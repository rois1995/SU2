# PC1 — phase-entry census without repair-queue churn (rev 5, 2026-11-29; released by Codex pass 4, its notes applied)

Author: Claude (solo mode, user order 2026-11-29). Reviewer: Codex (read-only) until "No blocker: release".
Evidence folder: `R/night_20261115/PC1/` (R = `integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57`).
Source base: `e1fd6a4e02` (FP4 accepted, build690, test binary sha256 `01915e72…3c52`).

## 1. Problem and measurement

At the entry to the quality phase, `EngineControl::CompletePhaseEntry` (`Common/src/adaptation/native_engine3d/EngineControl.cpp:585-645`)
1. calls `Selection::ChangePhase(true, ...)` (`EngineSelectionCensus.cpp:185-238`), then
2. measures q/J of every cell whose census row has no shape (`EngineCensus::Measure`, rows come from construction,
   which skips shape), each through `Selection::RefreshQuality` (`EngineSelectionCensus.cpp:257-318`).

In step 1, `track_repairs = true` and every unmeasured row has `quality_valid = false`, so `UpdateRepairs` calls
`AddRepairs` for EVERY cell: 4 vertex + 6 edge + 4 face features, each an insert into `repair_users`, `repair_queue`,
`repair_severity`, `repair_severity_queue` (unmeasured weight 2 per `RepairWeight`, `EngineSelectionQueues.cpp:110-128`).
In step 2, for every cell that the census finds good, `UpdateRepairWeight` removes weight 2 and adds weight 1 to each
of its 14 features (an erase and an insert into the `std::set` severity queue each), then `UpdateRepairs` →
`RemoveRepairs` removes it again, and `FinishRepairs` erases the zero-user features.

Measured (perf, LBR call graphs, 400 Hz, rank 4 of a frozen CL4 event-1 replay on build690,
`R/night_20261115/PC1/profile_A/`, window `construction_entry` 17:09:06 → `quality_entry` 17:09:24, 7095 samples = 17.7 s):

| Part of the window | seconds | share |
|---|---|---|
| repair-queue work inside the census (`UpdateRepairWeight`, `RemoveRepairs`, `FinishRepairs`, severity set insert/erase) | 6.42 | 36.2 % |
| repair-queue work inside `ChangePhase` (`AddRepairs` for all cells) | 5.62 | 31.7 % |
| census measurement (`ValidateMetricPatch` 3.66 s, field, features) | 4.56 | 25.7 % |
| `ChangePhase` consistency checks | 0.70 | 4.0 % |
| MPI / other | 0.43 | 2.5 % |

Top self symbols: `std::set<pair<long double,RepairFeature>>::insert` 15.0 %, its `equal_range` (erase) 14.1 %,
`AddRepairSeverity` 7.8 %, `RemoveRepairs` 7.5 %, `RemoveRepairSeverity` 7.1 %, `AddRepairs` 6.3 %.
CL7 (events 2-4) shows the same pattern per rank: census 4.7-9.6 s + scheduling 2.2-5.5 s, the rest waits
(`PC1/pe_diff.py`; note: its timer deltas run from `construction_entry` to the next timer checkpoint, `exit`, so they also hold quality time; the A/B interval uses `elapsed` on the paired stage rows). **[proven pattern]**

So about 68 % of the phase entry is the build-up and tear-down of repair demand for cells that are good.

## 2. Change (one rule)

**Rule.** A cell whose shape has not been measured has no repair demand yet. Its demand is decided once, when the
phase census measures it. This is how `RefreshQuality` already decides demand (`UpdateRepairs` adds a missing demand,
removes a stale one); the change only stops `ChangePhase` from seeding a demand that the census must re-decide.

Code:
1. `Selection::RepairNeeded(const CellState&) const` — new private helper with the exact predicate that
   `UpdateRepairs` (`EngineSelectionQueues.cpp:493-502`) and `RestoreRepairState` (`:731-736`) use today (with the
   `track_repairs` guard). Both call sites use it. No behaviour change (pure refactor).
