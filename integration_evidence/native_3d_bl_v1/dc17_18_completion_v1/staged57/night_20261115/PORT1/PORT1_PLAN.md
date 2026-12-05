# PORT1 — port the engine's quality repair and its border long-edge splits into the local core

Rev 1, 2026-12-05. Author: Claude (solo implementer mode, user order 2026-11-29). User choice 2026-12-05: "1, then
fix" (port the old engine repair into the core first, then the size fix for new points, CS1 cause), then "1" (port
jobs 3 and 4 of the survey: the border long-edge splits and the quality repair ladder, rank-local).
Base: QC1 adopted (production `501cc10530`, chain commit `f1686c176f`; S reference `N/QC1/accepted_reference.json`).
N = `integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115`.
Survey: `N/PORT1/survey.txt` (read-only source map, all line numbers below come from it).

Rev 1 asks Codex for a DIRECTION review: is the design sound, and is the measure-first order right? Staged code,
sealed manifests and the release harness come in rev 2+, after the prototype measurement (section 5).

Item class: **changes the mesh** of ordinary mode S with more than one rank (the closure pass, QC1 2.3). Accepted only
under the user's rule: all standing gates pass and two runs with the same binary give the same files; these files
become the new S reference. Serial runs, OFF, CORE and every other mode stay identical (section 4).

## 1. Why (measured facts)

| # | Fact | Source |
|---|---|---|
| P1 | After the core, the engine does five jobs: (a) closed collapse census, 0 collapses; (b) ownership migration, 219,528 cells, ~8.2 s; (c) split of the long edges the core leaves at rank borders: 149 long, 34 splits; (d) quality repair: q-bad 74 -> 0, J-bad 70 -> 0, ~21 s on rank 0, ~16 s of it join_wait + communication; (e) final surface proof (~41 s rank 0), heights, final census. | survey 1 |
| P2 | 16 of the 78 cells that are bad at the engine quality entry are made AFTER the core, by (b)+(c), on ranks 3 and 5. The other 62 are core leftovers. | QC3 probe, survey 1c |
| P3 | No measure disagreement: on the 78 engine-bad cells the core margin (mean nodal tensor) and the engine census agree. Unknown for other targets. | QC3 probe, survey R1 |
| P4 | CS1: on today's target, after the core, all long edges sit at a rank border (87 in the PF2 probe); under the stretched (cyl) target, interior long edges also remain, because the spoke rule plus the averaged endpoint tensor refuse their splits. | `N/CS1/CS1_FINDINGS.txt` |
| P5 | Engine ladder today (QC1 B runs): move 440 tries / 100 commits, optimizer 99 / 82, topology 149 / 1. Pre-QC1: 2220/377, 722/432, 2900/35. So the optimizer and the move do almost all the work; topology is rare. | survey 2 |
| P6 | The core already has: interior move (`MovePoint`, Free points), surface move with `MoveVertex`/`BindMovedPoint` (`MoveRung`), the same optimizer (`OptimizeMetricMesh` in `PatchRepair::Optimize`), the full patch transaction (Copy/Relabel/Interface/Stage/Screen/Trial/Install), local and remote contact. It lacks: seeds for interior bad cells in the patch step, a generic collapse of a bad-cell vertex onto any star node, a cone reconnect, the debt-sum acceptance, a fine-placement retry, and border long-edge splits. | survey 3, gap table |

Goal of the item: the engine gets **zero** q/J-bad cells and **zero** size-bad (long) edges at its hand-over on the
standing target. Then the engine's (c) and (d) do no work (the ladder code is never reached; the quality entry
degenerates to census + accept, survey 1 note). Removing (b), (e) and the engine call itself are LATER items.

## 2. The change (design)

All new work runs in the **closure pass** only (pass 6, `options.closure`, more than one rank, patch repair on).
Passes 1-5 and the serial path are not touched.

### 2.1 Part A: border long edges become interior, then split (job c)

1. **Focus marks long edges too.** In `FocusBorders` (`CNativeLocalCore3DShift.cpp:310`), step 1 also marks the
   meeting points that are an endpoint of a long edge (`Length > LongEdge`, the core length of `Mesh::Length`, computed
   from the owned row's two nodal tensors) of an owned cell. The rest of the round (exchange, restricted meeting,
   `ShiftBorders(Lower)`) is unchanged, so every cell still goes to exactly one rank. The admission does not change
   (the marks are the same bit vector).
   - Effect: the cells around such an edge move to one rank, so the edge becomes interior there.
   - Two rounds stay (`FocusShiftRounds = 2`).
