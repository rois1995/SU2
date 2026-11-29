# PC1 source check (R4), 2026-11-29

Plan: `PC1/inputs/PC1_PLAN.md` rev 5, sha256 69018c5c15e4e5add957aa1e2919dbb8484d958890ef34e79501803eae6c4cec
(Codex passes 1-4, `reviewer_handoff/scripts/s17/codex_review_pc1_pass{1..4}.md`, pass 4 "No blocker: release").
Base: e1fd6a4e02 (FP4 accepted, build690).

All contradictions found, one list:

1. Reading used. Item 3 says `defer_unmeasured = repairing && DeferPhaseRepairs(options)`. `CompletePhaseEntry` calls
   `ChangePhase` only when `!refine_geometry` (EngineControl.cpp). The code uses
   `repairing && !refine_geometry && DeferPhaseRepairs(options)` for both the deferral and the membership check, so the
   check runs exactly where a deferral can happen. `refine_geometry` is an engine-wide argument, so the decision stays
   collective.
2. Reading used. Item 3 names "one inline helper" without a place. `DeferPhaseRepairs` is an inline function in
   `native_engine3d/EngineControl.hpp`, which both `EngineSetup.cpp` and `EngineControl.cpp` see (single translation
   unit `CNativeEngine3D.cpp`).
3. Reading used. Step 3 of §4 says the agreeing section "runs to a valid result on both ranks". The fixture it is
   patterned on ("Metric improvement isolates remaining shape debt after construction") does not require a valid
   result. The PC1 section requires: quality entry seen on every rank, every cell shape-measured there, at least one
   bad cell, every bad cell with repair demand, no "Phase repair check" and no "intent differs" reason, input bytes
   unchanged.
4. Print-only. The `NATIVE3D_PHASE_DEFER` row prints `refreshed` as the size of `initial` (the census list), which also
   holds cells without a census row (they take `Add`); for mode S at the first quality entry all rows exist.

No contradiction without a clear reading.