2. `Selection::ChangePhase(bool improvement, const Owned&, identity, bool defer_unmeasured = false)`.
   At the start of the call, deferral is active only when `improvement && defer_unmeasured` AND the incoming repair
   state is empty: `queues.cell_repairs`, `queues.repair_users` and `queues.repair_zero` are all empty (pass 1,
   blocker 1: a later quality entry can carry feature history — users, epoch, blocked, fine state — from an earlier
   pass, and the legacy order keeps that history alive; with an empty incoming state there is no history to keep).
   If the incoming state is not empty, the whole call runs the legacy path.
   With deferral active, a row that "needs quality refresh" —
   `!row.shape_measured || (!heights.empty() && !row.debt.height_measured)` (one private predicate
   `NeedsQualityRefresh(row)`, the same test that builds `initial` for existing rows in `CompletePhaseEntry`,
   `EngineControl.cpp:606-611`; `heights` is `options.wall_heights`, constructors `EngineControl.cpp:316`,
   `EngineOwnership.cpp:323`) keeps all version / vertex / edge checks and the `valid` / `target_valid` update, but
   skips `UpdateRepairs` and `UpdateRepairWeight`. All other rows are handled as today. `ChangePhase` returns the
   number of deferred rows (`size_t`); legacy callers ignore it.
3. Enable decision, agreed on the whole communicator (pass 2, blocker 1). One inline helper
   `DeferPhaseRepairs(const EngineOptions&)` = `options.close_construction_collapse &&
   SU2NativeLocal3D::FP3Probe() == SU2NativeLocal3D::CollapseProbe::None`. `close_construction_collapse` is true only in
   mode S after the core completed step C (`NativeRemeshRun.inc:831-832`); every lab value of `SU2_NATIVE_FP3_PROBE`
   (1 Core, 2 Engine, 3 FP3B, 4 FP3D, 5 SC1Off, 6 SC1Count) gives false, so each lab control keeps the legacy path and
   its historical reference. The helper value is added as one more bit (`32 * int(DeferPhaseRepairs(options))`) to the
   EXISTING mode agreement pair in `EngineSetup::CheckInitialWallPolicies` (`EngineSetup.cpp:99-102`, today
   `16*surface_target + 2*intent + bidirectional`, MIN and MAX): a rank mismatch fails the setup with the existing
   message. No new collective; for every control the bit is 0, so the reduced values and call counts are unchanged.
   (In mode S the remesher already agrees the probe, `NativeRemeshRun.inc:244-248`; the engine agreement also covers
   a direct `AdaptMetric` call.) After setup, the helper is equal on all ranks for the whole engine call (options and
   the cached probe do not change).
   `CompletePhaseEntry` passes `defer_unmeasured = repairing && DeferPhaseRepairs(options)`. The empty-incoming-state
   test of item 2 stays rank-local: a rank with history takes the legacy path for its own rows; that is correct per
   rank. All other callers of `ChangePhase` (construction entries `EngineControl.cpp:500`, `:1430`, `:1516`,
   surface-repair entry `:547`, ownership `EngineOwnership.cpp:453`) keep the default `false`. The surface-repair entry
   has no shape census after it, so it must not defer.
4. Demand-membership check (pass 1 blocker 2, pass 2 blocker 1). `Measure` ends in its own collective join vote
   (`EngineCensus.cpp:362-369`), so `measured` is equal on all ranks. When `measured && repairing &&
   DeferPhaseRepairs(options)` (collective), EVERY rank — ranks with zero rows and ranks that took the local legacy
   path included — runs, before `PrioritizeGeometrySplits` and `PhaseOwnership`, one block under a NEW
   `SU2NativeTiming3D::Scope scheduling(SU2NativeTiming3D::Operation::Scheduling)` (pass 2, blocker 2: the existing
   Scheduling scope ends before `Measure`):
   `try { selection.CheckRepairMembership(working); [print, item 5] } catch (const std::exception& e) { failure.Set(2, 0, e.what()); }`
   then a NEW `context.exchange.Vote(context, failure)`; a false vote returns false. `CheckRepairMembership` throws
   `std::logic_error` when any working cell lacks a census row, a census row lacks a working cell, or
   `RepairNeeded(row) != queues.cell_repairs.count(id)`. It checks the cell-level membership only; it does not compare
   feature users, epochs, blocked bits, the two queues or bytes (these follow from membership at an empty incoming
   state, §3; Codex pass 2 confirmed). The check is valid on the legacy path too. One extra vote per deferred entry.