2. **Closure pass splits.** `RunPass`, patch-only branch with `closure`: run `SplitSweeps` (the existing split, the
   existing spoke rule, the existing `Blocked` test of border rings) BEFORE `QualityWork`. No collapse sweep.
   - Order: splits -> quality sweep -> patch step (QC1) -> ladder (2.2).
   - The split's new point keeps today's averaged tensor (the CS1 fix is the NEXT item, not this one).

### 2.2 Part B: the rank-local repair ladder (job d)

A new function `Mesh::LadderWork` in a new file `CNativeLocalCore3DLadder.cpp`, called last in the closure pass, after
`PatchWork`, only when `options.closure && surface`.

**Seeds.** Every live cell with `Margin < BadMargin` after the patch step. For each, its features in the engine order
(`RepairKeys`, survey 2): 4 vertices, 6 edges, 4 faces. A feature is **eligible** when every point of its star is not
frozen (no border point, not `Frozen` in the patch sense) and its star has at most 64 cells. Border features are left to
the engine (survey R3).

**Order.** A rank-local queue: the oldest epoch first, then the highest severity (sum of
`NormalizedShapeHingeDebt` over the feature's bad user cells), ties by the sorted point ids. A feature whose trial is
refused is blocked; it is reopened only when a committed edit changes its complete star (the engine's
`TouchRepairSupport` rule). No clock in any decision.

**Rungs per feature (the engine ladder, `EngineTrial.cpp:990/1217`), first approved wins:**

| Trial | Kind | Feature | Operator (shared function) |
|---|---|---|---|
| 0, 1, 2 | move | vertex | step 1, 1/2, 1/4 toward the centroid (surface neighbours if the vertex is on a physical face, else all star nodes); interior: the core move; surface: `MoveVertex` + `BindMovedPoint` on the patch's private context (the `MoveRung` path) |
| 3 | optimizer | any | `PatchRepair::Optimize` on the feature star (`OptimizeMetricMesh`, work 160, no clock) |
| 4..19 | topology | vertex | `CollapseVertex(old, v, apex)`, apex = (trial-4)-th star node in id order, at most 16 |
| 4..19 | topology | edge, face | `Reconnect(old, apex)`, same apex order |
| fine | optimizer | interior vertex | once per support: `Optimize` with `fine_placement = true` (engine 8.5s), when all other features of its cell are blocked |

Every candidate goes through the **existing** patch transaction: Copy -> Relabel -> Interface -> StageCells -> Screen
(no fixed point removed, memory, no new edge > `LongEdge`, exact positivity, local + remote contact) -> Trial (geometry
`Accept`, `WithinTolerance`, `OnEntityFace`, far rule) -> acceptance (2.3) -> Install. The core's trace rule stays: a
candidate that changes a surface edge trace is refused (`PatchRefusal::Traces`). So surface collapses and reconnects
that change traces are not ported in this item (survey R2; P5 says topology commits are rare).

### 2.3 Acceptance (one rule for the whole ladder)

A ladder candidate is accepted iff, over the old star and the fresh cells, measured with the core measure (q and J of
the mean nodal tensor; new points get their tensor as today):
1. the hinge-debt sum `sum NormalizedShapeHingeDebt(q, J)` falls by more than `1e-6` relative (the engine's
   `debt_progress` rule of `ValidateMetricChange(Repair)`, with the core's closure tolerance), AND
2. the changed-edge excess `sum max(0, L - 1.8)^2` does not rise (the engine's `MetricTrial` rule), AND
3. the fresh cell count is at most 128.

This is the engine rule, rebuilt on core measures. It is a strict decrease of one bounded quantity, so the ladder
cannot cycle (survey R6). It is used ONLY inside the ladder. The earlier closure work (QC1 rules) is unchanged.

Option for review: call the shared `ValidateMetricChange(old_count, before, fresh_count, measured, Repair, ...)`
(`CNativeMetric3D.hpp:138`) with a `PatchMetric` filled from core measures, instead of a re-implementation. I prefer
the shared call if `PatchMetric` can be filled without a `FrozenField`.

### 2.4 Caps, memory, determinism

- No clock in any decision. Caps: `LadderFeatureTrials = 19` (+1 fine), `LadderAttemptsPerPass = 400` (same order as
  `PatchClosureAttempts`), optimizer work 160 per trial, star <= 64 cells.
- Memory: the ladder's queue and its patch scratch are charged in the closure pass admission, the same way as the
  patch step (`PatchReserveBytes` pattern). The 19073 MiB job limit does not change.
- New point ids from the existing rank-strided `IdSequence`; so the result is a function of the rank count and inputs.
- Print-only (R11) under `options.timings`: one row per rank,
  `NATIVE3D_LOCAL_LADDER rank=<r> seeds=<n> features=<n> tried[move,opt,topo,fine]=... accepted[...]=...
  refused[<reason>...]=... bad_in=<n> bad_out=<n> long_split=<n> seconds=<t>`. No decision reads it. No new timer
  operation, no new `Session`/`CellState` field.

## 3. Acceptance of the item (gates)

1. Standing gates of ordinary mode S on G5 (both events): 5400 s, 19073 MiB with the job peak = sum of process peaks,
   physical validator, transfer, continued CFD, isolated restart, timer coverage 95 %, join agreement, owned proof
   faces sum. CL11 gates 1-7 on 4 events (as QC1).
2. Two runs with the same binary give the same six files (user rule). They become the new S reference.
3. Item result (report, not a gate unless the user says so): engine quality-entry q-bad and J-bad, engine
   `split_accepted`, engine size_bad at hand-over, engine quality-phase seconds; target zero / zero / zero.
4. Time: clean A/B against QC1 (A B B A A B). A time miss alone is OPEN for the user.
5. Shared-code safeguards (`R/shared_engine_regression_gates.json`) only if a shared function changes. The plan does
   not change any shared function; it only calls them.

## 4. What stays identical (executed identity checks in rev 2+)

Serial runs (no focus, no closure); mode OFF and CORE; G1, G2, GQ, G3 references; 2D. The closure pass runs only in S
with more than one rank, so every check that does not run it must give identical files.

## 5. Order of work (measure first)

1. **Prototype (scratch, no commit of production).** Apply A and B as a scratch patch on the QC1 build; run the frozen
   G5 event-1 replay (`N/QC0/run_replay.py`) and the cyl replay of CS1/QC3 (`N/QC3/run_replay.py`). Measure: bad cells
   and long edges at the engine hand-over, ladder rows, engine quality phase seconds, total time. Repeat once (same
   files?).
   Decision rule, written now: go on to staged code only if A+B lower the engine-bad cells at hand-over by at least
   half on today's target and do not raise them on the cyl target. Else: report, and stop the item (R5).
2. Rev 2 of this plan with the staged code and harness, Codex loop (stop rule for script-only findings).
3. Gates of section 3.

## 6. Risks and open points (for the review)

- R1 Measure: the ladder accepts by the core measure; the engine census decides at the end. P3 says they agree today;
  not known for the cyl target. The prototype measures it on both.
- R2 Geometry: the core refuses trace changes; the engine accepts them through `CheckReplacement`. Surface collapses
  are therefore not ported. If the prototype shows surface leftovers, a later item ports trace publication.
- R3 Borders: features with a border point are left to the engine. Part A plus the focus rounds should bring most bad
  cells inside one rank (QC1: 287 -> 14 border bad cells). The rest stays engine work.
- R4 Part A can move many cells (each long border edge pulls its cells). The prototype reports cells moved per round.
- R5 Spoke refusals (CS1) may refuse many of the border splits even when interior. The engine accepts 34 of 149 today
  with the same averaged tensor; the core may do about the same. The CS1 fix (next item) addresses the rest.
- R6 Gain is at most ~20 s per event on today's target (P1); the main value is that two engine jobs do no work, so
  the later removal of the engine call is possible.

Questions for Codex:
1. Is the ladder rule 2.3 (debt sum falls, excess does not rise) safe next to the QC1 closure rules that run before it?
2. Is 2.1 step 1 (focus also pulls long border edges) correct with the "each cell to exactly one rank" proof of QC1 2.2?
3. Should the ladder rather run before `PatchWork` (so the patch step sees fewer seeds), or last as planned?
4. Shared `ValidateMetricChange` call with a core-filled `PatchMetric`, or a local rule?