5. Print-only evidence (R11, under `options.timings`, inside the item-4 scope): one row per rank and enabled entry,
   `NATIVE3D_PHASE_DEFER rank=<r> deferred=<rows deferred in ChangePhase> refreshed=<initial.size()> repairs=<cell_repairs.size() after the census>`.
   No decision reads it.

If `Measure` returns false, the engine stops at once (`CompletePhaseEntry` returns false). No repair candidate is
selected from a partial census, but finalization still reads the queue count, the selection storage and (when
eligible) rejected-cell diagnostics (`EngineControl.cpp:139`, `:259`). On a failed deferred census these show the
partial state (deferred rows have no demand). This is a report difference only, on a run that already failed.

6. Timer name for the first-event reference decode (T1; pass 3 blocker). Where the 7.2 s unnamed span is:
   the build690 perf profile of rank 4 (`PC1/profile_A/perf.rank4.data`, 1-s buckets of the outermost engine frame
   after the remesh start) shows `CNativeRemesher3D::Remesh` then `SU2Native3D::DecodeReferenceImpl` (with
   `MappedFacetReference` construction and `MappedFacetReference::ValidateSurface`) for about 7 s, right before
   `BoundaryParameterState::WithMobilityPolicy` (the named `mobility_policy`). The call is `LoadReference(...)` in
   `RemeshRun::PrepareReference` (`NativeRemeshRun.inc:273-278`, body `CNativeReferenceIO3D.cpp:308-402`, decode
   `:303`). It runs only when the publication has no reference yet (`!pending->state.original`), i.e. in the first event.
   Change: that `LoadReference` call is wrapped in
   `std::optional<SU2NativeTiming3D::Scope> decode; if (control.timings && surface_mode && probe == int(SU2NativeLocal3D::CollapseProbe::None)) decode.emplace(SU2NativeTiming3D::Operation::Import);`
   the load result is captured in a local `bool`, and `decode.reset()` runs right after the call, before either return
   path is handled. (A fresh isolated S restart also has no retained reference and takes the same scope.) Existing operation `Import` (reading and decoding the reference is an
   import of the original geometry); its phase is the current phase (Preparation). The `World::elect`
   Communication scopes inside `LoadReference` nest in it. Guard: `surface_mode && probe == None` is the remesher's
   own mode-S default condition (`CNativeRemesher3D.cpp:249-253`, agreed across ranks at `NativeRemeshRun.inc:250-253`);
   OFF, CORE, BL and every lab probe keep their timer rows exactly (no new scope there). No result reads a timer
   (R11 style); with timings off the scope does nothing (`CNativeTimerTree3D.hpp:480`).
   Expected effect: event-1 unattributed time of mode S falls by about 6-7 s per rank (coverage up by ~1.5-2 points).

## 3. What changes in the results

- Same membership: after the census, `cell_repairs`, `repair_users` (users, epoch, blocked) and `repair_queue` hold the
  same keys as today. `repair_epoch` does not advance during the phase entry (it advances per round,
  `EngineAdapt.cpp:514-516`), and every demand is new, so epochs are equal.
- Same per-cell severity (`repair_cell_severity`), same `repair_bytes` after the census, empty `repair_zero`.
- Feature severity totals may differ in the last bits. Today a feature total starts at `2k` (k unmeasured users of
  weight 2). In `RefreshQuality`, membership is updated before the reweight: a good cell leaves with its old weight
  (`-2`, then `UpdateRepairWeight` finds no repairs); a bad cell stays and is reweighted (`-2 + w`), in `long double`;
  a bad weight `w` < 1 added to an integer total loses its low bits. With the
  change, a total is the plain sum of the bad weights. Two features with the same bad cells now tie exactly and are
  ordered by key; today the tie order follows rounding noise. `RestoreRepairState` (migration) already rebuilds totals
  as plain sums, so the new totals are the ones migration makes.
- `repair_bytes` and the live `Selection::Bytes()` inside the phase entry go down (no transient demand for all
  cells). Admission and donor import charge live bytes (`EngineExchange.cpp:108`, `EngineSelectionCensus.cpp:4`), so a
  batch retry or a storage refusal at the same ceiling can change in mode S. This can only admit more, never less.
- So mode S meshes MAY change (repair order in quality). PC1 is therefore a mesh-changing item for mode S under the
  user rule: all standing gates pass and two runs with the same binary give the same files; these files are then
  the new S reference. All other modes (OFF, CORE, G2, GQ, G3, `saved_current`, 2D) do not reach the new branch and
  must stay identical to their references.

## 4. Steps and gates

Timer attribution (pass 1 blocker 4, pass 2 blocker 2).
- PC1 removes named work only (Scheduling in `ChangePhase`, Census in `Measure`) and adds no unnamed work: the
  check, the vote and the print run under the new Scheduling scope of item 4 (the vote's own Communication scope
  nests inside it).
- Where the unattributed time is today. The coverage ledger counts root-exclusive time plus the `unattributed`
  rows (`CNativeTimerTree3D.hpp:354-364`). The phase `unattributed` rows are small (CL7 rank 4: construction
  0.03-0.29 s, quality ≤ 0.03 s, final proof ≤ 0.005 s per event). The rest is root-exclusive time, reported as
  preparation time. The only runs with span rows (`NATIVE3D_UNATTRIBUTED_SPANS`, printed with lab value 6) are the
  SC1 count runs (`SC1/G5/build682/count/trial1/full682_run1/rank_output/1/rank.{3,4}/stdout`): event 1 rank 3
  9.20 s of 9.44 s, of which ONE span is 7.22 s (0.21 → 7.43 s after the root start, between two `World::elect`
  Communication scopes at `CNativeDistributed2D.hpp:92`, in the first-event reference preparation); event 2
  1.40 s in pieces ≤ 0.64 s (the largest after `EngineAdapt.cpp:372`). **[proven rows]**
- How it gets names: item 6 (T1) names the 7.2 s first-event span as `Import` in mode S (its site is found with the
  perf profile, item 6). The guard keeps the exact control rows of every other mode. The remaining ~2 s in event 1
  and ~1.4 s in later events are pieces ≤ 0.65 s; they stay unnamed and are reported.
- Headroom for PC1. Coverage = 1 − U/T falls only because T falls. Worst accepted rank: CL7 event 1 rank 4,
  97.25 % (U ≈ 8.9 s, T 324 s); removing 12 s gives ≈ 97.1 %. G5 S1 event 1 rank 3 97.87 % (U 9.33 s of 438 s)
  → ≈ 97.8 %; event 2 99.0 % → ≈ 98.9 %. The run-to-run change of U seen on CL7 → CL7r rank 4 (8.91 → 9.33 s) is
  0.13 points; the margin to 95 % is about 2 points (≈ 6.5 s at T = 312 s). The projection is an estimate; the
  95 % per-rank gate stays a gate in the B replay report, in G5 and in the loop runs, unchanged. The exact control
  timer rows stay exact (the controls do not reach any new scope: item 4 is gated by the collective enable).

1. Source check (R4), one list of contradictions, before the first edit.
2. Stage the build690 test binary (sha256 `01915e72…3c52`) to `PC1/build690_bin/test_driver` before any rebuild.
3. Code (items 1-6 above), build691 (`-j2`, nice 19). Fixture `[.][PC1][mpi]` (2 ranks, new, hidden so the G1
   table does not change), patterned on "Metric lifecycle disagreement is refused collectively"
   (`UnitTests/Common/adaptation/CNativeDistributed3D_tests.cpp:5306-5313`): both ranks call `AdaptMetric`, rank 0
   with `options.close_construction_collapse = true`, rank 1 with `false`, probe 0; both results are invalid with
   "intent differs across workers" and the input bytes are unchanged. A second section with both `true` runs to a
   valid result on both ranks (the agreement accepts equal bits).
4. Offline replay: frozen CL4 event-1 replay A (staged build690) and B (build691), back to back, with the same
   unprofiled runner (`PC1/run_profile.py --no-perf --driver ...`). Report per rank the `construction_entry` →
   `quality_entry` interval (difference of `elapsed` on the two stage rows), native maxima, `NATIVE3D_QUALITY` queue counts, `NATIVE3D_STORAGE` bytes, the
   `NATIVE3D_PHASE_DEFER` rows (B: present on all six ranks with `deferred` = `refreshed` at the first quality entry;
   A: absent), the event-1 preparation `import` calls and exclusive seconds (B: one more call, up by the decode time; A: unchanged), per-rank
   coverage, and the mesh hash. Expected: the interval on the slowest rank falls by ≥ 50 %. Not a gate by itself;
   a rise of the native maximum above 5 % is a stop.
5. Scoped standing set (the 12 parts of FP4/CAP1: G1 serial/2/4, G2, GQ, first-collapse, exact C492, merit 481,
   native 2D, saved_current, G3, G4) — all must pass with their references unchanged. G1 covers the refactor of
   `RepairNeeded`. No `NATIVE3D_PHASE_DEFER` row may appear in any control.
6. G5 S1 and S2 on build691 with the FP4 gate definitions (`FP4/inputs/FP4_PLAN.md` §3: all standing gates of both
   events, both isolated restarts, 95 % coverage, peak sums, and the FP4 certificate-reuse checks: `proof_reused > 0`
   in event 2): S2 = S1 byte for byte; in each event the sum over ranks of `deferred` in `NATIVE3D_PHASE_DEFER` is > 0
   (else FAILED: the deferral did not act). If S1
   equals the FP4/CAP1 files, PC1 is "identical results" for these inputs; otherwise S1 = S2 become the new S
   reference (`PC1/accepted_reference.json`).
7. CL8 loop run (sealed CL4 config) + same-binary repeat CL8r, with the CL7 checks (validation, event gates,
   marker/tolerance wiring, strong proof check, FP4 reuse counters, `deferred` > 0 in every event, the 12 payloads equal). Report the phase-entry interval and native
   maxima against CL7.
8. Commit after each passed sub-step; progress file; handoff bullet.

Not evaluated by this plan: full OFF and CORE payload identity beyond the scoped controls (the branch is unreachable
there: `close_construction_collapse` is false, `NativeRemeshRun.inc:781-782`).

Failure handling: R5 (one diagnosis ≤ 60 min, one wiring correction, else revert).

## 5. Assumptions

| Assumption | Status |
|---|---|
| The repair churn is the main phase-entry cost | proven (perf, §1) |
| Census rows of deferred cells always get `RefreshQuality` (cells in `initial` are all measured or the engine stops) | confirmed by Codex pass 1; enforced by the membership check (item 4) |
| `repair_epoch` constant during the phase entry | proven by source (`EngineAdapt.cpp:514-516` only) — review to confirm |
| No decision reads repair state between `ChangePhase` and the end of the census | confirmed by Codex pass 1, except live-byte admission (§3) |
| The incoming repair state is empty at the first quality entry of an engine call | to be shown by the `NATIVE3D_PHASE_DEFER` rows (B replay, G5) |
| Mesh change in S, if any, comes from severity totals (exact ties and low-bit reordering of nearly equal totals) or from live-byte admission | inferred (§3); covered by the two-run rule |
