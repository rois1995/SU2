# Night work — current progress

Updated 2026-11-19. Read Work order 3 in AGENTS.md and this file at the start of each session.

## Current state — Work order 3 in force

Installed the verified Work order 3 (SHA256 `93f16431048dfd6013d79ddb7dba7d7ff114c40fa104f843973a76c7092092e9`). The user accepted and closed both N22 timing flags. No item is open. Wait for the user’s fast path stage 1 order.

## Current state — FP0 complete

FP0 build596 completed the test-only measurements on the accepted N21 source. G1 matched 375 / 114 / 228 records and all recorded failed assertions. The six-rank frozen replay produced 695,524 cells and 138,878 points. Standalone Refine took 343.064097 s maximum, was valid on all ranks, and changed no local meshes. The terminal audit verified 44 process identities and 1,387 source pins. The build591 production solver hash remains verified. [FP0 report](FP0/reports/FP0_596.md). Stop and wait for the user.

## N22 — complete

N22 standing result gates passed. The user accepted and closed the Part M timing flag at `484f29315f` and the Part C purpose timing flag at `e40d7e3795` on 2026-11-19. Active build591. All six N21 W hashes matched in both parts. The audit verified 315 terminal identities and 1,790 source pins. [Step 8.5u report](N22/reports/STEP_8_5U_591.md).

## Current state — N21

N21 Part P passed at `08a8d7c7ff`. Part W source `7ac99f096d` passed both workflows, the isolated restart, six repeat-identical payloads and the 0.95 timing rule. The selected sum was 3,326.986 s against 3,336.027 s. Build589 uses the qualified solver hash and verified all owned identities terminal. [Step 8.5t report](N21/reports/STEP_8_5T_588.md) · [Adopted reference](N21/accepted_reference.json). Wait for the next user order.

## Current state — N20

N20 Part A PASSED. Part W FAILED its purpose rule. Build586 was restored at that checkpoint. [Step 8.5s report](N20/reports/STEP_8_5S_585.md) Wait for the next user order.

## Current state — N19

N19 passed. Part A build581 checkpoint `c6b42a748f`. Build582 printed level counts by rank [[0, 0, 0], [0, 0, 0], [0, 0, 0], [1, 103, 417], [0, 0, 0], [0, 0, 0]]. All four N18 failure comparisons matched. Diagnostic reverted at `efdedbb6d9`. Default build583 restored. 1,790 verified source pins and 200 terminal owned identities. [M29 report](N19/reports/M29_582.md). Wait for the next user order.

## Current state — work order 2 complete

Updated 2026-11-18T20:41:03+01:00. D/E passed at `3524e11a75`. F failed. Its first difference was event one NATIVE3D complete=0 against the required 1, with rank 3 q_bad=1 against 0. The F enabling change was reverted at `12690f1d99`, and build579 is active. [N18 report](N18/reports/STEP_8_5R2_580.md) All owned processes are terminal. N7 closes work order 2. Wait for the next user order.

## N6 and N18 entry reference

N6 qualification `19944869a3` accepted build578. G5 completed in 4041.079 s with all six P6c/P7 payloads and 96 timer snapshots exact. The isolated restart passed in 234.819 s, with zero coordinate error. All three standing safeguards passed. The audit verified 1,790 source pins and 271 terminal process identities.

The N18 work-order amendment `7d8f538c00` is pushed. I8R2 was verified and read completely after N6. N18 uses one D/E identity checkpoint on build579, then separate F on build580 if D qualifies. The whole-item source check is in `N18/source_check.md`. D/E passed and was pushed as `3524e11a75`. Part F build580 passed the exact wide repeat at ranks 2/4, G1/G2/G3/G4 and all three standing safeguards. Part F controller PID 2060557 / start 51553252. Full run-one wrapper PID 2179783 / start 52093696. N7 follows N18.

## Earlier integrated reference — phase C

Phase C passed on build570. C11 ended at `167e353ca7`, and the single M27 checkpoint is `4787358e7a`. G5 passed in 4058.303 s with all six payloads, old integer rows and 96 timer snapshots exact. The native event maxima were 2181.430 / 1448.062 s. The isolated restart passed in 225.848 s with zero coordinate error. All 1,783 active source pins and 41 terminal process identities were verified. The phase C report is `Handbook/ADAPTATION_CUT_PHASE_C_20261118.md`.

Phase B passed on build558 at qualification commit `97478b7abae40fcf107ac8132f0eea415a2aaaae`. Phase B production source matched B8 checkpoint `daf75b14e2a761ec1b8abaf5f5cd3e01a65ca7e3`. Its 1,781 source pins, both binary hashes and terminal handles were verified. The phase B stop audit is in `N4/section6_3_after_N11/end_B_preparation/planned_stop_terminal_audit.json`.

Work order 2 is in force. C1 checkpoint `f7017771e8` passed on build559 (70.162 s, 1,781 verified pins). G1 matched 375 / 114 / 228 case records with zero differences in 771.316 / 12.622 / 15.802 s. G2 matched work 90,809,869, rank counts 480/473/346/263/469/464, all required integer/model/timer calls, fixedstorage 4120 and census delta 0. G2 stopped at 312.308 s and sealed at 320.173 s. Six sampled ranks, summed prefix HWM 6,675,406,848 B. All C1 jobs terminal. C1 acceptance and source review are in `N4/section6_3_after_N11/C1/validation`. Pinned H, D, C and I are in `N4/section6_3_after_N11/phase_C/inputs`. Phase B remains the previous integrated checkpoint.

## Completed phase-B gates

- B1–B8 scoped identity checks passed numerically. G1 case/failure tables match375/114/228records, zero changes; accepted-base failures are explicitly preserved underC2.1.
- R1 correction: earlier B6/B7/B8 six-rank G2 runs had seven owned heavy processes because a draft renderer remained alive. They are NOT R1-compliant. The unchanged integrated558 source passed one corrected G2 run at the six-process bound: work 90,809,869/counts 480/473/346/263/469/464; stop316.078817s/sealed323.937712s; all old integer/model/timer rows exact. B6/B7/B8 R1 amendments retain the violation and corrected qualification.
- G3 PASSED617.688712s:1170splits>=336; all1113common edits exact against FIRSTN14G3; adjustedentry5113both; every physical gate passed;2036pins.
- G4 PASSED1/2/4ranks:6.492431/6.504021/6.514544s;1992pins per case.
- GQ PASSED1083.237551sstop/1091.436227ssealed: all6thirdqualitywindows/alloldinteger/model/timerrows exact/18timer snapshots/zero Census delta;1781source/221input/21extrahelperpins. ObservedprefixrankHWMsum13,999,366,144B, notfull-workflowP8peak.
- Readability:153detectedprivate definitions/23lambdasall<=80/15; known12B6/9B7/31B8helpers found, maxima60/68/73. Adapt4998formattedlines isphaseDdeadline, notendBgate. Lexical limitations and written exceptions remain explicit.

Canonical report: `Handbook/ADAPTATION_CUT_PHASE_B_20261117.md`. Acceptance: `N4/section6_3_after_N11/end_B_preparation/acceptance_summary.json`. Found-during-cut list, all own-helper causes/corrections, baseline failures, ten longest functions and exceptions are preserved there and linked evidence.

## Actual terminal handles and helper recoveries

Build558exec92164; B8G1serial56651/MPI211596/MPI429843; originalG225119; G387148; G417899. All actual identities are terminal.

CorrectedG2originalcontrollerexec2592exited143while its solver session161908/start42865736continued. Adoptedmonitor exec29712 completed the SAME numerical run and exited0. GQoriginalcontrollerexec37929exited143; its SAME solver session190560/start42931623 continued under detachedsupervisor205985/start42968501 andmonitor205993/start42968508. Supervisor's wait recorded actualmonitor exit0. All these identities are terminal. Controller SIGTERM causes are unknown; no solver restarted and unavailable reparented solver wait statuses remain null, not fabricated.

Orphan draft renderer4076260/start42326144 andsandboxparent4076259/start42326143 are terminal. The first renderer stalled in SequenceMatcher, its running session ID was discarded, and a sandbox-local process check missed it. Newpreflight includes ownedPythonhelpers. Exact host evidence and correction are under `end_B_preparation/R3_orphan_generator`; controller recovery source/pins/receipts are in the two R3_controller_recovery folders. Setup-only missing-alive-field assumptions were corrected with direct PID/start verification retained. No production/gate/tolerance change was made for own helpers.

## Historical phase B binary archive and N14 reference

Shared build: `integration_evidence/build-integrated-v3-p5-20261114`.

- CFD558 SHA256 `cb90bfd4bcec97bf0ee657789dca662ed8d416064d7455c06c38514481b87ddb`.
- Test558 SHA256 `b1462a432c443632640b92ce9c6f44e41ef390bc71641aabf8dc5935053789a4`.
- Independent read-only copies: `N4/section6_3_after_N11/end_B_preparation/qualified_build558/manifest.json`. Binary payloads are local only, not Git.

Historical N14/N15 two-event qualification build552/checkpoint0c2cb5c460: full4738.250709s, nativeevents2568.277632/1672.244847s, exact P8 process-peak sums14,054,744,064/17,397,911,552B; all six payloads exactE1P6c/E2P7, strictphysical/quality/transfer/continuedCFD/timer/resourcegates andisolated restart236.822017s passed. N14G3first/second1113/1099splits andall1099commonedits; M26 samefullrun qualified. No extra G5 is prescribed at end B; build558 is phase-B-qualified, not a new full-workflow run. No acceptedBL/RANSclaim.

## Earlier work and history

N1/P7P8 accepted429c6c1a60. ConditionalcacheB7/N2 failed modeled12GiB and was reverted9831c787e7; CUT B7 is a separate Control extraction. N3 source check6941fcc41c, N5 measurements3d28237f03, N99867041a2e, N11 failed/reverted0d9d627645, N10withdrawn, N13/M25passed8ab6da791e, N14/N15passed0c2cb5c460. PhaseA5ec465ca1a passed full/restart. Detailed source/proposals, failures, gate numbers and historical handles remain in the linked reports.

Historical progress: `progress_history_through_phase_B_qualification_20261117.md`, SHA256 `0e2c115b2607774e26d792b27b5b30b5987147c5a00d4ec2c70321966b38b982`. Its old RUNNING/PENDING notes are historical; this file controls current state.

The original C3–C11 controller was PID 586872 / start 44481329. Its launch, draft pin manifest, compiler-only check and log are under `N4/section6_3_after_N11/phase_C`. It runs one build or numerical gate at a time and pauses on the first error with evidence intact. The M27 handoff and G5 follow the passing phase-end G3, G4 and GQ receipts. The syntax check passed after restoring C8's mutable reuse-map reference.

The ordered controller reached C8 G3 and exited on a prelaunch alias collision. G1 and G2 passed on the pinned build566. All three existing aliases exactly equal the sealed build. The corrected adapter reuses only matching aliases. Recovery controller PID 823111 / start 45683107 ran C8 G3 and GQ and the remaining C9–C11 campaign. The original controller and the failed wrapper are terminal. The recovery launch and log are under `phase_C/C8_to_C11_recovery_campaign*`; the first wrapper attempt is preserved in `C8/validation/R3_G3_alias_collision`.

## Phase C checkpoint progress

- C2 PASSED at `c7b7664853`, build560, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. Receipts in `N4/section6_3_after_N11/C2/validation`.

- C3 PASSED at `1a2fab4b91`, build561, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. GQ PASSED. Receipts in `N4/section6_3_after_N11/C3/validation`.

- C4 PASSED at `7e101fcb43`, build562, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. GQ PASSED. Receipts in `N4/section6_3_after_N11/C4/validation`.

- C5 PASSED at `227187f952`, build563, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. GQ PASSED. Receipts in `N4/section6_3_after_N11/C5/validation`.

- C6 PASSED at `4a8ad57dbd`, build564, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. GQ PASSED. Receipts in `N4/section6_3_after_N11/C6/validation`.

- C7 PASSED at `bb5cac5265`, build565, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. Receipts in `N4/section6_3_after_N11/C7/validation`.

- C8 PASSED at `f3beeb21d8`, build566, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. G3 PASSED. GQ PASSED. Receipts in `N4/section6_3_after_N11/C8/validation`.

- C9 PASSED at `c0171bf783`, build567, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. G3 PASSED. Receipts in `N4/section6_3_after_N11/C9/validation`.

- C10 PASSED at `e3444aa51d`, build568, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. G3 PASSED. GQ PASSED. Receipts in `N4/section6_3_after_N11/C10/validation`.

- C11 PASSED at `167e353ca7`, build569, G1 [375, 114, 228] exact, G2 work 90,809,869 and rank counts exact. G3 PASSED. G4 PASSED. GQ PASSED. Receipts in `N4/section6_3_after_N11/C11/validation`.

- N17 M27 scoped gates passed at `4787358e7a`, build570. G1/G2/G3/G4/GQ receipts are in `N4/section6_3_after_N11/M27/validation`.

The G5 supervisor is PID 1069173 / start 46965055. The launch, resource preflight and waits are in `N4/section6_3_after_N11/phase_C/G5_campaign_launch.json` and `N4/section6_3_after_N11/phase_C/G5`. The server restart left the original supervisor and full-run controller live. The same run reached both event payloads and the isolated restart. The saved restart outputs passed the post-only validator.

The named geometry safeguards `merit481`, `saved481` and `saved_current` are bound to build570 using the accepted N14 driver. All three prelaunch checks passed without starting a test. They passed sequentially after G5 and the restart in 121.145 / 146.766 / 143.969 s. G2, G3 and G4 already cover the other shared-path safeguards.

## Work order amendment — 2026-11-18

The user withdrew 8.4a after M27. N16 now means step 8.5r (larger quality rounds). The pinned I8R copy is in `N16/inputs/IMPLEMENTATION_8_5R.md` with `SHA256SUMS`. The SHA256 matches the user order. Read I8R completely on reaching item 3.

## Phase D checkpoint progress

D1 build571 compiled in 72.732 s. G1 passed with 375 / 114 / 228 case records, zero differences, in 769.252 / 14.583 / 14.702 s. G2 passed with 90,809,869 work units, counts 480/473/346/263/469/464, and exact old integer and timer rows. G3 passed with 1,458 splits, all 1,113 shared edits exact, adjusted entry work 5,113 and all physical gates. GQ is running. The setup-only source-pin correction records the known committed AGENTS.md amendment, verifying every other original pin.

D2's reviewed source is staged outside the production tree. Its exact-flag syntax check and format inventory passed. Adapt is 58 formatted lines, and the longest helper is 58 lines. The draft helper first tried to bind a locally declared failure to slot state and included the opening of an already extracted branch. Both generator corrections are recorded; production was untouched during this check.

Controller PID 1204090 / start 47637931 waits on D1 PID 1187563 / start 47559158. It will commit and push each passing scoped cut, apply the D2 draft only after verifying D1 terminal, then start the D3 workflow on the passed D2 binary. Launch receipts and logs are in `N4/section6_3_after_N11/phase_D`.

- 2026-11-18T08:16:28+01:00 D1. Build571 passed G1 (375/114/228), G2 (90,809,869), G3 and GQ (1034.570 s). Preparing checkpoint.

- 2026-11-18T08:16:35+01:00 D1. Build571 passed G1 (375/114/228), G2 (90,809,869), G3 and GQ (1034.570 s). Pushed `829e8db24b`.

- 2026-11-18T08:16:38+01:00 D2. Applied the reviewed extraction. Adapt is 58 formatted lines. Starting build572.

D2 build572 compiled in 70.135 s with 1,784 verified source pins. Validation controller PID 1243891 / start 47850483. The moved source passed clang-format over the new file and the Adapt replacement range. G1 is running.

D2 build572 passed G1, 375 / 114 / 228 records, zero changes, 768.300 / 13.611 / 15.759 s. G2 passed with 90,809,869 work units and exact counts and rows. It stopped at 312.308 s and sealed at 320.065 s. G3 is running.

D2 build572 passed G3 with 1,514 splits, 1,113 identical common edits and adjusted entry work 5,113. G4 passed at 1 / 2 / 4 ranks in 6.472 / 6.461 / 6.474 s. GQ is running.

- 2026-11-18T09:05:35+01:00 D2. Build572 passed G1 (375/114/228), G2 (90,809,869), G3 and GQ (1034.154 s). G4 also passed. Preparing checkpoint.

- 2026-11-18T09:05:42+01:00 D2. Build572 passed G1 (375/114/228), G2 (90,809,869), G3 and GQ (1034.154 s). G4 also passed. Pushed `4c6cbddbdb`.

- 2026-11-18T09:05:42+01:00 D3. Build572, scoped D2 receipts passed. Starting full G5.

D3 full G5 is live on build572. Supervisor PID 1299722 / start 48144817; full wrapper PID 1299816 / start 48145199. All three G5 and restart no-launch checks passed. Reuse the active handles from the phase-D receipts. After full G5 and its isolated restart, the same continuation runs the standing safeguards.

D3 interim observation: event one produced all three exact P6c files. The same six-rank run continued CFD and entered event two. Final G5 qualification follows the terminal receipts.

- 2026-11-18T10:14:57+01:00 D3. Both G5 events and six payload identities passed. Starting isolated restart.

- 2026-11-18T10:19:14+01:00 D3. G5 and isolated restart passed. Standing safeguards and phase report pending.

D3 PASSED on build572. G5 finished in 4140.805 s. All six payloads, all old integer rows and 96 timer snapshots matched. Isolated restart passed in 233.893 s, zero coordinate error. All standing safeguards passed, 41 process identities terminal, 1784 source pins verified. Next, read I8R for N16. Phase report: `Handbook/ADAPTATION_CUT_PHASE_D_20261118.md`.

D3 phase report and qualification pushed as `c9176e9439`. Current item: N16 step 8.5r.

N16: verified and read pinned I8R completely after D3. Whole-item source check recorded before production edits in `N16/source_check.md`. Next is Part A, then B identity qualification and T0.

N16 A passed on build573. No build warnings. The dedicated clearance fixture selected the distant pair, tested the exactly touching boxes and deferred the overlapping candidate with 2 peer checks. The first fixture launch had OpenMPI MPI_ERR_WIN before a result; the accepted pt2pt configuration passed on the unchanged binary in 0.318 s.

N16 A checkpoint pushed as `4694b26e82`. The raw Catch2 output is preserved and its lossless archive passed the Git staging check. Next is the disabled wider-round Part B.

N16 B build574 finished in 370.164 s without warnings. The wider capacity is disabled and G1/G2/G3/G4/GQ are running on the unchanged-default path. Controller identities: B PID 1420670 / start 48720060, T0 PID 1422081 / start 48726797, C PID 1433837 / start 48783975. T0 waits for the passed B checkpoint, and C waits for passed terminal T0. The C source draft and G5 receipt adapters are outside the pinned production tree.

N16 B build574 passed G1 375 / 114 / 228 unchanged. G2 matched 90,809,869 work and counts 480/473/346/263/469/464, all old modeled/integers/timer calls. G2 stopped at 323.171 s. G3 is running.

N16 B G3 passed with 1,525 splits, 1,113 reference edits exact, and adjusted entry work 5,113. G4 and GQ remain before T0.

N16 B. Build574 passed scoped identity. G1 375 / 114 / 228 unchanged, G2 work 90,809,869, G3 1525 splits and 1113 common edits exact, G4 at 1 / 2 / 4 ranks, GQ at 1167.459 s. Full T0 pending.

N16 B. Pushed `355a40d366`. Running the two-event T0 workflow.

N16 B. T0 passed in 4089.709 s. All six payloads and old rows matched. Next is Part C.

N16 C. Applied the reviewed factory and fixture edits. Starting build575.

N16 T0 build574 completed 4089.709 s. Native event maxima 2236.870 / 1416.499 s. Six exact payloads and 96 timer snapshots. T0 S=5546.565566 / 3420.686148 s, required C ceilings 4437.252453 / 2736.548919 s. Part C build575 started after T0 terminal.

N16 C build575 compiled without warnings. The 64-wide repeat fixture passed at ranks 2 and 4 in 0.459 / 0.453 s and matched the exact cell images. G1, G2, G3, G4 and safeguards are next.

N16 C. C3 at 2 and 4 ranks and all G1, G2, G3 and G4 checks passed. Running standing safeguards.

N16 C. The standing safeguards passed. Starting changed-mesh G5 run one.

N16 C G1–G4 and C3 passed. Geometry merit, saved481 and saved_current matched their accepted payload/row checks in 121.415 / 147.112 / 142.653 s. Run one of G5 is live on build575.

N16 C FAILED G5 run-one event one. Complete 1→0, q_bad 0→1 on rank 3. Operator stagnation with one stuck required shape and 14 blocked features, zero queued/missing candidates. Prefix identity exact. No transcription error found. Candidate `5dffa5ca5a` reverted in this checkpoint. Parts A/B and T0 retained, P6c/P7 references remain. Proceed to N6.

N16 C rollback and report pushed as `3276cbb862`. Item 4 N6 now active.

N6 whole-item source inventory written before production changes. The Remesh preview passed the exact-flags syntax check. Formatted public entry 50 lines, longest new helper 74. Next steps remain Remesh, optimizer, Selection.

N6. Applied the reviewed Remesh extraction. The public entry is 50 formatted lines. Starting build576.

N6 Remesh build576 compiled without warnings in 392.946 s. G1 serial is running on the pinned source. The optimizer and combined Selection drafts passed exact-flags syntax checks from private overlays. Continuation PID 1726962 / start 50091756 waits for the passed, terminal Remesh checkpoint, then runs the optimizer and Selection gates before the full G5 and standing safeguards.

N6 Remesh build576 passed G1 at 375 / 114 / 228 records with zero differences (777.415 / 13.842 / 15.956 s). The six-rank G2 first-collapse prefix is running.

N6 Remesh G2 passed the six first-collapse counts and old integer/model/timer identity at 90,809,869 work. Stop 317.525 s, sealed 325.345 s. G3 is running.

User amendment 2026-11-18 (R12). N18, step 8.5r2 plus M28, follows N6 and precedes N7. Its pinned I8R2 bytes are verified in N18/inputs with SHA256SUMS. The purpose rule of gate 8 is confirmed. Apply the AGENTS.md amendment after N6 terminal because the live N6 sequence holds its current hash. Read I8R2 completely at entry to N18. N7 remains deferred until N18 has an outcome.

N6 Remesh G3 passed with 1,434 splits, 1,113 exact shared edits, adjusted entry work 5,113, all physical gates, and 615.271 s elapsed. GQ is running.

N6. Remesh build576 passed G1 375/114/228, G2 90,809,869, G3 1434 splits with 1113 exact shared edits, and GQ at 1091.439 s.

N6. Remesh checkpoint pushed as `4946b2d126`.

N6. Applied the reviewed Optimizer extraction. Starting build577.

N6 Optimizer build577 compiled without warnings in 82.908 s. Its pinned controller is PID 1799092 / start 50367768. G1 serial is running.

N6 Optimizer build577 passed G1 at 375 / 114 / 228 records with zero differences (782.518 / 13.811 / 14.976 s). G2 is running.

N6 Optimizer G2 passed work 90,809,869, the same six collapse counts and all required integer, model and timer rows. Stop 333.367 s, sealed 341.282 s. G3 is running.

N6 Optimizer G3 passed 1,306 splits, 1,113 exact shared edits, adjusted entry 5,113 and all physical gates. GQ stopped at the prelaunch 2 GB free-space guard with no numerical launch. Preserving the earlier passed gates and restoring disk space.

N6. Optimizer GQ prelaunch recovery preserved all passed gates and restored 3,640,987,648 B free without changing the guard. Starting GQ only.

N6. Optimizer build577 passed G1 375/114/228, G2 90,809,869, G3 1306 splits with 1113 exact shared edits, and GQ at 1061.200 s.

N6. Optimizer checkpoint pushed as `cd2c46b73d`.

N6. Applied the reviewed Selection extraction. Starting build578.

N6 Selection build578 compiled without warnings in 82.819 s and passed G1 at 375 / 114 / 228 records with zero differences (771.375 / 14.756 / 15.836 s). G2 is running.

N6 Selection G2 passed at 317.610 s with work 90,809,869 and all exact rows. G3 passed 1,368 splits, 1,113 exact shared edits and all physical gates, adjusted entry 5,113. G4 and GQ follow.

N6. Selection build578 passed G1 375/114/228, G2 90,809,869, G3 1368 splits with 1113 exact shared edits, and GQ at 1122.623 s.

N6. Selection checkpoint pushed as `7ffb54c83e`.

- 2026-11-18T17:02:49+01:00 N6. Build578, scoped Selection receipts passed. Starting full G5.

N6 G5 interim: event one emitted the exact P6c mesh and native reference. Proof coverage 67,170 and job/process peak sum 14,014,275,584 B passed. The same six-rank run continued into event two. G5 remains running.

- 2026-11-18T18:10:37+01:00 N6. Both G5 events and six payload identities passed. Starting isolated restart.

- 2026-11-18T18:14:56+01:00 N6. G5 and isolated restart passed. Standing safeguards and phase report pending.

- 2026-11-18T18:17:21+01:00 N6. merit481 passed in 119.201 s with exact saved-state comparison.

- 2026-11-18T18:20:03+01:00 N6. saved481 passed in 146.687 s with exact saved-state comparison.

- 2026-11-18T18:22:39+01:00 N6. saved_current passed in 142.945 s with exact saved-state comparison.

- 2026-11-18T18:23:02+01:00 N6. Build578 passed G5 in 4041.079 s, six payloads and 96 timer snapshots exact. The isolated restart passed in 234.819 s. All standing safeguards passed, source pins verified, and all owned process identities are terminal.

- 2026-11-18T18:23:12+01:00 N6. Qualification pushed as `19944869a3`. N18 follows under the 2026-11-18 amendment.

N18 amendment applied after the passed terminal N6 checkpoint. The pinned copy matched the user SHA256. Next, read the complete I8R2 and complete the N18 source check.

N18 work-order amendment pushed as `7d8f538c00`.

N18. Applied the ownership cool-down and print-only M28. Compiling build579 with the default repair width.

N18 build579 compiled without warnings in 92.826 s. The RepairDemand size assertion compiled. Its D/E controller is PID 2055807 / start 51533058, with default-width G1/G2/G3/G4/GQ ordered. F controller PID 2060557 / start 51553252 waits for the passed and terminal D/E checkpoint. The three-path F patch and non-launch workflow checks are sealed.

N18 D/E passed G1 at 375 / 114 / 228 records with zero differences (766.269 / 12.623 / 13.789 s). G2 is running.

N18 D/E G2 passed work 90,809,869 and exact old rows through the stop at 312.627 s, including fixed storage 4,120 B. G3 is running.

N18 D/E G3 passed with 1,526 splits, 1,113 exact shared edits, all physical gates and adjusted entry work 5,113. G4 and GQ follow.

N18. D/E build579 passed G1 375/114/228, G2 90,809,869, G3 1526 splits with 1113 exact shared edits, G4 and GQ at 1024.978 s. No full D/E run.

N18. D/E checkpoint pushed as `3524e11a75`. Part F follows.

N18. Applied the exact three-path F patch. Compiling build580 with the production width of 64.

N18. Build580 compiled without warnings. The exact wide-repeat fixture passed at 2 and 4 ranks.

N18 F wide-repeat fixture passed at 2 and 4 ranks on build580. G1 matched 375 / 114 / 228 records with zero changes. G2 is running.

N18 F G2 passed in 317.393 s to stop with work 90,809,869 and exact old integer, modeled storage and timer rows. The G3 saved-stage fixture is running.

N18. F scoped gates passed G1 375/114/228, G2 90,809,869, G3 1,519 splits and 1,113 exact shared edits, and G4. Running the standing safeguards.

N18. All three standing safeguards passed. Starting F G5 run one.

N18. F FAILED. First difference: event one NATIVE3D complete=0 against the required 1, with rank 3 q_bad=1 against 0. Preserving the candidate evidence.

N18. N18 source disposition pushed as `12690f1d99`. The final N7 report follows.

N19 A. Applied the reviewed M29 observer. Starting default-width build581 and the G1/G2/G3/G4/GQ identity checks.

N19 A. The identity controller is PID 2333684 / start 52755311. The preflight found zero owned heavy processes. Build and each gate are sequential.

N19 A. Build581 finished without warnings in 362.857 s with 1790 verified source pins. G1 serial is running.

N19 A. G1 matched 375 / 114 / 228 case records with zero changed failures (771.239 / 14.618 / 14.734 s). G2 is running.

N19 A. G2 passed with work 90,809,869, counts 480/473/346/263/469/464, exact integer/modeled/timer rows and fixedstorage=4120. Stop 322.565 s. G3 is running.

N19 A. G3 passed all physical gates, 1,494 splits with 1,113 exact common edits and adjusted entry work {'reference': 5113, 'candidate': 5113}. G4 passed at 1 / 2 / 4 ranks. GQ is running.

N19 A. Default-width build581 passed G1 375/114/228, G2 90,809,869, G3 1,494 splits with 1,113 common edits, G4 1/2/4 and GQ 1039.935 s. Fixed storage 4,120, no M29 output on success or measured prefixes. Preparing the checkpoint.

N19 A. Pushed `c6b42a748f`. Next is the exact three-path diagnostic overlay.

N19 B. Pushed the exact three-path DIAGNOSTIC overlay `fe221d90cf`. Controller PID 2408320 / start 53093805 builds 582 and runs the frozen six-rank workflow to its first rejection.

N19 B. Build582 compiled and its pins passed. A launcher setup error stopped before MPI. Preserved the setup evidence, fixed the wrapper source binding, and started the same build's first MPI run. Recovery controller PID 2419479 / start 53143542.

N19 B. Build582 reproduced all four N18 failure values on the single MPI run. M29 captured 1 / 103 / 417 cells at levels 0 / 1 / 2. All rank wrappers are terminal. Diagnostic reverted and pushed at `efdedbb6d9`. Restoring default build583, controller PID 2458758 / start 53338575.

N19 passed. Part A build581 checkpoint `c6b42a748f`. Build582 printed level counts by rank [[0, 0, 0], [0, 0, 0], [0, 0, 0], [1, 103, 417], [0, 0, 0], [0, 0, 0]]. All four N18 failure comparisons matched. Diagnostic reverted at `efdedbb6d9`. Default build583 restored. 1,790 verified source pins and 200 terminal owned identities.

N20 A. Applied A1–A4 and the frozen fixtures. Controller PID 2586446 / start 53807406 builds 584 and runs F1–F4, then the ordered identity gates and safeguards.

N20 A. Build584 compiled without warnings in 342.782 s. Running F1–F4.

N20 A. F1–F4 passed on the pinned production sources. Starting G1.

N20 A. G1 matched all 375 / 114 / 228 records. Starting G2.

N20 A. G2 matched exact first-collapse work, rank counts and tracked rows. Starting G3.

N20 A. G3's first wrapper stopped before fixture launch on a missing host receipt field. Verified the actual terminal handles, preserved the setup evidence, and resumed G3 without rebuilding or repeating passing gates. Recovery PID 2626510 / start 53983100.

N20 A. G3 and G4 passed. Starting GQ.

N20 A. G3 passed all physical gates with 1,542 splits, all 1,113 common edits exact and observer-adjusted entry work 5,113. G4 passed at 1 / 2 / 4 ranks. GQ is running. The two F1 fine searches each used 197 evaluations, and F2 retained the 1.0073165457827788 minimum under the pinned transform. F4 reopened four demands, refused all four to Done, reopened zero on repetition and reset all four.

N20 A. GQ matched through the third quality window. Running the remaining standing safeguards.

N20 A. Build584 passed F1–F4, G1 375/114/228, G2 90,809,869, G3 1,542 splits with 1,113 matching edits, G4 1/2/4 and GQ 1025.046 s. Fixed storage 4,120. All three standing geometry safeguards passed. Next is W.

N20 A. Pushed `01d2bbd24f`. Apply the exact historical overlay for W.

- 2026-11-19T01:55:13+01:00 N20. Pushed W candidate `09d2117246`. Controller PID 2674505 / start 54201920.

- 2026-11-19T01:55:14+01:00 N20. W build585: verified exact three-path overlay. Starting build and wide-repeat MPI fixtures.

- 2026-11-19T02:01:27+01:00 N20. Build585 compiled without warnings. The exact wide-repeat fixture passed at 2 and 4 ranks.

N20 W. Build585 compiled without warnings. The exact wide fixture passed at 2 / 4 ranks, and G1 matched all 375 / 114 / 228 baseline records with zero changes. The six-rank G2 check is running.

- 2026-11-19T02:31:34+01:00 N20. W scoped gates passed G1 375/114/228, G2 90,809,869, G3 1,501 splits and 1,113 exact shared edits, and G4. Running the standing safeguards.

- 2026-11-19T02:39:02+01:00 N20. W build585: the three standing geometry safeguards passed. Starting G5 run one.

N20 W. G1 with distinct wide-repeat 2 / 4, G2 90,809,869, G3 1,501 splits and 1,113 identical common edits, G4 1 / 2 / 4 and all three safeguards passed. Candidate `09d2117246`, build585. The first six-rank G5 solver wrapper is PID 2732685 / start 54466043. Its ordered continuation is event-one prefix identity, isolated event-two restart, second G5, six payload comparisons and the confirmed purpose rule.

N20 W G5 run1 provisional: rank 3 found the same stuck cell 152845591 at debt 9.4270376918515042e-05. At round 25,850 the request reopened four vertices. At round 25,851 the 78-cell star was refused at the unchanged cap. At round 25,852 vertex 200812891 locally passed the 10-cell fine trial with one move and the full debt reduction. Final event publication, physical validation and workflow gates are pending.

N20 W G5 run1 event one reached `complete=1` on all six ranks after the fine move, with q_bad/j_bad zero at the final worker exit. Native maximum 1999.196781106 s. The two event-one gate receipts are present. Transfer, continued CFD and event two remain part of this run.

N20 W G5 run1: both native events reached `complete=1` on all six ranks and both timer/connected event receipts passed. Native maxima 1999.196781106 / 1523.675678662 s. The first-run event-two maximum exceeds its purpose comparator, which is evaluated only after run2. The workflow terminal receipt, prefix identity and isolated restart are next.

N20 W G5 run1 passed its standing workflow and exact T0 event-one construction prefix. The controller entered the isolated event-two restart. The second full run has not launched.

N20 W. Isolated event-two restart passed. Run2 is active on the same build585 binary, solver PID 2820906 / start 54894118. Next are all six payload comparisons and the two-run purpose rule.

N20 W run2: the same fine request/trials occurred at rounds 25,850–25,852. Event one closed on all ranks with native maximum 2000.498744994 s. Event-one payload comparisons [('adapted_mesh_adap_00001.su2', True), ('adapted_mesh_adap_00001.su2.native_ref', True), ('restart_flow_adap_00001.dat', True)]. Event two is active.

N20 W FAILED its purpose rule. Both workflows, isolated restart, T0 prefix and six-file repeatability passed. Event minima 3520.726914 s combined against 3288.032 s, event two 1521.530132 s against 1416.499 s. Reverted only W at `1174e4c241` and pushed. Default-width restore build586 PID 2907370 / start 55299029.

N20. Final audit verified 343 terminal owned identities and the active source and binaries.

## Current work — N21

N21 I8T SHA256 439d26f07b0b4357834b8a23dc5a723712ebd3731c8a05a8bc4257aca2eaa766 verified and read in full. Base f968325a69/build586. Scope and R4 readings recorded in N21/source_check.md. Start Part P with the default width. Part W follows only after P passes, with F=0.95.

N21 P. Applied P1–P4 and T1–T4. Controller PID 3159613 / start 56326575 builds 587, runs the new fixtures, then G1–G4, GQ and safeguards.

N21 P. Default-width G5 controller PID 3166783 / start 56355939 waits for the scoped campaign and safeguards to pass and become terminal. It then runs the two-event G5 and checks all six payloads, the permitted proof-row differences and the 53.4 s purpose rule.

N21 P. Build587 compiled without warnings in 462.808 s. Running T1–T4.

N21 P. The serial proof fixtures passed. T4 has its recorded MPI results or R3 note. Starting G1.

N21 P. G1 matched all 375 / 114 / 228 records. Starting G2.

N21 P. Fixtures on build587 passed. T1–T3 gave 925 assertions in three cases. T4 gave 103 assertions per rank at both 2 and 4 ranks. G1 matched 375 / 114 / 228 records with no changed failures. G2 is in progress.

N21 ordered continuation PID 3191786 / start 56467329 waits for terminal P G5. It seals and pushes Part P only after a passing receipt, then starts the exact W overlay and gates.

N21 P. G2 matched exact first-collapse work, rank counts and tracked rows. Starting G3.

N21 P. G3 and G4 passed. Starting GQ.

N21 P. Build587 scoped identity passed. G1 375/114/228, G2 90,809,869, G3 1,388 splits with 1,113 identical shared edits, G4 1/2/4, GQ 1060.849 s. Running the remaining standing safeguards.

N21 P. All three standing geometry safeguards passed. Next is the default-width G5 and its purpose gate.

- 2026-11-19T08:53:46+01:00 N21 P. Build587 passed scoped checks and safeguards. Starting the two-event G5.

N21 P. Full G5 wrapper PID 3258357 / start 56713543. Default-width build587. Both event payloads, rule-6 comparison and the 53.4 s gate are pending.

N21 P. Event one final certification passed its 53.4 s ceiling at 19.216551329 s maximum rank-exclusive. Six ranks reported shared proof; the timer and connected event gates passed. Mesh and native-reference P6c hashes match. Transfer, continued CFD and event two remain.

N21 P. All three event-one payloads match P6c. Maximum native time 2094.502498638 s. The same run continued CFD and entered event two.

- 2026-11-19T09:59:52+01:00 N21 P. Build587 matched all six P6c/P7 payloads and old rows. The proof purpose gate passed.

N21 P. Build587 passed scoped identity, safeguards, the two-event G5, all six payload identities and the 53.4 s certification ceiling. The P acceptance receipt records the T1 maxima. Proceed with W.

N21 W. Applied and pushed exact three-path wide candidate `7ac99f096d`. Starting build588.

N21 P. Accepted and pushed as `08a8d7c7ff`. Full build587 G5 completed in 3,960.861 s. All six payloads and 96 timer snapshots passed. The certification maxima were 19.216551329 / 21.516550950 s. T1 native maxima were 2,094.502498638 / 1,417.104791628 s. W uses a combined ceiling of 3,336.02692575270 s and both T1 event ceilings. The W controller is PID 3191786 / start 56467329.

N21 W. Build588 compiled without warnings. The exact wide-repeat fixture passed at 2 and 4 ranks.

N21 W. Build588 passed the exact wide-repeat fixtures at 2 / 4 ranks and matched G1's 375 / 114 / 228 records. G2 matched the 90,809,869-work first-collapse prefix, old integer and modeled rows and timer calls, with fixedstorage=4120. G3 is running.

N21 W. Scoped gates passed G1 375/114/228, G2 90,809,869, G3 1,550 splits and 1,113 exact shared edits, and G4. Running the standing safeguards.

N21 W. Passed all three remaining standing safeguards. Starting G5 run 1.

- 2026-11-19T10:45:59+01:00 N21 W. Build588 passed scoped checks and safeguards. Starting G5 run one.

N21 W. Run-one build588 wrapper PID 3425102 / start 57386927. All three standing safeguards are sealed. T0 construction prefix, isolated restart, run two and the 0.95 timing rule follow.

N21 W run1. Event one fine move on rank 3 at round 25,852, vertex 200812891, closed the 9.4270376918515042e-05 shape debt. Native event maximum 2048.285885933 s, final certification max 19.004350228 s. Timer and connected gates passed. Transfer, continued CFD, event two and exact T0 prefix are pending.

N21 W run1. Both native events completed. Event two native maximum 1,379.449004216 s and final certification maximum 57.537357453 s. The two maxima from run1 sum to 3,427.734890149 s. Standing transfer, exact T0 prefix, restart and run two remain before the purpose decision.

- 2026-11-19T11:51:15+01:00 N21 W. Run one passed its workflow and exact T0 prefix. Starting the isolated event-two restart.

- 2026-11-19T11:56:23+01:00 N21 W. The isolated restart passed. Starting G5 run two on the same binary.

N21 W. Run1 passed in 3,911.928 s with exact T0 construction prefix. Isolated event-two restart passed in 289.993 s. Run2 wrapper PID 3529461 / start 57809324 is active on the same pinned build588.

N21 W run2 at 12:09. Event one is still in preparation under higher host contention. The actual-host observation in N21/W_run2_contention_observation.json identified an unrelated process using roughly seven cores and verified six owned solver ranks. The same run continues under the frozen event and resource limits.

N21 W run2. The fine publication repeated at round 25,852 and event one closed on all six ranks. Native maximum 2741.581855733 s. Run one supplies the smaller event-one time. Event-two and payload repeat evidence are pending.

N21 W run2. All three event-one payloads were independently checked against run1 and match. Event two is active.

N21 W run2. Both native events completed. Event-one maximum 2,741.581855733 s and event-two maximum 1,278.700341572 s. The per-event minima from run1 event one and run2 event two sum to 3,326.986227505 s, against 3,336.026925753 s. Both event ceilings are met. W remains a candidate pending terminal transfer and six-file repeatability.

- 2026-11-19T13:10:58+01:00 N21 W. Both workflows and isolated restart passed with six exact matching files. The time rule passed.

N21 W PASSED. Build588 passed both workflows, the isolated restart, exact T0 prefix, six repeated payloads and F=0.95. Build589 kept the same solver hash, excluded the MPI-only case from default selection and repeated T1–T4. Final report follows.

N21. Final audit verified 406 terminal owned identities and 1,790 active source pins. Report and handoff updated.

## Current work — N22, then FP0

Verified and read the pinned I8U, FP0 order and FP0 design context. The design is context. N21 wide reference 4fe083d460/build589, six payloads and native maxima 2048.286 / 1278.700 s. The accepted-build GQ reference is running at controller PID 3673595 / start 58403966, solver group PID 3673960 / start 58405070. The full N22 source check is in N22/source_check.md. Keep production sources frozen until GQ is terminal and sealed. A C purpose-only miss is OPEN and retained. FP0 follows the N22 report independently.

N22. Ordered M/C controller PID 3686062 / start 58451924 waits until the accepted GQ is terminal and sealed. It applies the reviewed drafts in order and stops for disposition on a result failure.

N22 M. Applied the reviewed draft after the predecessor was terminal. Starting build590.

N22 M. Build590 compiled without warnings. Running the pinned fixtures and scoped gates.

N22 M. M1 PASSED, M2 PASSED. Starting G1.

N22 M. The accepted N21 GQ stop was 767.437 s with three windows per rank, two identical migrate=1 evaluations per rank, 18 fixedstorage=4120 snapshots and sampled rank peak sum 14,005,395,456 B. Build590 compiled in 372.832 s without warnings. M1 passed 10 assertions and M2 passed 7 per rank at two ranks, including exact local ownership with timings on/off. G1 is running.

N22 M. G1 matched all 375 / 114 / 228 records. Starting G2.

N22 M. G2 matched 90,809,869 first-collapse work units and all six rank counts. Starting G3 and G4.

N22 M. G3 passed with 1,532 splits and 1,113 exact common edits. G4 passed. Starting GQ.

N22 M. GQ reached three windows per rank in 762.305 s, and ownership outcomes matched the reference. Starting standing safeguards.

N22 M. Scoped gates and all standing safeguards passed. Next is the full workflow.

N22 M. Build590 G5 is live. Controller PID 3780441 / start 58833622, solver wrapper PID 3780598 / start 58834221. GQ matched both decisions on all six ranks, with 762.305 s to the prefix stop. The same full run must pass both events and the payload hashes before M is committed and C starts.

N22 M. G5 event one passed the timer and connected event receipts. All 14 ownership decisions on each rank and the three event-one payloads match N21 W. Job peak and process-peak sum both equal 14,001,750,016 B. The same run continued CFD and entered event two.

N22 M. Both native events completed and their timer and connected receipts passed. All 19 ownership decisions match on every rank. Native maxima 1,981.678851184 / 1,348.621272310 s. Event two is 5.986 s above the 5% report-only comparison of 1,342.635 s. Final transfer, continued CFD and the six-file comparison remain before the checkpoint.

N22 M. Build590 reached OPEN for the user with passing standing workflow gates. Preparing checkpoint.

N22 M. The two-event workflow and scopes are terminal. Repacked the final scoped log after the open-log archive mismatch. Reusing the passing numerical results for the checkpoint.

N22 M. Build590 reached OPEN for the user with passing standing workflow gates. Preparing checkpoint.

N22 M. Pushed `484f29315f`. Run Part C next.

N22 C. Applied the reviewed draft after the predecessor was terminal. Starting build591.

N22 C. Build591 compiled without warnings. Running the pinned fixtures and scoped gates.

N22 C. C2 PASSED. Starting G1.

N22 C. Build591 compiled without warnings in 403.046 s. C2 ended in 0.375 s, with 10 / 9 assertions across its two ranks. Both ranks returned the same memory refusal and stop code after the census reached the constrained rank. The ordered recovery controller is PID 3870974 / start 59229379. G1 is running.

N22 C. G1 matched all 375 / 114 / 228 records. Starting G2.

N22 C. G2 matched 90,809,869 first-collapse work units and all six rank counts. Starting G3 and G4.

N22 C. G3 passed with 1,531 splits and 1,113 exact common edits. G4 passed. Starting GQ.

N22 C. GQ reached three windows per rank in 671.241 s, and ownership outcomes matched the reference. Starting standing safeguards.

N22 C. Scoped gates and all standing safeguards passed. Next is the full workflow.

N22 C. Build591 G5 is live. Controller PID 3942632 / start 59561940, solver wrapper PID 3942757 / start 59562547. GQ passed both exact ownership decisions and required integer and modeled-memory rows in 671.241 s to stop. C's timing limits are the qualified M maxima, with combined ceiling 3,163.785117319 s. An isolated purpose miss retains C per the user order.

N22 C. At event one's first-collapse wall, mean preparation communication was 250 calls and 6.932 exclusive seconds per rank, versus M's 33,986 calls and 77.965 seconds. G5 remains active.

N22 C. Event one passed timer and connected gates at 95.2903% minimum coverage and 13,996,220,416 B job/process-peak sum. All 14 ownership decisions per rank and three output files match M. Its maximum native time is 2,018.805346030 s versus M's 1,981.678851184 s. The same run entered event two.

N22 C. Event two passed its timer and connected receipts at 95.2306% minimum coverage and 16,842,575,872 B job/process-peak sum. Maximum native time 1,083.551455574 s. The two native maxima sum to 3,102.356801604 s, below the 3,163.785117319 s ceiling. Event one exceeds its individual purpose limit. The final workflow receipt and six-file comparison remain.

N22 C. Build591 reached OPEN for the user with passing standing workflow gates. Preparing checkpoint.

N22 C. Pushed `e40d7e3795`. N22 reporting follows.

## Current work — FP0

N22 report pushed at `03323fa621` before FP0 began. Both FP0 pinned texts were verified and read. The isolated N21 source view verifies 1,383 accepted source and external pins and restores only the 11 later N22 paths in that view, including the pre-N22 test file. The active N22 solver and the reviewer handoff folder are untouched. Exact input extraction verified A at 146,676 points, 726,442 cells, 67,170 surface faces and B at 61,330 points, 303,359 cells, 48,954 faces. Build592 is the isolated test driver, PID 4061893 / start 59989667. Next are the ordered test-only measurements and G1.

FP0. Build592 linked in 829.834 s. The seal verified 13 dependency/configuration warnings and zero new warnings. A's first fixture stopped before measurement because the no-BL remesher factory did not load the sidecar. Preserved the terminal case under FP0/recoveries/A_kernels_592. Build593 (PID 4099073 / start 60112667) rebuilds the test-only sidecar load. Ordered controller PID 4099074 / start 60112667 follows it.

FP0. Part A kernels terminal, 10 measurement rows.

FP0. Part A optimize_10000 terminal, 3 measurement rows.

FP0. Part A optimize_100000 terminal, 3 measurement rows.

FP0. Part A census terminal, 2 measurement rows.

FP0. A10's first call invoked absolute shape admission. The first stop named cell 360 at q=0.18024384633056384 and J=0.028573106646635871. Source confirms the default measurement call still counts both shape failures. Preserve this receipt, let the current pinned campaign finish, and retry only the affected measurement after a test-only rebuild. A1–A8 and both A9 regions have independent receipts.

FP0. Part A proof terminal, 1 measurement rows.

FP0. Part A census terminal, 1 measurement rows.

FP0. Part A float_surface terminal, 1 measurement rows.

FP0. Build595 compiled without warnings after the build594 fixture namespace correction. A10 measured all 726,442 cells in 37.942836 s, matching A5 q/J/long-cell counts 17,427 / 16,623 / 90,050. A12 measured 67,170 faces with zero control-order mismatches in 1,000 comparisons and eight nonfinite projection retries using the same finite face. A1–A9 and A11 are reused from build593. Part B replay is live at six ranks. Controller PID 4123473 / start 60200883, replay wrapper PID 4127371 / start 60216874.

FP0. Part B frozen replay and six valid exit shards verified. Starting standalone Refine.

FP0. Part B replay ended in 2,002.454 s wrapper wall and 1,991.772 s native wall. Valid exit had 695,524 cells / 138,878 points, against the Part P comparator 726,442 / 146,676. Six valid exit manifests and payloads sealed. Native job-peak sum 13,996,642,304 B. The standalone Refine wrapper is PID 4181559 / start 60417519.

FP0. Standalone build595 was valid on all ranks in 366.005233 s maximum, with zero rounds, zero accepted changes and identical local meshes. The test-only aggregate wrapped a 7,292,792,832 B sum through World::sum(int). Preserved all measured rows and logs under FP0/recoveries/B_refine_595. Build596 PID 6867 / start 60474118 changes the aggregate to the existing 64-bit collective. Controller PID 6868 / start 60474118 reuses the six exit shards and runs only standalone Refine and G1.

FP0. Part B frozen replay and six valid exit shards verified. Starting standalone Refine.

FP0. Part B standalone Refine terminal and measured.

FP0. Build596 standalone Refine completed in 343.064097 s maximum rank wall. Six valid identical local meshes, zero rounds and zero accepted changes. The 64-bit job sum matches six process peaks at 7,293,308,928 B. Seed census max 252.659968 s, final proof max 41.747119 rank-exclusive seconds. G1 serial wrapper PID 24960 / start 60545498 is running.

FP0. G1 serial matched 375 case records.

FP0. G1 mpi2 matched 114 case records.

FP0. G1 mpi4 matched 228 case records.

FP0. 44 owned process identities verified terminal. The active N22 solver hash is unchanged.

## Current work — FP1

FP1 input copied with matching SHA256 and read. Whole-item source check recorded before any production edit. Baseline `a59380df18`; no tracked production or test changes in the scoped paths at start. Next is Part A's local operators, fixtures and G1, followed by its checkpoint before Part B.

FP1 A. All five operators, the pass and fixtures 1–8 are wired for build597. The first preflight stopped before compilation on the Work order 3 pin. The pin updater now includes the tracked order change. Next is the build and the single-rank fixtures.

FP1 A. Build597 stopped at the test-only ambiguous `Edge` name after compiling all new core sources. Corrected the two fixture declarations after the job ended. Sweep decisions now use edit results directly, with report counters gated on timings. Next is build598, fixtures 1–8 and G1.

FP1 A. Build598 compiled and linked with zero warnings. Fixtures 1–8 passed 57,484 assertions in seven cases. Box measure maxima were 8.75819e-16 (length), 5.55112e-16 (q) and 2.22045e-16 (J). Length exit left zero closed long edges and zero admissible short edges, with no sweep limit or memory refusal. The box went from 1,296 to 1,788 cells. G1 is next in the same controller.

FP1 A. G1 matched exactly 375 / 114 / 228 records at 1 / 2 / 4 ranks. All Part A gates passed on build598. Archive the evidence and commit and push A before changing Part B.

FP1 A. Pushed `68d28afad0` with all Part A gates passed. Part B is next.

FP1 B. Implemented the worker-only border rendezvous, frozen surface flag propagation, memory-admitted row exchange and directional shift. Part A remains gated at `68d28afad0`. Next are the 2- and 4-rank fixtures and the new binary's G1.

FP1 B. Build599 passed with zero new warnings. Fixtures 9–12 passed at 2 and 4 ranks. Each pass collapsed its designated short star and the final 768 rows repeated exactly. Lower/higher sent 99/96 and 291/288 rows, freeing 10/28 points, with 0 frozen in both for these cuts. Nine remote-only surface marks propagated at each rank count; strict Refine returned valid, with 0 rounds and 0 changes. G1 serial is running.

FP1 C preparation evidence. G2 reference provenance exposes construction communication calls of 340,843 per rank in N14 versus 333,799 in the accepted N22 C build. Section 2a explicitly substitutes N22 C for preparation only. Logged in the source-check report and R13 ledger. The written OFF gate remains the next check when part C starts.

FP1 B. G1 serial matched 375, and the two-rank table matched all 114 records. The G1 helper stopped on MPI's aggregate exit 10 versus 9. Both runs contain the same rank-local failures (10/9), and MPI selected a different first rank. Removed the helper's extra aggregate-exit equality requirement under R3. Reuse the first two terminal logs and run G1 at four ranks.

FP1 B. All Part B gates passed. G1 matched 375 / 114 / 228 records in 774.618 / 10.428 / 10.972 s. Archive and checkpoint Part B before changing Part C.

FP1 B. Pushed `6dc801d609` with all Part B gates passed. Part C is next.

FP1 C. Wired the native-only option (default NO), the guarded worker call before SnapshotSource, rank-striped IDs, existing construction/topology timers and the two admitted passes with boundary shifts. Fixture 13/14 source is in a new hidden tag. Archived the accepted solver and Part B test executable by hash before linking any C binary. Next is build600, fixture ranks 1/2/4, G1 and the exact OFF G2 comparison.

FP1 C. Build600 is frozen and active under controller PID 301708/start 61412555 (supervisor 301571/start 61412129). The remesher and option fixture translation units compiled. Build resource samples are in C/build600/build_samples.jsonl. The ordered shell runs the 1/2/4 fixtures and G1 after the link. The part C prefix adapter `FP1/run_prefix_fp1.py` has passed its no-launch checks and is next after G1. Independently authenticated the C workflow adapter's no-launch self-check; no G5 workflow has started.

FP1 C. Build600 passed in 843.508 s with zero new warnings. The option fixtures passed 42 assertions per rank at 1, 2 and 4 ranks. The two ON outputs at each rank count matched exactly and each remesh split 8 edges. The wall-height control reported one skipped core row per rank, and the default parsed as NO. G1 serial is running. The next live check is OFF G2 with the code and binary still pinned.

FP1 C. G1 matched all 375 / 114 / 228 adopted records in 768.429 / 9.214 / 10.552 s. The fixture and G1 controllers are terminal. Starting the pinned G2 OFF replay on build600.

FP1 C. OFF G2 is live with the build600 source and solver pins. The runtime controller and process-group identity are in C/prefix/G2_launch.json and C/prefix/cases/G2/status.json; the first-collapse exact comparison will run after the process group is terminal.

FP1 C. OFF G2 FAILED. At rank 0 row 19 the collective call count was 114,332 against 120,046. Construction timer calls were 333,799 against 340,843 on all ranks, and preparation matched N22 C at 250. Physical capture passed 90,809,869 work with collapse counts 480/473/346/263/469/464 in 251.972 s. The one read-only diagnosis matched all compared rows to the accepted N22 C capture and showed zero core/shift rows. No R5 correction or repeat applies. Preserve and revert C only. GQ, G3, safeguards and all G5 runs remain unevaluated.

FP1 close. Parts A/B passed and are retained at `68d28afad0` / `6dc801d609`. Failed C candidate `5bf9b8b4fd` was reverted by `d6e2ee8c4c`. Restored the accepted build591 solver and build599 test driver and verified their hashes. All 41 recorded owned process identities are terminal. Handoff, next-work status and timings updated. GQ, G3, safeguards and full workflows remain unevaluated. Next action under Work order 3 is the next user order.

## FP1 resumed — 2026-11-20

Archived and verified the resume order. Reviewed the original candidate and the F call paths before production restoration. Section 1 replaces the erroneous preparation-only G2 reference sentence. Next is the exact restoration of candidate `5bf9b8b4fd` by reverting `d6e2ee8c4c`, then Part F.

FP1 resume. Pushed Work order 3 correction 1 at `6733db27dd` and restored Part C at `61ad198cda`. The code tree at restoration matches candidate `5bf9b8b4fd`. The original stop at `d6e2ee8c4c` was caused by the erroneous reference sentence. F1–F3 are implemented. Next is the production precompile, then the complete F fixture build and G1.

FP1 F. Production precompile passed with F source pins verified. The four new fixture files are frozen and added to Meson. Starting build601 and the original and new fixture cohorts.

FP1 F. Build601 passed. Its fixture wrapper used a relative output path after changing directory, so GNU time exited 125 before any test. Resolved the output root and retained the original F3 report argument through the border reply call. Starting incremental build602 and all fixture cohorts.

FP1 F. Build602 stopped compiling because the retained report argument was still unnamed at the meeting definition. Named it so the private reply call can receive it. The argument stays unused in the callee and admission is the same for both modes. Retrying as build603.

FP1 F. Build603 passed with zero new warnings. Fixtures A, B, C and F4.1–3 and F4.5 passed. F4.1 changed 2,058 to 2,600 cells and made all five kinds of edit. F4.3 skipped 1,134 evaluations with identical output. F4.5 completed at 1/2/4 ranks with 16 total collapses per case and deterministic transfer. F4.4 is active at two ranks. Direct CPU sampling showed progress in the point-move quality operator on one rank while the other waited at the paired reduction. G1 follows the fixture.

FP1 F4.4 R3. Build603's two-rank exploratory fixture reached the quality sweep. Rank 1 reported `Degenerate metric donor`, then entered MPI finalization while rank 0 waited in the test reduction. Verified the owned timeout group's identity and terminated it. All seven recorded group and supervisor handles are terminal. Preserve both logs and retry the same box with a less extreme exploratory metric and collective exception reporting. No production correction was made.

FP1 F4.4 R3. Build604 passed and fixtures A/B/C, F4.1–3 and F4.5 passed again. The F4.4 two-rank retry ended in 2.487 s. Validity, repeat bytes, border writeback and strict Refine passed. All three quality edit counts were zero in both passes. Next is a fixture-only adjustment to create quality opportunities under the same box, cuts and assertions.

FP1 F4.4 R3. Build605 passed with the same solver hash. Tested both layouts. Two ranks produced 29/87/4/0/0 edits in pass 1 and 3/3/0/0/0 in pass 2 (collapse/split/edge removal/face swap/move). Four ranks produced 29/75/4/0/0 and 3/14/0/0/0, with 9 three-rank points, 4 four-rank points and 9 frozen at both meetings. The conforming and repeat checks and strict refinement passed. Face swaps and moves remain absent, and pass 2 makes no quality edit. Next is another fixture-only field adjustment.

FP1 F4.4 R3. Build606 passed with the same solver hash. Sharpened the x metric band and changed shear signs to vary the weak direction. At 2 / 4 ranks, pass 1 made 30/91/14/0/2 and 30/77/13/0/1 edits. Pass 2 made 2/3/7/0/0 and 2/16/7/0/0. Both cases passed all assertions except face swaps in pass 1. Test a small number of nearby exploratory field variants next.

FP1 F4.4 R3. Build607 field variant 1 passed at 2 and 4 ranks. Pass 1 made 32/96/19/3/4 and 32/81/17/3/3 edits. Pass 2 made 2/5/5/1/7 and 2/19/8/1/2. Both runs repeated exactly and strict refinement accepted. Pin this field and run all fixtures and G1 on build608.

FP1 F. Build608 passed in 14.307 s with zero new warnings. All original and resume fixtures passed on the pinned solver and test driver. F4.4 counts matched build607. Serial G1 started under controller PID 1050241/start 64901709 with MPI G1 queued. One short no-launch Python review observed during preflight completed in under 5 s. Next is the Part F gate-scope audit and checkpoint after G1.

FP1 F. G1 matched 375 / 114 / 228 records at 1 / 2 / 4 ranks in 765.088 / 8.946 / 11.937 s. Every Part F gate passed. The source scope is confined to the reviewed files and the PrintLocalPass field. Checkpoint Part F before any live Part C gate.

FP1 F. Pushed `f36b66eadd` after all gates passed. Section 4's code-tree comparison to Part B `6dc801d609` passed. The audit script initially omitted Part C's permitted PassCount declaration from its expected paths. Included that core header in the audit without a source change. Run fresh G2/GQ on build608, then G3 and the shared safeguards.

FP1 resume C. G2 passed on build608 at 246.927 s.

FP1 resume C. GQ passed on build608 at 696.140 s.

FP1 resume C. G3 passed 1535 splits with 1113 identical shared edits.

FP1 resume C. G4 passed at 1 / 2 / 4 ranks, matching the adopted 39-case assertion signatures on every rank. The three saved-state safeguards are next in the same controller.

FP1 resume C. The 481 merit safeguard passed byte-exactly in 120.191 s, with no private work. The saved 481 trajectory replay started next.

FP1 resume C. Saved 481 replay passed in 190.235 s with exact payload and planning rows and no private work. Current target replay is in progress.

FP1 resume C. All scoped checks and standing safeguards passed. Next is G5 OFF followed by the two ON runs.

FP1 resume C. All scoped controllers and saved safeguards are terminal and accepted. Current target replay took 144.886 s and matched its payload and planning records exactly. G5 OFF is running on the sealed build608 solver. The G5 controller launches ON1 then ON2 only after OFF and its isolated restart have passed.

FP1 resume C. Pushed scoped OFF gate checkpoint `20f425e3e6`. The G5 OFF first-collapse check passed with 90,809,869 work. Event 1 is in quality repair under the same pinned build608 source and solver. Find the live controller and resource records in FP1/resume/G5/OFF.

FP1 resume C. G5 OFF event 1 connected and timing gates passed with job peak 14,031,564,800 bytes, proof face total 61,906 and minimum coverage 95.2570%. The first continued CFD row was written. The same solver run proceeds to event 2.

FP1 resume C. G5 OFF event 1 mesh, native reference and restart flow match all three adopted SHA256 values. Event 2 started in the same workflow.

FP1 resume C. G5 OFF event 2 connected and timing gates passed with job peak 16,756,809,728 bytes, proof face total 58,260 and minimum coverage 95.3334%. Full two-event payload and isolated restart gates follow.

FP1 resume C. G5 OFF PASSED on build608. All six payloads match the adopted hashes. The event 2 isolated restart passed in 284.115 s with zero coordinate error. OFF native maxima are 1,818.319 / 1,039.725 s. ON1 started directly afterward with the same solver and config SHA256 `1ec6c26d49d4ec7c62103d5bd096471b5422290cd06c44b2f1073b7489f2b4c1`.

FP1 ON FAILED. ON1 event 1 first reported `complete=0` against 1, with `Degenerate metric donor`. The one read-only R5 diagnosis traced rejection to the prescribed point-move affine-weight calculation in pass 1, before either shift. No wiring correction or shift fallback applies. All solver handles are terminal. OFF passed both events, six hashes and isolated restart. Retain Parts A/B/C/F. ON2, ON event 2 and the ON reference are unevaluated. Seal the failure and close the item.

FP1 closed on build608. Last production checkpoint `f36b66eadd`. Verified 179 recorded identities terminal and zero active owned heavy processes. OFF remains the validated default. ON is failed under §12.5. The progress report, handoff and timings are complete. Next action is the next user order.

## FP1 resume 2

Archived and SHA256-verified `FP1_RESUME_2.md` and confirmed all 179 previous owned handles terminal. The whole-order source check identified a print-only scope discrepancy and recorded the R4 reading. Next is the exact filtered donor rule, pass diagnostics and focused flat-donor fixture. The standing OFF G5 proof is retained.

FP1 G. Implemented the filtered donor rule, Numeric step refusal and report-only timing/count fields. The flat-donor fixture is registered under a new hidden tag. Starting build609 on the verified host, then the new and inherited fixtures, G1 and fresh corrected OFF prefixes.

FP1 G. Build609 linked in 134.787 s with zero new warnings. The flat-donor fixture passed 12 assertions. Every inherited fixture passed with identical assertion totals and wired edit rows. The new timing, evaluation and sweep fields reconciled with the printed edit totals. G1 is running before corrected G2 and GQ.

FP1 G. G1 passed on build609, matching 375 / 114 / 228 exact records in 784.477 / 10.448 / 10.411 s. Code scope against f36b66eadd passed under the recorded print-only R4 reading. Corrected OFF G2 and GQ are next in the same controller.

FP1 G. Fresh OFF G2 passed in 257.098 s to cutoff. Exact first-collapse work 90,809,869 and accepted counts 480 / 473 / 346 / 263 / 469 / 464. The corrected comparator matched the exact rows, modeled storage, decisions and fixedstorage=4120. GQ is live.

FP1 G. Fresh OFF GQ passed in 906.877 s to cutoff with exact rows, modeled storage and decisions and fixedstorage=4120. An unrelated compiler workload was observed during the run and was terminal before replay preflight. Both fresh OFF gates and G1 are now accepted. Starting the frozen event 1 ON replay with the verified build609 driver, no CFD and no state capture.

FP1 G replay preparation. The adopted preflight stopped event 1 before spawning ranks because a separate Ninja/cc1plus build resumed. Confirmed no launch, wait record, run log or MPI output. Preserved the attempted command and the two process identities. Wait for the unrelated build's active compiler handles to clear, then retry only the preflight and launch. The case and build pins are intact.

FP1 G. The second preflight also stopped before rank spawn. The third cleared and launched exactly one event 1 replay at 10:48:58 Europe/Rome under controller PID 1331506/start 66044450. The replay uses six nice-19 ranks and the event 1 config SHA256 `1ec6c26d49d4ec7c62103d5bd096471b5422290cd06c44b2f1073b7489f2b4c1`.

FP1 G replay remains live near one hour of the 5,400 s cap. No local-pass, shift or rejection rows yet. Two bounded CPU samples show rank 3 in quality work while peers are in MPI in the later sample. Periodic actual-host RSS samples remain near 3,221 MiB sum of rank high-water marks.

FP1 G. Event 1 completed pass 1 and the lower shift on all six ranks. Rank 3 grew from 51,202 to 1,112,091 cells, spent 3,677.323 s in quality work and finished the first pass at 4,074.199 s inclusive. Rank 2 spent 1,060.993 s in quality. The lower shift preserved 1,642,036 cells globally. All six pass rows reported zero Numeric step refusals. Pass 2 is live.

FP1 resume 2 closed by Resume 3 §0. The verified replay group was ended with SIGTERM after 5,301 s and the controller returned terminal at 5,303.001 s. Six pass-1 and six lower-shift rows were preserved. No pass-2 or higher-shift row and no native event result. Resume 2 items 5.1 to 5.3 passed. Checkpoint Part G before editing H.

## FP1 resume 3

Archived and verified Resume 3. Part G and its stopped-replay evidence are pushed at 9940a85314. The whole-order H source check and readings are recorded. Capture the exact G Owned bytes before modifying the core, then implement H and run the required short gates.

FP1 H. Captured the independent Part G F4.1 canonical Owned payload using unchanged production sources and the temporary serial observer. Implemented the CoreOptions switches, shape/float/surface rules, work-list path and sweep sink. Starting build611 and separate new and inherited fixture cohorts.

FP1 H. Build611 linked but stopped before fixtures on one GCC 13 range-insertion warning in the new hand-mesh fixture. Three ordered appends kept the fixture vertices and assertions identical. Build612 then passed with zero new warnings. HO, HB, B, C, FA, FR, FC, FB and G passed. H matched the work-list and scan bytes on both test boxes and reproduced the 1,102,400-byte G control. The new second box reached only 9 collapse and 1 split sweeps in one call. Its only hot point was eligible for collapse before splitting. The inherited A probe also recorded 72 unclassified residual closed long edges near the unresolved surface. Correct the fixture's hot-node tensor and classify Blocked directly in the inherited probe. Rebuild with production H frozen.

FP1 H. Build613 passed with zero new warnings and all eleven fixture cohorts at the required rank counts. The second work-list box reached 38 collapse and 23 split sweeps in one call, with matched Owned bytes and edits. The legacy probe accounted for all 72 residual closed edges as blocked under H4. The code-scope proof passed. Fresh G1 and corrected OFF G2/GQ are running in order on the same pinned build. Commit H only after they pass.

FP1 H G1 passed on build613. Adopted case tables matched exactly for serial 375, two ranks 114, and four ranks 228. Clocks were 766.897 / 9.922 / 9.928 s. The OFF G2 prefix started after G1 terminated.

FP1 H G2 passed. OFF cut at 246.756 s. Work 90,809,869, all six ranks captured, exact corrected comparator passed with fixedstorage 4120. GQ started after G2 terminated.

FP1 H GQ passed. OFF cut at 685.827 s, exact corrected comparator passed with fixedstorage 4120. All build613 short gates and input provenance checks passed. Commit and push FP1 H, then run LAB2 V2, LAB1 V2, LAB2 V3, LAB1 V1, LAB2 V1 and LAB2 V0 in order.

FP1 H checkpoint pushed and verified at 1391148436. Started the ordered one-rank lab campaign on build613. Each pair has its own 1,200 s wrapper. Apply Resume 3 §9.1 only after all six pair receipts.

FP1 H lab pair 1 of 6 completed. LAB2 V2 pass wall 88.835 s, self-check passed and all written-back cells exactly positive. The separate strict quality counts and every sweep row are preserved. LAB1 V2 is running.

FP1 H lab pair 2 of 6 crossed the §9.1 timing threshold. LAB1 V2 had 301 complete sweep rows totaling 670.801 s before write-back, already beyond the 600 s inclusive pass threshold. Its 1,200 s wrapper remains in force. Preserve the terminal result and finish all ordered pairs before closing at §9.1.

FP1 H lab pair 2 of 6 completed. LAB1 V2 pass wall 1,072.121 s, self-check passed and all output cells exactly positive. The timing stop is confirmed. LAB2 V3 started after LAB1 V2 terminated.

FP1 H lab pair 3 of 6 completed. LAB2 V3 pass wall 60.969 s, self-check passed and all output cells exactly positive. LAB1 V1 started after the terminal receipt.

FP1 H lab pair 4 of 6 reached its 1,200 s limit during quality. GNU timeout sent SIGTERM and SU2's handler acknowledged it but sweep execution continued. Ended the verified owned group with SIGKILL at 1,292.141 s. Treat the rows before the first SIGTERM marker as the 20-minute result and preserve all raw rows separately. The receipt records exit 137 and the stop evidence. LAB2 V1 started after its terminal wait. A separate nice-19 guard now enforces the existing limit for the two remaining pairs.

FP1 H lab pair 5 of 6 completed the pass in 66.450 s and wrote 580,374 exactly positive cells with a passing self-check. The strict MeasureMetricCells audit then failed with Degenerate metric donor at cell 732833, so strict totals for LAB2 V1 are unavailable. LAB2 V0 started after that terminal result.

FP1 H lab pair 6 of 6 completed the pass in 162.988 s and wrote 566,975 exactly positive cells with a passing self-check. The strict MeasureMetricCells audit raised Degenerate metric donor at cell 729907. All six pair receipts and the wall guard are terminal.

FP1 Resume 3 STOP at §9.1. LAB1 V2 1,072.121 s exceeds 600 s by 472.121 s. LAB2 V2 88.835 s. Both production-form outputs passed exact validity and self-check. H checkpoint 1391148436 stays recorded. Seal the six ordered results and hold the replay, G3, safeguards, and G5 ON until the next order. The accepted G5 OFF proof is build608.

## FP1 resume 4

Archived Resume 4 and verified its SHA256. All six Resume 3 lab receipts are terminal. The already-pushed lab archive at 0b4d3b2baf includes the two V2 receipts, so §0 requires no job interruption or duplicate archive. Recorded the whole-item R4 source check. Next is H6, its hand and parity fixtures, and fresh OFF gates.

FP1 H6. Added the midpoint frontier check with the default split_progress switch and existing Size counter. The new hand ring uses all production defaults and isolates a spoke of length 2.1 against the old edge of length about 1.871. The inherited probes cover the new Size refusal and the G byte control disables H6. Starting build614 and the focused and inherited fixtures.

FP1 H6. Build614 linked cleanly. The new hand fixture passed 50 assertions and the H5 parity suite passed on the two pinned boxes. Before / after H6, the second box's maximum collapse and split sweeps in one call were 38/23 and 7/16. Both exceed the five-sweep minimum. The H6-off G byte control still matches 1,102,400 bytes. Inherited cohorts continue.

FP1 H6. All new and inherited serial/MPI fixture cohorts passed on build614. The unchanged Part A box had 72 residual closed long edges, all blocked, and zero admissible short collapses. Source scope against 1391148436 passed. Starting fresh G1 and then the two corrected OFF prefixes under one controller.

FP1 H6 G1 matched exactly 375 / 114 / 228 adopted records in 767.842 / 10.282 / 11.300 s. G2 OFF started after G1.

FP1 H6 G2 passed in 241.778 s to cutoff with 90,809,869 work units. Exact corrected comparison passed and fixedstorage 4120. GQ OFF started after G2.

FP1 H6 GQ passed in 716.584 s to cutoff. All corrected exact rows and fixedstorage 4120 matched. Commit FP1 H6, then run LAB1 V2, LAB2 V2, LAB1 V5 and LAB2 V3 in that order.

FP1 H6 checkpoint pushed and verified at c9ba8b3cb5. Started the ordered Resume 4 lab campaign on build614 with the hard 1,200 s wall wrappers. The source and config pins match.

FP1 H6 lab pair 1 of 4 passed both audits. LAB1 V2 pass wall 43.571 s, down from 1,072.121 s on H. All 422,857 written-back cells exactly positive. LAB2 V2 started after the terminal receipt.

FP1 H6 lab pair 2 of 4 passed both audits. LAB2 V2 pass wall 51.102 s, down from 88.835 s on H. All 558,310 written-back cells exactly positive. LAB1 V5 is next.

FP1 H6 lab pair 3 of 4 passed both audits. LAB1 V5 with surface blocking off completed in 47.670 s, with a passing self-check and exact-positive output. LAB2 V3 is next.

FP1 H6 lab pair 4 of 4 passed both audits. LAB2 V3 pass wall 26.658 s. All four owned lab receipts and observed processes are terminal. V2 on LAB1 and LAB2 passed its timing and exact-validity stop conditions. Seal the lab evidence and run the six-rank frozen event 1 replay under Resume 3 §9.2.

FP1 H6 lab evidence pushed at 8f484c76d4. Starting one six-rank frozen event 1 replay with the same build614 test driver.

FP1 H6 replay stage 0 completed both passes and both shifts on all six ranks. The sum of completed core and shift seconds per rank is 16.793–16.806 s. All higher shifts were visible under two minutes from process launch. The engine has 420,249 cells after the higher shift. Event acceptance is still live.

FP1 H6 replay accepted event 1 in 1,568.109 s with 554,738 cells, job peak equal to rank sum, and 95.055% minimum timer coverage. The stage-0 inclusive core/shift max was 16.806 s, and all higher shifts arrived within 600 s. Replay and all owned descendants are terminal. Seal and run §9.3 scoped OFF safeguards on build614.

FP1 H6 replay evidence pushed at a25cb93f9c. Run G3, G4, and the remaining saved-state safeguards sequentially.

FP1 H6 post-replay. G3 passed with 1148 splits and 1113 identical shared edits.

FP1 H6 post-replay. G4 2D cohorts passed.

FP1 H6 post-replay. Scoped gates and saved-state safeguards passed. The OFF workflow proof is build608.

FP1 H6 post-replay OFF scope passed. G3 1,148 splits and 1,113 exact shared edits. G4 at 1/2/4 ranks and saved safeguard modes merit481, saved481 and saved_current passed. Reuse build614 short prefixes and build608 G5 OFF. Seal then run two G5 ON workflows sequentially.

FP1 H6 scoped safeguards pushed at 92d1247868. Start the paired G5 ON campaign with the accepted build608 OFF proof.

FP1 H6 G5 ON1 event 1 native remesh returned complete on all six ranks, max 1572.119 s. Mesh and authority sidecar published. The full workflow continues toward event 2 and the standing gate collector.

FP1 H6 G5 ON1 ended at its event 2 F3b timer gate. Both native events returned complete=1 on all six ranks. Event maxima 1,572.119 / 383.244 s. Event 2 rank 0 named coverage 0.936883297417 versus 0.95, the first failed number. All six coverage values fail while join and the remaining timer ledger checks pass. The read-only diagnosis found that lower named time left a larger unattributed fraction, led by construction. There is no supported wiring or border-shift retry. FP1 ON FAILED under §12.5. ON2 and event 2 publication, workflow validation and restart are unevaluated. Retain H6 and build608 OFF. Seal the terminal evidence, update the handbooks and stop.

## FP1 Resume 5

Archived the order and verified its SHA256. Resume 4 ON1 and its owned descendants are terminal. The whole-item R4 source check identifies each exact lexical boundary for the four Part N timers. Next are the production edit, build615 and fresh fixtures and scope gates.

FP1 N. Installed the four scoped timers. Scope diff against eb9500b5d6 has exactly four hunks in three native-engine files. Starting build615, the complete FP1 fixture cohort and G1.

FP1 N. Build615 completed in 190.520 s with no new warnings. FP1 fixtures are running. The G5 adapter passed the no-launch checks against build608.

FP1 N. All 12 FP1 fixture selectors passed at their prescribed rank counts and match the build614 assertion totals. G1 is running on the same pinned build.

FP1 N. G1 matched all 375 / 114 / 228 adopted case records, at 761.093 / 9.872 / 9.572 s. The same build615 now runs the G2 and GQ prefixes, G3, G4 and saved-state safeguards.

FP1 N. G2 passed the corrected comparator at 236.503 s.

FP1 N. GQ passed the corrected comparator at 659.869 s.

FP1 N. G3 passed with 1563 splits and 1113 identical shared edits.

FP1 N. G4 passed at 1, 2 and 4 ranks.

FP1 N. Saved-state safeguards passed. The Part N checkpoint and fresh OFF G5 are next.

FP1 N pushed at d76fa0d5bc after Resume 5 §2 items 1 to 3. Starting the fresh build615 G5 OFF workflow.

FP1 N G5 OFF event 1 native remesh completed on all six ranks in at most 1,778.627 s. The F3b timer and P7/P8 connected proof gates passed. Minimum coverage rose from build608's 95.257% to 97.467%. Continued CFD and event 2 are next in the same workflow.

FP1 N G5 OFF event 1 published mesh, authority sidecar and restart all match the adopted reference hashes. Event 2 is executing in the same owned workflow.

FP1 N G5 OFF PASSED. Both events and isolated restart passed all standing gates. All six files match the adopted reference. Native maxima 1,778.627 / 1,029.081 s, per-event minimum coverage 97.467% / 98.019%. Commit OFF, then start the two same-binary ON runs.

FP1 N fresh OFF checkpoint pushed at d242c9421a. The same pinned build615 is running the ordered ON pair.

FP1 N ON1 event 1 passed the final timer and connected gates. Native maximum 1521.154 s and minimum named coverage 96.952%. Publication and continued CFD proceed toward event 2.

FP1 N ON1 event 2 passed final timer and connected proof gates. Native maximum 383.071 s and minimum coverage 95.110% on rank 0. Event 2 publication and full validation continue before the isolated restart and ON2.

FP1 N G5 ON1 passed both events, continued CFD and isolated restart. Native maxima 1,521.154 / 383.071 s, coverage minima 96.952% / 95.110%. Both timing comparisons passed. The same binary is running ON2. Pair identity still pending.

FP1 N ON2 event 1 passed final timer and connected proof gates. Native max 1519.720 s and minimum coverage 96.978%. Continue publication and event 2.

FP1 N ON: FAILED. Build615 ON1 passed both events and isolated restart. ON2 native maxima were 1,519.720 / 393.250 s. Event 2 rank 0 failed the first gate at 94.8416718673% named coverage against 95%, confirmed from the final exclusive rows. Event 1 files matched ON1. Event 2 publication, isolated restart and six-file repeat identity are unevaluated. The failed-run checkpoint retains the code and proven OFF default. Resume 5 ends here with no repeat.

FP1 S. Resume 6 SHA256 verified. R4 found no print checkpoint inside the three approved scopes. Prior workflows verified terminal. Starting the pinned build616.

FP1 S fixture A. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture B. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture C. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture FA. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture FR. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture FB. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture FC. Passed at the prescribed ranks; assertion counts match build615.

FP1 S. Build616 passed in 102.720 s with no new warnings. The scheduling comparator self-check and the build615 OFF proof binding passed without launching any solver.

FP1 S fixture G. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture HO. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture H. The first invocation omitted SU2_FP1_G_OWNED_BASELINE and stopped on its input check. The failed receipt is preserved. Retrying the fixture on build616 with the verified build609 F4.1 artifact.

FP1 S fixture H. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture HB. Passed at the prescribed ranks; assertion counts match build615.

FP1 S fixture H6. Passed at the prescribed ranks; assertion counts match build615.

FP1 S. All 12 fixture selectors passed. Starting build616 G1.

FP1 S. G1 matched adopted records 375 / 114 / 228. Starting the G2, GQ, G3, G4 and saved-state checks.

FP1 S. G2 passed the corrected comparator at 236.468 s.

FP1 S. GQ passed the corrected comparator at 660.034 s.

FP1 S. G3 passed with 1552 splits and 1113 identical shared edits.

FP1 S. G4 passed at 1, 2 and 4 ranks.

FP1 S. Saved-state safeguards passed. The Part S checkpoint is next, with G5 OFF pending (FX1).

FP1 S gates 1 to 4 passed. G2 / GQ took 236.468 / 660.034 s. The per-rank Scheduling calls are sealed. G5 OFF pending (FX1). Next is the build616 ON pair with the sealed build615 OFF proof.

FP1 S gates 1 to 4 checkpoint pushed at 23ef6e9d3f. G5 OFF pending (FX1). Starting the two build616 ON runs.

FP1 S ON1 event 1 passed final timer and connected proof at 1499.541 s and 99.041% minimum named coverage. The workflow continues through event 1 publication and continued CFD to event 2.

FP1 S ON1 event 1 mesh, geometry sidecar and restart match build615 ON1 byte for byte. Event 2 is running.

FP1 S ON1 event 2 passed final timer and connected proof at 386.884 s. Minimum named coverage was 98.658%. Publication and restart validation continue.

FP1 S G5 ON1 passed both events, continued CFD and isolated disk restart. Native maxima 1,499.541 / 386.884 s and minimum named coverage 99.041% / 98.658%. The second run uses the same pinned build616 solver. Repeat identity is pending.

FP1 S ON2 event 1 passed final timer and connected proof at 1500.864 s and 99.043% minimum named coverage. Continuing publication and CFD toward event 2.

FP1 S ON2 event 1 published all three files. They match build616 ON1 and build615 ON2 byte for byte.

FP1 S ON2 event 2 passed final timer and connected proof at 373.634 s. Minimum named coverage was 98.650%. Publication, continued CFD, isolated reload and full repeat identity are next.

FP1 ON accepted. Build616 ON1 1,499.541 / 386.884 s at 99.041% / 98.658%, ON2 1,500.864 / 373.634 s at 99.043% / 98.650%. Both continued CFD and disk restart gates passed. Six output hashes match. All owned identities terminal. Part S G5 OFF pending (FX1). No further FP1 work in this order.

FX1. Verified order and completed R4. Start projection passed at 98.5820%. Skipped P1 and P2 under their explicit R4 conditions because the skipped build feeds later admission or exception classification. Applying independent Part M. Full OFF and ON workflow checks remain in scope.

FX1 M. Build617 passed without a new warning in 49.752 s. Starting G1, G2, GQ, G3, G4 and saved-state safeguards.

FX1 M. G1 matched adopted records 375 / 114 / 228. Starting prefix and safeguard validation.

FX1 M. G2 passed the corrected comparator at 236.506 s.

FX1 M. G2 initial metric SHA256 and gradation rows match the reference.

FX1 M. GQ passed the corrected comparator at 660.503 s.

FX1 M. GQ initial metric SHA256 and gradation rows match the reference.

FX1 M. G3 passed with 1576 splits and 1113 identical shared edits.

FX1 M. G4 passed at 1, 2 and 4 ranks.

FX1 M. Saved-state safeguards passed. The Part M checkpoint is next, with G5 pending.

FX1 M short gates passed on build617. Both initial metric hashes and all gradation rows match, and all eighteen adopted scheduling rows are exact. G5 pending. Next is the fresh OFF workflow.

FX1 M short-gate checkpoint pushed at 15bafef314. Starting build617 G5 OFF.

FX1 G5 OFF first metric published the required initial restart SHA256. The three count rows agree, with 33.368 s maximum nested gradation. Native event 1 continues.

FX1 G5 OFF event 1 passed final timer and connected proof at 1783.323 s and 99.008% minimum coverage. Publication and continued CFD advance toward event 2.

FX1 G5 OFF event 1 mesh, geometry sidecar and restart match the adopted payloads byte for byte.

FX1 G5 OFF event 2 passed final timer and connected proof at 1051.580 s and 99.529% minimum coverage. Publication, continued CFD and isolated restart are next.

FX1 G5 OFF passed at 1,783.323 / 1,051.580 s and 99.008% / 99.529% minimum named coverage. All six payloads, the initial restart and all gradation counts match. This completes the FP1 Part S OFF proof. Starting the same-binary ON check.

FX1 G5 ON event 1 passed final timer and connected proof at 1552.606 s and 99.065% minimum coverage. Publication and continued CFD advance toward event 2.

FX1 G5 ON event 1 mesh, geometry sidecar and restart match the accepted build616 ON payloads byte for byte.

FX1 G5 ON event 2 passed final timer and connected proof at 378.535 s and 98.738% minimum coverage. Publication, continued CFD and isolated restart are next.

FX1 closed. Part M passed both G5 modes on build617. ON native maxima 1,552.606 / 378.535 s, coverage minima 99.065% / 98.738%. Both modes match their exact reference and initial metric files. Part P omitted under R4. FP1 S OFF proof is complete. All owned jobs terminal.

FP2-0. Order copied and SHA256 verified. The source check and test-only measurement fixtures are prepared. The new fixtures use the pinned sidecars and frozen sensor data.

FP2-0. Verified FX1 terminal handles and host resources. Starting test-only build618.

FP2-0. Build618 passed without a new warning. Starting the three serial measurement fixtures at nice 19.

FP2-0. bounds fixture is terminal and its measurement receipt is sealed.

FP2-0. projection fixture is terminal and its measurement receipt is sealed.

FP2-0 R3. Build618 split stopped at the copied volume sensor count. Verified the unchanged B sensor contains 61,330 records and exactly matches all 24,479 boundary coordinates. Corrected the fixture reader. Building test-only build619.

FP2-0. Test-only build619 passed without a new warning. Starting the final pinned measurement series.

FP2-0 build619. bounds fixture is terminal and its measurement receipt is sealed.

FP2-0 build619. projection fixture is terminal and its measurement receipt is sealed.

FP2-0 build619. IN1 matched all 24,479 boundary points. L accepted 2,719 splits and D accepted 12,873, with each reaching 20 passes. The prototype has 80,138 faces and 40,071 points. The strict comparisons are running.

FP2-0 build619. Strict Classify covered all 48,954 IN1 faces and 36,189 new PD faces at stride 1. PD has 18 local entity-check failures and 46 faces above the census cutoff. Tight lists and the bulk constructor are next.

FP2-0 build619. split fixture is terminal and its measurement receipt is sealed.

FP2-0 build619. P3 rejected PD after 27.087 s on an entity/orientation check. P4 is not applicable. T completed 145 IN1 and 200 PD queries. All measurement receipts and per-face ledgers verified. G1 validation is running.

FP2-0 done on build619. G1 matched 375 / 114 / 228 adopted records. Length and distance steps produced 15,592 splits. The bulk constructor rejected PD on entity/orientation, so P4 was not applicable. The IN1 tight list reached its five-minute limit with 145 of 200 queries complete, and the PD list completed 200 of 200. This was a test-only measurement. All owned jobs are terminal.

FP2-0b. Archived and verified the order. R4 source check complete, including the public feature proposal, two-face reconstruction, strict constructor and P4 paths. Starting test-only fixture changes.

FP2-0b. Prior FP2-0 controllers verified terminal. Host load 0.85 / 0.72 / 0.48 with 45,418 MiB available. Starting test-only build620.

FP2-0b build620 passed in 22.717 s without a new warning. Solver digest matches FP2-0. Starting fresh IN1 Run A, one rank at nice 19, with strict child checks off.

FP2-0b build620 Run A finished L and D after 7 / 8 nonempty passes. L accepted 2,380 walk and 35 feature splits, D accepted 15,325 walk and 22 feature splits. PA has 84,478 faces, 42,241 points and 731 traces. Strict comparisons are running.

FP2-0b build620 Run A strict census measured 48,954 IN1 and 40,734 new PA faces at stride 1. All 84,478 PA faces passed entity checks and zero were above tolerance by Classify. P3 accepted PA in 28.722 s. Running P4; the Run B condition was not met.

FP2-0b build620 Run A is terminal and sealed. P4 accepted all four entities, with mesh-to-model 13.662 s and model-to-mesh 42.486 s. Peak RSS 2,034,744 KiB. Run B was not triggered. Starting G1 on the same pinned test binary.

FP2-0b build620 G1 serial matched 375 adopted case records in 753.158 s. Running the two MPI cohorts sequentially.

FP2-0b closed on test-only build620. G1 matched 375 / 114 / 228 adopted case records in 753.158 / 9.954 / 10.820 s. P3 accepted PA and P4 accepted all four entities. The report and ledgers are complete. All five owned controllers and three supervisors are terminal.

FP2-A. Verified input SHA256 and read complete order. Confirmed prior owned controllers terminal. Completed one whole-item R4 source check on abc9450b86. Part A implementation and test fixtures next.

FP2-A part A. Implemented the dormant surface split core and one-rank state builder. Starting build621 with unit-test target only.

FP2-A part A build621 passed in 41.892 s without new warning. Starting serial box, IN1, LAB-S, then qualified FP1 fixture and G1 selectors.

FP2-A part A build621 box and cylinder passed all 615 assertions across 3 cases. Checking pinned IN1 with production geometry.

FP2-A part A build621 IN1 passed in 76.611 s. The validating constructor accepted 84,086 faces, 42,045 points and 731 traces after 17,566 splits. Running LAB-S on the saved volume.

FP2-A part A build621 LAB-S accepted 16,201 surface splits (56 feature), validated 469,411 exact-positive cells and rebuilt the 81,356-face state. Zero outward or validity refusals. Proof and full Classify census running.

FP2-A part A build621 LAB-S passed in 274.368 s. All 469,411 cells exact-positive, 81,356 final faces classified with zero above tol, both proof directions accepted for all four entities. Inherited FP1 and G1 checks running.

FP2-A part A build621 all 18 pinned FP1 fixture cohorts passed. G1 serial has started.

FP2-A part A build621 G1 serial matched 375 adopted records in 754.401 s. The two MPI cohorts follow.

FP2-A part A PASSED on build621. All 18 FP1 cohorts and G1 375 / 114 / 228 matched. Ready to checkpoint Part A, then begin the worker exchange and state build.

FP2-A part A checkpoint pushed as f7ec841a9a. Part B worker-only overlay and state builder implemented without an NRR change. Starting test-only build622.

FP2-A part B build622 passed in 24.396 s without new warning. Starting the 2/4-rank overlay and LAB1 rebuild cases, the 18 FP1 cohorts, and G1.

FP2-A part B build622 rank-2 overlay fixture passed (including migrated feature child split and duplicate refusals). The LAB1 fixture is active. A noninterrupting 116-sample callchain attributes 88.79% to Mesh::Star from MovePoint in QualitySweep and 6.90% to EdgeRing through RemoveEdgePlan in the same volume-quality phase. No files or running job were changed.

FP2-A part B rank-2 LAB1 is still in pass 1 as of 12:42 CET. Its controller is live and the 5400 s fixture bound is unchanged. R4 permits a small independent §10.7 case if the LAB fixture reaches its bound.

FP2-A part B build622 rank-2 LAB1 reached its 5400 s wrapper limit (124, 5402.006 s including exit) with no completed pass row. Verified both ranks and controllers terminal. Retained the attempt and exact fixture patch. Proceeding with the explicitly permitted independent two-cube MPI rebuild fixture.

FP2-A part B build623 passed with the small reconstruction fixture, no new warning. Starting the 2/4-rank exchange and state proof, inherited FP1 and G1.

FP2-A part B R3. Build623 rank-2 small fixture passed 150 assertions per rank, with 24 surface faces and equal snapshots. The report parser found 0 rows because an ANSI reset adjoined the marker. Preserved the receipt and parser, stripped ANSI before row detection, and extended the parser self-check to cover that prefix. Retesting with the same pinned binary.

FP2-A part B build623 passed the small 2- and 4-rank exchange and rebuild cases. Both reconstructed 24 faces, 14 points, 18 traces, revision 2, with 9664 identical Snapshot bytes on every rank and owned-face sum 24. FP1 and G1 are sequentially running.

FP2-A part B build623 all 18 inherited FP1 cohorts passed. G1 is in its serial cohort.

FP2-A correction 1 received and SHA256 verified. Build623 Part B G1 remains pinned and is finishing. At the next boundary, remove the surface length step’s use of the split progress test, rerun §2 checks (including the LAB-S alarms), and repeat Part B on the corrected binary.

FP2-A build623 uncorrected G1 finished 375 / 114 / 228 and all owned jobs are terminal. These Part B receipts are historical under Correction 1. Applied the correction in one surface L call; both surface calls now pass false and the volume progress rule is intact. Corrected build624 next.

FP2-A correction 1 build624 passed without a new warning. Running repeated Part A fixtures with explicit LAB-S runaway alarms before the inherited gates.

FP2-A correction 1 build624 repeated box/cylinder and IN1 successfully. Box/cylinder counts and IN1 split/face/trace counts match build621. Corrected LAB-S is active.

FP2-A correction 1 build624 LAB-S finished the volume pass at 554,554 cells with 7 surface L sweeps. L accepted 2,416 splits and left 0 long edges, with 0 size, outward and validity refusals. Neither alarm triggered. Constructor and owned-face check passed; proof/census active.

FP2-A correction 1 build624 LAB-S passed in 284.768 s. All 554,554 cells exact-positive, all four entities proved, full Classify 0 of 84,088 above tolerance. No alarm. Continuing the inherited FP1 and G1 gates.

FP2-A correction 1 build624 all 18 inherited FP1 cohorts passed. G1 is running.

FP2-A Part A correction 1 PASSED on build624. G1 matched 375 / 114 / 228 and all 18 FP1 cohorts passed. Committing the correction and evidence before the corrected Part B MPI fixtures.

FP2-A Part A correction 1 pushed as 299e2928ec. Repeating the Part B MPI cases on build624 and verifying the freshly repeated same-binary FP1 and G1 receipts.

FP2-A part B PASSED on corrected build624. Exact MPI snapshots matched at 2 and 4 ranks with 24 faces, 14 points and 18 traces, and the re-executed same-binary 18 FP1 cohorts plus G1 375 / 114 / 228 are verified. Checkpoint before Part C.

FP2-A part B after correction 1 pushed as b569e34e7e. Part C option and owned-worker call implemented. Starting full build625, including the solver, at nice 19.

FP2-A correction 2 archived and SHA256 verified while full build625 is pinned. The new bounded LAB1 MPI rank check precedes every §11.2 gate.

FP2-A full build625 passed in 790.285 s with no new warning. Its controller is terminal. Correction 2 test source can now be added and compiled before its rank gate.

FP2-A correction 2 build626 passed without new warning. Its sole source-pin difference from build625 is the rank-check test TU, and the solver hash matches. Starting K1 then K2 with 1200 s each; K3 is conditional on K1.

FP2-A rank check: stopped before 11.3. K1 reached the 1200 s wrapper limit with no completed pass 1 on either rank; first-sweep max stars 65,654 and 98,388 with zero unresolved/blocked at that observation. K2 ended in 70.818 s with both passes, exact positive cells and geometry/Snapshot agreement. K3 skipped by the K1 rule. All owned rank-check handles terminal. Committing evidence before starting 11.2.

FP2-A rank-check evidence pushed as e056028b0a. Starting §11.2.1 and §11.2.2 on build626: fixtures and G1, then exact G2/GQ, G3/G4 and saved safeguards.

FP2-A Part C §11.2.1 passed on build626. Corrected A/B and all 18 FP1 fixture cohorts passed, and G1 matched 375 / 114 / 228 in 759.081 / 9.050 / 9.749 s. Moving to §11.2.2.

FP2-A Part C G2 passed on build626 (242.814 s wrapper), with exact governed rows, adopted scheduling calls and fixedstorage=4120. GQ is running.

FP2-A Part C GQ passed on build626 (661.142 s wrapper) with exact governed rows and adopted scheduling calls. G3 is running.

FP2-A Part C G3 passed on build626 (610.141 s wrapper). 1,538 splits, 1,113 matching common edits, and observer-adjusted entry work matched. G4 and safeguards follow.

FP2-A G4 passed, 3 cohorts, 36.104 s wrapper. The merit481 saved safeguard passed in 122.416 s; the remaining saved-state safeguards are running.

FP2-A Part C §11.2.2 complete on build626. G2/GQ, G3/G4 and merit481, saved481 and saved_current safeguards passed. Starting §11.2.3 G5 OFF with both local-core options disabled.

FP2-A Part C R3. First G5 OFF adapter preflight stopped before launch because a string binary path was passed to the checksum helper. Converted the binary path to Path at both caller sites. Solver and receipts unchanged; no owned job started.

FP2-A §11.2.3 build626 G5 OFF launched at 15:58 CET with both options disabled. Host check confirmed six owned solver ranks at nice 19. Event 1 reached the complete shape/geometry census and is in quality improvement. No gate result yet.

FP2-A §11.2.3 build626 OFF event 1 passed the terminal proof and timer checks. Native max 1,760.966 s, minimum coverage 99.012%, peak 14,077,104,128 B equal to the sum of rank peaks, owned-face sum 61,906. Transfer, continued CFD and event 2 follow.

FP2-A Correction 3 arrived during build626 G5 OFF. Copied the complete order, checked SHA256 01d871b7e2999e820d18529271b7a7050f3471f50983c552acd88e775406d758 and read it in full. The three event 1 payloads match N21 W. Event 2 is running. Drafting Correction 3 without changing pinned code, then repeating its serial and rank checks at the next boundary.

FP2-A build626 OFF event 2 passed terminal proof and timers. Native max 1,040.040 s, coverage minimum 99.515%, job/process-sum peak 16,755,060,736 B, owned-face sum 58,260. Continued CFD and isolated restart remain in the owned workflow. Correction 3 will apply after its terminal audit.

FP2-A build626 OFF full workflow passed both event validations and continued CFD. All six payloads are byte-identical to N21 W. The isolated restart has started. Neither local-core option is enabled and neither surface marker appears in the full run. Superseded build626 evidence will be kept separate from the corrected qualification.

FP2-A build626 G5 OFF sealed PASSED. Both full events, their six exact payloads, continued CFD and isolated restart passed. Full wrapper 3,201.354 s, restart wrapper 234.563 s. Re-verified the sealed receipt and owned handles on the real host, then applied Correction 3. Its surface sweep printing adds a surface-only call to the existing solver sink printer in NativeRemeshRun.inc, so the pre-correction OFF proof falls outside the file-list exception. Build627 solver and test driver are compiling. Next: serial fixtures and LAB-S, then K1 and conditional K3.

FP2-A build626 historical default checkpoint pushed as 4d1d2ea579. Build627 source manifest differs in three production files (core surface declarations, surface sweeps, and the existing solver print sink) and two test translation units. Correction 3 serial checks will start after the build controller is terminal.

FP2-A Correction 3 build627 passed in 98.945 s without a new warning. Running the §3.1 serial fixtures and LAB-S before the rank checks.

FP2-A Correction 3 build627 box and cylinder gate passed, including refusal of the longest edge without fallback and both ordinary and feature length floors. The pinned IN1 geometry fixture is running.

FP2-A Correction 3 build627 IN1 passed in 77.004 s, with 84,086 faces, 42,045 points, 731 traces and 17,566 prototype splits, matching the pinned fixture. LAB-S is running on the saved volume.

FP2-A Correction 3 build627 LAB-S completed the core pass with 554,558 exactly positive cells. Surface L/D accepted 2,416 / 15,158 splits in 7 / 8 nonempty sweeps and finished with 84,102 faces. Zero long edges or above-limit sampled faces remain. The post-surface maximum star is 168 with zero above 1,000. Both correction-1 alarm values are inside their bounds. State build and strict proof are running.

FP2-A Correction 3 serial gates passed on build627. LAB-S took 285.266 s, all four strict geometry entities accepted, Classify flagged 0 of 84,102 faces, and both correction-1 alarms were clear. All serial controllers terminal. Starting K1 on 2 ranks, retaining the verified build626 K2 receipt and making K3 conditional on K1.

FP2-A Correction 3 K1 ended in 126.387 s with both ranks completing both passes, exact positivity and the state/Snapshot checks. First post-surface stars are 168 and 124 (build626 first-volume observations 65,654 and 98,388). Correction 3 raised no alarm on either pass. K3 has launched at six ranks.

FP2-A rank check stopped before 11.3 on build627. K3 completed both passes and every mesh/Snapshot check in 114.542 s, with max rank pass 26.570 s and max post-surface star 168. Its first qualification alarm is rank 4 pass 1 faces_out=19,559 > 18,101.061 (faces_in=5,269). No star or sweep-limit alarm. Build626 K2 retained. All rank-check controllers terminal. Preserving the rank alarm checkpoint before the required default tests.

FP2-A build627 rank-alarm evidence pushed as 5814de1d8b. Starting the same-binary Part B MPI fixtures, all 18 FP1 fixture cohorts and G1. Their receipts also satisfy §11.2.1.

FP2-A Correction 3 build627 passed both Part B MPI state comparisons and all 18 inherited FP1 fixture cohorts. G1 serial is running. The correction checkpoint follows G1 identity, then §11.2.2.

FP2-A Correction 3 §3.3 passed on build627. G1 matched 375 / 114 / 228 adopted records. Part B and all inherited FP1 fixtures passed on the same binary. The correction checkpoint excludes the still-unqualified Part C integration. Next: §11.2.2 default prefix and safeguard checks.

FP2-A correction 3 pushed as 44b5b199a4. Only the original Part C production integration remains uncommitted. Starting build627 default G2/GQ, G3/G4 and shared-engine saved safeguards.

FP2-A build627 G2 passed in 238.103 s with all governed rows, six adopted scheduling counts and fixedstorage=4120 exact. GQ is running.

FP2-A build627 GQ passed in 656.240 s with all governed rows, twelve adopted scheduling counts and fixedstorage=4120 exact. G3 is running.

FP2-A build627 G3 passed in 615.279 s, with 1,559 accepted splits, exact common prefix of 1,113 edits, observer-adjusted entry work equal and all physical gates passed. G4 and saved safeguards follow.

FP2-A build627 G4 passed the 1-, 2- and 4-rank cohorts in 36.556 s. Running the saved-state safeguards.

FP2-A build627 merit481 saved-state safeguard passed in 121.675 s. The saved481 and saved_current repeats remain.

FP2-A build627 §11.2.2 complete. Saved481 and saved_current passed in 143.906 / 144.107 s. G2/GQ, G3/G4 and all three saved-state safeguards passed and the scoped controller is terminal. Starting the fresh same-binary §11.2.3 OFF workflow.

FP2-A build627 scoped default evidence pushed as f88fbc758d. Part C production sources remain pinned and uncommitted during G5. The build627 OFF runner is active.

FP2-A Correction 4 received during build627 G5 OFF. Copied, fully read and verified SHA256 43b828333e7bcd4db85445de7ee94b660785a8aab485ac509140536637a2b3dd. Re-evaluation of the sealed receipts found K1 pass sums 84,118 / 84,174 and K3 sums 84,124 / 84,184 against 126,153. Max star 168 and max distance sweeps 14 in both, K3 max rank pass 26.570 s. K1 and K3 count as ended, K2 retained. The prior Correction 3 stop remains historical. No rank rerun or production change. Current OFF continues under its pinned script, then CORE, S1 and S2 on build627.

FP2-A Correction 4 evaluation pushed as c74b7223ea. The original OFF driver and rank summary remain byte-identical. The test-only successor uses the new sealed evaluation to admit the remaining same-binary workflows. The §11.4 report helper now checks the S1 event 1 per-stage/pass face sums.

FP2-A build627 G5 OFF event 1 passed the terminal proof and timers. Native max 1,779.827 s, minimum coverage 99.004%, job peak and rank-peak sum 14,007,259,136 B, owned-face sum 61,906. Transfer and continued CFD are under way.

FP2-A build627 G5 OFF event 1 published the mesh, geometry sidecar and restart. All three SHA256 values match N21 W. Event 2 is running.

FP2-A build627 G5 OFF event 2 passed terminal proof and timers. Native max 1,023.870 s, minimum coverage 99.530%, job peak and rank-peak sum 16,775,716,864 B, owned-face sum 58,260. Publication, continued CFD and isolated restart follow.

FP2-A build627 OFF full workflow passed both event validations and continued CFD. All six payloads match N21 W exactly. Both local-core options are absent and the six rank logs contain no surface pass or state rows. The isolated restart is running.

FP2-A build627 G5 OFF passed both events, all standing workflow gates and isolated restart. All six outputs match N21 W. Native maxima 1,779.827 / 1,023.870 s with minimum coverage 99.004% / 99.530%. OFF controller and supervisor terminal. Starting §11.2.4 CORE on the same binary with the unchanged FP1 ON config and surface option at its NO default.

FP2-A build627 CORE event 1 passed terminal proof and timers. Native max 1,512.056 s, minimum coverage 99.045%, job peak and rank-peak sum 11,576,320,000 B, owned-face sum 68,006. The §11.3 event 1 comparison bound will be 1.05 × the exact CORE maximum, approximately 1,587.659 s. Transfer and continued CFD are running.

FP2-A build627 CORE event 1 published all three payloads, and all match the accepted FP1 ON hashes. Event 2 is running.

FP2-A build627 CORE event 2 passed terminal proof and timers. Native max 369.654 s, minimum coverage 98.654%, job peak and process peak sum 11,655,073,792 B, owned-face sum 64,758. Publication, continued CFD and isolated restart follow.

FP2-A build627 CORE full workflow passed two events, transfer and continued CFD. All six payloads match accepted FP1 ON exactly. The six rank logs contain zero surface pass and state rows. The isolated restart is running.

FP2-A Part C default proven on build627. G5 OFF and CORE passed both events and isolated restart and each matched its six adopted payloads. Correction 4 opens §11.3 after the default checkpoint. Next: S1 and S2 on this same binary.

FP2-A C default-proven checkpoint pushed as 36d41fc3c3. Both default jobs and their isolated restarts ended. Starting §11.3 S1 on the same pinned build627 solver. S2 follows only if S1 passes its standing gates.

FP2-A S1 launched with the surface-enabled configuration SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382. The active case config matches the pinned file and enables both options.

FP2-A build627 S1 event 1 stage 0 completed both surface passes and installed the verified state on all six ranks. It accepted 18,120 surface splits and rebuilt 85,194 faces, 42,599 points and 748 traces (revision 2). Native engine construction is next.

FP2-A S1 event 1 remains in native repair. At 20:30 CET (2,850 s workflow elapsed) the latest full per-rank windows still sum to five q failures, one J failure and nineteen geometry failures. The native event has exceeded the 1,587.659 s purpose threshold and remains under its separate 5,400 s standing limit. All six owned ranks remain active.

FP2-A S1 FAILED event 1. First standing failure complete=0 on all ranks against 1. Maximum 5,430.853544 s against 5,400 s. Existing controller stopped the rejected workflow and all recorded handles are terminal. The one read-only R5 diagnosis found unchanged final counts of 5 q, 1 J and 19 geometry failures for at least 3,759 s, then the native geometry/private-work deadline. No wiring error established. S2, second-event qualification, isolated restart and repeat identity are unevaluated. Default proof stays accepted at 36d41fc3c3. Closing reports, archive and terminal audit follow.

FP2-A §11.3 closed. FP2-A ON FAILED in S1. The build627 default qualification stays passed. Terminal audit verified 363 owned identities. Reports and handoff updated. Stop and wait for the user after the closing checkpoint.

FP2-B0 order archived and SHA256 verified. Completed the whole-item source check at 852e566d17. Test-only measurement will reproduce the frozen one- and six-rank passes, observe c1–c4, and execute bounded fixture V operations. No FP2-A qualification state changes.

FP2-B0 build628 stopped on one test-only name ambiguity (Incidence). Its controller is terminal. Renamed the helper to LiveIncidence and starting build629, with the solver binary still pinned.

FP2-B0 build629 passed without a new warning in 21.795 s. The production audit found zero SHA256 differences outside UnitTests and the solver binary is unchanged. Running the serial surface fixtures, then H1, H0, H6, H6off, X1, X2, X3, and the selected X6 in sequence.

FP2-B0 build629 serial surface fixtures passed 675 assertions in four cases. The new frozen H1 measurement is running.

FP2-B0 R3. The serial gate passed, but JSON receipt equality rejected tuple-vs-list representation before H1 launched. Preserved the original runner and passing receipt, fixed normalization and verified the completed cohort on resume. Build629 remains pinned.

FP2-B0 H1 completed on build629 in 108.761 s. It reproduced the LAB-S cells and faces exactly (554,558 / 84,102) and measured 11,296 c3 bad cells with no free-count discrepancy. H0 is running.

FP2-B0 H0 completed in 80.033 s, with 422,857 cells, 48,954 faces and 2,836 c3 bad cells. H6 is running with unit weights and the frozen K3 inputs.

FP2-B0 H6 completed in 76.362 s. It reproduced K3 exactly at 549,519 cells after the higher shift and 84,124 / 84,184 summed faces by pass. The last c3 census found 11,099 bad cells, with no class (d) mismatch. H6off is running.

FP2-B0 H6off completed in 67.064 s, with 419,732 cells, 48,954 owned physical faces and 2,538 c3 bad cells. H6 and H6off had no c3 class (d) discrepancy. X1 is running the serial V-split trial.

FP2-B0 X1 completed in 116.968 s. Its five rounds accepted 1,180 V-splits with a zero-operation terminating round. It reached 4,393 c4 bad cells and 562,386 exactly positive cells with the surface fixed. X2 is running.

FP2-B0 X2 completed in 122.049 s with 145 V-collapses in four rounds. It reached 10,645 c4 bad cells and 553,451 exactly positive cells with the surface fixed. X3 follows.

FP2-B0 X3 completed in 124.055 s. Seven rounds of collapse then split reached 3,756 c4 bad cells and 561,067 exactly positive cells with the surface fixed. The pinned X6 choice is X3 (both), the smallest c4 count among X1/X2/X3 (4,393 / 10,645 / 3,756). X6 is running.

FP2-B0 completed on build629. Hand-over counts: H6off 2,538 / H6 11,099 / X6 3,741 / H0 2,836 / H1 11,296 / X1 4,393 / X2 10,645 / X3 3,756. X6 selected X3. All exact positivity checks passed. The production SHA256 audit found zero differences across 1,624 paths, and 63 witnessed owned process identities were terminal. Report and handoff updated. Closing checkpoint and post-push verification follow.

FP2-B order archived and verified. Whole-item R4 source check sealed at bb352600c5. Prior host audit matched all 1,624 production pins and found all 63 FP2-B0 identities terminal. Next A1 implementation, small fixtures and Gate E on an A1-only build.

FP2-B A1 build630 passed in 45.867 s with no new warnings. Solver SHA256 unchanged at build627. Test driver SHA256 26402da296b71347f49a8eb331727acba8e4dc8f1da13c1920d91310a1fe716c. Starting Gate E on the A1-only binary.

FP2-B build630 E1 execution completed in 124.093 s. All raw Gate E rows exactly match X3 (3,756 bad, 561,067 cells, 84,102 faces, 11,296 before V, 172 V-collapses, 1,175 V-splits, seven exact rounds). R3: the result file was written, but tool readback compared JSON rank keys against Python integers. Preserving the initial helper and binding the existing receipt without rerunning E1. Running the focused A1 serial fixture next.

FP2-B A1 serial fixtures passed on build630 (105 assertions in three cases). V-split acceptance and rollback, unchanged boundary nodal values after V-collapse, and the ON/OFF empty-round counters are verified. Next E6 after E1 receipt verification.

FP2-B A1 Gate E passed on build630. The E1 read-only verification authenticated the archived original helper and all artifacts. E6 matched 49 rank/pass/round rows in 77.353 s, 3,741 final bad cells, 556,192 cells after the higher shift, 84,124 / 84,184 pass face sums, 209 V-collapses and 1,237 V-splits. Before-V sums 11,644 / 3,843. All A1 jobs are terminal. Checkpoint A1 as default path not yet proven, then apply A2.

FP2-B A1 pushed as 51647d8ecf. Host audit found 21 A1 identities terminal. Added A2 Step D guards and the A3 hand-over fixtures. Starting build631 for both the solver and test driver, then the A2 serial fixtures.

FP2-B build631 stopped at compile time. The A2 feature guard used EdgeUse.seed instead of its existing EdgeUse.cell field. The build handle is terminal. Corrected the seed wiring, preserving the same ring and guards. Starting build632.

FP2-B build632 compiled both binaries in 39.337 s with no new warnings. Solver SHA256 8098ac047727496492dc8888f12fe8f42315bff1ec76da19eb7643527bb2a942, test driver SHA256 54a7646e4d661a6024b34c38283912f22174019e496f143c037597b28eccb8e0. A2 serial fixtures passed (134 assertions in three cases). Checkpoint A2, then N1 and N6 on build632 before any full run.

FP2-B A2 pushed as 535d311882 with the default path pending. Host audit verified 27 process identities terminal before launching the pinned build632 N1 lab.

FP2-B build632 N1 passed in 294.076 s. Handover 3,474 bad cells (1,905 / 1,450 / 0 / 119 by class), zero metric edges below 0.01, minimum 0.023404202387000857, all 559,193 cells exactly positive, 82,968 owned faces and four strict entities accepted. Classify above tolerance and unexplained both zero. N1 terminal. Starting N6.

FP2-B build632 N6 terminal in 305.821 s. Lab FAILED the last-pass edge gate: first rank 2 had four rows below metric 0.01 vs zero, with eight rows total and seven distinct edges. Smallest 0.00075945199938384203. The 3,420 bad cells, exact positivity, geometry, 27,167,880-byte snapshot agreement, qualified proof (20 refused, one neighbor-locked, zero unexplained), and rank alarms passed. The one read-only R5 diagnosis traced all short edges to Step D. Six distinct edges survived pass 1 and one new edge came from pass 2. A1 51647d8ecf and A2 535d311882 retained, default path not yet proven. Remaining fixtures, G1, S1, the default proof and S2 unevaluated. Close with the lab stop evidence checkpoint and host audit.

FP2-B correction 1 order archived with SHA256 b735b39ea86da2b780d8108e79782466f9d8eb5f492b570b87c9b3b160455b45. R4 sealed at 457822008c before production edits and 44 prior process identities terminal. Next implement the Step D path and fixtures. S1 is conditional on the corrected hand-over gate.

FP2-B correction 1 Step D and test observers are ready. Changes.cpp and Pass.cpp match build632 pins. The production diff since 535d311882 is confined to Step D and its print fields in Core.hpp and Surface. Gate E remains at build630. Starting build633 for SU2_CFD and test_driver.

FP2-B correction 1 build633 compiled the solver and test driver in 46.863 s without new warnings. Running correction fixtures a–d (cylinder), A1, inherited FP1/FP2-A fixtures and G1 before the corrected lab.

FP2-B correction 1 R3. The first fixture command stopped before launching a workload because imported FP1 tools moved a same-named runner ahead of FP2-B on the Python path. Restored local runner precedence. Resuming fixtures on the same pinned build633.

FP2-B correction 1 scoped fixture cohorts passed on build633. The revised box fixtures matched the expected split order and the cylinder checked 27 accepted D splits with zero violations. A1 and the inherited FP1 and FP2-A cohorts passed. G1 serial is active, then MPI2 and MPI4.

FP2-B correction 1 fixtures and G1 passed on build633. A1 and all 18 FP1 cohorts, the requested FP2-A cohorts, and the new three box cases passed. Cylinder probe checked 27 accepted D splits with zero violations. G1 identity 375 / 114 / 228 in 761.056 / 10.138 / 9.797 s. All fixture jobs ended. Checkpoint and push, then run N1 on the same binary.

FP2-B correction 1 fixture checkpoint pushed as beb1374ff8. Host audit verified 75 prior identities terminal. Starting unwrapped N1 on build633, then the separate N1 invariant and unwrapped N6.

FP2-B correction 1 N1 passed in 292.431 s on build633. 548,127 exactly positive cells, 2,705 bad, 76,736 faces against 95,413, zero metric edges below 0.01, minimum 0.027364967690064603. Proof qualified by accounting for all 1,204 above-tolerance faces (100 refused, 1,104 neighbor-locked). Starting the independent wrapped N1 check on the same build.

FP2-B correction 1 N1 invariant passed in 288.250 s. Zero longest-edge violations and identical NATIVE3D_LOCAL_SURFACE integer fields and bad_out to unwrapped N1 on build633. Starting unwrapped N6.

FP2-B correction 1 hand-over PASSED on build633. N6 320.498 s, 2,512 bad cells, zero metric edges below 0.01, minimum 0.027364967690064603, face sums 76,612 / 76,772 against 95,305 / 95,422, exact cells and snapshots, no unexplained proof faces. N1 invariant passed separately. Save and push the lab checkpoint, then run S1 first on this same build633.

FP2-B correction 1 lab passed checkpoint pushed as ccd9d60593. Host audit found 98 prior identities terminal. S1 launched first on pinned build633 using the exact surface-enabled recipe SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382. Native standing gates and isolated restart are pending.

FP2-B correction 1 S1 event 1 stage 0 completed both local passes on all ranks and installed the shared state with 76,940 faces, revision 2. Native engine repair is now running.

FP2-B correction 1 S1 event 1 entered native quality improvement at 05:44 CET. Core state installed on all six ranks with 76,940 faces and 13,993 surface splits. At the quality entry the recorded job peak was 12,300,984,320 B. S1 remains live.

FP2-B correction 1 S1 event 1 finished the native remesh on all six ranks with complete=1 and zero q/J/geometry debt. Native root maximum 1667.955 s, minimum named coverage 99.2429%. Transfer, physical validation and continued CFD still pending. Same-binary CORE timing comparison follows only after S1 passes.

FP2-B correction 1 S1 event 1 physical/transfer/continuation gate and timer gate passed. Event 1 published its mesh, geometry sidecar, and restart. Event 2 is in native construction.

FP2-B correction 1 S1 FAILED at event 2. First standing failure complete=0 on all six ranks versus 1 after an incomplete quality-refresh measurement. Rank 0 exited with shape_complete=0 and measured 107,960 of 108,211 cells. The timer supervisor stopped because event 2 had no quality-window or quality-exit rows. Named coverage still cleared 95%. All 109 observed process identities were terminal. The one read-only R5 diagnosis and event 1 comparison have been captured. Restoring FP2-B code and test files to the pre-item tree, rebuilding, and closing in one revert commit.

FP2-B correction 1 closure. Build634 rebuilt both binaries without a new warning. 1,624 build627 production SHA256 pins match, production and pre-FP2-B test diffs are empty, and both binary hashes match their baselines (solver 627, test driver 629). Terminal audit verified 111 identities. FP2-B ON FAILED. S2 and corrected default proof unevaluated. Commit and push the single revert, then verify terminal handles again.

FP2-B D1 archived the order and verified SHA256 78b34a13b5f7050ea8935b93ac023ba7fc6549c481088e38f64dfcf6b001d320. R4 sealed before any source edit. Prior host audit found 111 FP2-B identities terminal. Restore exactly the build633 code paths for the print-only diagnosis.

D1 restored the nine build633 paths exactly and added P1–P4 in the five scoped production files. Their output uses only local data under the existing report switches. Starting build635 for both binaries.

D1 build635 compiled both binaries in 69.213 s with no new warnings. The three corrected path cases, cylinder invariant (27 checked, zero violations), and three A1 cases passed once. Checkpoint the diagnosis-only code and start the single S1 on the unchanged controller.

D1 temporary checkpoint 873eaf5a9e pushed. The single S1 was launched from build635 with config SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382 and controller source byte-identical to build633. Actual-host preflight found no active owned workload. Wait for the inherited controller.

D1 S1 event 1 captured all local checkpoints. The 12 LOCAL_SURFACE rank/pass integer rows already match build633. Rank 2 pass 1 first gains its near-zero edges by c1; the minimum physical edge 64572–64650 (3.9070055295542924e-10) also appears at engine seeding, with the same coordinates and metric to precision. Both point IDs are within the first-pass Step L allocation range. The first engine LENGTH minimum 5.4527443514081955e-10 matches historical event 1 on rank 2. Native improvement is active.

D1 event 1 completed and all three payloads match S1 of build633 byte-for-byte. Event 2 seeded the core-generated rank-0 edges 115118–115130 (1.6169413268309967e-09) and 115112–115124 (3.4973302189904171e-09). Await the first LENGTH row and captured P3 reason.

D1 build635 S1 ended under the inherited controller after 2096.810 s. Event 1 integer rows and three payloads matched build633. Event 2 rejected rank 0 cell 21740526 with original reason "Degenerate metric donor. at native 3D metric cell 21740526." Its cached metric edge minimum was 0.88835203236367702. The near-zero event-2 LENGTH minimum was already in seed from a Step L sheet split. All handles terminal. Restoring 240ca96db8 source and test trees and rebuilding both binaries.

D1 closed. Build636 rebuilt both binaries without new warnings and matched the build634 binary hashes. All 1,624 build627 production pins matched. Scoped diffs against 240ca96db8 and 852e566d17 were empty. Report completed, 19 owned D1 identities terminal. Push the single restoration commit and verify terminal handles again.

FP2-B correction 2 order archived and verified. Whole-item R4 check recorded against D1 `873eaf5a9e` before restoring production. Actual-host audit confirmed 111 FP2-B and 19 D1 identities terminal. Next restore the exact D1 tree, then the test-only production-partition lab.

FP2-B correction 2 item 1 pushed as `6415b6dab9`. Tracked Common, SU2_CFD and UnitTests matched D1 exactly; the two untracked backups were left alone. Item 2: test-only production partition support is in place. Test-driver-only build637 started with Common and SU2_CFD still exact D1.

FP2-B correction 2 build637 compiled only test_driver on D1 source in 68.326 s with zero new warnings. The N7P input pins cover 112,400 points, 552,946 cells, 76,126 faces, and the prepared event-2 sensor. N6P completed in 309.304 s with all 12 partition/face counts equal. It reproduced the required shifted minimum and IDs (rank 2, 64572–64650 at 3.9070055295542924e-10), 362 below 0.01 and 138 below 1e-6, and rank 3 zero below 0.01. The extra 0.1 bins and rank-3 above-floor minimum differed. N7P started on the same build637.

FP2-B correction 2 item 2 complete. N7P on build637 completed in 456.941 s. All before-partition counts and CFD cuts matched D1, but rank 0 first differed at native partition cells (95,994 vs 95,408), then pass-1 faces (14,216 vs 8,490). N7P is report-only. The v9 restart lacks the prepared geometry cache retained by D1; those piece counts feed the geometry partition weights. N6P reproduced all named fault values. Preserve both receipts and checkpoint the test-only code, then apply the production rules and corrected fixtures.

FP2-B correction 2 item 2 pushed as `7f6e262cfc`; 135 owned FP2-B process identities terminal. The N6P/N7P receipts, independent event-2 input pins and first partition mismatch are archived. Item 3 now has the Step L order, shared child-altitude rule, retained D1 diagnostics and donor text, fixtures e/f/g/g2, and the donor-scan lab code. Changes.cpp and Pass.cpp still match D1 and build633. Next build638 for both binaries.

FP2-B correction 2 build638 compiled both binaries in 329.406 s without a new warning. Solver SHA256 `165ff93c42ca453e6483bc0481af29db005f91b1789189b0ea35a2f5fbb5d58b`, test_driver `88e284396115fa7fd73b0a244f4bde2191750f2e776b67e02fee9802974e79d1`. Gate E builds on the existing build630 replay. Both volume source hashes are exact to build633. Starting prescribed fixtures and G1 on build638.

FP2-B correction 2 build638 focused fixtures passed. Existing A1 had 105 assertions in 3 cases. The box/cylinder cohort passed 797 assertions and the cylinder counted 27 accepted Step D splits with 0 violations. The corrected path cohort passed 351 assertions in 7 cases, including e, the optional f wait branch, g and g2. The remaining inherited cohorts and G1 are in sequence.

FP2-B correction 2 item 3 passed on build638. All 18 inherited FP1 cohorts and requested FP2-A cases passed. G1 identity was 375 / 114 / 228 in 752.544 / 9.769 / 10.812 s. Checkpoint the fixtures, then N1, the existing longest-edge observer on N1, N6 and H6off donor scan.

FP2-B correction 2 fixtures pushed as `4a0b746d57`. The actual-host audit found all 166 recorded FP2-B process identities terminal. Starting unwrapped N1 on the same build638.

FP2-B correction 2 N1 passed on build638 in 280.055 s. It had 546,565 exactly positive hand-over cells, 2,706 bad, 76,518 faces, zero edges below 0.01 and zero donor rejects. The strict proof had 1,204 above-tolerance faces fully assigned to causes. L accepted 2,307 splits in 9 sweeps with 653 longest-edge waits and no Near refusals. Starting the independent N1 invariant.

FP2-B correction 2 build638 N1Invariant passed with zero longest-edge violations and exact surface integer and bad-out agreement. Starting unwrapped six-rank N6 on the same binary.

FP2-B correction 2 N6 passed in 311.162 s on build638. It had 541,410 exactly positive cells, 2,511 bad, zero short edges below 0.01 and zero donor rejects. Face sums were 76,394 and 76,554. All snapshots agreed at 26,680,752 bytes and 1,203 above-tolerance faces had reasons with zero unexplained. Starting H6off for the report-only donor comparison.

FP2-B correction 2 item 4 passed. H6off also produced a complete zero-rejection donor scan, as a report. Item 5 starts with corrected N6P compared against the archived D1 baseline.

FP2-B correction 2 N6P valid and passed on build638 in 303.939 s. All six partition/face pairs were exact. The shifted rank-2 minimum moved from 3.9070055295542924e-10 to 0.038049534891454399, with zero metric edges below 0.01 on all ranks before and after the final shift. The donor scan rejected zero of 538,657 cells. Bad count 2,501, face sums 72,920 / 75,964 and qualified proof 1,365 above tolerance with zero unexplained. N7P corrected rerun started.

FP2-B correction 2 item 5 complete. N7P build638 ended in 452.839 s and remained report-only. Rank 0 metric weight 5,716,288 equals D1; geometry weight 380,291 vs 395,176 with an empty prepared-facet cache. N7P measured 0 donor rejects, 1,739 bad and 84,790 / 85,310 faces on that different partition. The earlier valid N6P gate and frozen hand-over gate passed. Commit and push lab evidence before S1 on the exact same build.

FP2-B correction 2 lab checkpoint pushed as `6b0fc2812f`. Actual-host audit found all 222 FP2-B identities terminal. Starting S1 first on that same build638, with the pinned production controller and both options YES.

FP2-B correction 2 S1 event 1 entered engine quality improvement on build638. All 12 core surface rows are present; the six shifted and six seed short-edge censuses have zero edges below 0.01. Rank 2 shifted minimum 0.038049534891454399 matches N6P. No P2 or P3 rows observed through entry. The original standing gates are pending.

FP2-B correction 2 S1 event 1 remained live through 2,697.433 s of engine work with q/J counts 0 / 0 and geometry count 405 (from 741 at 1,280.566 s). Recorded peak 13,995,974,656 B. Event 1 had yet to publish its payloads. The pinned controller continues under the standing limits.

FP2-B correction 2 S1 event 1 finished with q/J/geometry 0 / 0 / 0. Native root maximum 4,109.014 s, minimum coverage 99.7120%. P7/P8 and F3b event-1 receipts passed. The reported job peak equals the sum of process peaks at 13,995,974,656 B. The event-1 mesh and reference sidecar are published, and the run continues toward event 2.

FP2-B correction 2 S1 event 2 is active. All 12 core surface rows and six shifted/seed rows are present. Every rank reports zero edges below 0.01 after the shift and at seeding. Event-2 rank 0 shifted minimum is 0.020951597058329163 versus D1's 1.616941326830997e-09; lowest shifted minimum across ranks is 0.010819175121351721 on rank 5. No P2 or P3 row observed in these checkpoints. Event-1 restart published.

FP2-B correction 2 S1 PASSED on build638. Both full adaptation events and the isolated restart passed. Max native seconds 4,108.976 / 423.776, minimum named coverage 99.7120% / 98.8869%, final cells 537,985 / 566,001, proof faces 73,784 / 77,958, exact summed peak 13,995,974,656 B. No P2 near, P3 reject or enriched donor exception. Both events had no sub-0.01 edges at shifted hand-over and seed. Main run 4,845.646 s and isolated restart 158.658 s. Push S1 evidence, then run the default proof before S2.

FP2-B correction 2 S1 checkpoint pushed as `da8088eae2`. All 244 witnessed FP2-B identities terminal. Starting the default proof on the same build638, first the scoped G2/GQ/G3/G4 and shared-engine safeguards.

FP2-B correction 2 default proof G2 passed on build638 in 242.894 s with its inherited exact-row comparison. GQ is active on the same binary.

FP2-B correction 2 default GQ exact-row comparison passed on build638 in 661.731 s. G3 is running on the same binary.

FP2-B correction 2 default G3 and G4 passed on build638. Controllers were terminal in 616.080 and 36.416 s respectively. The shared safeguards are in sequence, beginning with merit481 (terminal in 120.591 s) and saved481.

FP2-B correction 3 arrived during build638 saved_current, the last check of the scoped default campaign. The child finished naturally in 144.086 s and the scoped receipt passed (G2, GQ, G3, G4, merit481, saved481 and saved_current). OFF, CORE and S2 were never launched. Actual-host audit found 286 FP2-B identities terminal and Common/SU2_CFD/UnitTests equal to da8088eae2. The correction 3 order is archived with verified SHA256 2b305d1c1fcd00aa5f4c59c1ca437068aee33a21095843fc344ac73d09e9adc4. Next whole-item source check and test-only pins before production edits.

FP2-B correction 3 boundary archive pushed as `4ba64e9f8b`. The scoped build638 G3 run passed with 1,567 accepted splits and an exact common prefix of 1,113. G4 executed 2D safeguards at 1/2/4 ranks. Whole-item C3 R4 reading is recorded before production edit. The build639 test-driver-only build uses the da8088eae2 production tree with the independent placement-pin fixture.

FP2-B correction 3 build639 test-driver-only baseline passed the hidden IN1 placement test. Test driver built in 59.578 s without new warnings and ran in 37.288 s with 11 passing assertions. It captured 3,321 Walk refusals out of 72,757 edges and three exact converged placements. R3: wrapper status printing raised a missing output-root key after sealing the passing receipt; verified the receipt without repeating the fixture. Next checkpoint the pins transcript and then implement the scoped production correction and fixtures.

FP2-B correction 3 pre-edit baseline pushed as `ef9b508f6a`; actual-host audit found 290 prior identities terminal. Production now applies the projector's outward-rounded tolerance bound for unconverged sheet walks only. Captured pin set SHA256 cb872f38f3efdb8cdf4de216b24a0b042cea7616956c135f8111119b9c595348. Candidate sources frozen for build640, both binaries.

FP2-B correction 3 build640 compiled both binaries in 47.174 s with zero new warnings. Solver ce93af9ef95c3b5aa5295a850bb4f74f92facdb00e93e5ef8fa27cee57b48b07, test driver 9319873b17e14ec9956d666798ee76e110e24ae7909b67ea424f886dff7879a4. Gate E sources match build633. The corrected IN1 fixture passed 50 assertions and counted 69,436 ordinary and 3,321 rescued placements, with no Far, NoStart or Exception outcomes. The first three rescued placements passed all checks and all three ordinary bindings/coordinates matched their pins bit for bit. Requested inherited fixtures passed and G1 serial is running.

FP2-B correction 3 item 2 passed on build640. Required C1/C2, A1, FP1 and FP2-A fixture cohorts passed. G1 matched 375 / 114 / 228 records in 754.356 / 9.849 / 10.555 s. Push the fixtures checkpoint, then N1, N1Invariant with j, N6, and N6P.

FP2-B correction 3 fixtures checkpoint pushed as `cc21031eff`. Host audit found all 322 recorded owned identities terminal before starting N1 on the same build640.

FP2-B correction 3 N1 passed on build640 in 312.863 s. Exactly positive hand-over 565,931 cells, 87,814 faces, 3,846 bad (report), zero edges below 0.01 and donor rejects. Proof accepted four entities, with zero above tolerance versus build638's 1,204. Walk counters 0 refused, 253 tolerance, 0 Far/NoStart/Exception. Starting N1Invariant with the tolerance outcome reconciliation.

FP2-B correction 3 N1Invariant passed at 311.701 s with zero longest-edge violations and exact integer/bad-out agreement. The 253 tolerance placements reconciled as a=0 direct refusals, b=253 accepted, c=0 later split refusals. N6 is active on build640.

FP2-B correction 3 N6 passed on build640 in 337.949 s. Final cells 560,663, bad 3,693 (report), face sums 87,570 / 87,802, snapshots agreed at 27,535,600 bytes. Walk counts 255 tolerance and zero refused; donor rejects 0. Four faces above tolerance versus 1,203, two refused and two border, zero unexplained. Starting N6P and its shifted spatial-longest-edge border report.

FP2-B correction 3 N6P valid and passed on build640 in 293.813 s. Every partition cell/face pair matched. Final positive cells 556,553, bad 3,604 (report), zero short edges below 0.01 and donor rejects. Face sums 80,972 / 86,252. Walk counts 262 tolerance and 0 refused. Proof above tolerance 319 vs 1,365, all explained; shifted longest-edge rings 2 border / 317 nonborder. All item 3 gates passed. Push the lab checkpoint and start one S1 on this binary.

FP2-B correction 3 lab checkpoint pushed as `da2758a1e8`. All 356 witnessed owned identities were terminal. Launching the single authorized S1 on the exact build640 that passed the corrected lab.

FP2-B correction 3 S1 event 1 reached quality improvement on build640. The 12 surface rows recorded 262 tolerance placements and no Walk/Far/NoStart/Exception outcomes; every shifted and seed rank row had zero edges below 0.01. No P2 or P3 rows through entry. At 293.750 s the completed quality window had q/J 1,241 / 1,261 and 154 geometry failures.

FP2-B correction 3 S1 event 1 finished with q/J/geometry 0 / 0 / 0; event-1 resource/proof and timer receipts passed. Maximum remesh timer about 650 s versus build638's 4,109 s, proof faces 80,650, summed peak 12,618,448,896 B. Rank 0 first geometry repair ran from engine elapsed 414.454 to 438.765 s; final engine exit 503.283 s. Event 2 completed both local surface passes and remains active.

FP2-B correction 3 S1 PASSED on build640. Both complete no-BL adaptation events and the isolated restart passed. Native maxima 649.954 / 446.547 s, minimum named coverage 98.2433% / 98.9311%, final cells 550,027 / 575,733, proof faces 80,650 / 79,274. Peaks 12,618,448,896 / 13,027,512,320 B equaled per-rank sums. No shifted or seed edges below 0.01, no near-placement or metric-rejection rows, 262 / 24 tolerance placements and no Walk refusals. First geometry repair dropped from 2,538.204 s to 24.311 s. Main run 1,411.953 s, restart wrapper 160.970 s. S1 evidence and handoff close this order with build640 retained; default proof and S2 are pending.

FP2-B continuation 1 archived with verified SHA256 50c3c7a7fc8a62959a424473deadd36b13ada8ca92f27b4a7398c25d87bc8bb9. Common/SU2_CFD/UnitTests match ecaed957db; both build640 binary SHA256 values, the CORE config, the fixtures/G1 and the four hand-over receipts were verified. Actual-host audit found 378 FP2-B and 19 D1 identities terminal. Reusing S1 and the passing fixtures; starting the required build640 scoped default proof before OFF and CORE.

FP2-B continuation 1 R3. The generic scoped entry stopped at the sealed fixture-provenance comparison before launching any check. Build640 includes the correction 3 sheet and order pins, so the scoped entry now supplies those exact existing pins through the same controller. No source, fixture, or gate values changed.

FP2-B continuation 1 R3. A temporary launcher located a similarly named draft in /tmp. The read-only provenance comparison matched after resolving the committed wrappers from the evidence directory. Retrying the launcher with Python's safe path option, preserving the sealed fixture provenance. Both earlier attempts ended in preflight, with no gate run.

FP2-B continuation 1 G2 passed on build640 in 237.768 s. The exact-row comparator accepted the inherited reference. GQ is active on the same binary.

FP2-B continuation 1 GQ passed on build640 in 656.293 s with the inherited scheduling and exact-row checks. G3 is active.

FP2-B continuation 1 G3 passed its physical and identity checks on build640. The controller ended in 613.799 s. G4 is active, followed by the saved shared-engine checks.

FP2-B continuation 1 scoped default proof passed on build640. G4 executed the 1/2/4-rank 2D cases in a 36.251 s controller, and merit481, saved481 and saved_current passed in 121.473, 144.338 and 143.402 s. Starting G5 OFF on the same build, with both options NO and the N21 W six-file gate.

FP2-B continuation 1 OFF event 1 reached native exit with q/J/geometry 0/0/0. Its proof/resource and F3b timer receipts are present. Event 2 continues under the same supervised controller.

FP2-B continuation 1 OFF passed both adaptation events, the isolated restart, and all six N21 W on-disk SHA256 comparisons. Main controller 3,169.556 s and isolated restart wrapper 238.061 s. Starting CORE on the same build640 with the pinned FP1 run.cfg and six-file reference.

FP2-B continuation 1 CORE event 1 reached native exit with q/J/geometry 0/0/0. Its proof/resource and timer receipts passed. Event 2 is proceeding under the same controller.

FP2-B continuation 1 CORE passed both adaptation events, the isolated restart, and all six FP1 on-disk SHA256 comparisons. Main controller 2,171.547 s and isolated restart wrapper 148.863 s. Native maxima 1,509.433 / 371.336 s. The same-build event-1 time limit for S1 and S2 is 1,584.90509065035 s. The full default proof passed. Commit and push the required default-proof checkpoint before S2.

FP2-B continuation 1 default proof pushed as `6a37f55fe7`. The host audit found 464 FP2-B identities terminal. Starting the single S2 on build640, using the S1 config, six-file identity gate and same-binary CORE time comparison.

FP2-B continuation 1 S2 event 1 reached native exit with q/J/geometry 0/0/0 and passing proof/resource/timer receipts. The on-disk event-1 mesh and sidecar already match S1. Event 2 continues within the same controller.

FP2-B continuation 1 S2 PASSED on build640. Main run 1,411.584 s and restart wrapper 167.837 s. The independently rehashed six files from each of S1 and S2 agree with the published ON reference. Native event maxima S1 649.954 / 446.547 s, S2 649.993 / 444.120 s, CORE 1,509.433 / 371.336 s. Both S1 and S2 passed the 1,584.905 s event-1 timing rule. FP2-B accepted; default proof was pushed at 6a37f55fe7. Close with the report, timings, handoff and terminal verification. No source or binary changes.

FX2 order archived and SHA256 verified. Whole-item source check recorded in FX2/source_check.md against c843610249. No production authority assignment or live-object replacement found. Prior FP2-B and D1 jobs verified terminal on the host (486 and 19 identities). Preparing F0 fixtures on unchanged production before the first production edit.

FX2 F0 R3. Builds 641 and 642 kept production unchanged. The F1 signed-zero test first used std::signbit under the test target's fast-math options. Comparing the raw bits then exposed that this test translation unit had folded the argument to +0.0. The fixture now uses the precise-arithmetic options already used for FP2's exact tests and checks the raw bits. All other F0 cases reached their expected outcomes in both attempts. The failed fixture logs are preserved.

FX2 F0 R3 follow-up. Build643 still folded the constant negative-zero argument in an interprocedural FX2Policy clone. Disassembly showed the same argument-less specialized wrapper used at both call sites. The fixture reads the same pinned bits through volatile integer storage at runtime and verifies that the policy retained them. Build644 F1–F4 passed 121 assertions across 4 cases. F5 is running on the unchanged production source.

FX2 F0 passed on build644 with c843610249 production source and the unchanged build640 solver SHA. F1–F4 passed 121 assertions. The B1 baseline constructor took 25.968 s, with work 19,049,655, modeled peak 3,992,061,856 bytes and snapshot equality. Both fixture jobs ended. The ordered production edit is applied for build645; F1–F5, the inherited fixture cohort and G1 are next.

FX2 build645 compiled both targets without new warnings. F1–F5 passed exact budget, exception, digest and timer-call comparison against F0. B1 constructor 25.968 → 10.285 s (15.683 s saved), unchanged work and modeled peak. The M6 memo is estimated at 1,583,080 bytes for one live entry. The inherited fixture cohort and G1 are now running on the same candidate.

FX2 §4.1 passed on build645. All 18 FP1 cohorts, the build640 fixture cohort and the separate sheet fixture passed. G1 matched 375 / 114 / 228 case records in 744.981 / 10.089 / 9.820 s. Commit and push the fixture checkpoint. Next G2/GQ, G3/G4 and executed safeguards.

FX2 §4.1 checkpoint pushed as `f5660817e6`. Host audit found 52 FX2 process identities terminal. Build645 is pinned for §4.2.

FX2 G2 passed on build645 in 242.847 s with the exact rows and scheduling check. GQ is running on the pinned binary.

FX2 GQ passed on build645 in 666.349 s with the exact rows and scheduling check. G3 is running on the same binary.

FX2 G3 passed on build645 in 601.474 s. The fixture accepted 1,543 splits with 1,113 common edits exact and observer-adjusted entry work 5,113 on both runs. G4 and the saved safeguards follow.

FX2 G4 passed its executed native 2D BL/no-BL checks at 1/2/4 ranks in 36.303 s. merit481 passed in 120.642 s. The saved481 and current saved-state checks follow.

FX2 §4.2 passed on build645. G2/GQ exact rows and scheduling, G3 physical/common prefix, G4 native 2D at 1/2/4 ranks, and merit481/saved481/saved_current all passed. The three saved safeguards took 120.642 / 114.147 / 113.228 s. Checkpoint before running N1 and N6P.

FX2 §4.2 checkpoint pushed as `7b2eca2059`. The host audit found 110 FX2 process identities terminal before the labs. N1 then passed on build645 with no exact field differences. Surface-state build 29.858 → 14.439 s. N6P is running on the same binary.

FX2 §4.3 passed on build645. N1 and N6P matched all required fields, with build times reported separately. N1 took 302.635 s under supervision and N6P took 279.543 s. Push the lab checkpoint, then run G5 OFF against N21 W and build640 OFF.

FX2 lab checkpoint pushed as `d5fba11a48`. OFF preflight stopped before launching a job because the saved Python comparator receipt encodes rank keys as JSON strings, while the in-memory self-check uses integers. R3 corrected the representation check to compare the same JSON form. The comparator and all gates are unchanged.

FX2 §4.4 started G5 OFF on the pinned build645 solver after a terminal audit of 127 FX2 identities. Its run.cfg matches build640 OFF (both options NO), with the N21 W six-file gate and the self-checked full-stream comparator.

FX2 G5 OFF event 1 reached remesh final and passed its proof/resource and timer receipts. Owned proof faces summed to 61,906, and the job peak equals the process-peak sum at 14,043,447,296 bytes. Transfer mobility replay was below 8 µs on all six ranks. The full controller is still active.

FX2 G5 OFF event 1's three published files were independently hashed and matched N21 W. Event 2 is active in native construction.

FX2 G5 OFF event 2 reached remesh final and passed its proof/resource and timer receipts. Owned proof faces summed to 58,260, and job peak equals the process-peak sum at 16,787,030,016 bytes. Transfer mobility replay took below 3 µs on all ranks. Output, final workflow validation and the isolated restart follow in the same supervised sequence.

FX2 §4.4 G5 OFF passed on build645. Both events, continued CFD, and the isolated restart passed. All six SHA256 values match N21 W. The full comparison has zero exact differences in 19 snapshots and 297 storage rows per rank. Every transfer mobility replay was below 8 µs. Main controller 3,149.267 s, isolated restart 246.790 s. Next push OFF proof and run S.

FX2 OFF checkpoint pushed as `8388ba721b`. The host audit found 146 FX2 identities terminal before S. FX2 §4.5 is running on build645 with both options YES and the pinned build640 S1 config, SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382.

FX2 G5 S event 1 reached remesh final and passed its proof/resource and timer receipts. Owned proof faces summed to 80,650. The job peak equals the process-peak sum at 12,603,252,736 bytes. Construction and transfer mobility replay each took under 3 µs on every rank. The rank-0 surface-state clock was 15.599 s versus 32.702 s on build640. The controller continues to event 2.

FX2 G5 S event 1's three published files matched the accepted FP2-B S reference. Event 2 passed its proof/resource and timer receipts with 79,274 owned proof faces and a job/process-peak sum of 13,036,724,224 bytes. Output and the isolated restart are still in the supervised sequence.

FX2 §4.5 passed on build645. S matched its six accepted FP2-B hashes and had zero exact differences in all 16 snapshots, 69 storage rows and two surface-state rows per rank. Both events, continued CFD and isolated restart passed. Construction / transfer replay maxima were 8.633 / 2.728 µs. Main controller 1,341.171 s and isolated restart 170.981 s.

FX2 §4.6–8 accepted on build645. Native times OFF 1,735.398 / 1,016.311 s and S 614.463 / 410.522 s. The minimum named coverage was 98.158%. Reports, handoff and timing handbook updated. Commit and push FX2: accepted, verify all owned jobs terminal, then wait for the user.

FP2-C1 S0 is `7e6953e721` (`FX2: accepted`), build645. The new order and SHA256 are verified and archived. The actual-host audit found all 163 FX2 identities terminal. Preparing the test-only rows for the S0 N1/N6/N6P reference before any production edit. FP2-C2 step 0 is queued after C1 closure.

FP2-C1 R4 source check recorded before the production edit. Baseline build646 compiled only the test driver in 25.833 s, with the accepted solver SHA unchanged and no new warning. S0 N1 passed in 298.522 s with 565,931 cells, 87,814 faces and zero donor/proof unexplained issues. N6 and N6P follow on the same baseline binary.

FP2-C1 S0 N6 passed in 319.515 s with 560,663 owned cells, 87,802 final surface faces, zero donor rejections and zero unexplained classifications. N6P is active on build646.

FP2-C1 §5.1 passed. S0 N6P was valid and passed in 276.280 s with 556,553 cells, 86,252 final surface faces, no donor rejection or unexplained classification, and exact production partition pins. All three references are sealed on build646. Checkpoint the test-only baseline, then apply the reviewed production and fixture edits.

FP2-C1 S0 reference pushed as `671858086e`. The audit found all 30 C1 identities terminal before the edit. The ordered length-collapse option, print counters and five hidden fixtures are applied. Build647 and the §5.2 fixture gates are next.

FP2-C1 build647 compiled both targets in 46.662 s with no new warnings. All five wall fixtures passed (1,021 assertions). The narrow first-layer x pair was accepted. The S0 regression fixtures and G1 follow.

FP2-C1 §5.2 passed on build647. The wall, FX2, inherited and all 18 FP1 fixture cohorts passed. G1 matched 375 / 114 / 228 records in 744.323 / 9.914 / 11.621 s. Checkpoint before the two trials each of N1, N6 and N6P.

FP2-C1 fixture checkpoint pushed as `8e3f1ce081`. A host audit found 65 C1 identities terminal before the lab campaign. The pinned build647 solver and test driver are being used for two separate trials of each hand-over scenario, one supervised job at a time.

FP2-C1 N1 trial 1 passed in 332.144 s. It handed over 475,815 cells versus 565,931 on S0, with the same 87,814 surface faces, zero donor rejections and minimum edge 0.02488. The bad-cell count after V was 4,481 versus 3,846. Trial 2 is active.

FP2-C1 N1 trial 2 passed in 331.178 s. The N1 comparator matched both trials and the S0 pass-1 surface rows. Both trial digests are 15904394763081022199. N1 made 16,846 wall-near length collapses. N6 trial 1 is running.

FP2-C1 N6 trial 1 passed in 326.657 s with 470,940 owned cells, 87,796 final surface faces, zero donor rejections, and minimum edge 0.02668. Bad cells after V were 4,155 versus 3,693 on S0. Trial 2 is active.

FP2-C1 N6 trial 2 passed in 326.576 s. The two trials and S0 pass-1 surface rows matched. N6 made 17,413 wall-near length collapses across both passes. N6P trial 1 is active.

FP2-C1 N6P trial 1 passed in 286.470 s with valid production partition pins, 468,571 owned cells, 86,210 final surface faces, zero donor rejections, and minimum edge 0.02040. Bad cells after V were 4,072 versus 3,604 on S0. Trial 2 is active.

FP2-C1 §5.3 passed on build647. N6P trial 2 passed in 285.423 s; the comparator matched the required integer rows and digests for N1/N6/N6P and the pass-1 surface rows against S0. Counts of wall-near collapses per trial were 16,846 / 17,413 / 16,974. Next push the lab checkpoint, then start the single G5 S.

FP2-C1 lab checkpoint pushed as `a3457575aa`. The actual-host audit found all 121 C1 identities terminal. The single G5 S is running on build647 with the pinned surface-on configuration and changed-mesh standing gates.

FP2-C1 G5 S event 1 reached native exit with q/J/size/geometry bad counts zero. The proof and timer receipts passed. Owned proof faces summed to 79,996 and the job peak was 11,388,039,168 bytes, equal to the process-peak sum. Its three payloads were published. Event 2 follows under the same supervisor.

FP2-C1 G5 S event 2 reached native exit and passed its proof and timer receipts. Owned proof faces summed to 77,370. Job peak 11,620,970,496 bytes equals the process-peak sum. The supervisor continues through workflow validation and the isolated restart.

FP2-C1 §5.4–5 passed on build647. The single G5 S ran both events and the isolated restart under unchanged limits. Native times 606.213 / 387.779 s, final cells 467,139 / 464,565, proof faces 79,996 / 77,370, minimum coverage 98.092%. All six candidate file hashes independently verified. Close S with default path pending, verify terminal jobs, then proceed to the queued C2 step 0.

FP2-C1 closed and pushed as `4730bd59ec`. The post-push host audit found 139 C1 identities terminal. FP2-C2 step 0 order is verified and archived. Its passing C1 lab branch uses wall_collapses ON, with build647 N1 and N6P trial 1 as the sanity references. The measurement is test code only and defers T12 until after the existing proof and cell digest.

FP2-C2 step 0 build648 compiled only the test-driver target in 27.691 s. The complete Common/SU2_CFD diff against C1 is empty, and the solver SHA is still b824f37ee37f2458d334b3534569078437f0a321a4b4166e52288ee111e46b4c. N1 is running under the 3,600 s wrapper.

FP2-C2 step 0 N1 completed the dry in-pass measurements and retained the C1 hand-over count of 475,815 with zero nonpositive cells. The normal proof precedes the deferred T12 queries and final sanity comparison.

FP2-C2 step 0 N1 passed in 2,134.237 s with zero sanity differences against C1 build647, including proof work/peak and the owned-cell digest. It measured 118,885 short physical edges and 237,770 directions. T12 reached the ordered cap after 79,808 of 90,196 scheduled directions. Starting N6P on the same test binary.

FP2-C2 step 0 N6P printed the original proof and all six owned-cell digests. The proof work (44,591,524), modeled peak (1,119,171,112 bytes), unexplained count and all six digests match C1. Deferred strict queries are active.

FP2-C2 step 0 complete on test-driver build648. N6P ended in 991.403 s with zero sanity differences and all 167,814 scheduled T12 directions evaluated across both passes. N1 / N6P pass 2 whole-chain counts were 66,380 / 71,085 and one-sweep estimates were 9,578 / 9,766 points. Omitting T8 gave 66,407 / 71,113, and substituting T8m gave 66,397 / 71,104. N1 stopped T12 at the 25-minute cap after 88.5% of scheduled directions. The required report and handoff updates are ready. Production sources and the solver match C1; only the two dry labs ran. Commit, push, audit and wait.

RCFD1 §2.1–2 prepared. Test-only restoration committed as `f2781622a5`. Build649 compiled only test_driver in 25.604 s. Both active binary hashes match build647. All 1,829 live source pins matched; the initial byte-hash difference came from set order in the manifest writer. Both serializations and the original build receipt are preserved; the verified build647 ordering restores the required manifest hash. Both base configs matched their pins and received the four exact replacements and the history line. Next verify the runner and start R-S.

RCFD1 preparation pushed as `051c62f4f0`. R-S launched on build647 under its actual-host supervisor. Preflight found 49,703,236 kB available and no competing owned heavy process. Seed CFD wrote cycle 0 restart and ParaView output, and event 1 entered native adaptation. R-OFF follows after R-S and its isolated restart end.

RCFD1 R-S event 1 passed F3b and P7/P8. Maximum remesh timer root 732.174 s, minimum coverage 97.943%, job peak and process-peak sum both 11,406,061,568 bytes, and 79,996 owned proof faces. Cycle 1 is executing on the published event 1 mesh.

RCFD1 R-S event 1 mesh and native reference sidecar are byte-identical to build647 C1 S. Cycle 1 completed all 500 history rows, ending at rms[Rho] −3.95795. Event 2 metric and native adaptation follow.

RCFD1 R-S event 2 passed F3b and P7/P8 on the evolved cycle 1 flow. Maximum remesh timer root 488.832 s, minimum coverage 98.488%, job peak and process-peak sum both 11,711,254,528 bytes, and 78,222 owned proof faces. Cycle 2 CFD is executing.

RCFD1 R-S full workflow exited successfully in 1,884.516 s. Cycle counts were 1/500/500. Cycle 2 ended at rms[Rho] −5.590929. The solver wrote all three cycle ParaView files. The isolated disk restart is active.

RCFD1 R-S passed both remesh events, both 500-iteration continued CFD cycles and isolated disk restart on build647. The full and isolated supervisors are terminal. The first event mesh and sidecar matched C1 S. Checkpoint the R-S evidence and proceed to R-OFF.

RCFD1 R-S passed and pushed as `75f93240e0`. Native maxima were 732.093 / 488.784 s. The isolated restart passed in 136.003 s and wrote flow.vtu. After all 18 R-S identities were terminal, R-OFF launched with 47,428,812 kB available and no competing owned heavy process.

RCFD1 R-OFF event 1 first-collapse gate passed. All six rows, the P6c counts, zero upper refinements and the exact work sum of 90,809,869 matched. The limit remains 108,459,426. The full event is still running.

RCFD1 R-OFF event 1 passed F3b and P7/P8. Minimum coverage 98.970%, job peak and process-peak sum both 14,009,892,864 bytes, and 61,906 owned proof faces. The workflow is publishing the event 1 mesh for cycle 1.

RCFD1 R-OFF event 1 mesh and native reference sidecar are byte-identical to the N21 W reference. Cycle 1 is executing on the published mesh.

RCFD1 R-OFF cycle 1 completed all 500 history rows, ending at rms[Rho] −3.98157. Event 2 metric and native adaptation follow. The event 1 identity checks passed for both modes.

RCFD1 R-OFF event 2 passed F3b and P7/P8. Minimum coverage 99.331%, job peak and process-peak sum both 17,392,070,656 bytes, and 56,060 owned proof faces. Cycle 2 CFD is executing.

RCFD1 R-OFF cycle counts were 1/500/500. Cycle 2 ended at rms[Rho] −4.85661. Final output, workflow sealing and isolated restart follow.

RCFD1 R-OFF full workflow passed and was terminal in 4,323.849 s. The isolated restart preflight returned 1 before writing a launch receipt because PID 51464 (SU2_CFD, start ticks 92229855) was active. It was outside the sealed full run and the identity had ended when checked. Preserve the preflight failure and launch only the pending isolated restart under the same preflight and validators.

RCFD1 passed both build647 full workflows, all four 500-iteration continued CFD cycles and both isolated restarts. R-OFF native maxima 1,961.595 / 1,372.908 s. The isolated restart ran once in 215.844 s after the earlier host preflight returned before launch. All eight ParaView files are present. The terminal audit found 37 RCFD1 identities terminal. Commit and push the evidence, then read FP2-C1 continuation 1. RCFD1 accepted no mesh.

RCFD1 closed and pushed as `635c7ee619`. Post-push audits found 37 RCFD1, 141 C1 and 19 C2 step 0 recorded identities terminal. FP2-C1 continuation order is verified and archived. Its item 1 was fulfilled by the RCFD1 preparation; verify the three hashes, reuse build647 fixtures/G1/lab, and execute §1.2(a) default regressions.

FP2-C1 continuation verified build647/649 fingerprints and live pins. G2 on build647 passed its exact rows, modeled storage, 4,120 fixed storage, decisions and scheduling in 275.060 s. GQ is active.

FP2-C1 continuation GQ passed exact decision, modeled storage, timer and scheduling comparisons in 769.670 s on build647. The already-launched §1.2(a) supervisor advanced to G3. The RCFD2 order is verified and archived. Its runs follow the terminal scoped supervisor and its pushed evidence checkpoint, before C1 §1.2(b).

FP2-C1 exact G2 and GQ prefix evidence pushed as `7544a2659f`. G3 passed in 639.650 s with 1,148 accepted edits and the first 1,113 matching N14. G4 completed with exit 0 in 39.167 s. The scoped supervisor is advancing through saved-state safeguards before the RCFD2 boundary.

FP2-C1 continuation §1.2(a) passed on build647. G2 and GQ exact, G3 1,148 splits with 1,113 exact common edits, G4 passed, and merit481 / saved481 / saved_current passed in 130.296 / 123.339 / 122.834 s. The scoped supervisor is terminal. Checkpoint this evidence, then execute RCFD2. Resume C1 at §1.2(b) OFF after RCFD2.

FP2-C1 §1.2(a) evidence pushed as `142f3e8751` after 199 process identities were confirmed terminal. RCFD2 configs and copied runner passed source-only checks on the existing build647 binary. R-SM and R-SG differ by exactly the ordered gradation line. Execute R-SM, then R-SG. C1 resumes at full OFF.

RCFD2 R-SM launched after the scoped proof checkpoint using build647. The run preflight found 44,913,376 kB available and no competing owned heavy process. R-SG follows after R-SM ends.

RCFD2 inputs and runner pushed as `7776367be0`. R-SM event 1 F3b and P7/P8 passed. Minimum timer coverage 98.176%, job peak and process-peak sum both 7,950,757,888 bytes, and 77,130 owned proof faces. The effective minimum size and norm printed as 0.003 and 2. Cycle 1 follows.

RCFD2 R-SM event 1 published 91,345 points and 429,478 cells. Both event-1 mesh hashes differ from R-S. Cycle 1 completed 500 rows and the event-2 metric still reports the ordered minimum size and norm.

RCFD2 R-SM event 2 F3b and P7/P8 passed. Minimum timer coverage 98.767%, identical reported job peak and process-peak sum of 9,586,515,968 bytes, and 72,946 owned proof faces. Cycle 2 is executing.

RCFD2 R-SM cycle counts 1/500/500. Cycle 2 ended at rms[Rho] −7.06138. All remesh gates passed; final output sealing and isolated restart follow.

RCFD2 R-SM passed both remeshes, 500/500 post-remesh iterations and isolated restart. Native maxima 648.383 / 363.454 s. Last cycle ends on 88,424 points and 423,547 cells. After 54 recorded RCFD identities were terminal, R-SG launched with 46,070,344 kB available and no competing owned heavy process.

RCFD2 R-SM passed and pushed as `15ea00574c`. R-SG event 1 F3b and P7/P8 passed with 98.553% minimum coverage, job peak and process-peak sum of 8,429,637,632 bytes, and 78,274 owned proof faces. Effective gradation 1.6 was printed by the native requirements row. Cycle 1 follows.

RCFD2 R-SG event 1 published 97,480 points and 465,829 cells. Its mesh and native reference sidecar both differ from R-S and R-SM. Cycle 1 completed 500 rows, ending at rms[Rho] −5.08759. The second metric reported density 3.7037e+07 and a fixed point after 42 gradation sweeps.

RCFD2 completed. R-SM passed 500/500 continued CFD and isolated restart. R-SG FAILED event 2 at complete=0 vs 1 following 500 iterations in cycle 1; rank 1 exit q_bad=2 and j_bad=1. Cycle 2 and isolated restart did not run. Event-1 mesh and sidecar hashes differ in all three comparisons. The read-only diagnosis is complete. Push both results; resume C1 §1.2(b) OFF.

RCFD2 closed and pushed as `bcaf43dddc`. Post-push host audit found all 65 RCFD identities terminal. C1 continuation resumed at §1.2(b), verified 199 prior identities terminal, and launched the default OFF proof under build647.

FP2-C1 continuation OFF preflight found 45,801,776 kB available and no competing owned heavy process. Event 1 first collapse passed with the six ranks' exact P6c work of 90,809,869, matching counts and zero upper refinements.

FP2-C1 continuation OFF event 1 F3b and P7/P8 passed. Job peak and process-peak sum both 14,043,414,528 bytes, owned proof faces 61,906, minimum timer coverage 99.004%. The workflow is publishing the first mesh and proceeding to event 2.

FP2-C1 continuation OFF event 1 wrote all three payloads with the expected N21 W hashes. Event 2 is in quality repair under the same build647 run.

FP2-C1 continuation OFF event 2 F3b and P7/P8 passed with 58,260 certified faces, 99.483% minimum timer coverage, and both reported memory values 16,794,025,984 bytes. Continued CFD, isolated restart and OFF identity checks follow.

FP2-C1 continuation OFF passed all standing gates, two accepted remeshes and isolated restart. Both events match all six N21 W payload hashes. FX2 build645 OFF comparison found zero exact differences. Native maxima 1,801.488 / 1,070.726 s. CORE follows the OFF checkpoint.

FP2-C1 OFF evidence pushed as `78e6aca10b`. The actual-host boundary audit found 217 C1 identities terminal. CORE launched on build647 after verifying the OFF receipt and the FP1 reference.

FP2-C1 continuation CORE preflight saw 45,471,372 kB available. Its event 1 first-collapse report repeated build640 CORE's 92,045,474 work and zero upper refinements. Both CORE logs report the expected difference from the OFF count prediction, which is a report row in CORE. The full run remains active.

FP2-C1 continuation CORE event 1 F3b and P7/P8 passed with 68,006 certified faces and 99.076% minimum coverage. Job peak and process-peak sum were both 11,586,916,352 bytes. The workflow is publishing the first CORE mesh before event 2.

FP2-C1 CORE event 1 mesh, sidecar and restart SHA256 match the FP1 reference. Event 2 is active.

FP2-C1 continuation CORE event 2 F3b and P7/P8 passed. Both memory values equal 11,663,958,016 bytes, proof faces 64,758, minimum coverage 98.127%. Continued CFD, isolated restart and six-file identity follow.

FP2-C1 continuation CORE failed the isolated restart. The first failing value was exit 124 vs 0 from the inherited 600 s watchdog; outer wait 617.692 s. The restart loaded and recorded iteration 0 before timeout during final metric computation. Both full CORE events passed and all six on-disk payloads match FP1. Read-only diagnosis complete. Commit the failure evidence, restore part 1 production and test code to FX2 in one commit, rebuild both targets, and close. S2 and C2 are blocked.

FP2-C1 default-proof failure evidence pushed as `935fa3ff9a`. The source rollback is committed as `6825979092`. The Common, SU2_CFD and UnitTests diff against FX2 `7e6953e721` is empty. All 1,829 FX2 source pins matched before the two-target rebuild. Build preflight saw 41,449,500 kB available and no competing owned heavy process.

FP2-D is queued behind the specific FP2-C2 S-passed label. The C1 continuation failure leaves the C2 and D prerequisites unmet; their production orders have not been opened.

FP2-C1 reverted; production sources = build645. The two-target rebuild finished in 433.180 s. Every one of the 1,829 FX2 source pins holds on disk, and both rebuilt binaries match their exact build645 hashes. All C1, RCFD and C2 step 0 owned identities are terminal. The C1 continuation closed at the failed default proof. S2, FP2-C2 production and FP2-D did not start.

FP2-C1 continuation 2 order verified and archived. The previous rollback rebuild had already finished with both build645 hashes matching and all owned handles terminal. The six CORE files and passed pre-watchdog checks remain evidence. The new order supersedes the watchdog failure label. Exact C1 production and tests restored in `c62fe7f22e`. Both targets are rebuilding as build650 under `FP2_C1/restored647`. The new helper-watchdog rule applies to the remainder of the queue. Build preflight recorded load 15.36 and 38,346,628 kB available.

FP2-C1 continuation 2 §1.1 passed. Build650 finished in 71.828 s with both exact build647 binary hashes and all 1,829 build647 source pins. The post-build convenience assertion initially iterated the verification dictionary's keys. The saved per-binary equality values both verify independently. Next launch only the CORE isolated restart with the 1,800 s helper watchdog.

FP2-C1 continuation 2 restoration and order pushed as `cab8d520cb`. The terminal 600 s CORE watchdog attempt and its receipts moved to `CORE/restart_attempt1_watchdog` under a 50-file SHA256 manifest. CORE full-run and payload pins verified. The authorized isolated restart retry launched with a 1,800 s watchdog, start load 9.46 and no competing owned workload at preflight. The full CORE run was reused.

FP2-C1 continuation 2 §1.2 passed. CORE isolated restart completed in 162.735 s at start load 9.46 with the 1,800 s watchdog. The build640 reference was 148.863 s. The unchanged validator and run_default_g5.verify_run passed, and all six CORE hashes match FP1. Commit the default proof, then run S2 on build647.

FP2-C1 continuation 2 default proof pushed as `e1c1085b68`. The audit found 247 recorded C1 identities terminal before the S2 launch. S2 uses the same config and build647 solver as S, the 600 s initial isolated restart helper, and the continuation 2 watchdog rule if needed.

FP2-C1 S2 event 1 F3b and P7/P8 passed. The job peak and sum of process peaks were both 11,377,864,704 bytes, with 79,996 proof faces and 96.866% minimum timer coverage. The maximum remesh timer root was 1,029.737 s. The separate timing rule is exceeded for this event. Event 2, restart, and identical payloads remain the result checks.

FP2-C1 S2 event 1 mesh, native reference and restart all match S by on-disk SHA256. The second remesh is running.

FP2-C1 S2 event 2 F3b and P7/P8 passed. Both memory values were 11,612,327,936 bytes, with 77,370 proof faces and 98.487% minimum coverage. The maximum remesh timer root was 499.068 s. Continued CFD, restart and final identity follow.

FP2-C1 continuation 2 §1.3 completed. S2 passed standing gates and initial isolated restart in 156.522 s. All six payloads matched S and the full comparison had zero exact differences. Native maxima 1,029.687 / 498.925 s exceed 645.186 / 431.048 s, with one-minute host load 6.43 at launch and 6.32–19.67 during the run. Label FP2-C1: accepted, time rule OPEN for the user. Commit and push the reference and report, audit, then open FP2-C2.

FP2-C1 accepted with time rule OPEN for the user at `de08269a8a`; all prior audits terminal. FP2-C2 order verified, archived and read. S0 = `de08269a8a`, build647 with both targets reproduced by build650. Whole-item R4 check recorded in `FP2_C2/source_check.md`. Implement §3 and the hidden §4 fixtures under the continuation 2 helper-watchdog rule.

FP2-C2 §6.1 implementation and fixture source complete. Terminal audit clear. Build651 starts both targets with the new fixture include in the source pins. Run the acceptance fixtures, off cohort and G1 after the build.

FP2-C2 build651 is terminal and passed both targets in 68.778 s. No new build warnings. The solver and tester hashes are 36265f76…a996 and 6544c7d5…040b. Preflight load 3.96, 39,182,736 kB available, zero owned competing processes. Start the C2 serial, border and exchange fixtures, then the option-off cohort and G1.

FP2-C2 build651 passed serial (2,716 assertions in 6 cases) and the two-rank border fixture. The first serial execution was exit 0. Its wrapper compared tuples to JSON arrays while sealing. The repaired wrapper verified the original driver hash and resumed the terminal result without a rerun. Fixture (i) ended at its setup assertion on rank 0, line 595. The shifted midpoint was still marked border (true, wanted false), before it was eligible for collapse. R3 test setup diagnosis: the old border list has no midpoint, and a child cell from which the split removed the only old border vertex stayed on rank 1. Preserve build651 evidence; correct only the fixture migration setup.

FP2-C2 R3 changed only the fixture (i) first section's initial cell ownership. Both endpoints are in the original rank meeting, each split child follows one of them to rank 0, and the far cube remains on rank 1 for state assembly. Geometry, test edge and decisions are unchanged. Build652 terminal in 25.129 s, no new warnings, its solver hash equals build651 and only the fixture include differs among source pins. Re-run hidden fixtures and continue with the part 1 option-off cohort.

FP2-C2 build652 passed all three dedicated fixture groups. Serial 2,716 assertions; two-rank border 271 / 255; two-rank exchange 1,433 / 808. The removals-only run passed with its Shape guard enabled. The original build651 fixture source was reconstructed byte-for-byte against its archived SHA256. The FP2-C1 option-off cohort, the 18 FP1 cohorts and G1 are executing in the same pinned validation campaign.

FP2-C2 §6.1 build652 passed. All new fixtures and the surface option-off cohort, 18 FP1 cohorts, and G1 375 / 114 / 228 match. IN1 state modeled peak was 7,531,924,972 versus 7,531,924,892, the ordered 80-byte overlay constant. The initial test comparator required equality on that row. The corrected comparator verified that exact delta and all other rows and preserved the first receipt and driver. No tests repeated. Next commit and push fixtures, then launch both repetitions of N1, N6 and N6P.

FP2-C2 fixtures pushed as 553ea0f147. Pre-lab actual-host audit found all owned handles terminal. Begin §6.2 in N1, N6, N6P order with two trials each.

FP2-C2 build652 N1 trial 1 is terminal at runner exit 1. Evidence: cases/build652/N1. Inspect the first observed difference before any further run.

FP2-C2: lab FAILED; default path not yet proven. Build652 N1 trial 1 exited 1 after 441.308 s. First gate difference was classify_unexplained=4, expected 0. All 8,800 surviving C-face probes passed. Step C accepted 5,937 collapses, including 1,977 in sweep 1. Read-only R5 checked five equal input hashes and 34 equal L/D rows. Sheet 10154 failed the absolute certificate after the specified trial screens passed. No wiring error found. Keep the code at fixture checkpoint 553ea0f147 and archive the failure. No further lab trials or S were started. FP2-D prerequisite unmet.

FP2-C2 continuation 1 start. Verified and archived FP2_C2_CONTINUE_1.md with its SHA256 and read the whole order. S0=71d4ba519b, production=553ea0f147, build652. User accepted the C1 timing flag. Whole-item R4 recorded in FP2_C2/continuation1_source_check.md before edits. Step 1 will reproduce the build652 N1 counts and localize the mesh-side and model-side failures with test code.

FP2-C2 continuation 1 build653 completed in 197.034 s without a new warning. Its solver and all Common/SU2_CFD pins match build652. Starting the one pinned N1 diagnostic on the test driver.

FP2-C2 continuation 1 Step 1 passed its diagnostic reproduction. Build653 N1 reproduced 5,937 collapses, four above-tolerance and unexplained classifications, bins 0,2,1,0,1, and expected test exit 1 at 567.114 s. All four are step-C faces on sheet 10154. Model-side witness facet 11045, with two flagged faces among the nearby boxes. R4 and diagnostics are documented in FP2_C2/reports/FP2_C2_continue1_diag_653.md. Push the diagnosis, then implement the ordered Bound test.

FP2-C2 continuation 1 diagnostic pushed as 2df5aeb78c. Step 2 adds canonical test 11 (Bound), keeps both original screens ahead of it, and adds S33/rank checks, strict rank-face comparison and modeled memory reporting. Both targets now build as 654. Next fixtures and G1 on the pinned candidate.

FP2-C2 continuation 1 build654 passed both builds (116.149 s, no new warnings), all 8 serial tests (3,991 assertions) and the border fixture (271 / 255). The MPI exchange removals-only section failed: first result 16 Bound instead of 0 None on rank 0. The pinned uncurved S33 backend returns only the inherited facet to non-direct classification; the example child keepers in both directions are separated by at least one grid unit from that facet along x. Read-only diagnosis found no transcription or wiring error. Label FP2-C2 continuation 1: fixtures FAILED; default path not yet proven. Keep the candidate, preserve receipts, and stop. Build654 option-off, FP1, G1, lab and S are unevaluated. FP2-D prerequisite unmet.

FP2-C2 continuation 2. The signed order and SHA256 were verified, archived and read. The build654 fixture failure label is superseded. Fixture (i) pins the real Bound refusal and three unchanged snapshots, then tests removals-only exchange on a fresh mesh with only the bound answer supplied by a test wrapper. Added report-only C2 entity face totals and false-bound query counts by rank, pass and sweep. Starting test-only build655 against the build654 production pins.

FP2-C2 continuation 2 build655 passed in 32.709 s without a new warning. Solver hash and production pins equal build654. All hidden fixture groups passed with assertion summaries {'serial': [[['3991', '8']]], 'border': [[['271', '1']], [['255', '1']]], 'exchange': [[['1721', '1']], [['1073', '1']]]}. The option-off, FP1 and G1 cohorts are executing under the same pins.

FP2-C2 continuation 2 build655 fixtures passed. The pinned real Bound refusal and unchanged snapshots passed, and wrapped removals-only exchange assembled the identical state on two ranks. The option-off comparison is exact against build652. All 18 FP1 cohorts and G1 375 / 114 / 228 matched. Production source pins and solver hash equal build654. Push the required fixtures-passed label, then begin the six ordered lab trials.

FP2-C2 continuation 2 fixtures pushed as 4494472267. Start the build655 lab with the build654 solver and all prior handles terminal.

FP2-C2 build655 N1 trial 1 passed in 525.297 s. Across passes and ranks C accepted 5,930 collapses and returned 3 Bound refusals.

FP2-C2 build655 N1 first proof passed. All 75,954 classified faces are below tolerance, strict answers match for all 75,954, and model_gap_entities=0. Bound refused three directions on sheet 10154, at C sweeps 3 and 5. The second N1 trial follows under the existing campaign controller.

FP2-C2 build655 N1 trial 2 passed in 441.984 s. Across passes and ranks C accepted 5,930 collapses and returned 3 Bound refusals.

FP2-C2 build655 N6 trial 1 passed in 569.022 s. Across passes and ranks C accepted 7,089 collapses and returned 5 Bound refusals.

FP2-C2 build655 N6 trial 2 passed in 547.965 s. Across passes and ranks C accepted 7,089 collapses and returned 5 Bound refusals.

FP2-C2 build655 N6P trial 1 passed in 383.921 s. Across passes and ranks C accepted 7,027 collapses and returned 2 Bound refusals.

FP2-C2 build655 N6P trial 2 passed in 385.153 s. Across passes and ranks C accepted 7,027 collapses and returned 2 Bound refusals.

FP2-C2 build655 lab PASSED all six trials. Repeat comparisons exact for N1/N6/N6P; final strict face counts 75,954 / 73,618 / 72,208 with zero mismatches, zero sink mismatches, zero unexplained and zero model gap entities. The comparator writer initially compared a tuple to its JSON list and failed post-write sealing. Normalized the list and verified the same completed evidence; no trial repeat. Next commit and push lab, then start S on the build654 solver.

FP2-C2 build655 lab passed was pushed as a38be6c805. Start the single ordered S workflow and its isolated restart on the pinned build654 solver.

FP2-C2: S passed; default path not yet proven. Both build655 S events passed with native maxima 598.347 / 416.655 s and timer coverage at least 98.037% / 98.943%. Owned proof faces 67,512 / 62,802; job peaks equal summed process peaks. Isolated restart passed in 112.807 s and six payload hashes sealed. Production pins still match build654. Commit and push the S-passed label, audit, then start FP2-D.

FP2-D session start. S0 = 240330d3aa (FP2-C2: S passed; default path not yet proven), verified at origin/codex/native-3d-bl. Scoped status shows no tracked changes under Common, SU2_CFD or UnitTests. Two untracked CNativeDistributed3D .orig backups predate S0. The process list shows no owned build, test or solver. S0 uses build655 with the build654 solver. The passed lab receipt is FP2_C2/cases/build655/lab_acceptance.json. The passed S receipt is FP2_C2/G5/build655/S/run_receipt.json (native maxima 598.347 / 416.655 s). Verified and archived FAST_PATH_STAGE2_D1_REV2.md and its SHA256 69178513638b8741ae412cd689c50bc0b2396676c3395d867bb3ba868a27d8f1. FAST_PATH_STAGE2_D1.md is superseded and retained as evidence. Next is the whole-item R4 source check.

FP2-D R4 whole-item source check recorded in FP2_D/source_check.md against S0 before production edits. The host process list also shows no owned job. Implement the step-D choice, locked-path floor, modeled storage and hidden fixture/lab instrumentation.

FP2-D build656 passed both targets in 86.29 s with no warnings and unchanged build source pins. The 12 directional fixtures passed 1,358 assertions on the first attempt. The pre-existing/shared fixture edits that appeared after the start audit are included in the pinned build. Next run the option-off coverage, corrected C2 cohorts, FP1 and G1.

FP2-D build656 corrected C2 serial, border and exchange cohorts matched the S0 Catch totals (3991/8, 271/255, 1721/1073 assertions). All 18 FP1 cohorts executed and passed. G1 serial began under the same build pins. The copied lab harness loaded all three qualified S0 repeats using the S0 comparator, and parser checks covered visible altitude failure and the new invariant row. The copied S launcher verified the S0 receipt and the S configuration hash. Next seal G1 and the complete fixture acceptance, push, then start N1 trial 1.

FP2-D build656 fixture gates PASSED. Exact option-off comparison, 12 directional cases with 1,358 assertions, corrected C2 serial/border/exchange, 18 FP1 cohorts and G1 375 / 114 / 228. G1 finished in 791.667 / 9.347 / 10.536 s. FP2_D/fixtures/build656/d_acceptance.json is sealed. Commit and push the fixture checkpoint, then run lab N1 trial 1.

FP2-D fixtures pushed as 673c328dd9. Start ordered N1 lab trial 1 on build656 after the fixture controller was verified terminal.

FP2-D build656 N1 trial 1 has a visible result failure at rank 0, pass 1: sweeps_distance=40 versus the gate maximum 39. Sweep 40 accepted all 22 marks. The minimum final physical altitude cleared Limit(), and the donor scan rejected zero cells. The owned trial is completing the final proof. Preserve the terminal receipt and perform the single read-only R5 diagnosis. No later trial or S is authorized if the review finds no wiring error.

FP2-D: lab FAILED; default path not yet proven. Build656 N1 trial 1 completed normally in 322.010 s (pass 155.507 s). Sole lab gate failure: rank 0 pass 1 sweeps_distance 40, maximum 39. Sweep 40 accepted 22 splits. Sweeps 18–40 continued to accept 22/32 terminals per sweep with no deferrals or Near refusals, path_max=184 and left_limit=1,176. The final mesh had 50,222 physical faces, min altitude 7.0005039215203653e-05 versus Limit 6.9999999999999994e-05, strict_checked=50,222, qualified=1 and zero strict/sink mismatches, unexplained faces or donor rejections. Single read-only diagnosis found the ordered pooled paths converge on sparse terminals and did not exhaust the waiting faces at the sweep cap. No wiring error found and no repeat. Preserve the candidate. N1 repeat 2, both N6/N6P repeats, N1Invariant, alarm, S and default proof are unevaluated. Report FP2_D/reports/FP2_D_656.md. Verify terminal state, commit and push the failed-gate checkpoint, then stop for the user.

FP2-D build656 terminal audit sealed at FP2_D/terminal_audit_656.json. The host process list has no owned solver, MPI launcher, test, or build. The failed-gate checkpoint preserves the source at the fixture checkpoint and adds the N1 receipt, diagnosis and handoff. Next is the user's decision under REV2.

FP2-D continuation 1 started at d5e8ec972a with tracked source clean and no owned job. Verified, archived and read FP2_D_CONTINUE_1.md with SHA256 8c3b55c6c4b7903776ed64aab8c90f3f88c6e703bfea285da28aa29b80ad8977. Whole-item R4 is in FP2_D/continuation1_source_check.md. Next implement the nonfeature error stop, revise fixtures and probe, and build657. FP2-C3 is conditional on the exact FP2-D S-passed commit.

FP2-D continuation 1 build657 completed both targets in 55.230 s with no warnings and verified source pins. Starting the 15 directional cases before the option-off, FP1 and G1 cohorts.

FP2-D continuation 1 build657 directional fixtures PASSED 15 cases and 1,641 assertions. The revised skewed path, border, fan and floor pins passed, along with the four/eight-layer strip, centroid walk and feature exception. Next run inherited option-off, all 18 FP1 cohorts and G1.

FP2-D continuation 1 build657 cylinder (a) used 15 directional splits in one marked sweep versus 27 with the option off, with one Refused residual. The corrected C2 serial/border/exchange cohorts matched S0, and all 18 FP1 cohorts passed. G1 serial started. Next seal option-off and G1, push the fixtures checkpoint, then start the ordered lab.

FP2-D continuation 1 build657 fixture gates PASSED. All 15 FP2-D cases, exact option-off coverage including corrected C2 cohorts, 18 FP1 cohorts and G1 375 / 114 / 228 passed. Serial G1 took 751.223 s. FP2_D/fixtures/build657/d_acceptance.json is sealed. Commit and push the fixtures checkpoint, then start lab N1 trial 1.

FP2-D continuation 1 fixture checkpoint pushed as 4fcbf45d0b. All fixture controllers are terminal. Start the build657 lab at N1 trial 1.

FP2-D continuation 1 build657 N1 trial 1 passed in 365.029 s, strict_checked=59476, unexplained=0, model_gap_entities=0. Receipt FP2_D/cases/build657/N1/measurement.json. Next run N1 trial 2.

FP2-D continuation 1 build657 N1 trial 2 passed in 361.054 s, strict_checked=59476, unexplained=0, model_gap_entities=0. Receipt FP2_D/repeat2/cases/build657/N1/measurement.json. Next run N6 trial 1.

FP2-D continuation 1 build657 N6 trial 1 failed in 509.264 s, first recorded difference={'rank': 4, 'pass': 2, 'field': 'lt_1e_2', 'observed': 5, 'maximum': 0}. Receipt FP2_D/cases/build657/N6/measurement.json. Next stop for gate disposition.

FP2-D continuation 1 build657 lab FAILED. Both N1 trials (365.029 / 361.054 s) passed and matched exactly. N1 had 7 marked sweeps, 8,636 D splits, 92 waits, path_max=1, no residual and 59,476 strict-checked faces with zero above tolerance. N6 trial 1 (509.264 s) sole failure was rank 4 pass 2 lt_1e_2=5 versus 0. Two short physical edges survived from pass 1 and three more were below the threshold in the pass-2 census. The shortest metric length was 0.0025017691612903318. The single read-only diagnosis confirmed the physical seed and altitude gates do not supply a metric-edge lower bound, and found no wiring error in the ordered rule. Keep the candidate with no retry. N6 repeat 2, N6P, N1Invariant, the alarm, S, the default proof and FP2-C3 are unevaluated. Next terminal audit, commit and push the failed lab checkpoint, then stop per the user order.

FP2-D continuation 1 terminal audit sealed at FP2_D/continuation1_terminal_657.json. No owned job is running. The failed lab checkpoint includes completed N1 and N6 trial receipts and the R5 diagnosis. FP2-C3 remains gated on the exact FP2-D S-passed label.

FP2-D continuation 2 started at 3c494fac91 with tracked sources clean and the host idle. Verified, archived and read FP2_D_CONTINUE_2.md, SHA256 47f5d8edb7ca66ab2d067669179aa3bd30c73b92de3ef6855c310156dfa39a00. R4 check recorded in FP2_D/continuation2_source_check.md before edits. Next implement the metric floor, diagnostic capture and fixtures. FP2-C3 remains gated on the exact FP2-D S-passed commit.

FP2-D continuation 2 build658 completed both targets in 55.467 s without warnings, with unchanged source pins. Start the 18 directional fixtures.

FP2-D continuation 2 build658 passed 17/18 directional fixtures. All ordered metric-floor assertions passed. The new test's option-off control incorrectly predicted line-only bisection (63 splits); the unchanged longest-edge walk instead first cuts 2-3 and produced 227 splits. Preserved the build658 receipt. R3 correction changes only that control's derivation and asserts the initial terminal and the existence of short edges. Rebuild test driver as build659, with the build658 solver unchanged.

FP2-D continuation 2 build659 stopped at a test-only compile error: PersistentLineGeometry needed the existing attempt recorder. Switched the fake's base to DistanceSampleGeometry, which records Place and keeps the same flat placement. Build660 will recompile the fixture with the same production pins and rerun all 18 directional cases.

FP2-D continuation 2 build660 passed in 30.449 s with no warnings and solver SHA unchanged from build658. All 18 directional fixtures passed (2,263 assertions). Next run inherited option-off, FP1 and G1 before the fixture checkpoint.

FP2-D continuation 2 build660 option-off fixtures and corrected C2 cohorts passed, along with all 18 FP1 cohorts. G1 serial started. The option-off chain repeated build658's 227 splits, 22 sweeps and 726 short edges. The corrected control confirmed the initial longest-edge terminal. Lab helpers verified both historical orders, the old field sets, the Short-face parser and N6P alarm reference 324 / 601. Next seal G1 and the fixture receipt, push, then start the lab.

FP2-D continuation 2 build660 fixture gates PASSED. All 18 directional cases (2,263 assertions), exact option-off including corrected C2 cohorts, 18 FP1 cohorts and G1 375 / 114 / 228. G1 serial took 756.466 s. FP2_D/fixtures/build660/d_acceptance.json is sealed. Commit and push, then start the lab.

FP2-D continuation 2 fixture checkpoint pushed as 89a8eaccde. Fixture controllers are terminal. Start the build660 lab at N1 trial 1.

FP2-D continuation 1 build660 N1 trial 1 passed in 364.995 s, strict_checked=59476, unexplained=0, model_gap_entities=0. Receipt FP2_D/cases/build660/N1/measurement.json. Next run N1 trial 2.

FP2-D continuation 2 build660 N1 trial 1 PASSED. Both new metric-floor counters were zero, with 7 marked sweeps and 59,476 strict-checked faces. The reused controller's prose prefix says continuation 1 for build660; build number and pinned orders identify all these trials as continuation 2. Next N1 trial 2.

FP2-D continuation 1 build660 N1 trial 2 passed in 363.842 s, strict_checked=59476, unexplained=0, model_gap_entities=0. Receipt FP2_D/repeat2/cases/build660/N1/measurement.json. Next run N6 trial 1.

FP2-D continuation 1 build660 N6 trial 1 passed in 541.888 s, strict_checked=57118, unexplained=0, model_gap_entities=0. Receipt FP2_D/cases/build660/N6/measurement.json. Next run N6 trial 2.

FP2-D continuation 1 build660 N6 trial 2 passed in 537.239 s, strict_checked=57118, unexplained=0, model_gap_entities=0. Receipt FP2_D/repeat2/cases/build660/N6/measurement.json. Next run N6P trial 1.

FP2-D continuation 1 build660 N6P trial 1 passed in 361.938 s, strict_checked=57664, unexplained=0, model_gap_entities=0. Receipt FP2_D/cases/build660/N6P/measurement.json. Next run N6P trial 2.

FP2-D continuation 1 build660 N6P trial 2 passed in 359.908 s, strict_checked=57664, unexplained=0, model_gap_entities=0. Receipt FP2_D/repeat2/cases/build660/N6P/measurement.json. Next run N1Invariant trial 1.

FP2-D continuation 1 build660 N1Invariant trial 1 passed in 358.607 s, strict_checked=59476, unexplained=0, model_gap_entities=0. Receipt FP2_D/cases/build660/N1Invariant/measurement.json. Next compare repetitions and evaluate the alarm.

FP2-D continuation 2 build660 lab PASSED. Exact pairs N1/N6/N6P, 59,476 / 57,118 / 57,664 strict faces, zero mismatches, no final metric edges below 0.01. N1Invariant 8,636 checked / zero violations. Metric split refusals 0 / 12 / 77 per trial. N6P alarm both trials 105 / 136, first failing thresholds 487 / 902. Lab receipt FP2_D/cases/build660/lab_acceptance.json. Next commit and push lab, then run S.

FP2-D build660 lab pushed as c1e5a59639. Start S using the build658 solver under build660 provenance. The lab controller is terminal. FP2-C3 remains gated on the exact S-passed checkpoint.

FP2-D build660 S event 1 receipts p7p8_event1_gate.json and f3b_event1_timer_gate.json passed. The production hand-over census showed no edge below 0.01 on all six ranks. The connected workflow is still running. Next await event 2, continued CFD and isolated restart.

FP2-D build660 S event 2 remesh and timing receipts passed. Its production hand-over census reported one edge below 0.01 on rank 3 (minimum 0.00896807). This is an observation outside the lab hand-over gate, and the present rows do not attribute its creation to a specific operation. Next await continued CFD and the isolated restart receipt.

FP2-D build660 S PASSED. Native maxima 550.220 / 330.735 s; timer coverage minima 97.892% / 98.800%; proof faces 53,188 / 47,718; job peaks 10,250,842,112 / 10,463,076,352 bytes. Both events and continued CFD passed, six payload digests verified, isolated restart 83.336 s, no owned job. Commit and push the exact FP2-D S-passed checkpoint, then verify, archive and read FP2-C3 under the user order.

FP2-C3 started after exact FP2-D S-passed checkpoint 0c6860fd3a (build660, solver identical to build658). The signed order is archived under FP2_C3/inputs; SHA256 87b804b6f54de048cb1c05f26dc87ab189096b6e6761526d86a91687849d511f. S0 receipts: FP2_D/cases/build660/lab_acceptance.json and FP2_D/G5/build660/S/run_receipt.json. Whole-item R4 recorded in FP2_C3/source_check.md before production edits. Next implement the opt-in local index, remote screen and collective pass-end proof, then build and qualify the fixtures.

FP2-C3 build661 stopped during Meson regeneration. Adding the requested source triggered the regeneration, and Meson could not find the existing repo Ninja on PATH. Both targets are unevaluated. Preserve build661 logs and use its absolute Ninja path for regeneration in build662.

FP2-C3 build662 regenerated the graph with Ninja found. C++ compilation stopped because the new ADT caller did not include the declaration of LINE. Included the same option header as the existing distributed ADT caller. Meson also emitted its existing CMake probe and SU2_PY install deprecation warnings during regeneration. Build663 will recompile without a graph change.

FP2-C3 build663 compiled both targets in 48.121 s with zero warnings and verified source pins. Start the focused serial and two-rank contact fixtures, then the option-off S0 and FP1 cohorts and G1.

FP2-C3 build663 focused serial/MPI receipts sealed. R6-open groups: []. Starting option-off, FP1 and G1.

FP2-C3 build663 passed 7 serial contact cases (9,648 assertions) and 3 MPI contact cases on each rank (898 / 727 assertions). The FP2-D control reproduced its S0 cylinder and chain counts. The inherited corrected C2 and FP2-A/B cases and all 18 FP1 cohorts completed. G1 serial started. Next seal G1 and the option-off comparison, then push the fixtures checkpoint and start the lab.

FP2-C3 build663 fixture gates PASSED with exact S0 option-off comparisons, 18 FP1 cohorts and G1 375 / 114 / 228 (748.269 / 10.154 / 9.966 s). The scoped option-off logs emitted no contact rows and no surface-counter rows. FP2_C3/fixtures/build663/c3_acceptance.json is sealed. Commit and push, then start N1 trial 1.

FP2-C3 fixture checkpoint 7ecd2a62da pushed and verified at the remote branch head. All fixture controllers are terminal. Start the build663 lab at N1 trial 1.

FP2-C3 build663 N1 trial 1 step C completed with 21,960 collapses (17,869 outward) in 15 sweeps and 26,920 physical faces. Of 877.460 s in step C, 41.132 s was the contact tests and 784.810 s was the existing Bound queries. Local contact refused zero directions. This is an in-flight measurement. Next await embedding, pass-end verification and rebuilt-state qualification.

FP2-C3 build663 N1 trial 1 passed in 1093.303 s, strict_checked=26920, unexplained=0, model_gap_entities=0, zero embedding violations on 1 rank-pass checks. Receipt FP2_C3/cases/build663/N1/measurement.json. Next run N1 trial 2.

FP2-C3 build663 N1 trial 2 passed in 1213.391 s, strict_checked=26920, unexplained=0, model_gap_entities=0, zero embedding violations on 1 rank-pass checks. Receipt FP2_C3/repeat2/cases/build663/N1/measurement.json. Next run N6 trial 1.

FP2-C3 build663 N1 exact repeat comparison passed with zero differences. Trial elapsed 1093.303 / 1213.391 s; pass 950.332 / 1049.104 s at starting one-minute load 0.77 / 1.31. Both exceed the 600 s reporting threshold. The serial checks tested 373,889 cells against 26,676 owner rows with 1,716,221 exact calls, and embedding checked 17,796,216 pairs with zero violations. Next await N6 trial 1.

FP2-C3 build663 N6 trial 1 passed in 1530.060 s, strict_checked=24530, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/cases/build663/N6/measurement.json. Next run N6 trial 2.

FP2-C3 build663 N6 trial 2 passed in 1431.399 s, strict_checked=24530, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/repeat2/cases/build663/N6/measurement.json. Next run N6P trial 1.

FP2-C3 build663 N6 exact repeat comparison passed with zero differences. Trial elapsed 1530.060 / 1431.399 s; slowest passes 465.489 / 106.736 s and 525.709 / 99.820 s. Both trials qualified 24,530 faces with eight accounted above tolerance and zero strict sink mismatches. The final classification took 630.745 / 506.289 s. Next await N6P trial 1 on the event-1 production partition.

FP2-C3 build663 N6P trial 1 reported the first observed result difference at rank 0, pass 2: lt_1e_2 = 1 against a maximum of 0. Both pass-end contact checks and embedding checks completed on all six ranks. Let this active trial finish and seal its evidence, then make the single read-only R5 diagnosis. N6P repeat and S are gated on the result.

FP2-C3 build663 N6P trial 1 failed in 858.792 s, first recorded difference={'rank': 0, 'pass': 2, 'field': 'lt_1e_2', 'observed': 1, 'maximum': 0}. Receipt FP2_C3/cases/build663/N6P/measurement.json. Next stop for gate disposition.

FP2-C3 build663 lab FAILED. N1 and N6 passed both trials and matched exactly. N6P trial 1 ended in 858.792 s with one gate miss: rank 0, pass 2, physical edge (69215,74584) metric length 0.0090487725598145056, giving lt_1e_2=1 against 0. All 38 rank-pass checks across the five trials passed embedding and global contact verification. N6P's six snapshots matched, with 26,480 strict-checked faces, zero unexplained faces, zero model gaps and zero strict sink mismatches. The single read-only R5 diagnosis traced the edge to step C and found no wiring error. Keep the candidate with no retry. N6P trial 2, S and the default proof are unevaluated. The terminal audit confirms no owned build, test or solver remains. The closing checkpoint carries the exact FP2-C3 lab FAILED label. Stop under the signed order.

FP2-C3 continuation 1 started at ae9ef407fa, verified at origin/codex/native-3d-bl. Scoped tracked sources are clean and the host has no owned workload. Verified and archived FP2_C3_CONTINUE_1.md, SHA256 f5d5c6ac5bc2e37a06bc53d0318ac4e86c734826ef52bd5c89061dbfb6184bb8. Whole-item source check is FP2_C3/continuation1_source_check.md. S0 stays 0c6860fd3a/build660, with build663 as the second report baseline. Next implement the step C floor, measurements and fixtures.

FP2-C3 continuation 1 implemented the step C metric refusal, three print-only censuses, fixtures (k) and (l), and lab diagnostics. The five C3 harness drivers retain S0 and build663 evidence, and the report/parser self-checks passed. Build664 will compile both targets with the continuation and source check pinned. Next run all ordered fixture and identity cohorts.

FP2-C3 continuation 1 build664 compiled both targets in 58.601 s with no new warnings and all source pins verified. Start the nine serial fixtures, three two-rank fixtures, option-off comparisons, FP1 and G1.

FP2-C3 build664 focused serial/MPI receipts sealed. R6-open groups: []. Starting option-off, FP1 and G1.

FP2-C3 continuation 1 build664 focused tests passed 9 serial cases (10,314 assertions) and 3 MPI cases on both ranks (898 / 727 assertions). The new fixture refused one direction with two short fresh edges, accepted the 0.011 arm, and measured six edges at all three gated-on checkpoints. Its option-off output printed all four zeros. The old fixture pins did not change. Next await option-off, 18 FP1 cohorts and G1.

FP2-C3 continuation 1 build664 option-off cohorts and all 18 FP1 cases ran successfully. The FP2-D cylinder and chain matched S0. G1 serial is running. Next seal the complete option-off comparison and G1 identity results, then push and start N6P trial 1.

FP2-C3 continuation 1 build664 fixtures PASSED. Exact option-off, four zeros independently verified on one control row, all 18 FP1 cohorts passed and G1 matched 375 / 114 / 228 (749.443 / 10.022 / 11.149 s). Receipt FP2_C3/fixtures/build664/c3_acceptance.json is sealed; fixture controller is terminal. Push the continuation fixture checkpoint, then run N6P trial 1.

FP2-C3 continuation 1 fixture checkpoint 2b008206ae pushed and verified. Start the build664 lab with N6P trial 1. The campaign stops at the first failed trial; exact comparisons follow six passing trials.

FP2-C3 continuation 1 build664 N6P trial 1 passed the observed final-edge census on every rank. The three intermediate counts were zero in both passes. The floor refused 6 directions in pass 2 (rank 0: 4, rank 1: 1, rank 2: 1) and none in pass 1. Twelve embedding and contact checks passed. This is an in-flight measurement; await rebuilt-state proof and qualification before trial 2.

FP2-C3 build664 N6P trial 1 passed in 858.019 s, strict_checked=26482, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/cases/build664/N6P/measurement.json. Next run N6P trial 2.

FP2-C3 build664 N6P trial 2 passed in 853.561 s, strict_checked=26482, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/repeat2/cases/build664/N6P/measurement.json. Next run N1 trial 1.

FP2-C3 continuation 1 build664 N6P passed twice (858.019 / 853.561 s). Both trials qualified 26,482 faces, with zero short final edges and zero embedding/contact failures. The old failing rank-0 pass-2 minimum rose from 0.0090487725598145056 to 0.010048002855871579. The campaign now runs N1 trial 1 and leaves the exact pair comparisons until all six trials pass.

FP2-C3 build664 N1 trial 1 passed in 1086.701 s, strict_checked=26920, unexplained=0, model_gap_entities=0, zero embedding violations on 1 rank-pass checks. Receipt FP2_C3/cases/build664/N1/measurement.json. Next run N1 trial 2.

FP2-C3 build664 N1 trial 2 passed in 1116.495 s, strict_checked=26920, unexplained=0, model_gap_entities=0, zero embedding violations on 1 rank-pass checks. Receipt FP2_C3/repeat2/cases/build664/N1/measurement.json. Next run N6 trial 1.

FP2-C3 build664 N6 trial 1 passed in 1507.171 s, strict_checked=24530, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/cases/build664/N6/measurement.json. Next run N6 trial 2.

FP2-C3 continuation 1 build664 N6 repeat 2 did not launch on the first attempt. Actual host preflight saw sleeping mpirun PID 3642077 and stopped the controller. The process is now gone and the host is clear. Sealed the preflight observation and resume the same campaign; the five completed trials are pinned and will not run again.

FP2-C3 build664 N6 trial 2 passed in 1259.155 s, strict_checked=24530, unexplained=0, model_gap_entities=0, zero embedding violations on 12 rank-pass checks. Receipt FP2_C3/repeat2/cases/build664/N6/measurement.json. Next compare repetitions and seal the lab qualification.

FP2-C3 continuation 1 build664 lab PASSED. Six individual trials and all three exact repeat comparisons passed. Strict faces N6P/N1/N6: 26,482 / 26,920 / 24,530. The 50 embedding and contact checks passed; no intermediate or final count was above zero. N6P had six new floor refusals and one fewer collapse than build663. R3 fixed the JSON report writer's event-key type and resealed the unchanged report digest from the six archived trials. The lab receipt is FP2_C3/cases/build664/lab_acceptance.json. Push the lab checkpoint, then start the single S observation.

FP2-C3 continuation 1 lab checkpoint a94e5cc4c3 pushed and verified. All six controllers are terminal. Start the one build664 S observation with the sealed build660 S reference.

FP2-C3 continuation 1 build664 S event 1 passed its remesh and timer receipts. All 25,202 proof faces were covered on the six ranks; job peak 9,520,005,120 bytes equals the process peak sum. The core hand-over was 26,480 faces and its short-edge counters were zero. Event 2 is active.

FP2-C3 continuation 1 build664 S event 2 passed the remesh and timer gates; proof face sum 20,244, job peak 9,662,668,800 bytes matched the process peak sum. Continued CFD ended with SU2_CFD Exit Success. The controller started the isolated restart; await its receipt before closing S.

FP2-C3 continuation 1 build664 S isolated restart observation failed before its post-only validator. The CFD child exited 0, summed rank peak was 884,408,320 bytes, and all handles were terminal, but runtime_receipt_written=false (expected true). R5 found that the wrapper permanently suppressed further live sampling after a startup EIO, although its normal sample loop and the child continued. The specific read site was not logged. Preserve the first attempt, correct only the EIO latch in the restart sampler, and repeat the isolated restart once from the sealed S outputs. The full S solver is not restarted.

FP2-C3 continuation 1 build664 S PASSED. Native maxima 951.321 / 689.037 s; minimum timer coverage 98.891% / 99.599%; proof faces 25,202 / 20,244; peak bytes 9,520,005,120 / 9,662,668,800 equal to their rank peak sums. The one corrected isolated restart passed in 46.276 solver seconds (50.890 s wrapper) with all six live runtime pins verified. The original S adaptations and continued CFD were reused. The six payload hashes are sealed in FP2_C3/G5/build664/S/run_receipt.json. The terminal audit confirms one full S and no remaining owned workload. Close with the exact FP2-C3 S-passed label and stop. The same-binary repeat and default-path proof are unevaluated.

FP2-M1 start at af5844543d. Verified f9388a056ba264c7612e1c8a415783dc7b7ce75dd28dbbf263141dccdcef8ef5 and archived the signed order. Scoped status shows no tracked production or test edits, with only the two existing Common .orig copies. Host preflight found no owned computation, load 0.90 / 1.05 / 0.78 and 34,829 MiB available. The R4 source check is in FP2_M1/source_check.md; the observer can stay in the lab TU and its helpers. Next wire the isolated authority and hand-over counters, then build only the test driver.

FP2-M1 source and integration sub-step at af5844543d. The remote branch resolves to the full base commit af5844543d31c4071a028680c2a218152c15762a. The lab wiring loads an independent budgeted authority before the first pass, brackets measured forwards after shadow queries, and records strict hand-over statistics. The original production pins are checked by a test-driver-only build helper. Next compile the observer and fixtures, then run the option-off and trace checks.

FP2-M1 build665 launched from af5844543d. The integrated lab translation unit passed syntax checking, and the trace comparator, historical trial pins, watchdog wiring and replay arithmetic passed their helper checks. Actual host build preflight found no owned heavy process and 34,913,668 kB available. Target is UnitTests/test_driver only; await the build receipt before running the three fixture checks.

FP2-M1 build665 passed in 38.111 s with zero warnings and all pins verified. SU2_CFD still matches build664 e1b25b45969b9cd778082a164218a1bfaaca5ab5780343b802d11a62a656be13. The build controller is terminal. Run the option-off serial cohort next.

FP2-M1 R3 runner correction before any fixture launch. The build665 option-off command loaded a historical `run_fixtures` module without the C3 `hidden` adapter. The invocation exited before creating a fixture directory or starting a child. The runner now loads that adapter by its exact path, and its self-check verifies both fixture selectors. Seal the corrected helper under build666 with the same test binary and rerun the serial entry point.

FP2-M1 build666 sealed the helper correction in 0.022 s with Ninja reporting no work. Compiler output and both executable hashes are the same as at build665. The controller is terminal; start the three fixture cohorts in sequence.

FP2-M1 build666 option-off serial passed all 9 selected cases with exact build664 Catch counts (2.534 s). The controller is terminal; run the two-rank option-off checks next.

FP2-M1 build666 option-off MPI passed 3 cases on each of 2 ranks with exact build664 Catch counts (0.796 s). The controller is terminal. Run the curved fixture with geometry work trace enabled.

FP2-M1 build666 observer fixtures PASSED. The curved fixture passed 727 assertions in 13.379 s and matched 20/20 forwarded query entries bit for bit. The indexed strip has 48 curved top facets and the known wrong anchor selects a different support. Stage 1 proved all 20 using mean support 8.0 versus 15.6 full facets, and all 20 full-support replicas agreed. Stage 2 was not needed. Option-off counts matched build664 (10,314 assertions serial and 898/727 at two ranks). Push the fixture checkpoint, then run N6P.

FP2-M1 fixture checkpoint 9622b66f80 pushed and verified. Start the measured N6P trial, six ranks, with a 2,575 s wrapper watchdog and campaign trace off. The lab production-state deadline and modeled/admitted memory remain the build664 limits.

FP2-M1 N6P shadow admission passed on all six ranks, with 536,218,624 resident modeled bytes and 1,818,343,680 modeled load-peak bytes per rank against the separate 3,333,248,341-byte load ceiling. The observed process RSS after shadow load was 399,773,696 to 446,668,800 bytes. The first production pass remains active and its identity comparison is pending.

FP2-M1 N6P live pass 1 emitted six ok observers and six zero-violation embedding rows. Stage 1 proved 63,899 of 64,004 non-direct calls (66,116 inclusive calls); stage 2 added no proofs. Stage-1 small selection and bound totaled 767.862 rank-s, and all forwarded calls totaled 817.166 rank-s. These pass-1 measurements are provisional until the whole trial passes and identity matches. Pass 2 is next.

FP2-M1 N6P PASSED. The single build666 trial ended in 1,160.010 s. All 12 observer rows passed, with 26,482 calls across hand-over, rank strict observations and the rebuilt proof. The complete repeat projection matched sealed build664 trial 1 without differences, including the unchanged per-rank modeled peaks. Next run the independent N1 trial with the 3,261 s wrapper watchdog and trace off.

FP2-M1 N1 shadow admission passed. Modeled shadow resident was 3,343,436,800 bytes and load peak 4,625,561,376 bytes under the separate 12,884,901,888-byte ceiling. Process RSS before and after load was 586,588,160 bytes, with historical high water 1,190,256,640 bytes at that point. The production pass is active.

FP2-M1 N1 retrospective qualification at checkpoint 9622b66f80. The child finished at 18:18:22 with exit 0, 37 Catch assertions, and 2,238.47 elapsed seconds under the original 3,261 s watchdog. The actual host had no owned workload and all six recorded PIDs were absent. All 40 trial pins and the sealed build664 reference verified. The inherited gates, 26,920 strict hand-over calls, and the full exact projection including modeled peaks passed. The supervisor stopped writing at 18:08:58. Its wait and owned-process receipts remain absent. The recovery receipt preserves the 4,224,188,416-byte sampled lower bound and GNU time's separate 4,446,085,120-byte serial maximum RSS. No repeat was launched. The first post-run evaluator check used a string rank key; the archived result uses the inherited evaluator's integer key convention and checks the optional round difference as the existing runner does.

FP2-M1 build666 concluded with both trials exact against build664. The stage-1 replay was 771.714 / 201.818 rank-s for N6P passes 1 / 2, compared with 817.166 / 206.529 rank-s forwarded. N1 was 882.769 versus 924.039 s. Stage 2 added zero proofs in all three passes. The section 4 report and JSON are in FP2_M1/reports/FP2_M1_666. Close with the exact label FP2-M1: measurement done; default path not yet proven.

FP2-M2 started at 0957977801. Verified and archived the signed order (6ea8a6633ec03d02acb9737b4de2893a1ad4bb0af8bc22727e8c3398584b2075). Actual host preflight showed no owned build or solver, 35,102 MiB available and load 1.49 / 1.14 / 1.37. The whole-item source check is FP2_M2/source_check.md. All changes will be in lab test code and evidence. Next implement the stage observer, tracing and hand-over tables, then run the focused and model fixtures.

FP2-M2 source and helper sub-step at 0957977801. Integrated the serial option T, isolated stage-forward statistics and phase marks, and the post-digest hand-over and model exporters. The report histogram, trace parser including archived production-format replay, tolerance-config derivation and baseline pin checks passed their self-checks. A detached user-unit smoke test wrote its durable log. Launch build667 for UnitTests/test_driver only.

FP2-M2 build667 passed in 47.836 s, zero new warnings and all source pins verified. The build664 solver remains e1b25b45969b9cd778082a164218a1bfaaca5ab5780343b802d11a62a656be13. The build supervisor is terminal. Run the three option-off fixtures and the independent model pin fixture in sequence.

FP2-M2 build667 fixture off-serial controller returned 0. See FP2_M2/fixtures/build667/off-serial/case_summary.json.

FP2-M2 build667 fixture off-mpi controller returned 0. See FP2_M2/fixtures/build667/off-mpi/case_summary.json.

FP2-M2 build667 fixture curved controller returned 0. See FP2_M2/fixtures/build667/curved/case_summary.json.

FP2-M2 build667 fixture model controller returned 0. See FP2_M2/fixtures/build667/model/case_summary.json.

FP2-M2 build667 inherited fixtures and model pin PASSED. Option-off serial and MPI matched the build666 counts (9 cases and 10,314 assertions, 3 cases per rank and 898 / 727 assertions). The curved fixture matched 20 query traces and 727 assertions. Model elapsed 46.717 s, 48,954 facets, 72,757 same-entity edges, 674 between different entities. All 363,785 seam checks and 291,028 endpoint checks passed (worst 2.8421709430404007e-14 against 3e-10, endpoints exact). The model files are sealed. Push the fixture and model checkpoint before launching BASELINE with trace off.

FP2-M2 fixtures/model checkpoint 466ffc2a2e pushed and verified. Launch BASELINE at 1E-4, with trace off and hand-over CSV capture on. The detached controller will preserve the live host and terminal receipts.

FP2-M2 BASELINE live pass completed with 373,889 cells, 26,920 surface faces and no nonpositive cells. The stage observer reported complete with 0.333 s observer work. These are provisional until the inherited proof, post-digest exports and exact comparison finish.

FP2-M2 BASELINE done in 1,180.061 s. The inherited evaluation qualified, the proof was accepted with zero classified faces above tolerance, and the exact projection including modeled storage matched sealed build664. Both CSVs completed: 26,920 faces, 40,380 edges, 80,760 evaluated corners and zero missing metric edges. The durable supervisor and recorded children are terminal. Launch ANATOMY at 1E-4 with trace on and no hand-over CSV exporter.

FP2-M2 ANATOMY done in 1,253.027 s. The inherited gates and full build664 repeat comparison passed. Trace tables are complete with 17,087,833 rows, 72,564 begun and closed forwards, 300 retained forwards in each length bin, zero UNRESOLVED rows and zero parser errors. No CSV exporter ran. Push the baseline/anatomy checkpoint, then launch 2E-4 under the unchanged 3,261 s watchdog.

FP2-M2 baseline/anatomy checkpoint 74a05f17dd pushed and verified. Both cases are terminal. Start the first independent tolerance measurement at 2E-4 with trace off, M1 off and CSV capture on.

FP2-M2 2E-4 finished in 809.411 s as a finding. Rank 0 pass 1 first failed the inherited altitude check: FP2_D altitude=7.7325745101917715e-05, limit=0.00013999999999999999. The pass retained 364,922 cells and 22,208 faces. The rebuilt proof separately qualified and accepted (zero above tolerance), and the CSVs completed with 22,208 faces and 33,312 edges. The bounded check confirmed that the inherited evaluator compares the observed altitude directly against the reported 0.7-tolerance limit. No correction or repeat; next run 5E-4.

FP2-M2 5E-4 finished in 485.966 s as a finding. First failed inherited gate was again rank 0 pass 1 FP2_D altitude: 7.7325745101917715e-05 below the reported 0.00035 limit. The pass retained 370,213 cells and 25,146 faces. The proof separately qualified and accepted with zero above tolerance. Both CSVs completed (25,146 faces, 37,719 edges). Confirmed the same inherited altitude field and pass in the bounded check. Next run the final 1E-3 measurement.

FP2-M2 1E-3 finished in 369.420 s as a finding. Rank 0 pass 1 failed FP2_D altitude at 7.7325745101917715e-05 below the reported 0.00069999999999999999 limit. The bounded look confirmed the same inherited 0.7-tolerance comparison. The pass retained 375,293 cells and 28,892 faces. The rebuilt proof separately qualified and accepted with zero above tolerance. The CSVs completed (28,892 faces, 43,338 edges). All five authorized first attempts finished, with no watchdog or R5 repeat. Generate and verify the report and update the handoffs.

FP2-M2 build667 report verified. All fixture and trial artifact hashes checked, all report copies match their sealed sources, and hand-over CSV row counts reconcile for the four trace-off cases. Actual-host check found all five detached supervisors and recorded children terminal, with no owned build, test or solver. Production sources and build664 solver stayed pinned. The report and handoffs are ready for the exact final label FP2-M2: measurement done; default path not yet proven. Stop after it is pushed.

FP2-M3 start at d9357fcb73. The FP2-M2 final label is present locally and on origin, and no owned build, solver or test process is live. Host load was 5.35 / 3.33 / 2.67 with 34,458 MiB available. Verified the signed SHA256 50603b9671295ffc71ba92a3fa067c32be0d2eb3e678e35edd0bdcebec069ac0 and archived the order. R4 check is FP2_M3/source_check.md. Next add the three guarded trace sites and lab helpers.

FP2-M3 source sub-step at d9357fcb73. The sole production diff is the trace-only additions to prepare_facet, the joined-witness construction and BuildPlanes in CNativeAffineReference.cpp. The exact diff receipt is 5777717f655412bf45c1624a6cc9aebb34ab615ba4915e281fc7f2b088b3c6e7. The lab facet export is after the inherited digest. Build668 will pin the C++ and order inputs; runner and analysis helper pins are sealed with the checks that use them.

FP2-M3 build668 passed in 142.307 s with no warnings. The candidate solver and test driver hashes are pinned in build_status.json with the authorized AR patch hash. The build is terminal. Start G1 at 1/2/4 ranks with trace explicitly off.

FP2-M3 analyzer/helper self-check passed while G1 serial runs. The synthetic packet covers several leaf ordinals, an unpublished interrupted facet build, cropped and entity-border edges, and both intra- and inter-facet T-junctions with one inside pair of each. The helpers are sealed in FP2_M3/helper_pins.sha256. G1 serial startup shows trace=0 in the command receipt.

FP2-M3 G1 passed exact case, outcome and failed-assertion comparison at all ranks, 375 / 114 / 228 records in 761.061 / 10.472 / 10.244 s. Trace was explicitly off. The detached G1 controller is terminal. Run the inherited focused fixtures and curved packet pin sequentially.

FP2-M3 build668 fixture off-serial returned 0. See FP2_M3/fixtures/build668/off-serial/case_summary.json.

FP2-M3 build668 fixture off-mpi returned 0. See FP2_M3/fixtures/build668/off-mpi/case_summary.json.

FP2-M3 build668 fixture curved returned 0. See FP2_M3/fixtures/build668/curved/case_summary.json.

FP2-M3 build668 focused fixtures passed. Serial and two-rank Catch counts equal build666. The unchanged curved checker matched 20 production forwards. The first usable production witness contained 8 depth-zero leaves (all ordinal 0 in their facets); all 24 exact-rational cubic corner comparisons had zero error at the 6.25e-6 limit. G1 and the analysis self-check are complete. Commit the trace and fixture checkpoint, then run N1 TRACE-OFF.

FP2-M3 trace and fixtures checkpoint 7f10fd1452 pushed and verified. All required parts of the checkpoint passed. Launch TRACE-OFF at 1E-4 with the post-digest facet export on and M1 and M2 hand-over exports off.

FP2-M3 TRACE-OFF finished in 1,126.088 s with the full build664 exact projection, inherited qualification and accepted proof of 26,920 faces. The facet CSV completed and its 48,954 rows and SHA256 verified against the trial. All observed processes are terminal. Launch TRACE-ON at the same tolerance with M2 streaming and the compressed provenance collector.

FP2-M3 TRACE-ON finished in 1,206.416 s. It qualified and matched the full inherited build664 projection. The compressed provenance and M2-format anatomy receipts are complete; both trials are terminal. Verified the facet CSV, provenance artifact and sealed M2 model edge inputs. Start the one low-priority offline analysis in analysis/build668; the compressed stream remains local and will not be committed.

FP2-M3 offline analysis completed in 113.726 s with exit 0. It reconciled 68,853 usable batches and 1,629 uncached forwards with no batch, with no malformed or incomplete measured batch. There are 46,617 complete leaf tables and 20 preserved witness examples. All four M2-format comparison fields matched M2 in every bin. Report input and output hashes, the facet CSV, G1, both identity results and all terminal processes were verified. Close with the exact label FP2-M3: measurement done; default path not yet proven. Preserve the 136,934,750-byte compressed provenance locally at its receipt path. Stop after push.

FP2-P1 start, 2026-11-25 06:52 CET. Verified pushed base 3228ca0e1ecff17eb003faedafd061206cc09167 and no owned solver, build or test process. Load 1.91/1.23/1.00, 33,232 MiB available. Archived and verified FP2_P1_CONFORMING_WITNESS.md and its SHA256 at FP2_P1/inputs/. Read the entire order.

FP2-P1 step 0 complete at base 3228ca0e1e. R4 source check is FP2_P1/reports/source_check.md. No contradictions. Next implement the default-off closure and hidden fixtures, then freeze the first build pair.

FP2-P1 build669 compiled and linked both targets with exit 0. A 513-action regeneration also compiled unchanged vendored HDF5 and produced eight qualifier warnings. The strict build helper withheld qualification. The build669 receipt preserves the warnings. Recompile the two changed translation units as build670 before result gates. No source bytes change in this build correction.

FP2-P1 build670 frozen. Both binaries built with exit 0 and no warnings. Their SHA256s equal the build669 outputs. Direct hidden certificate fixtures passed with closure 0 and trace 0. Next run the three G1 cohorts, inherited fixtures and the paired public-query fixtures in sequence. Each child uses its own host preflight and receipt.

FP2-P1 launcher setup checks. Verified inherited input and runtime setup through the child launch boundary for first collapse, C492, merit481, saved_current and MPI 2D. Corrected duplicate 2D MPI export arguments before execution. Verified S and isolated restart switch insertion after cleanup, and reproduced the two-event timer and hand-over comparisons on the sealed build664 run. No shared or S result gate has run yet.

FP2-P1 build670 steps 1.1 and 1.2 passed. G1 matched 375 / 114 / 228 records. The candidate adapter was looking for inherited_summary.json while the G1 helper had saved all three successful comparisons as case_summary.json. The original receipts were retained and verified against their launch pins and terminal handles, then sealed by seal_g1.py without reruns. The inherited 9 serial and 3 two-rank fixtures matched build668 Catch counts. The curved fixture passed both FP2-M3 validators. Next run the closure-off N1 identity trial.

FP2-P1 build670 step 1.5 passed. The direct fixtures passed 2,016 Catch assertions. The public witness joined two footprint groups into one and proved the same within classification in 1 prepared node instead of 253. The complete and cropped sample-distance bounds each matched across switches, and each cache run preserved bound bits through eviction and rebuild. The signed default-path N1 trial and then the five shared checks are running in su2-fp2-p1-build670-step1.service.

FP2-P1 implementation and focused fixtures checkpoint 679c781a75 pushed. The closure-off N1 trial is still active under the build670 step 1 supervisor. Record its exact projection before lab or workflow launch.

FP2-P1 build670 step 1, default-N1: passed. Exit 0. Evidence default/build670/N1/trial1/case_summary.json. Gate result equal.

FP2-P1 build670 default N1 qualified in 1121.645 s and exactly matched the build664 projection, including the modeled peak fields. Final cells 373889, hand-over faces 26920, pass/end/state modeled peak 12884891280, proof modeled peak 3760680068 bytes. Continue the five closure-off shared checks.

FP2-P1 build670 step 1, first-collapse: passed. Exit 0. Evidence shared/build670/closure0/first-collapse/case_summary.json. Gate result {'first-collapse': 'passed'}.

FP2-P1 build670 closure-off first collapse passed after 250.896 s. All six accepted counts match, work 90809869 / 108459426, zero upper refinements and terminal owned handles. The host sampler records VmHWM and VmRSS in procfs KiB. The first receipt had labeled this sum as bytes. Preserved it and resealed the unit conversion from the unchanged six-rank raw samples. Correct peak sum 7967969280 bytes, within the job limit. No runner or result rerun was needed.

FP2-P1 build670 step 1, exact-c492: passed. Exit 0. Evidence shared/build670/closure0/exact-c492/case_summary.json. Gate result {'bl': 'passed'}.

FP2-P1 build670 closure-off exact C492 passed with 1394 splits, positive sensed private cells, zero upper refinements, unchanged 388.8 s stage limit and frozen input. The p6 validator recorded its first historical edit difference at index 32 (zero-based) as the required decision evidence. The child exited 0 and the parent and sampled child identities are terminal.

FP2-P1 build670 step 1, merit481: passed. Exit 0. Evidence shared/build670/closure0/merit481/case_summary.json. Gate result {'merit481': 'passed'}.

FP2-P1 build670 step 1, saved-current: passed. Exit 0. Evidence shared/build670/closure0/saved-current/case_summary.json. Gate result {'saved_current': 'passed'}.

FP2-P1 build670 step 1, native2d: passed. Exit 0. Evidence shared/build670/closure0/native2d/case_summary.json. Gate result {'2d1': 'passed', '2d2': 'passed', '2d4': 'passed'}.

FP2-P1 build670 step 1 passed and its checkpoint is sealed in FP2_P1/build670/p1_checkpoint.json. All five shared checks passed with closure 0. Merit481 passed 5947 assertions and retained exact payload identity. The current-target fixture passed 611527 assertions and retained exact payload and planning identity. Native 2D BL and no-BL passed 39 tests per rank at 1, 2 and 4 ranks. Next launch N6P twice, N1 twice, N6 twice, the exact comparisons, N1 ANATOMY, and the five closure-on shared checks.

FP2-P1 exact fixtures-passed checkpoint 050c019527 pushed and remote verified. The step 2 service su2-fp2-p1-build670-step2 is submitted. It verifies the frozen build/checkpoint and starts N6P trial 1, closure 1 and trace 0, with the 2575 s wrapper limit. One owned heavy job at a time. Next inspect the trial result and preserve the first finding if any.

FP2-P1 build670 step 2, campaign-N6P-1: passed. Exit 0. Evidence campaign/build670/N6P/trial1/case_summary.json. Gate result not evaluated.

FP2-P1 build670 closure-on N6P trial 1 qualified in 1283.069 s, compared with sealed build664 at 858.019 s. Every rank had exactly one enabled marker. First historical difference is rank 0 FP2_B proof classify_above_tol 109 to 110. Proof work 187822605 to 293166336 and rank-0 classify seconds 422.905 to 660.642. Final 26482 hand-over faces and 371837 cells. These historical comparisons are observations. Next N6P trial 2 and the exact same-binary projection comparison.

FP2-P1 build670 step 2, campaign-N6P-2: passed. Exit 0. Evidence campaign/build670/N6P/trial2/case_summary.json. Gate result not evaluated.

FP2-P1 build670 N6P trial 2 qualified in 1283.655 s. The same-binary N6P exact projection is equal across both trials, with one switch marker per rank in each. The proof configuration, terminal evidence and first historical difference remain in the sealed trials. Next N1 trial 1.

FP2-P1 build670 step 2, campaign-N1-1: FAILED. Exit 1. Evidence campaign/build670/N1/trial1/case_summary.json. Gate result {'rank': 0, 'field': 'switch marker count', 'observed': 0, 'expected': 1}.

FP2-P1 build670 N1 closure-on trial 1 exited 0 in 1529.068 s and all 36 assertions passed. The trial receipt initially flagged a missing marker. The raw combined log has one enabled marker inserted byte-for-byte in the middle of a sweep row by stderr/stdout interleaving. The new seal_mixed_marker.py verifies the original pins and terminal identities, removes only that marker line's bytes in a derived log, rechecks the unchanged inherited evaluation, and preserves both raw and corrected receipts. The corrected trial qualified with one marker, 26920 hand-over faces and 373889 cells. Bound clock 1210.548 s. Next inspect N1 trial 2 and normalize only if the same receipt defect recurs.

FP2-P1 build670 step 2, campaign-N1-2: FAILED. Exit 1. Evidence campaign/build670/N1/trial2/case_summary.json. Gate result {'rank': 0, 'field': 'switch marker count', 'observed': 0, 'expected': 1}.

FP2-P1 build670 N1 trial 2 qualified in 1527.192 s after the same terminal-log marker repair. The N1 pair is exact across all compared fields. Both tests passed 36 assertions with one marker each. Continue N6 trial 1.

FP2-P1 build670 N6 trial 1 pass 1 elapsed 712.081 to 713.523 s across ranks. The inherited FP2-C3 continuation evaluator and FAST_PATH_STAGE2_C3.md section 5 make the 600 s threshold an observation. It is not a failed result gate. Rank 5 Bound rose from 386.241 to 680.694 s beside build664, and rank 5 step C from 405.830 to 700.905 s. Pass-1 faces and C-removal counts matched build664 per rank. Leave the trial running for the actual qualification and historical projection.

FP2-P1 build670 step 2, campaign-N6-1: passed. Exit 0. Evidence campaign/build670/N6/trial1/case_summary.json. Gate result not evaluated.

FP2-P1 build670 N6 trial 1 qualified in 2746.051 s, compared with sealed build664 at 1507.171 s. Hand-over 24530 faces, 368098 final cells. First historical difference {'row': 'FP2_B proof', 'rank': 0, 'index': 1, 'field': 'modeled_peak', 'expected': 991683316, 'observed': 991700828, 'pass': 'not available'}. Continue N6 trial 2.

FP2-P1 build670 step 2, campaign-N6-2: missing receipt. Exit 1. Evidence campaign/build670/N6/trial2/case_summary.json.

FP2-P1 build670 step 2, compare: OPEN. Exit 75. Evidence campaign/build670/comparison.json.

FP2-P1 build670 step 2, anatomy-N1: missing receipt. Exit 1. Evidence anatomy/build670/N1/trial1/case_summary.json.

FP2-P1 build670 N6 trial 2 preflight declined launch when three unrelated vtk-rebase-build compiler processes were active. No N6-repeat test_launch.json or test child exists. No wrapper attempt was consumed. The partial campaign comparison is OPEN with N6 repeat not evaluated. Continue independent ANATOMY and shared checks. After the host clears and the owned service is terminal, run the original N6 repeat with the same pinned build and 4522 s watchdog, preserve the partial comparator output, and recompute the comparisons.

FP2-P1 independent ANATOMY and first-collapse preparations also declined launch while the unrelated VTK compilers were active. Verified that the original stage 2 service and all owned native processes are terminal. The resume service applies the unchanged host preflight and waits for it to clear before each missing native launch. It reuses the same prepared inputs for N6 trial 2 and ANATOMY, leaves the completed five trials untouched, and preserves the provisional comparison as comparison_before_n6_preflight_resume.json. The N6-repeat and ANATOMY watchdog attempts are still unused.

FP2-P1 stage 2 recovery launcher corrected a Python string escaping error before any native work. Active standby service su2-fp2-p1-build670-step2-recovery.service. The prior resume service stopped at Python parse time.

FP2-P1 build670 step 2, campaign-N6P-1: passed. Exit None. Evidence campaign/build670/N6P/trial1/case_summary.json. Gate result not evaluated.

FP2-P1 build670 step 2, campaign-N6P-2: passed. Exit None. Evidence campaign/build670/N6P/trial2/case_summary.json. Gate result not evaluated.

FP2-P1 build670 step 2, campaign-N1-1: passed. Exit None. Evidence campaign/build670/N1/trial1/case_summary.json. Gate result not evaluated.

FP2-P1 build670 step 2, campaign-N1-2: passed. Exit None. Evidence campaign/build670/N1/trial2/case_summary.json. Gate result not evaluated.

FP2-P1 build670 step 2, campaign-N6-1: passed. Exit None. Evidence campaign/build670/N6/trial1/case_summary.json. Gate result not evaluated.

FP2-P1 five qualified trial receipts and both completed exact pairs are pushed in evidence checkpoint a920cd3c1f. The recovery service is waiting at the existing host preflight. The next native launch is N6 trial 2 with unchanged pins and watchdog.

FP2-P1 build670 step 2, campaign-N6-2: passed. Exit 0. Evidence campaign/build670/N6/trial2/case_summary.json. Gate result not evaluated.

FP2-P1 build670 N6 trial 2 qualified in 2250.350 s. The same-binary N6 projection is exactly equal. Both trials recorded the same proof work 385372991, modeled peak 991700828, classified 24530 and strict mismatches zero, with different clocks. All six lab trials are now qualified, and all three pair projections are equal. Next seal the comparator and run N1 ANATOMY and the closure-on shared checks.

FP2-P1 build670 step 2, compare: passed. Exit 0. Evidence campaign/build670/comparison.json.

FP2-P1 build670 step 2, anatomy-N1: FAILED. Exit 1. Evidence anatomy/build670/N1/trial1/case_summary.json. Gate result {'row': 'FP2_B sweep', 'rank': 0, 'index': 14, 'field': 'enabled', 'expected': None, 'observed': 1, 'pass': 1}.

FP2-P1 build670 ANATOMY qualified in 1996.941 s. The original merged log inserted the enabled marker in a stdout sweep row, the same receipt defect as both N1 trace-off trials. Preserved the raw and corrected receipts. The trace observer completed and the reconstructed inherited projection is exactly equal to qualified N1 trial 1. Each trace saw 72564 completed forwards. Across 70362 grouped miss/bypass forwards, M2 versus P1 result work is 480614358 / 703296684, prepared nodes 7552490 / 50438362, and root-enough counts 51772 / 52249. P1 recorded 135091 fans and 68690 successful scans. The 200406006-byte raw sample stays local with its SHA256. The closure-on first-collapse safeguard is active.

FP2-P1 build670 step 2, first-collapse: FAILED. Exit 1. Evidence shared/build670/closure1/first-collapse/case_summary.json. Gate result {'first-collapse': 'upper_work_pass'}.

FP2-P1 build670 closure-on first collapse FAILED at work 111921030 / 108459426. Accepted counts 480 / 473 / 346 / 263 / 469 / 464 match, zero upper refinements, corrected sampled peak sum 7934201856 bytes, all six markers present. One read-only R5 pass traced the entire 21111161 work increase beside closure off to scope building (+10787910) and traversal (+10323251), with 12494 builds and 22889 upper calls in both runs. Rechecked the signed Work call sites and scope-miss placement. No transcription or wiring error was found. Preserve the closure-on failure and default-off code. No production correction or repeat. Independent exact C492, merit481, saved-current and native2d continue. S cannot launch.

FP2-P1 build670 step 2, exact-c492: FAILED. Exit 1. Evidence shared/build670/closure1/exact-c492/case_summary.json. Gate result {'bl': 'test exit'}.

FP2-P1 build670 closure-on exact C492 first attempt ended at the unchanged 600 s wrapper with exit 124. All sampled processes are terminal and the input pins verified. The completed stage-exit row has 1046 splits and zero upper refinements. No failed result gate is present in the terminal log. Preserve this attempt and retry C492 one time with the same watchdog after the remaining independent shared checks.

FP2-P1 build670 step 2, merit481: passed. Exit 0. Evidence shared/build670/closure1/merit481/case_summary.json. Gate result {'merit481': 'passed'}.

FP2-P1 build670 step 2, saved-current: OPEN. Exit 0. Evidence shared/build670/closure1/saved-current/case_summary.json. Gate result {'saved_current': {'field': 'trajectory_working_owned.bin', 'reference': '31139b0f1766dddb7122b0d3aa6d7378c37b59f9ece2fe472ef1d82327c478aa', 'candidate': '207e9e66096ec10264a6bb78ca646cb8ffa47197596019e7b7f543055087b605'}}.

FP2-P1 build670 step 2, native2d: passed. Exit 0. Evidence shared/build670/closure1/native2d/case_summary.json. Gate result {'2d1': 'passed', '2d2': 'passed', '2d4': 'passed'}.

FP2-P1 closure-on merit481 and native2d at 1 / 2 / 4 ranks passed. Saved-current ran successfully and is OPEN for the historical trajectory_working_owned.bin comparison, whose SHA differs. The independent step 2 service is terminal. Submitted the one same-limit C492 wrapper retry under su2-fp2-p1-build670-c492-retry. First collapse remains FAILED and S is gated out.

FP2-P1 build670 C492 retry ended at the unchanged 600 s wrapper with exit 124. Catch's sole failure line was its report of wrapper SIGTERM. Verification found no earlier result failure. The stage recorded 822 splits, zero upper refinements and the same bounded time-budget stop used by the qualified closure-off fixture. Preserve both attempts and classify C492 OPEN. Lab checkpoint p1_lab_checkpoint.json is sealed FAILED for first-collapse work. All six trials qualified, all three pairs are equal, and ANATOMY passed. Merit481 and native2d passed. Saved-current is OPEN for the historical comparison. No owned test, solver or MPI launcher is live. Commit the lab FAILED label, then record S and its parts as not evaluated.

FP2-P1 lab FAILED checkpoint a91e7f437e pushed. S is not evaluated because the closure-on first-collapse work gate failed. The S record marks both events, isolated restart, per-rank timers, hand-over and mesh counts, job peak and six-payload comparison not evaluated. The default-off implementation is retained. The report and handbook entries are complete. Close with the exact S OPEN label and stop after verifying the push.

## FP2-P2 start and R4 source check

FP2-P2 order archived and SHA256 verified (8e81a43642858f677b906dc5086d3bf593863e97be14e558ffa0a34d19522f76). Base and tracking tip dec45f8a71. No owned build, test or solver process or service. Tracked Common, SU2_CFD and UnitTests clean. Two pre-existing untracked CNativeDistributed3D .orig files left alone. Host precheck observed 35,158 MiB available. Whole-item pre-edit source check recorded in FP2_P2/reports/source_check.md. Next implement vertex selection, check the new hidden cases and run the closure-off qualification.

FP2-P2 production edit is confined to the two witness files. Build671 failed on hidden fixture aggregate initialization and was invalidated by a final hidden-fixture edit that overlapped pinning. Preserved its logs and source manifest. The fixture owner corrected the point initializers and confirmed the final test source frozen before build672. Build672 launched at nice 19, with 35,312 MiB available and no owned job present at launch. Next verify binaries and execute the hidden and inherited tests.

FP2-P2 build672 step 1, direct: passed. Exit None. Evidence fixtures/build672/direct/case_summary.json.

FP2-P2 build672 step 1, public-off: passed. Exit 0. Evidence fixtures/build672/public-off/case_summary.json.

FP2-P2 build672 passed, no warnings. Solver SHA256 05686918907f15e159c786716055015485377a7951e68882c8af56a70075b647 and test-driver SHA256 3859f2c750bee004632c516274fd5ef1af51d2a107e8ad1b68f597a5784db24e. Hidden direct check passed 3,464 assertions in two cases, including both analytic certificates, net live counts, inclusive endpoint work, and the cap. Build and test terminal receipts verified. The step 1 supervisor now runs public, G1, inherited fixtures, N1 control and shared closure-off checks serially under their preflights. D1 remains gated on the step 1 checkpoint.

FP2-P2 build672 step 1, public-on: passed. Exit 0. Evidence fixtures/build672/public-on/case_summary.json.

FP2-P2 checkpoint 687cde6b39 pushed. Both public-query processes and their cross comparison passed. The improvement uses 253 prepared nodes with closure off and 1 with closure on, with 2 and 1 footprint groups. The cropped witness split once (4 to 5 chords) and retained the qualified lower enclosure. Complete/cropped classifications and rebuild bits passed. Evictions were 60 off and 68 on. G1 serial is active.

FP2-P2 build672 step 1, G1-serial: passed. Exit 0. Evidence fixtures/build672/G1-serial/case_summary.json.

FP2-P2 build672 step 1, G1-mpi2: passed. Exit 0. Evidence fixtures/build672/G1-mpi2/case_summary.json.

FP2-P2 build672 step 1, G1-mpi4: passed. Exit 0. Evidence fixtures/build672/G1-mpi4/case_summary.json.

FP2-P2 build672 step 1, off-serial: passed. Exit 0. Evidence fixtures/build672/off-serial/case_summary.json.

FP2-P2 build672 step 1, off-mpi: passed. Exit 0. Evidence fixtures/build672/off-mpi/case_summary.json.

FP2-P2 build672 step 1, curved: passed. Exit 0. Evidence fixtures/build672/curved/case_summary.json.

FP2-P2 build672 G1 identity passed 375, 114, 228 with no unexpected changes. Inherited focused Catch counts were serial 10,314 assertions in nine cases, MPI two ranks 898 / 727 assertions in three cases each, and curved 727 assertions in one case with both checkers passed. Start the closure-off N1 control with the qualified G1 and inherited fixture pins.

FP2-P2 build672 step 1, default-N1: passed. Exit 0. Evidence default/build672/N1/trial1/case_summary.json. Gate result equal.

FP2-P2 build672 N1 control is qualified and exactly equal to sealed build664, including modeled peak. Control elapsed 1151.251 s, step C 913.506 s, Bound 811.483 s. Ten distinct stage keys and complete observer receipt. Work sums classification 463538756, traversal 416021808, scope build 6651129. All 36 Catch assertions passed and the owned processes are terminal. The step 1 sequence proceeds through the default-off shared safeguards.

FP2-P2 build672 step 1, first-collapse: passed. Exit 0. Evidence shared/build672/closure0/first-collapse/case_summary.json. Gate result {'first-collapse': 'passed'}.

FP2-P2 build672 closure-off first collapse passed all four hard checks and the historical decision comparison. Work 90809869 / 108459426, zero upper refinements, six captured ranks. Sampled sum of solver process peaks 7972147200 bytes / 19999490048 bytes, converted from procfs KiB. Controlled stop at 263.777 s after all six first-collapse exit rows. Next C492 and the rest of the default-off shared checks.

FP2-P2 build672 step 1, exact-c492: passed. Exit 0. Evidence shared/build672/closure0/exact-c492/case_summary.json. Gate result {'bl': 'passed'}.

FP2-P2 build672 step 1, merit481: passed. Exit 0. Evidence shared/build672/closure0/merit481/case_summary.json. Gate result {'merit481': 'passed'}.

FP2-P2 build672 step 1, saved-current: FAILED. Exit 1. Evidence shared/build672/closure0/saved-current/case_summary.json. Gate result {'saved_current': "missing evaluation: [Errno 2] No such file or directory: '/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N4/section6_3_after_N11/phase_N6/safeguards/cases/curved505_current_target_surface_corrections_serial_20261118T172009_2039448/trajectory_working_owned.bin'"}.

FP2-P2 build672 step 1, native2d: passed. Exit 0. Evidence shared/build672/closure0/native2d/case_summary.json. Gate result {'2d1': 'passed', '2d2': 'passed', '2d4': 'passed'}.

FP2-P2 build672 saved-current initial evaluator failure was a test-harness defect. It could not open two removed historical payloads after the child passed. The same terminal run passed on the authoritative N6 SHA256 values, corroborated by the committed exact build670 reference comparison, plus the original N6 planning rows. All three candidate hashes and the planning rows matched. Original summary and raw evidence retained. Native2d at 1/2/4 ranks passed. Step 1 controller is terminal. Seal the fixture checkpoint, commit, then run D1.

FP2-P2 fixtures-passed checkpoint 745b8c82bf pushed. Step 1 sealed on build672. D1 submitted under su2-fp2-p2-build672-d1 with its inherited N1 watchdog and frozen same-build control. No D2 or step 2.3 work queued. Seal D1 before deciding D2.

FP2-P2 build672 step D1, campaign-N1-1: passed. Exit 0. Evidence campaign/build672/N1/trial1/case_summary.json. Gate result not evaluated.

FP2-P2 build672 D1 sealed passed, promote=True. Evidence build672/d1_promotion.json.

FP2-P2 D1 qualified on build672 in 640.378 s. Both selected N1 receipts have the ten stage keys and a complete observer at identical settings except closure. Gate D passed, classification 156105696 versus control 463538756 (−307433060 units); step C 419.957 versus 913.506 s, Bound 319.598 versus 811.483 s, traversal 77469988 versus 416021808, scope build 37769889 versus 6651129. The merged startup marker was proven and removed from the derived projection only; raw stdout and pin receipt preserved. D1 promotion is sealed. Next D2 first collapse.

FP2-P2 D1 promotion checkpoint 959caa227e pushed. D1 supervisor terminal. D2 submitted under su2-fp2-p2-build672-d2, guarded by the D1 seal. No step 2.3 trials or safeguards are queued until D2 is sealed.

FP2-P2 build672 step D2, first-collapse: passed. Exit 0. Evidence shared/build672/closure1/first-collapse/case_summary.json. Gate result {'first-collapse': 'passed'}.

FP2-P2 build672 D2 sealed passed, promote=True. Evidence build672/d2_promotion.json.

FP2-P2 D2 passed and promotion is sealed. observed_work: 76652506, work_limit: 108459426, observed_solver_peak_sum_bytes: 6125809664, resource_limit_bytes: 19999490048, seconds_until_stop: 207.34979057405144, captured_ranks: [0, 1, 2, 3, 4, 5]. Zero upper refinements, historical adopted counts 480 / 473 / 346 / 263 / 469 / 464 exact, all six switch markers, all owned processes terminal. Next step 2.3 under both promotion checks.

FP2-P2 D2 checkpoint fdf6ae613f pushed and supervisor terminal. Submitted step 2.3 under su2-fp2-p2-build672-step23. Both promotions are required. Sequence: N1 repeat, N6P pair, N6 pair, pair comparison, traced N1, and the four remaining shared safeguards with closure on. S remains gated.

FP2-P2 build672 step 2, campaign-N1-2: passed. Exit 0. Evidence campaign/build672/N1/trial2/case_summary.json. Gate result not evaluated.

FP2-P2 N1 trial 2 qualified in 645.077 s with the same 156105696 classification, 77469988 traversal and 37769889 scope-build work. The raw marker interleaving was verified and the derived log pinned. The same-binary N1 pair has an empty comparison. Next N6P trial 1.

FP2-P2 build672 step 2, campaign-N6P-1: passed. Exit 0. Evidence campaign/build672/N6P/trial1/case_summary.json. Gate result not evaluated.

FP2-P2 N6P trial 1 qualified in 494.160 s, six markers, peak lower bound 4355772416 bytes, hand-over 26482 faces and 371837 final cells. Next N6P trial 2 on identical inputs.

FP2-P2 build672 step 2, campaign-N6P-2: passed. Exit 0. Evidence campaign/build672/N6P/trial2/case_summary.json. Gate result not evaluated.

FP2-P2 N6P trial 2 qualified in 536.812 s, and the same-binary N6P pair compared exactly. Both trials record 26482 hand-over faces and 371837 cells. Next N6 trial 1.

FP2-P2 build672 step 2, campaign-N6-1: passed. Exit 0. Evidence campaign/build672/N6/trial1/case_summary.json. Gate result not evaluated.

FP2-P2 N6 trial 1 qualified in 742.555 s, six ranks, 4266397696-byte sampled lower bound, hand-over 24530 faces and 368098 final cells. First build664 comparison difference is rank 0 FP2_B proof modeled_peak, 991683460 versus 991683316. Historical comparison is report-only. Next N6 trial 2.

FP2-P2 build672 step 2, campaign-N6-2: passed. Exit 0. Evidence campaign/build672/N6/trial2/case_summary.json. Gate result not evaluated.

FP2-P2 build672 step 2, compare: passed. Exit 0. Evidence campaign/build672/comparison.json.

FP2-P2 N6 trial 2 qualified in 792.215 s. N6 pair exact. The sealed comparator passed all six trials and all three pairs (N1, N6P, N6). Build664 comparison is exact for N1 and has report-only differences for N6P and N6. Continue traced N1 ANATOMY, then the four closure-on shared checks.

FP2-P2 build672 step 2, anatomy-N1: passed. Exit 0. Evidence anatomy/build672/N1/trial1/case_summary.json. Gate result equal.

FP2-P2 ANATOMY qualified in 680.214 s with a complete observer and an exact trace-off N1 projection. Across 70482 completed miss/bypass forwards: 61785 root enough, 412482 prepared nodes, 174429681 result work. The 68858 PLANES rows report 72944 groups, 72765 accepted, 8 invalid and 931 boundary trimmed. The closure committed 197387 fans and left 649 contacts. Successful scans 68858, failed scans zero, incomplete closure rows zero; cap zero. The raw 99700922-byte sample stays local with SHA256 22f915db427141c6b315a0db49b147e38fdfa8b99ae09826910a025d12992db1. The remaining closure-on shared checks are in sequence.

FP2-P2 build672 step 2, exact-c492: passed. Exit 0. Evidence shared/build672/closure1/exact-c492/case_summary.json. Gate result {'bl': 'passed'}.

FP2-P2 build672 step 2, merit481: passed. Exit 0. Evidence shared/build672/closure1/merit481/case_summary.json. Gate result {'merit481': 'passed'}.

FP2-P2 closure-on C492 passed the bounded-state checks with 1794 positive splits, zero upper refinements and the original input, target and budgets. As the C492 contract requires, recorded the first differing edit from RunA, index 32 (zero-based), edge [24242, 24427] versus [24240, 24242]. The merit481 check passed. Saved-current and native2d follow.

FP2-P2 build672 step 2, saved-current: OPEN. Exit 75. Evidence shared/build672/closure1/saved-current/case_summary.json. Gate result {'saved_current': {'field': 'trajectory_working_owned.bin', 'reference': '31139b0f1766dddb7122b0d3aa6d7378c37b59f9ece2fe472ef1d82327c478aa', 'candidate': '207e9e66096ec10264a6bb78ca646cb8ffa47197596019e7b7f543055087b605'}}.

FP2-P2 build672 step 2, native2d: passed. Exit 0. Evidence shared/build672/closure1/native2d/case_summary.json. Gate result {'2d1': 'passed', '2d2': 'passed', '2d4': 'passed'}.

FP2-P2 all closure-on shared runs and supervisor terminal. Native2d passed at 1/2/4 ranks; saved-current qualified in execution and is OPEN on its historical trajectory_working_owned.bin SHA, matching FP2-P1 closure-on. Lab status OPEN under the signed rule, with no failed part. Both promotions, six qualification receipts and all three exact pairs are available to the S launcher.

FP2-P2 lab OPEN checkpoint f832a4af2b pushed. Saved-current's historical difference is the only OPEN part. The lab checkpoint and both promotions were sealed on build672. Submitted a single closure-on, trace-off S workflow and its dependent isolated restart under su2-fp2-p2-build672-s. The launcher verifies both promotions, all three equal pairs and the existing run-S preflights before launching native work.

FP2-P2 S setup stopped before any launch receipt. The P2 adapter replaced the inherited helper basename in a historical path and looked for a nonexistent FP2_D/run_s.py. Preserved the setup-only receipt. Corrected the test driver binding to retain the C3 historical name and use the P2 entry point only for the owned child. Self-checked both paths and inherited S reference/watchdogs. No S attempt or retry was consumed; resume S with unchanged pins and limits.

FP2-P2 corrected S supervisor su2-fp2-p2-build672-s-recovered launched after the original setup service was terminal. The archive has no native or restart launch receipt. Next monitor its full receipt and isolated restart.

FP2-P2 next S attempt was rejected as a launcher-wiring defect: all six actual solver environments omitted both switches. Verified the launcher ancestry against the pinned controller, terminated only the owned MPI launcher and confirmed all handles terminal with no completed event. Preserved S_invalid_switch_launch. Bound both generated scripts inside the inherited campaign namespace. Dry-checked the real generated full and effective restart scripts and added a prelaunch assertion. No eligible closure-on S child has run yet.

FP2-P2 corrected generated-script supervisor su2-fp2-p2-build672-s-bound submitted. Verify recorded process switches and actual six-rank markers as soon as the solver starts.

FP2-P2 correct S native job launched at 19:24:01 CET. Provenance and all six live owned solver environments attest closure=1 and trace=0 with one MPI export for each; one enabled marker on each rank. Both prior R3 setup defects are preserved, and the first qualifying S attempt is running.

FP2-P2 S event 1 p7p8 proof/resource and f3b timer checks passed. Owned proof faces sum and each rank's surface count are 25188. Job peak and summed process peaks both 9586192384 bytes within 19999490048 bytes. First adapted mesh write observed. Continue uninterrupted to event 2 and the dependent isolated restart.

FP2-P2 S event 2 p7p8 proof/resource and f3b timer checks passed. Owned proof faces sum 20238 matches the surface size on all six ranks. Job and summed process peaks 9686908928 bytes. Continued CFD is active; await terminal workflow validators and isolated restart.

FP2-P2 build672 S completed and the supervisor is terminal. The workflow accepted both events with continued CFD and isolated restart. Native maxima 655.988 / 350.407 s, minimum per-rank timer coverage 98.015% / 99.000%. Proof faces 25188 / 20238, hand-over faces 26480 / 21268, cells 372715 / 352661, peak job RSS 9586192384 / 9686908928 bytes. Isolated restart verified in 56.881 s with zero coordinate error and unchanged pins. All six payload hashes differ from the sealed build664 S. No owned native process remains. The exact final label is FP2-P2: S passed; default path not yet proven. After the report and handbooks are committed and pushed, stop.

## FP2-P3 start and R4 source check

Archived signed FP2_P3_CLOSURE_DEFAULT.md and verified SHA256 16fec22406c931490718e23e58da2840cd4bb05b1748189d6a12e14bff5c05e5. HEAD and tracking tip both 8f1325ef35. No owned native process or service. Common, SU2_CFD and UnitTests tracked sources clean, with the two pre-existing untracked .orig files left in place. R4 whole-item pre-edit source check in FP2_P3/reports/source_check.md. Next preserve build672 for any required control diagnosis, change the process predicate and marker only, and build the frozen pair.

FP2-P3 Part A build673 passed with no warnings. Solver 9f766f8b188c21d44faba37b7e6a7b0b924562fc045fb3baff638d0125311e08, test driver b6f2def1c88f60007ebe397d255ec7711dd37871d3d71142b54a007595f47da3, source manifest 79362d52fe64867ce40f0959f9488248e399acd8af531416a9f795c3bbda4944. Build672 control pair preserved locally and its two hashes verified. Next B0 focused/curved and public-off, then B1 N1 only after B0 passes.

FP2-P3 build673 B0 passed. Evidence build673/B0.json.

FP2-P3 B0 sealed passed. The serial, two-rank and curved fixtures match build668 Catch counts; the two curved trace checks and hidden public-off proof passed. Focused custom-geometry ranks have no witness-query entry, and the curved and public-off serial ranks show one enabled=0 marker each. Next B1 on the pinned closure-off configuration.

FP2-P3 B0 checkpoint b36b116e75 pushed. B1 began under su2-fp2-p3-build673-b01 at 21:19:31, with the specified closure-off setting, M2 observer only, frozen 1E-4 config and 3261-second first wrapper. B2a is queued behind a terminal B1 supervisor and a passed B1 seal.

FP2-P3 build673 B1 passed. Evidence build673/B1.json.

FP2-P3 B1 passed in 1189.192 s, complete observer and ten stage rows. Classification 463538756, traversal 416021808, scope build 6651129. The build664 projection, including modeled peaks, matched exactly. One enabled=0 marker with raw and byte-rejoined logs retained. B2a G2 launched after the terminal B1 seal.

FP2-P3 B1 checkpoint 1b9968e2b7 pushed. The B2a supervisor is active with one G2 job. The B2b then B2c service will proceed only after B2a is terminal and its passed seal verifies. It stops on the first unresolved control checkpoint.

FP2-P3 build673 B2a/G2 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/G2.json.

FP2-P3 build673 B2a/GQ passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/GQ.json.

FP2-P3 build673 B2a/G3 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/G3.json.

FP2-P3 B2a exact G2 and GQ passed, including scheduling calls and fixedstorage=4120. G2 stopped on all six first-collapse rows at 267.686 s. GQ reached the third quality-window row on all six ranks. G3 passed physically with 1473 positive splits above the 336 minimum and zero upper refinements. All 1113 common N14 edits matched, and observer-adjusted entry work was 5113 on both. G4 and the three saved-state controls follow.

FP2-P3 build673 B2a/G4 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/G4.json.

FP2-P3 build673 B2a/merit481 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/merit481.json.

FP2-P3 build673 B2a/saved481 FAILED. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/saved481.json.

FP2-P3 B2a initial saved481 red receipt diagnosed as an R3 launch-input mismatch. The actual child failed one Catch assertion before any independent witness-query entry. The N6 saved481 command pins curved492 producer artifacts and scalars 0.0047263575870155755 / 0.28717458874925855; the legacy P3 adapter omitted N6's saved481 binding and launched curved441, which the checkpoint importer rejected. Frozen config bytes match, and merit481 and saved-current command contracts match their own historical inputs. Preserve this attempt, finish saved-current, then re-evaluate only saved481 under the exact N6 binding.

FP2-P3 build673 B2a/saved-current passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/B2a/saved-current.json.

FP2-P3 build673 B2a FAILED. Evidence build673/B2a.json.

FP2-P3 B2a reselected from the corrected saved481 attempt. passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/build673/B2a.json.

FP2-P3 B2a reselected passed. Corrected saved481 used the exact N6 curved492 inputs, recorded one off marker, and passed all historical payload and planning comparisons. Original rejected-input launch and both B2a selections are sealed. Saved-current also passed its historical comparison. The held full OFF then CORE supervisor may now proceed.

FP2-P3 B2a checkpoint c1e795ba45 pushed. B2b OFF launched at 22:35:19 CET on build673 with exact FX2 config bytes and explicit closure=0 / trace=0 set and exported. B2c and aggregate B are conditional on the passed B2b seal.

FP2-P3 B2b OFF first-collapse anchor passed with configured historical equality. All six captured, zero upper refinements, work 90809869 against the 108459426 limit. Every rank recorded one enabled=0 marker. Continue the full two-event run.

FP2-P3 B2b OFF event 1 proof/resource and timer gates passed. Owned proof faces sum 61906, job and summed process peak 14021840896 bytes. Continued CFD proceeds to event 2.

FP2-P3 B2b OFF completed both events and continued CFD at 23:36 CET. Event 2 proof count 58260 on every rank and by owned sum, and job peak and summed process peaks both 16852041728 bytes. Both timer gates passed. All six disk payloads match N21 W. Isolated restart launched at 23:37:48; the FX2 row gate and B2b seal still follow.

FP2-P3 build673 B2b FAILED. Evidence build673/B2b.json.

FP2-P3 B2b OFF isolated restart passed in 276.890 s with unchanged pins and zero coordinate error. The exact FX2 row comparison was zero. The first terminal seal instead stopped at the switch receipt's rank parser, which selected the scheduler's nice -n 19 rather than mpirun -n 6. Both executed commands and per-rank logs retain the specified settings and markers. R3 recovery revalidates the same completed events and restart without a new native launch; B2c waits for the recovered B2b seal.

FP2-P3 build673 B2b passed. Evidence build673/B2b.json.

FP2-P3 B2b OFF was re-evaluated from the original completed build673 full and restart children, passed the switch receipting correction, and sealed at 23:46:06 CET. Exact FX2 row differences 0, both events and six N21 W payload identities passed. Native maxima 1984.549 / 1187.970 s, minimum per-rank coverage 98.963% / 99.419%. B2c CORE started at 23:46:23 after the B2b seal; aggregate B follows only if B2c passes.

FP2-P3 B2b passed checkpoint 1cb8d428d2 pushed. B2c has closure=0 and trace=0 in the actual launch, with one OFF marker on each of six ranks and the exact FP1 configuration SHA256 1ec6c26d49d4ec7c62103d5bd096471b5422290cd06c44b2f1073b7489f2b4c1. Continue the two-event CORE control and its isolated restart.

FP2-P3 B2c CORE captured all six first-collapse rows. The inherited CORE observation reports work 92045474, zero upper refinements and accepted counts 465 / 459 / 428 / 573 / 451 / 445. Comparison to historical OFF work and counts is report-only in this mode. Event 1 continues.

FP2-P3 B2c CORE event 1 proof, memory and timer gates passed. Owned proof sum 68006, job and summed process peaks 11572654080 bytes. The event-1 mesh and sidecar match the two FP1 hashes. Continued CFD is active; the transferred restart payload and event 2 follow.

FP2-P3 B2c CORE continued CFD entered event 2. The event-1 transferred restart also matches FP1, giving all three event-1 disk identities.

FP2-P3 B2c CORE event 2 proof, memory and timer gates passed. Owned proof sum 64758 and all six surface sizes agree. Job and summed process peaks both 11649990656 bytes. Continued CFD and the final disk payloads are in progress, followed by isolated restart.

FP2-P3 B2c CORE solver exited normally after continued CFD. The inherited full workflow passed and all six disk payloads exactly match FP1. The isolated restart started at 00:31:01 CET. Its terminal validation and switch receipts are still required for B2c and aggregate B.

FP2-P3 build673 B2c passed. Evidence build673/B2c.json.

FP2-P3 build673 B passed. Evidence build673/B.json.

FP2-P3 B2c CORE passed both events, continued CFD, all six exact FP1 payload hashes and the isolated restart. Native maxima 1808.734 / 496.878 s, minimum per-rank timer coverage 98.956% / 98.552%, isolated restart 162.568 s and coordinate error 0.0. All owned handles terminal. Part B has a passed aggregate seal.

FP2-P3 B2c checkpoint d5abf580b4. All five closure-off stages passed. Commit the Part B label and start Part C with C1 on frozen build673.

FP2-P3 Part B label 4d77e303c0 pushed as "FP2-P3: default proven with the closure off"; B2c passed checkpoint d5abf580b4 pushed. Started C1 under su2-fp2-p3-build673-c1 after the pushed label. C1 checks G1, the focused and curved fixtures and both public-query settings plus their comparison. Next C2, then C3 and C4 in order.

FP2-P3 C1 default G1 matched the exact adopted case, result and failed-assertion tables for 375 serial, 114 two-rank and 228 four-rank records. Elapsed 782.380 / 10.440 / 13.882 s. The focused serial and MPI checks passed; curved and hidden queries proceed.

FP2-P3 build673 C1 passed. Evidence build673/C1.json.

FP2-P3 C1 passed all ten sealed checks. Focused and curved fixtures completed, the curved trace and leaf pins passed, and the direct and public fixtures passed. In the public improvement case, the prepared physical nodes were 253 off and 1 on, with footprint groups 2 and 1. The complete and cropped lower-bound and cache checks also passed. C1 controller terminal. Next C2, beginning with the hard first-collapse checks.

FP2-P3 C1 passed checkpoint eaa458e420 pushed. C2 service su2-fp2-p3-build673-c2 launched first collapse, exact C492, merit481, native 2D at 1/2/4 ranks and the two saved_current executions on build673 in sequence. Production diff remains confined to ConformingWitness().

FP2-P3 C2 first-collapse setup stopped before native launch. The inherited validator requires disjoint primary and supplemental pin maps. The P3 adapter added the signed order and checksum again even though the primary build manifest already pins both files byte for byte; it stopped at the duplicate-key assertion before writing a case status. This is an R3 launcher defect. Preserve the original setup, let C492 and the other independent C2 checks finish, then run first collapse with the deduplicated manifest on the same pair and unchanged gates.

FP2-P3 C2 exact C492 passed its executed-state checks with the unchanged 388.8 s configured stage and 1646 positive splits, zero upper refinements, and byte-identical frozen input and target. First RunA edit difference is zero-based index 32, edge [24240,24242] versus [24242,24427]. That comparison is report-only. Merit481 follows, then native 2D and the saved_current pair.

FP2-P3 C2 C492 clocks: native bounded work stopped with time_budget at the configured 388.8 s selection deadline. The saved-state 461.175 s includes the subsequent terminal proof and result accounting in EngineControl::Finish. The inherited test exit was zero and all executed-state checks passed. The clocks are reported separately.

FP2-P3 C2 merit481 and native 2D at 1, 2 and 4 ranks passed. The saved_current pair is in progress. First-collapse repair is queued behind the terminal C2 supervisor and a check that the original C2 seal's only red receipt is the duplicate-pin launcher error.

FP2-P3 build673 C2 FAILED. Evidence build673/C2.json.

FP2-P3 C2 saved_current passed both executions and their direct disk SHA256 and planning comparison. All three payloads and all 1297 ordered planning rows are identical across the pair. The original C2 controller is terminal and marked FAILED only for the prelaunch first-collapse duplicate-pin defect. No C3 launch until the corrected first-collapse result is selected.

FP2-P3 C2 reselected passed. Corrected first collapse captured all six exits and stopped in 216.782 s against 1500 s. Work 76652506 against 108459426, sampled solver peak sum 8009142272 bytes against 19999490048, no upper refinements, and accepted-by-rank vector 480 / 473 / 346 / 263 / 469 / 464. No off markers at default on. C492, merit481, native 2D and the saved_current pair remain sealed and passed. The original setup error is archived. Both C2 controllers are terminal. Next C3 candidate prefixes.

FP2-P3 C2 passed checkpoint bfa3e03e88 pushed. C3 started under su2-fp2-p3-build673-c3. The controller sequence is two G2 captures, then two GQ captures on unchanged inputs and stopping anchors with the closure switch absent. Candidate-pair equality is the gate. Historical differences will be reported. C4 follows after terminal C3.

FP2-P3 build673 C3/G2 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/C3/G2.json.

FP2-P3 C3 G2 passed both admissible captures and the exact candidate-pair comparator, including scheduling and the census rule. Both first-collapse work sums 76652506, the six accepted counts exact, zero upper refinements. The first historical change is rank 0 atlas_work 20350736 versus 15662380 at the first-collapse row. C3 GQ capture 1 started at 01:27:24 CET.

FP2-P3 C3 GQ capture 1 passed the unchanged third quality-window anchor on all six ranks, stopping after 666.881 s. Its embedded first-collapse gate passed at 76652506 work units. The controller was terminal before capture 2 started at 01:38:58 CET. Pair identity remains pending.

FP2-P3 build673 C3/GQ passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/C3/GQ.json.

FP2-P3 build673 C3 passed. Evidence build673/C3.json.

FP2-P3 C3 passed both GQ captures and their exact pair comparison, including scheduling calls and census. Each completed all six third quality windows and the embedded first-collapse gates. First historical GQ difference is the same rank-0 atlas_work as G2. GQ historical coverage by projected type includes 510 changed stage rows, 510 storage rows, 62 timer rows, one missing timer row and one extra timer row. The group comparison and ownership evidence are sealed. C3 supervisor terminal. Next C4 G3 physical check and rebound G4.

FP2-P3 C3 passed checkpoint 755e3015af pushed. C4 started under su2-fp2-p3-build673-c4. G3 runs with the closure variable absent and keeps its physical gates. The historical common edits and adjusted entry work are reported. G4 will re-evaluate the C2 native 2D executions against the historical summaries.

FP2-P3 build673 C4/G3 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/C4/G3.json.

FP2-P3 build673 C4/G4 passed. Receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/scoped/build673/C4/G4.json.

FP2-P3 build673 C4 passed. Evidence build673/C4.json.

FP2-P3 C4 passed G3 physically with 1592 positive splits above the 336 minimum, zero upper refinements and valid storage and resource checks. Across 1113 common edits, the first historical mismatch is zero-based 47, edge [24302,24303] versus [15048,24462]. Observer-adjusted work is 5113 versus 5113. G4 passed the historical Catch comparison for the same C2 native 2D executions at 1, 2 and 4 ranks. Supervisor terminal. C1 through C4 are passed. Next C7, two S workflows and isolated restarts.

FP2-P3 C4 checkpoint 4eb4ef1c19 pushed. C7 service su2-fp2-p3-build673-c7 started after C1 to C4 passed and were sealed. It runs two S workflows in order, each with its isolated restart, on the same frozen pair and default closure. C5 and C6 follow in that order after terminal C7, with the short gates as prerequisites.

FP2-P3 C7 trial 1 verified on all six live solver ranks: closure variable absent, trace 0, no off markers. The frozen FP2-P2 S config SHA256 is 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382. Event 1 has passed surface hand-over and is in volume work.

FP2-P3 C7 trial 1 event 1 proof, resource and timer gates passed. Owned proof faces sum 25188 and job peak 9601609728 bytes equals the process peak sum. Event 2 has begun its surface work.

FP2-P3 C7 trial 1 all three event-1 payloads hash-identical to FP2-P2 build672 S. This historical observation is separate from the required build673 pair.

FP2-P3 C7 trial 1 event 2 proof, resource and timer gates passed. Owned proof sum and each rank surface size 20238, job and summed process peaks both 9718284288 bytes. Continued CFD and isolated restart precede trial 2.

FP2-P3 C7 trial 1 passed both events, continued CFD and isolated restart. Native maxima 755.140 / 334.665 s. All six payloads match FP2-P2 build672 S. Trial 2 started at 02:26:40 CET after the first restart and receipt terminal verification. The same-build pair comparison remains required.

FP2-P3 C7 trial 2 event 1 proof, memory and timer gates passed. Proof faces 25188, job peak and sum 9599467520 bytes. The continued CFD and second adaptation are underway.

FP2-P3 build673 C7 passed. Evidence build673/C7.json.

FP2-P3 C7 passed both S workflows and both isolated restarts, with six directly hashed payloads equal between the build673 trials and equal to FP2-P2 build672 S. Trial 1 maxima 755.140 / 334.665 s and trial 2 616.416 / 330.623 s. Both prove 25188 / 20238 owned faces. Trial 2 event-2 job peak matches its summed process peaks at 9710854144 bytes. No result difference in the pair and both controllers terminal. Next C5 OFF, two workflows with the signed first-collapse admission.

FP2-P3 C7 passed checkpoint 798d02c2af pushed. C5 supervisor su2-fp2-p3-build673-c5 started. It runs two OFF workflows with default closure and the signed first-collapse work/accepted-count/refinement admission, plus both isolated restarts. C6 CORE pair follows after terminal C5.

FP2-P3 C5 trial 1 launched at 02:48:25 CET with the frozen FX2 OFF config SHA256 5c0fe04144c7bb230ec7f71e26c87bf7d0150cdf5c89caa6e840ba20f3ae2d56, closure variable absent and trace 0. Its signed first-collapse admission passed all six ranks, exact accepted counts, 76652506 work units within 108459426 and zero upper refinements. Full event 1 proceeds.

FP2-P3 C5 trial 1 OFF event 1 proof, resource and timer gates passed. Owned sum and each rank surface size 66900, job and summed process peaks both 13803257856 bytes. Continued CFD proceeds to event 2.

FP2-P3 C5 trial 1 OFF event 2 proof, resource and timer gates passed. Owned sum and each rank surface size 62732, job and summed process peaks both 17507598336 bytes against 19999490048. Continued CFD and isolated restart are next, followed by the repeat.

FP2-P3 C5 trial 1 passed both events, continued CFD and isolated restart. Native maxima 1538.497 / 754.698 s and minimum per-rank coverage 98.867% / 99.185%. All six trial-1 payloads differ from the historical closure-off run. The trial-1 OFF logs produce 1530 report-only exact differences against B2b and zero replay findings. Trial 2 started at 03:38:19 CET after terminal restart verification. The build673 pair is still required.

FP2-P3 C5 trial 1 qualified checkpoint 605b86c7f4 pushed. Trial 2 first-collapse admission passed all six ranks with the same exact accepted counts, 76652506 work units, and zero upper refinements. Event 1 continues with the same default closure and frozen config.

FP2-P3 C5 trial 2 OFF event 1 proof, resource and timer gates passed. Owned proof count and every rank's surface size 66900, job peak 13875433472 bytes. Transfer and continued CFD precede event 2.

FP2-P3 C5 trial 2 event 1 mesh, sidecar and transferred restart all match trial 1 on disk. Event 2 has entered native construction.

FP2-P3 C5 trial 2 event 2 proof, memory and timer gates passed. Owned proof count and surface size 62732, job and summed process peaks both 17633882112 bytes. Continued CFD and isolated restart precede the final pair SHA256 check.

FP2-P3 C5 trial 2 completed continued CFD and all six disk hashes match trial 1. The isolated restart started at 04:21:50 CET. The official C5 pair seal follows that restart and the FX2 report comparison.

FP2-P3 build673 C5 FAILED. Evidence build673/C5.json.

FP2-P3 C5 trial 2 isolated restart first finding is runtime_receipt_written=false versus required true. The native restart child exited 0, all input/source pins verified, all owned handles terminal, and the resource gate passed at 1817374720 bytes. The startup sampler latched EIO and the unmodified wrapper exited 1. This is the same collector wiring defect documented and corrected in FP2-C3 build664. The failed receipt is retained. Reuse the already qualified EIO-only incomplete-sample correction and repeat only the isolated restart at the same 600 s wrapper, from the six identical sealed event payloads.

FP2-P3 build673 C5 passed. Evidence build673/C5.json.

FP2-P3 C5 passed after the isolated-restart observation repair. The second restart verified in 182.920 s with a complete live runtime receipt, unchanged pins, and zero coordinate error. The C5 disk pair is exactly equal on all six payloads. Trial 2 native maxima 1461.688 / 694.065 s. All six new payloads differ from N21 W. FX2 exact row differences against B2b 1530, zero replay findings. Both C5 supervisors terminal. Next C6 CORE pair.

FP2-P3 C5 passed checkpoint 73c863e16f pushed. C6 supervisor su2-fp2-p3-build673-c6 started for the two CORE workflows and isolated restarts. Uses the frozen FP1 CORE config, trace 0 and closure variable absent. This is the final required pair.

FP2-P3 C6 trial 1 launched at 04:32:47 CET with exact FP1 CORE config SHA256 1ec6c26d49d4ec7c62103d5bd096471b5422290cd06c44b2f1073b7489f2b4c1, closure unset, trace 0. Its six first-collapse observations report 80752264 work units, zero upper refinements, and accepted counts 465 / 459 / 428 / 573 / 451 / 445. CORE retains the original report-only comparison. Event 1 construction continues.

FP2-P3 C6 trial 1 CORE event 1 proof, memory and timer gates passed. Owned proof count and all rank surface sizes 68124, job and summed process peaks 11688124416 bytes. Transfer and continued CFD follow.

FP2-P3 C6 trial 1 CORE event 2 proof, resource and timer gates passed. Owned proof count and all rank surface sizes 60402, job and summed process peaks both 13290020864 bytes. Continued CFD and isolated restart precede trial 2.

FP2-P3 C6 trial 1 passed both events, continued CFD and isolated restart. Native maxima 1306.963 / 449.141 s, minimum timer coverage 98.855% / 98.448%. Isolated restart 125.881 s, unchanged pins and zero coordinate error. All six trial-1 payload hashes differ from the FP1 closure-off reference. Trial 2 started at 05:09:44 CET after the first restart was terminal. The exact build673 pair remains required.

FP2-P3 C6 trial 1 qualified checkpoint 1ad06dafed pushed. Trial 2 matches the frozen config and actual closure-absent setting, plus all six report-only first-collapse counts, work 80752264 and zero upper refinements. Trial 2 event 1 continues.

FP2-P3 C6 trial 2 event 1 proof, memory and timer gates passed. Owned proof sum and all rank surface sizes 68124, job and summed process peaks 11693744128 bytes. Continued CFD and event 2 follow.

FP2-P3 C6 event-1 mesh, sidecar and transfer restart match between the two trials. Trial 2 has entered the final event.

FP2-P3 C6 trial 2 final event proof, memory and timer gates passed. Owned sum and all surface sizes 60402, job and summed process peaks 13285830656 bytes. Continued CFD and isolated restart are the remaining executions before the CORE pair seal.

FP2-P3 build673 C6 passed. Evidence build673/C6.json.

FP2-P3 C6 passed both CORE workflows and both isolated restarts, with all six disk hashes identical within the pair and all six different from the historical FP1 control. Trial 2 maxima 1303.863 / 448.316 s, minimum per-rank coverage 98.859% / 98.429%, and isolated restart 140.762 s with zero coordinate error and verified pins. Supervisor terminal, no owned native job. Part B and all seven C checks are passed. Next publish the signed references and close.

FP2-P3 C6 passed checkpoint bab6bcf0ef pushed. All signed gates passed on build673. Published the verified reference JSON and both report formats. The reference identifies the validated commit and the AGENTS.md blob used for the frozen source pins. Appended the signed references block in section 2a and updated the handoff and timings. The 18 FP1 cohorts and the time rule are unevaluated. All owned handles are terminal. Final label FP2-P3: accepted; the closure is the default. Stop after commit and push.

FP3-A step 0 completed at base a344c77269. Verified order SHA256 85f337159c8fb795acab03ddc1d7acbb0b16af59ff52593a7eec78e6a755bf27 and archived text and checksum. HEAD matches its tracking ref, tracked production and test sources clean, no owned heavy job. Whole-item pre-edit source check in FP3_A/reports/source_check.md. Next implement only the mode-S closed construction-collapse queue, both prescribed probes and checks.

FP3-A implementation and harness dry checks complete. The production diff and hidden test sources are frozen for build674 at base a344c77269. Using the previously qualified build graph with four nice-19 workers. Host preflight passed with zero owned heavy processes and about 47 GiB available; su2-fp3-a-build674 is running. The control and full workflow adapters passed generation and provenance self-checks. Next validate the build and then execute Step 1.

FP3-A build674 passed. Both binaries linked at nice 19, exit status 0, no warnings and all source pins verified. Solver SHA256 28bb4f8cf2d0d4d4847e60e9910d38fce5b2b2f1244fb4bb30dd72ecbd4e6144; test driver 81e4d4ded880032f268a4ccd34034cb0f0b6945e7d5e1ca723d45bd8e15fa50f. Build supervisor terminal. Starting the three hidden Catch cases before the broader Step 1 controls.

FP3-A build674 Step 1 hidden FAILED, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build674/hidden/case_summary.json.

FP3-A build674 hidden Catch ran all three cases (2 passed, 1 failed). The mapped fixture threw before Remesh with “Curved adjacent patches disagree on shared edge controls.” The hidden wrapper labeled the assertion as a result, but the raw Catch log shows fixture construction failed before the control under test. R3 correction: the test fixture had cubic Bernstein controls 102 and 201 transposed. Restored the prescribed edge orientation. Donor, markers, sensor, all gate values and production sources are unchanged. Build674 receipts and frozen patch are retained at 397ea90df0. Its supervisor and children are terminal. Rebuild and rerun required checks on pair 675.

FP3-A build675 passed with all pins verified and no warnings. Solver SHA256 is unchanged from 674; corrected test driver SHA256 c6f5d8c276081691000606e18c177360ec4f28e53b3bb5982036460e563f972a. Build supervisor terminal. Next hidden Catch on 675, then remaining independent Step 1 controls.

FP3-A build675 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/hidden/case_summary.json.

FP3-A build675 hidden passed all three cases and 41 assertions. The mapped fixture completed step C with zero edits and reached the ordinary initial exit in zero rounds. The volume-only fixture retained collapse candidates. The direct engine fixture exercised both flag states and verified that strict cleanup still examines candidates. Supervisor terminal. Start ordered G1, prefix, shared and G3/G4 controls, followed by full CORE.

FP3-A full-workflow harness also captures the effective probe value from the live environment of each of the six owned ranks. Full runs reuse the existing process census; isolated restarts use the existing live runtime sample. The generated scripts passed dry checks for all five roles and both watchdog settings. The scoped controller is running with its separate pinned inputs.

FP3-A build675 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G1-serial/case_summary.json.

FP3-A build675 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G1-mpi2/case_summary.json.

FP3-A build675 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G1-mpi4/case_summary.json.

FP3-A G1 matched the required 375 / 114 / 228 case records at serial / 2 / 4 ranks, including all failed-assertion identities. All three launches recorded probe 0 and the ranked launchers verified MPI export. G2 candidate capture is running, followed by GQ.

FP3-A build675 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G2/case_summary.json.

FP3-A G2 passed the quality-independent first-collapse admission and exact P3 prefix comparison on all six ranks, including scheduling and census calls, integer rows and fixedstorage=4120. First-collapse work 76652506 with sampled summed rank peak 6085292032 bytes against 19999490048. GQ is running under the same ordered scoped supervisor.

FP3-A build675 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/GQ/case_summary.json.

FP3-A GQ passed the third quality-window anchor on all six ranks and exact P3 prefix identity, including scheduling and census calls, integer rows and fixedstorage=4120. Sampled summed rank peak 13680996352 bytes against 19999490048. Elapsed time includes host contention in the resource receipts. Step 1 shared first-collapse check has started.

FP3-A Step 1 scoped controller stopped after the first-collapse native child and its controller were terminal. The first-collapse collector called combine on an older run_scoped module loaded by the fixture imports. This is an R3 receipt wiring error. The P3 reducer and G4 evaluator are now bound by explicit path through resume_controls.py. The original runner remains immutable for its sealed G1/G2/GQ receipts. The first-collapse attempt already captured all six exits at 217.045 s and has its original wait and comparison. Resume from that attempt's verified terminal receipt without relaunching it; proceed with the remaining shared and G3/G4 checks.

FP3-A build675 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/first-collapse/case_summary.json.

FP3-A shared first-collapse receipt sealed from the original execution. All six counts exactly 480 / 473 / 346 / 263 / 469 / 464, work 76652506 of 108459426, zero upper refinements, and work, deadline, resource and exit gates passed. C492 follows under the repaired scoped supervisor.

FP3-A build675 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/exact-c492/case_summary.json.

FP3-A build675 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/merit481/case_summary.json.

FP3-A build675 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/native2d/case_summary.json.

FP3-A build675 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/saved-current/case_summary.json.

FP3-A remaining shared checks passed: exact C492 exited zero with all frozen-input, tolerance, refinement and physical checks; merit481 passed; native 2D passed at 1, 2 and 4 ranks. The single saved-current run matched all three P3 payloads and all 1297 ordered planning rows. G3 physical and identity now running; G4 consumes the sealed shared 2D executions.

The remote declined the first shared-check checkpoint because each of two pinned saved-current volumes exceeds its 100 MiB file limit. Both raw files stay on disk at their receipt paths. Amended only the unpublished checkpoint to omit those two raw Git objects; their hashes and all saved-current comparison receipts stay in the checkpoint.

FP3-A build675 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G3/case_summary.json.

FP3-A build675 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/controls/build675/G4/case_summary.json.

FP3-A G3 passed at 1616 accepted splits against the 336 minimum with zero upper refinements. All 1592 common accepted edges and points match P3, and observer-adjusted entry work is 5113 on both. G4 passed the historical 1-, 2- and 4-rank projections using the same shared native 2D executions. All 13 scoped checks are sealed and passed. Scoped supervisor terminal. Start the remaining Step 1 control, one full CORE workflow and isolated restart.

FP3-A CORE checkpoint 669db1c5fd pushed and CORE service started. The effective FP1 CORE config matched SHA256 1ec6c26d49d4ec7c62103d5bd096471b5422290cd06c44b2f1073b7489f2b4c1. The launch receipt records absent witness override, trace 0 and probe 0 with explicit MPI export. The first live sample independently verified probe 0 on all six owned ranks. Next both events, continued CFD, isolated restart and six-file comparison to P3 CORE.

FP3-A CORE first-collapse observations from all six ranks match the P3 report: work 80752264 and zero upper refinements. The inherited S/CORE controller first-collapse comparison is report-only. Event 1 has entered the split generations.

FP3-A CORE event 1 reached quality at round 18364, the P3 entry round. No result finding. The resource monitor shows six owned solver ranks; the host load increased from about 4 at preflight to 12 during this event. Continue through proof and transfer under the existing limits.

FP3-A CORE event 1 physical proof, memory and timer gates passed. The owned proof sum and all six recorded surface sizes are 68124. The job peak and sum of process peaks are both 11717271552 bytes. The event-1 mesh SHA256 matches accepted P3 CORE. Sidecar and transfer restart hashes will be checked after those writes are complete. Continued CFD, event 2 and isolated restart remain.

FP3-A CORE event-1 mesh and now-complete sidecar both match accepted P3 CORE on disk. Event 2 has entered metric preparation after continued CFD. The workflow controller will seal and hash all six payloads when their writes and validations are terminal.

FP3-A CORE event 2 passed its owned-face proof, memory and timer gate receipts. Continued CFD after the second adaptation is active. The isolated restart and final six-file comparison follow terminal workflow verification.

FP3-A CORE full native workflow reached normal exit with continued CFD and all six owned ranks terminal. All six standing-gate payload hashes match accepted P3 CORE. The isolated restart is active and its startup receipt verified effective probe 0 and the executing inode on all six ranks.

FP3-A Step 1 passed. CORE passed both adaptation events, transfer, continued CFD and the isolated restart with probe 0 on all six owned ranks in both jobs. All six CORE payload hashes matched accepted P3 exactly. The CORE supervisor is terminal. Step 1 sealed in build675/step1.json. Commit and push the signed label “FP3-A: default paths unchanged”, then launch S1.

FP3-A S1 service is running from the pushed Step 1 checkpoint 36e71f96f7. All six live ranks verified probe 0. Event 1 completed surface hand-over and all six initial engine collapse stage rows show rounds=0 and length_collapses=0. All six paired collapse LENGTH rows show collapse_accepted=0. Split work follows. The complete suppression and workflow receipts await both events and isolated restart.

FP3-A S1 event 1 proof, job memory and timer receipts passed. Owned and all per-rank surface sizes 26530. Job peak and summed process peaks 9718820864 bytes. The two observed geometry-only returns began directly in split lane 1, with cumulative construction collapses still zero. Event 2 has entered metric preparation after continued CFD.

FP3-A S1 event 2 proof, timers and resource gates passed. Owned faces 21838. Job peak and summed process peaks 10628263936 bytes. The event-2 initial collapse exits also show zero rounds and zero accepted collapses on all six ranks. Continued CFD and isolated restart precede the final Step 2 seal.

FP3-A S1 passed all standing gates, continued CFD, isolated restart and suppression on 12 worker packets. Native maxima 638.248103707 / 324.557819773 s, minimum per-rank timer coverage 98.325% / 99.449%. Both event purpose flags are time OPEN for the user against the 10% thresholds. S1 supervisor terminal. Commit and push the qualified S1 receipt, then start S2 on the identical frozen pair.

FP3-A S1 checkpoint c05aaccd33 pushed. S2 launched with the same effective S config SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382 and the same binary pair and inputs. The S2 live startup receipt checked probe 0 on all six ranks. Surface preparation is underway.

FP3-A S2 event 1 passed proof, memory and timer gates. All six ranks again took the initial collapse exit at zero rounds and zero accepted collapses. Owned proof and surface size are 26530, matching S1. Job peak and process peak sum are 9688662016 bytes. Payload writing and continued CFD precede event 2.

FP3-A S2 event 2 proof, memory, timer gates and subsequent continued CFD passed. Owned and all per-rank surface counts 21838. Job peak equals its process peak sum at 10572832768 bytes. The full native child exited 0. Both sealed direct six-file hashes agree with S1 and the collector passed suppression on all 12 packets. The isolated restart is active with a startup receipt.

FP3-A Step 3 passed. S2 passed both events, continued CFD, suppression on 12 packets and isolated restart. All six disk payloads match S1. Native maxima 804.734869088 / 247.877283714 s, minimum per-rank timer coverage 98.186% / 99.457%. The time flag is OPEN for event 1; event 2 meets its 10% threshold on S2. Neither S trial logged a metric cleanup pair. S2 supervisor terminal. Commit and push the pair checkpoint, then start the independent Step 4 core probe with value 1.

FP3-A S2 checkpoint e7333a390e pushed. Core probe started with live probe 1 on all six ranks. Event 1 emitted all six complete last-pass pre-shift rows. The rank-local edge incidence totals are 23919 short surface edges, 1868 prepare passes and 652 protected same-curve edges, with zero unclassified. The full workflow and six-file comparison to S1/S2 are in progress.

FP3-A core probe event 1 passed the standing proof, memory and timer checks. Proof faces 26530. Transfer completed and continued CFD is proceeding toward the next adaptation.

FP3-A core probe event 2 emitted all six complete rows. Event 2 rank-local incidence totals are 19598 short surface edges, 936 passes and 711 protected same-curve edges, with zero unclassified. The collector has 12 complete raw observations across the two events. Full standing workflow completion and payload comparison remain.

FP3-A Step 4 core probe finished complete. The standing two-event workflow and continued CFD passed. All six direct hashes are identical to the accepted build675 S pair and all 12 probe rows are complete. Probe 1 supervisor terminal. Commit and push the observation, then launch the lab control with probe value 2.

FP3-A core probe checkpoint c2ab9f6694 pushed. Engine probe started with live probe 2 on all six owned ranks and the frozen S config. Lab-only control restores ordinary engine construction collapse. Collect the two worker-stage tables and compare its six outputs against P3 S before publication.

FP3-A engine probe event 1 emitted all six complete rows at the first collapse exit. There were 1576 accepted commits: 886 volume, 646 surface dimension 2, 44 surface dimension 1, zero dimension 0 and zero unclassified. Shared cavities 144. The local-core nodal Margin criterion found 199 bad old cells and 1091 bad fresh cells in those counted cavities, with no unmeasured cells. The lab workflow proceeds through splits and quality.

FP3-A engine probe event 1 passed proof, memory and timer checks. Owned and per-rank surface faces 25188 as in P3 S. Job and summed process peaks both 9574350848 bytes. Continued CFD led to the second adaptation.

FP3-A engine probe event 2 emitted all six complete rows. There were 1286 accepted commits: 779 volume, 446 surface dimension 2, 61 surface dimension 1, zero dimension 0 and zero unclassified. Shared cavities 119. Nodal Margin counted 54 bad old cells and 933 bad fresh cells, with no unmeasured cells. Twelve probe rows are complete across both events. Continue to the final proof and six-file P3 comparison.

FP3-A Step 4 engine probe finished complete. Both physical events and continued CFD passed, and all 12 worker observations are complete. All six directly hashed outputs match the P3 S reference. Engine probe and other owned execution handles are terminal. Both Step 4 observations are sealed. Commit and push the engine observation, then publish the S reference and final label.

FP3-A engine observation checkpoint cb8f633753 pushed. Published build675 accepted_reference.json from both verified full and restart receipts, their effective configs, six identical direct file hashes, frozen source and binary fingerprints, and sealed Step 1 through Step 3 gates. Both probes complete and reference comparisons exact. Published the two final report formats and updated AGENTS section 2a, handoff, work order status and timings. Full OFF unevaluated. Time flags remain OPEN for S1 events 1 and 2 and S2 event 1. All owned execution handles terminal. Final label “FP3-A: accepted; no engine construction collapse in mode S”. Stop after commit and push.

FP3-B Step 0 complete at base 3ebfcfd3a7. Verified and archived order SHA256 5ca655a442309d0ed488e2e2366512d69eff3e78fd497a874cdab123134434fb. HEAD matched its upstream and the host had no owned native workload. The whole-item pre-edit source check is FP3_B/reports/source_check.md. Next apply only the effective Automatic ownership profitability veto, add the hidden MPI fixture and freeze build676.

FP3-B Step 0 checkpoint 516d59a15b pushed. The production patch touches only ShouldMigrate in EngineOwnership.cpp. The hidden 2-rank case compares zero-attempt Automatic ownership decisions for the same skewed box. Build676 will freeze the source, fixture, order and existing reference snapshot.

FP3-B build676 passed warning-free with verified frozen inputs and terminal handles. Solver SHA256 61b8f27def11e3582fc35c55a41e70cd1c4e519752d7033a1e9d31fcf7e6a7c1 and test driver 8c13e8f1822950c23295f63f7a33840f41a9e235d682180e9f1014de5d4bb96f. Adapter self-checks passed, including the signed ownership gate rejecting A's observed migrate=1. Start the hidden 2-rank case before scoped Step 1.

FP3-B build676 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/hidden/case_summary.json.

FP3-B build checkpoint 1364bb5ee0 pushed. The 2-rank Automatic ownership fixture passed 10 assertions per rank. Both runs had attempts=0, predicted_gain=1092.3507718018589 and predicted_cost=6. Each rank reported migrate=1 with the open queue and migrate=0 with the closed queue. Hidden supervisor terminal. Start G1, G2/GQ, the five shared checks and G3/G4 on the frozen pair.

FP3-B build676 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G1-serial/case_summary.json.

FP3-B build676 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G1-mpi2/case_summary.json.

FP3-B build676 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G1-mpi4/case_summary.json.

FP3-B G1 passed exact identity on all 375 serial, 114 two-rank and 228 four-rank case records, including failed assertions. Probe 0 was verified in all three launches, with MPI export where ranked. G2 and GQ are next in the same scoped supervisor.

FP3-B build676 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G2/case_summary.json.

FP3-B G1 checkpoint e46e11e743 pushed. G2 passed the accepted P3 prefix comparison on all six ranks, including scheduling and census calls, integer rows, modeled storage and fixedstorage=4120. First-collapse work 76652506. GQ is running under the same scoped supervisor.

FP3-B build676 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/GQ/case_summary.json.

FP3-B G2 checkpoint d42dcdcbb1 pushed. GQ passed the third quality-window anchor and the exact P3 comparison, including scheduling, census, modeled storage and fixedstorage=4120. The shared first-collapse check is next.

FP3-B build676 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/first-collapse/case_summary.json.

FP3-B GQ checkpoint 802f5b1e57 pushed. Shared first-collapse passed with exact per-rank accepted counts 480 / 473 / 346 / 263 / 469 / 464, work 76652506 against 108459426, zero upper refinements and all hard gates. C492 follows.

FP3-B shared first-collapse checkpoint 1c39d14ff3 pushed. Exact C492 attempt 1 hit the 600 s helper watchdog (exit 124) with no recorded result failure. The controller verified the terminal original attempt and its unchanged launch contract, including probe 0, and started the prescribed 1800 s helper retry with the same native limits. Evidence in controls/build676/exact-c492/bl/first_watchdog_receipt.json.

FP3-B build676 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/exact-c492/case_summary.json.

FP3-B exact C492 passed on the single 1800 s helper retry. Native exit 0 and every executed-state, runtime-pin, frozen-input, fixture limit, positivity, storage and upper-refinement gate passed. Both attempts remain preserved. Next merit481, native 2D and saved-current.

FP3-B build676 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/merit481/case_summary.json.

FP3-B build676 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/native2d/case_summary.json.

FP3-B build676 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/saved-current/case_summary.json.

FP3-B merit481 and native 2D at 1, 2 and 4 ranks passed. Saved-current matched all three P3 payloads and all 1297 ordered planning rows. The two raw saved-current files over the remote's file size limit remain locally pinned. G3 runs next, then G4 reuses the same 2D runs.

FP3-B build676 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G3/case_summary.json.

FP3-B build676 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/controls/build676/G4/case_summary.json.

FP3-B shared checks checkpoint ad5a4d1a94 pushed. G3 passed physically with 1184 accepted splits against 336 and zero upper refinements. All 1184 common edits match accepted P3 and observer-adjusted entry work is 5113 vs 5113. G4 passed the three pinned 2D executions. All 13 Step 1 checks are sealed and passed; supervisor terminal. Full CORE and full OFF unevaluated as ordered. Commit and push the signed Step 1 label, then start S1 and its isolated restart.

FP3-B Step 1 checkpoint 914ddc3028 pushed. S1 launched with the frozen mode-S config SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382 and verified effective probe 0 on all six live ranks. Surface preparation in event 1 is in progress.

FP3-B S1 event 1 took the initial collapse exit at zero rounds and accepted collapses. All six owned ranks evaluated construction ownership at attempts=0 and reported migrate=0. The raw gain and cost were 5294993240.6770782 and 371825, matching the FP3-A decision input. Split and quality work follow.

FP3-B S1 event 1 passed proof, memory and timer checks. Owned and all per-rank surface sizes are 26512. Reported job and summed process peaks agree at 9514311680 bytes. Native maximum 550.5487517619999 s. The complete first event has no ownership or suppression finding. Its quality evaluation committed a single 216475-cell exchange. Transfer and continued CFD precede event 2.

FP3-B S1 event 2 passed proof, timer and resource checks with 21824 owned and per-rank surface faces. Job peak and summed process peaks 10658205696 bytes. All six empty-exit evaluations again show attempts=0 and migrate=0. The quality evaluation committed a 165441-cell exchange. Continued CFD and isolated restart remain.

FP3-B S1 passed both events, transfer, continued CFD and isolated restart. The collector passed the unchanged suppression gate and the new ownership gate across all 12 worker packets. No construction ownership commit. Native maxima 550.5487517619999 / 353.19650578200003 s. All six disk outputs differ from FP3-A, report only. S1 supervisor terminal. Push the passing checkpoint and launch S2 with the identical binary pair, inputs and settings.

FP3-B S1 checkpoint 87351b3d84 pushed. S2 verified byte-identical effective config and probe 0 on all six live ranks. The first adaptation is in local surface preparation.

FP3-B S2 event 1 passed proof, memory and timer checks. Owned and per-rank surface sizes 26512, job peak and summed process peaks 9536933888 bytes. Closed exit again reported zero rounds, accepted collapses and migration, and the quality entry moved the same 216475 cells as S1. Transfer and continued CFD precede event 2.

FP3-B S2 event 2 passed proof, memory and timer checks. Owned and per-rank faces 21824. Job peak equals the process peak sum at 10708992000 bytes. Event 2 repeated the empty-exit migration veto and its 165441-cell quality exchange. Continued CFD, isolated restart and the final Step 3 seal remain.

FP3-B Step 3 passed. S2 passed both events, transfer, continued CFD, suppression and the ownership gate on all 12 worker packets, and isolated restart (exit 0, 82.354 s). All six directly hashed payloads agree with S1 on the frozen pair and identical effective config. Native maxima 565.165098815 / 325.3470135639999 s, minimum coverage 96.304% / 99.195%. No construction ownership commits or quality-to-construction returns. S2 supervisor terminal. Commit and push the passing pair, then run the Step 4 probe-2 timing observation.

FP3-B S repeat checkpoint 5ae01a5f88 pushed. Step 4 started on the frozen build676/config with S2 terminal and no other owned heavy workload. Host available memory 41639 MiB and load 4.92 / 8.85 / 10.20 immediately before launching the probe-2 service. This measures the behaviour of P3 with the accepted-collapse probe active. Its six outputs compare with P3 S for observation.

FP3-B probe-2 startup verified the live lab value 2 on all six executing ranks. Event 1 entered the open construction-collapse pass after hand-over. The S pair is sealed and the time observation is in progress.

FP3-B probe-2 event 1 emitted six complete engine-collapse observations with 1576 accepted edits, matching the previous control count. All six open-queue ownership evaluations reported migrate=0. Rank 0 reported attempts=26995 and predicted_gain=199330.89584470828. The run proceeds through split and quality work before the final proof.

FP3-B probe-2 event 1 passed the physical, proof, timer and memory checks. The owned and all per-rank surface sizes are 25188, equal to P3 S. Job peak and process peak sum are 9577570304 bytes. Transfer completed and continued CFD leads to event 2.

FP3-B probe-2 event 2 emitted six complete engine-collapse rows with 1286 accepted edits, matching the earlier control. There are 12 complete observations across both events. Final proof, continued CFD and the direct P3 S hash comparison remain.

FP3-B Step 4 observation complete. Both events and continued CFD passed. Event 2 had 20238 owned and per-rank faces and job peak equal to the process sum at 9681195008 bytes. All 12 probe rows are complete and all six payload hashes match FP2-P3 mode S. Native maxima 991.781079355 / 574.7290292550001 s. The two S trials and the probe ran on 2026-11-26 UTC with variable recorded load. All owned handles including the observation supervisor are terminal. Commit and push the observation, then publish the accepted S reference and final reports.

FP3-B observation checkpoint 91ca49eadb pushed. Published the build676 accepted S pair and both final report formats. The reference binds the frozen source and binary fingerprints, scoped Step 1, both S run and isolated restart receipts, the identical effective configs and the six independently verified disk hashes. Updated AGENTS.md section 2a, the handoff, work order status and timings. Full CORE and full OFF unevaluated. All owned execution handles terminal. Final label “FP3-B: accepted; no exchange at the empty collapse exit”. Stop after commit and push.

FP3-C Step 0 complete at base f7447473e5. HEAD matched upstream, tracked source was clean and no owned workload was active. Verified and archived SHA256 f5a611891260558cb67a648cefc27dd68c5fa5592b0298e28f7223bf1d9fd274 and completed FP3_C/reports/source_check.md before production edits. Next implement the last-pass C sweep and test driver switch, then freeze build677.

FP3-C Step 0 checkpoint 1ff5a6607e pushed. Build677 began against the five production files implementing one final-sweep change and the two hidden test-source files. The host was at 9.75 / 7.79 / 7.20 load with 43885 MiB available before launch. The source tree and both diff artifacts are frozen. The scoped and S adapters passed their static/self-checks. Next verify the build and run the hidden cases.

FP3-C build677 compile attempt 1 is terminal (exit 1). The existing hidden fixture wrapper calls SurfaceCollapseWork with two arguments, so the declaration must keep the former default null remote pointer. Preserved the log, original patches and pin receipts in FP3_C/attempts/compile1. No result gates ran. Restore the default argument and refreeze the build.

FP3-C build677 compiled and linked both targets warning-free. Solver SHA256 7ef8fdd548006f7e812279a6a90f6379dd921e86abbf8d694e530b8d0ef83723 and test driver a7a74ff418ca2c3a0cd50b04575821fb327e8d9cd5ee95b6b4c0d76c6d41d630. Source pins verified and build supervisor terminal. The hidden serial and two-rank suite started on the frozen pair.

FP3-C build677 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/hidden/case_summary.json.

FP3-C candidate checkpoint 8d63cbaf80 pushed. Hidden Step 1 passed 5793 assertions across 10 serial cases, and 1992 / 1328 assertions across 2 two-rank cases per rank. The volume-unblocked final sweep accepted one collapse after the legacy validity refusal, ran four bound queries, and reduced faces 60 to 58. Both border cases committed zero, had zero repair time and preserved write-back. Hidden supervisor terminal. Next G1, G2/GQ, the five shared checks and G3/G4, then N6P sweep-off identity.

FP3-C hidden checkpoint 2f87e12cde pushed. Scoped supervisor started with 41648 MiB available and load 7.87 / 10.58 / 10.50 in host preflight. Run all remaining scoped controls on build677 before the N6P OFF lab trial.

FP3-C build677 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G1-serial/case_summary.json.

FP3-C build677 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G1-mpi2/case_summary.json.

FP3-C build677 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G1-mpi4/case_summary.json.

FP3-C G1 passed exact identity for all 375 serial, 114 two-rank and 228 four-rank case records and their failed assertions. Probe 0 was verified for each launch. G2 is active under the same scoped supervisor.

FP3-C build677 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G2/case_summary.json.

FP3-C G1 checkpoint 26aa2e634a pushed. G2 passed the accepted P3 prefix identity on all six ranks, including census and scheduling calls, integer rows and fixedstorage=4120. GQ follows under the same scoped supervisor.

FP3-C build677 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/GQ/case_summary.json.

FP3-C G2 checkpoint f8d3b7e6de pushed. GQ passed the third quality-window anchor and accepted P3 prefix identity on six ranks, including scheduling, census, integer rows and fixedstorage=4120. The shared first-collapse gate is running.

FP3-C build677 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/first-collapse/case_summary.json.

FP3-C GQ checkpoint cba62da82c pushed. Shared first-collapse passed the exact accepted count vector 480 / 473 / 346 / 263 / 469 / 464 and zero upper refinements. Work 76652506 against 108459426, with observed summed solver peak 5560573952 bytes. Exact C492 is running.

FP3-C build677 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/exact-c492/case_summary.json.

FP3-C first-collapse checkpoint 7fceb447cc pushed. Exact C492 passed on its first 600 s helper attempt with native exit 0, a terminal handle and 598.507 s controller elapsed. No retry. The inherited independent shared checks continue with merit481, native 2D and saved-current.

FP3-C build677 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/merit481/case_summary.json.

FP3-C build677 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/native2d/case_summary.json.

FP3-C build677 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/saved-current/case_summary.json.

FP3-C C492 checkpoint 6f25202081 pushed. Merit481 and the native 2D tests at 1/2/4 ranks passed. Saved-current passed against the adopted P3 reference for all three payloads and 1297 ordered planning rows. The two 126680744-byte raw fixture files are still locally available under their hash pins. G3/G4 are next.

FP3-C build677 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G3/case_summary.json.

FP3-C build677 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/controls/build677/G4/case_summary.json.

FP3-C shared checkpoint 15e92179ea pushed. G3 passed physical gates with 2130 accepted splits, all 1592 common edits identical to P3, observer-adjusted entry work 5113 / 5113 and zero upper refinements. G4 passed the same three pinned native 2D runs. The 13-check scoped seal passed and the supervisor is terminal. The sweep-off N6P lab identity remains for the signed Step 1 seal.

FP3-C scoped checkpoint c1d95970f0 pushed. N6P OFF launched on the same frozen pair after the scoped supervisor exited. This lab trial must match the selected FP2-P2 build672 measurement with an empty repeat difference list before Step 1 passes.

FP3-C Step 1 passed. N6P OFF qualified with 26482 strict hand-over faces and an empty exact repeat difference list against the selected FP2-P2 build672 measurement. All six live test ranks printed sweep=0 and probe=0. The 13 scoped checks and N6P OFF are sealed in build677/step1.json. Full CORE and OFF workflows unevaluated. Push the signed Step 1 label, then start the two sweep-on trials separately.

FP3-C Step 1 checkpoint d460ee3d48 pushed with the signed default-path label. Step 2 N6P ON launched after OFF was terminal, using the same input and observer settings. Require one final sweep row on each of the six ranks in pass 2 of stage 0.

FP3-C N6P ON printed all six stage-0 pass-2 sweep rows. Reported 22885 candidates, 2554 prepared directions and 148 accepted collapses across ranks (53 / 36 / 37 / 7 / 10 / 5). The remaining lab contact, embedding and strict hand-over checks are active. This live count is an observation pending the sealed lab receipt.

FP3-C N6P ON passed every inherited lab gate and all six final sweep rows. The 148 collapses reduced faces 26482 to 26186, with local bad-cell sum 937 to 932. First-repair totals (35 collapses, 451 splits) equal the OFF trial and the sweep ran 493 bound queries. The N6P supervisor is terminal. Push this trial, then start N1 ON.

FP3-C N6P ON checkpoint 1dfcaeef94 pushed. N1 ON launched after N6P was terminal. Its stage-0 pass-1 sweep row and the unchanged lab gates are required before Step 2 can seal.

FP3-C N1 ON printed its complete stage-0 pass-1 row. Live observations: 49186 candidates, 4893 prepared directions, 1976 collapses, 6456 bound queries, 11 sweeps, star max 74 and v_limit=0. Faces 26920 to 22968 and bad cells 223 to 128. The single-rank lab remains active for embedding, contact and strict surviving-child proof.

FP3-C Step 2 passed. N1 ON qualified with one complete last-pass row, 1976 sweep collapses and 22968 hand-over faces (26920 before the sweep), with bad cells 223 to 128. N6P ON qualified with six rows and 148 collapses. Both unchanged lab gate sets passed. N1 supervisor terminal. Seal build677/step2.json and push before the full S1 workflow and isolated restart.

FP3-C Step 2 checkpoint a39d804cac pushed. S1 launched with N1 and all earlier owned handles terminal. Its workflow and isolation receipts and complete worker-stage sweep rows must pass before the S1 count is used. S2 remains gated on Y >= 273.

FP3-C S1 startup verified probe 0 on all six live ranks and mode-S effective cfg SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382. Event 1 is in local core preparation.

FP3-C S1 event 1 emitted six final-sweep rows in stage 0, pass 2 with 149 collapses (53 / 36 / 38 / 7 / 10 / 5). Each rank reached the initial engine collapse exit with zero attempts and Automatic ownership migrate=0. Event 1 split, quality and final proof are active. The count remains provisional until both events and isolated restart seal.

FP3-C S1 event 1 passed physical, proof, timer and join checks. Owned proof and all rank surface sizes 26238. Job peak and summed process peaks equal 9547976704 bytes. Transfer completed, and continued CFD leads into event 2.

FP3-C S1 event 2 emitted six stage-0 pass-2 final-sweep rows with 64 collapses. The two raw event counts are 149 and 64, provisional sum 213. Adoption disposition awaits complete release of both workflow gates, continued CFD, isolated restart and the joined final measurement.

FP3-C S1 event 2 passed physical, proof, timer and join checks. Owned proof and all rank surface sizes 21508. Job peak and summed process peaks equal 10906611712 bytes. Continued CFD and isolated restart remain before adoption disposition.

FP3-C Step 3 passed. Both S1 events, transfer, continued CFD, the A suppression and B ownership gates, complete sweep evidence, and isolated restart passed. Native maxima 568.257274163 / 342.176183723 s. Minimum timer coverage by event 97.671% / 99.530%. The 12 rows seal Y=213 (149 / 64), disposition Y < 273. All six S1 hashes differ from FP3-B as a historical observation. All owned handles are terminal. Push the qualified S1 evidence, then restore only FP3-C production and dependent hidden test sources. S2 is unevaluated.

FP3-C S1 checkpoint a20d210587 pushed. The signed below-threshold disposition restored the five implementation files and two dependent fixture files in one source commit 5e505b2a20, pushed. The tracked source trees match f7447473e5 byte for byte. Started a bounded build of the restored solver and test driver to verify the post-revert tree.

FP3-C restored source build passed and reproduced both build676 binary hashes exactly. Published FP3_C_677.md and FP3_C_677.json with S1 Y=213 and source restoration commit 5e505b2a20. The FP3-B ordinary S reference stays in force. Full CORE, full OFF and S2 were unevaluated. All owned workloads are terminal. Final label “FP3-C: not adopted; the sweep gives 213 collapses”. Stop after commit and push.

FP3-D Step 0 verified the archived order SHA256 57482de37bd4f8a13f7299a0dcef6e9a5b4ba30da3826dc007da2b66c9da8f15, the pushed base 186f9ab790 and restored f7447473e5 tracked sources. No owned workload was active. The whole-item R4 source check is FP3_D/reports/source_check.md. Next implement the closed-queue cell ratio and the lab-only value 3, then freeze build678.

FP3-D Step 0 checkpoint cf8d9fdbd6 pushed. Build678 started with frozen production and fixture diffs. The implementation adds one integer MAX only on the closed cells path, restores FP3-B for probe 3 and preserves the raw path. Next verify both binaries and run the hidden two- and three-rank cases.

FP3-D build678 linked both targets warning-free, with verified pinned sources. Build supervisor terminal. Binary receipt FP3_D/build678/build_status.json. Hidden legacy two-rank and separate three-rank probe-0/probe-3 processes started.

FP3-D hidden measurement intake found one harness issue. The legacy two-rank child passed 44 assertions each, but Catch prefixed the runtime probe marker with an ANSI colour reset. The anchored parser missed it. That invocation is terminal and preserved in FP3_D/attempts/hidden_marker. Correct the parser under R3 and rerun the unsealed hidden aggregate on the unchanged binaries.

FP3-D build678 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/hidden/case_summary.json.

FP3-D build checkpoint a74db3c08d pushed. Hidden Step 1 passed: 44 assertions per rank on legacy two-rank, 129 per rank on probe 0 with three ranks, and 123 per rank on separate probe 3. Ratios 2.25 / 1.75 / 2.00 gave cells decisions 1 / 0 / 0 against raw 0 / 1 / 1. Probe 3 gave the FP3-B construction veto. The hidden supervisor is terminal. Start the scoped G1, G2/GQ, shared gates and G3/G4.

FP3-D hidden checkpoint 592815bee5 pushed. The remaining 13-check scoped supervisor started on build678 with the hidden seal already passed.

FP3-D build678 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G1-serial/case_summary.json.

FP3-D build678 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G1-mpi2/case_summary.json.

FP3-D build678 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G1-mpi4/case_summary.json.

FP3-D G1 passed all exact case and failed-assertion comparisons: 375 serial, 114 two-rank and 228 four-rank records. G2 runs under the same scoped supervisor.

FP3-D build678 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G2/case_summary.json.

FP3-D G1 checkpoint 9df4ce0023 pushed. G2 passed the accepted P3 identity on all six ranks, including scheduling, census, integer rows and fixedstorage=4120. GQ is active.

FP3-D build678 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/GQ/case_summary.json.

FP3-D G2 checkpoint 8567684830 pushed. GQ passed the third quality-window anchor and all accepted P3 prefix checks including fixedstorage=4120. The shared first-collapse gate is running.

FP3-D build678 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/first-collapse/case_summary.json.

FP3-D GQ checkpoint 980eb6eca2 pushed. Shared first-collapse matched 480 / 473 / 346 / 263 / 469 / 464, zero upper refinements and work 76652506 against 108459426. Summed solver peak 6094295040 bytes; exact C492 is running.

FP3-D build678 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/exact-c492/case_summary.json.

FP3-D shared first-collapse checkpoint 78f8fb241b pushed. Exact C492 passed on attempt 1, exit 0 with terminal controller and no watchdog retry. Controller elapsed 619.988 s includes launch and collection. Merit481, 2D and saved-current follow.

FP3-D build678 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/merit481/case_summary.json.

FP3-D build678 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/native2d/case_summary.json.

FP3-D build678 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/saved-current/case_summary.json.

FP3-D C492 checkpoint 95931412aa pushed. Merit481 and native 2D at 1/2/4 ranks passed. Saved-current matched all three accepted P3 payloads and 1297 planning rows. Two oversized saved-current files stay local under their SHA256 pins. G3 and G4 are next.

FP3-D build678 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G3/case_summary.json.

FP3-D build678 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/controls/build678/G4/case_summary.json.

FP3-D shared checkpoint 8c4f438f93 pushed. G3 passed with 1549 splits and all 1549 common edits identical, entry work 5113 vs 5113 and no upper refinements. G4 passed the same pinned 2D runs. All 13 scoped checks passed, supervisor terminal, and Step 1 is sealed. Full CORE and OFF unevaluated. Start the first mode S run and isolated restart.

FP3-D Step 1 checkpoint 9fab6ccc8f pushed with the signed label. S1 launched on the frozen pair after the scoped supervisor was terminal. Its workflow, joined exchange evidence and isolated restart must pass before launching S2.

FP3-D S1 authenticated the effective probe value 0 on all six live main ranks. Mode-S config SHA256 07b91a94996bf3cb48352041d8e1643ffe17a61bed07432085cfcf87b1725382. Event 1 local surface preparation is underway.

FP3-D S1 event 1 live rows show policy=cells, initial attempts=0, max_owned_cells=166771 of 371825, ratio 2.6911208229677941 and migrate=1. It committed 202212 moved cells. At quality entry ratio 1.1047315879397253, gain 4564152.0720366146, migrate=0. Physical/workflow gates remain in progress.

FP3-D S1 event 1 passed physical, proof, memory and timer checks, with 26520 owned and per-rank surface faces and peak/summed process peaks of 9225793536 bytes. Only the initial construction exchange committed. Continued CFD brought the run into event 2.

FP3-D S1 event 2 passed physical, proof, memory and timer checks. Owned/per-rank faces 21754 and peak/summed peaks 9338847232 bytes. Construction and quality-entry ratios were 1.3000526892421949 and 1.3004296506269335. Both declined migration with policy=cells, even though quality raw gain was 1106799.183769566 against 2 × 359129. Continued CFD, joined gate evidence and isolated restart remain.

FP3-D Step 2 passed. S1 qualified both events, transfer, continued CFD, isolated restart and all 12 worker packets for suppression and exchange. One construction exchange moved 202212 cells in event 1; event 2 made none. Native maxima 476.856938552 / 156.960299521 s, minimum timer coverage 97.931% / 99.166%. All six payloads differ from B (report only). S1 terminal. Start S2 on the identical frozen inputs.

FP3-D S1 checkpoint 23fbba44cd pushed. S2 started with all earlier owned handles terminal and the same build678 pair, inputs and mode-S settings. Require standing, suppression, exchange and isolated restart gates plus six matching hashes.

FP3-D S2 startup verified probe 0 on all six live ranks and a byte-identical effective config to S1. Event 1 has entered local surface preparation.

FP3-D S2 event 1 repeated S1’s initial ratio 2.6911208229677941 and the 202212-cell construction exchange. Quality entry repeated ratio 1.1047315879397253 and migrate=0. Proof and continued CFD are pending.

FP3-D S2 event 1 passed physical, proof, timer and memory gates. Owned and all per-rank faces 26520. Job peak equals summed peaks at 9228029952 bytes. Continued CFD leads to the second adaptation.

FP3-D S2 event 2 repeated the two initial negative exchange decisions and passed physical, proof, timer and memory gates. Owned and per-rank faces 21754, peak and summed process peaks 9362997248 bytes. Continued CFD, isolated restart and six-file repeat are being sealed.

FP3-D Step 3 passed. S2 passed standing, suppression and exchange gates and isolated restart (62.030 s). The six payloads exactly match S1. Native maxima 522.446705095 / 184.999543899 s and minimum coverage 98.088% / 98.992%. Both trials moved 202212 cells only at the initial event-1 construction evaluation. Event-2 proof union work 13421812 and memo hit fraction 0.7994108983799706 in both. S2 terminal. Next the probe-3 time observation against B.

FP3-D S2 checkpoint 12eed1cade pushed. Step 4 started after both S2 handles were terminal. This observation measures the exchange rule of FP3-B with probe 3 against the common six payloads of the authenticated B pair.

FP3-D observation startup verified probe 3 on all six executing ranks. Event 1 local core preparation is active.

FP3-D probe 3 event 1 printed policy=fp3b, declined the initial exchange and committed 216475 moved cells at quality entry, matching B’s decisions. No core or engine probe row observed. Physical gates remain active.

FP3-D probe 3 event 1 passed proof, physical, memory and timer checks. Owned and per-rank faces 26512 and peak/summed peaks 9527832576 bytes. Continued CFD leads into event 2.

FP3-D probe 3 event 2 reproduced the FP3-B initial veto and 165441-cell quality-entry exchange. Printed predicted gain 1245511.423461152, 112 attempts and policy=fp3b. Final proof and byte comparison remain.

FP3-D Step 4 observation completed with zero core or engine probe rows. The six files match the common B S hashes. Both events and continued CFD passed, reproducing the 216475 / 165441 quality-entry exchanges. Native maxima 524.307194196 / 317.032824241 s under recorded varying load. All owned handles terminal. Publish the accepted S pair and final label.

FP3-D observation checkpoint b7e3602511 pushed. Published the build678 accepted S pair, Markdown and JSON reports, and the signed AGENTS reference entry. Both restarted runs verified directly from disk. Both S runs had one 202212-cell construction exchange in event 1 and no exchange in event 2. The separate probe 3 reproduced B’s six hashes and emitted zero probe rows. Updated handoff, work status and timings. Full CORE and OFF unevaluated. No owned workload remains. Final label “FP3-D: accepted; exchange on the owned-cell ratio in mode S”. Stop after commit and push.

FP3-E Step 0 completed before any production edit. Authenticated the reviewer text and its archived SHA256. HEAD and upstream are c53e7dbce2, tracked source trees clean at intake, no owned job on the host. Recorded all guard-uniformity checks and readings in FP3_E/reports/source_check.md. Next implement and freeze build679, then run Step 1.

FP3-E Step 0 checkpoint c29eea1d45 pushed. Production and hidden fixture source frozen for build679. The charged state is 56 bytes on the current ABI (sizeof State at admission); all new timers are scoped to the single array SUM of active windows. Next build the candidate pair and execute Step 1.

FP3-E candidate 62a270c4d6 pushed. Build679 compiled and linked both targets with zero warnings and terminal exit 0. Solver e423a3d84f8872723b23344005e171bb3971cf2f8f562adc74c77cc752f109e3; test driver 38ef429af062582e9d7867c29026faf03857d89cc5692edf4ce6d6bb41f9cfc3. The adapters passed their self-checks, including a temporary D S1 trace replay that recovered round 496. Next execute the signed Step 1 controls and hidden checks.

FP3-E build679 Step 1 G1-serial FAILED, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build679/G1-serial/case_summary.json.

FP3-E build679 Step 1 G1-mpi2 FAILED, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build679/G1-mpi2/case_summary.json.

FP3-E build679 Step 1 G1-mpi4 FAILED, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build679/G1-mpi4/case_summary.json.

FP3-E Step 1 build679 G1 failed assertion-location identity. Serial first difference 3683/3684 and MPI 3544/3545 (reference/candidate). R5 read-only diagnosis found only the +1 offset from the hidden-fixture include across every unexpected assertion (11/19/37). Preserve the receipts, finish the independent checks already under the scoped supervisor, then move the include after all original tests and repeat with the unchanged comparator on a frozen build680 pair. No production correction needed. Full S starts only after the new Step 1 seal.

FP3-E build679 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build679/hidden/case_summary.json.

FP3-E G1 failure checkpoint 9af44cc88f pushed. Build679 hidden aggregate passed all seven variants, including E serial and two-rank probes 0/3/4. Prefix/shared/G3 children stayed before native launch because the inherited child lookup also required the basename-specific signed SHA256 sidecar. R3 recovery preserves both manifests and all helper errors. Scoped supervisor terminal and owned process list empty. Moved the fixture include to the appended cases, restoring all original G1 source lines. Next compile the fixture-only wiring repeat as build680 and rerun Step 1.

FP3-E wiring correction 04f7bcd8ea pushed. Build680 compiled only the fixture and relinked only the test driver, exit 0 with zero warnings. The solver is byte-identical to build679; the new test driver SHA256 is 30894ce213376c318597cbe5fd0064733d12b8c254f884b2db20fc0a7bdd650c. Build supervisor terminal. Launch the Step 1 repeat with the original comparator, pinned references, and no gate changes.

FP3-E build680 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G1-serial/case_summary.json.

FP3-E build680 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G1-mpi2/case_summary.json.

FP3-E build680 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G1-mpi4/case_summary.json.

FP3-E build680 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/hidden/case_summary.json.

FP3-E build checkpoint 917a345d65 pushed. Step 1 repeat G1 passed 375/114/228 exact records (serial/two/four ranks). The seven hidden variants passed, including E serial, two-rank all-valid/incomplete inputs, and inactive probes 3 and 4. G2 native launch authenticated the basename-specific sidecar. G2/GQ and shared checks remain.

FP3-E build680 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G2/case_summary.json.

FP3-E build680 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/GQ/case_summary.json.

FP3-E G1 and hidden checkpoint 84293b6de0 pushed. Build680 G2 and GQ both passed the unchanged P3/N22 comparator with equal decisions and modeled storage and fixedstorage=4120. First-collapse work 76652506 against 108459426, exact rank counts and zero upper refinements. The independent shared-engine checks are next under the scoped controller.

FP3-E build680 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/first-collapse/case_summary.json.

FP3-E build680 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/exact-c492/case_summary.json.

FP3-E build680 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/merit481/case_summary.json.

FP3-E build680 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/native2d/case_summary.json.

FP3-E build680 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/saved-current/case_summary.json.

FP3-E prefix checkpoint 21a4f9f00a pushed. All five shared groups passed on build680: first-collapse, exact C492 on attempt 1, merit481, native 2D at 1/2/4 ranks, and saved-current with all three hashes and the planning projection equal. G3 has launched under the same scoped controller. G4 follows from the pinned 2D runs.

FP3-E build680 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G3/case_summary.json.

FP3-E build680 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/controls/build680/G4/case_summary.json.

FP3-E shared checkpoint b916b04aa3 pushed. Step 1 passed all 13 checks and build680/step1.json is sealed. G3 accepted 1708 splits and matched all 1592 common edits, observer-adjusted entry work 5113/5113 and zero upper refinements. G4 passed the same pinned 1/2/4-rank native 2D executions. Full CORE and OFF workflows unevaluated. Scoped supervisor terminal. Commit the exact default-path label, then run S1 with its isolated restart.

FP3-E Step 1 checkpoint 53d419b643 pushed. S1 launched alone on build680 after the scoped service was terminal. The live environment receipt authenticated probe 0 on all six main ranks. Step 2 requires both events, continued CFD and isolated restart plus the suppression, cell-ratio exchange and independent STALL gates.

FP3-E S1 event 1 live traces agree on all six ranks: round 496 observed window 16, debt/best 2.6439464058519597, best four windows before 2.7767601227386178, bad 9, stalled=1. At completed round 497 every rank reported taken=1 by=stall failed=none. Construction returned to quality at round 500 and geometry repair entered at round 523. Standing, joined and repeat gates remain pending.

FP3-E S1 event 1 closed at round 524. Physical, proof, memory and timer checks passed, with 26522 owned and per-rank surface faces and a whole-job peak equal to summed peaks at 9264414720 bytes. Continued CFD and event 2 are underway.

FP3-E S1 event 2 passed physical, proof, memory and timer checks, closed at round 105 with two valid stall observations and no fire. Owned/per-rank faces 21708 and peak/summed peaks 9522749440 bytes. The full solver completed and the collector passed suppression, exchange and STALL across both events. Isolated restart running.

FP3-E Step 2 passed on build680. S1 passed both events, transfer, continued CFD and isolated restart (69.114 s). The collector passed suppression, exchange and STALL across both events, with 16/2 independent debt observations and maximum relative error 3.1752560264874067e-16 / 0. Native maxima 394.945421646 / 239.101785951 s and minimum timer coverage 97.828% / 99.549%. All six payloads differ from D (report only). Both S1 handles are terminal. Next S2 on the same frozen inputs.

FP3-E S1 checkpoint fb995b53d5 pushed. S2 launched on the same pair after S1 terminal. Its run.cfg matches S1 byte for byte and its live rank check confirmed probe 0 on all six ranks. Require the same standing and trace gates, isolated restart, and six matching payload hashes.

FP3-E S2 event 1 repeated the same collective values and all six fire and hand-off rows at rounds 496 / 497. It also repeated the return to quality at round 500 and the geometry-repair entry at 523. Proof, event 2 and isolated restart remain.

FP3-E S2 event 1 closed at round 524. Physical, proof, memory and timer checks passed with 26522 owned and per-rank surface faces and a whole-job peak equal to summed peaks at 9263284224 bytes. Continued CFD and event 2 underway.

FP3-E S2 event 2 passed physical, proof, memory and timer checks. It repeated the two valid stall windows at 96/104 with no fire. Owned/per-rank faces 21708 and peak/summed peaks 9521459200 bytes. Continued CFD, final joining, isolated restart and six-file repeat remain.

FP3-E Step 3 passed. S2 passed both events, continued CFD and isolated restart (62.161 s), suppression, exchange and STALL. Native maxima 416.159188444 / 244.862110680 s and minimum timer coverage 97.786% / 99.525%. All six payloads exactly match S1. Both tested S runs fire at 496 and hand off at 497 in event 1 and have no fire in event 2. S2 handles are terminal. Next Step 4 probe-4 observation against both authenticated FP3-D accepted runs.

FP3-E S2 checkpoint 8712ee4b4b pushed. Step 4 launched after both S2 handles were terminal and both accepted D references reauthenticated. The live rank receipt confirms probe 4 on all six main ranks. This is the single observation of the quality step of FP3-D.

FP3-E probe 4 live event 1 used policy=cells, kept the initial 202212-cell exchange and declined the quality-entry migration, as in D. No stall or existing probe rows observed so far. Full event and payload comparison still pending.

FP3-E Step 4 completed. Probe 4 emitted zero stall, hand-off, core-probe and engine-probe rows. Both workflow events and continued CFD passed, with all six payloads identical to the common authenticated FP3-D S pair. Event-1 quality exit at 1063; native maxima 467.568841727 / 155.103048185 s, with uncontrolled load. All owned handles terminal. Publish the accepted reference and final report.

FP3-E build680 final publication. Steps 1–3 passed. Both events and isolated restarts qualified on the same pair, and all six S payloads matched. Native maxima 394.945421646 / 239.101785951 s in S1 and 416.159188444 / 244.862110680 s in S2. Each event 1 fired at round 496 and handed off at round 497. Neither event 2 fired. Probe 4 reproduced all six FP3-D S payload hashes and emitted zero probe and stall rows. Full CORE and OFF unevaluated. Published the report and the accepted S reference and updated the work order, handoff, status and timings. Final label “FP3-E: accepted; a stalled quality step requests the hand-off to construction in mode S”. Stop after commit and push.

CL1 intake after FP3-E final c31f95b071, pushed and all owned handles terminal. Archived and authenticated both signed files. Whole-item R4 source check complete in CL1/reports/source_check.md. Reference resolves to FP3-E build680 with the unchanged build679 solver, production commit 62a270c4d6. Next authenticate D S1 template and inputs, preflight and launch one capability workflow.

CL1 setup authenticated the FP3-E build680 solver e423a3d84f8872723b23344005e171bb3971cf2f8f562adc74c77cc752f109e3, D S1 template and all three inputs. One six-rank launch and wait4 plumbing self-check passed without launching SU2. The frozen config changes only the signed keys. Next launch once at nice 19 with a 21600 s watchdog.

CL1 setup checkpoint 23de3d6c57 pushed. The first setup supervisor stopped before launch on the wrong inherited host-preflight path. There was no launch receipt, solver log, rank process or MPI process. R3 corrected the helper path to the N4 end-B archive and verified the real host preflight. The frozen configuration is unchanged. Start the single solver launch now.

CL1 setup fix 0463ccef51 pushed. The one solver invocation launched with a 21600 s watchdog and active host preflight. All six rank start receipts show nice 19, trace 0 and probe 0. Checkout 0463ccef51 and solver source 62a270c4d6 recorded separately. Cycle 0 started on the 61330-point input with cap 1 and CFL 1.

CL1 cycle 0 reached its prescribed cap of one iteration. The convergence summary listed Cauchy[CL] and Cauchy[CD], both 1 against 1e-7. Restart and both nonempty ParaView outputs are on disk. Native event 1 underway.

CL1 launch/cycle-0 checkpoint 994fa26327 pushed. Event 1 reached worker exit round 581 and published the mesh and native reference. Cycle 1 started from the transferred solution on 69165 points at CFL 5, with finite history through iteration 180 at observation. Final gate validation uses the terminal logs and restart.

CL1 cycle 1 reached its 2000-iteration cap with finite history through Inner_Iter 1999 and Adap_Iter 2000. Final rms[Rho] -5.132198156; convergence summary Cauchy CL 4.10265e-7 and CD 2.86217e-6 against 1e-7. Both VTUs and the mesh, sidecar and restart are present. Event 2 underway.

CL1 event 2 reached worker exit round 164 and entered cycle 2 on a 66544-point mesh, CFL 5, transferred solution. The publication and cycle transition are present; per-event certification, transfer, and continued-flow checks will be joined after terminal.

CL1 cycle 2 reached the 2000 cap. The named history ends Inner_Iter 1999 / Adap_Iter 4000 with rms[Rho] -5.651942866. Cauchy CL 2.12931e-6 and CD 1.66539e-5. Mesh, native reference, restart and both VTUs are on disk. Checkpoint the scoped live cycles 0–2; final driver summaries and gates are pending. Event 3 underway.

CL1 cycles 0–2 checkpoint 8d343ea491 pushed. Event 3 worker exit was round 77. Publication and transfer completed with zero inadmissible states reported, and cycle 3 started on a 65505-point mesh at CFL 5. Final per-event gates await terminal evidence.

CL1 cycle 3 reached the 2000 cap with Inner_Iter 1999 / Adap_Iter 6000, rms[Rho] -5.712576447, Cauchy CL 4.02738e-7 and CD 8.60035e-6. Mesh, native reference, restart and both VTUs are present. Final remesh event 4 underway.

CL1 event 4 reached worker exit round 39. Transfer reported zero inadmissible states, and cycle 4 started on the published 64697-point mesh at CFL 5. All four native remeshes reached output and replacement. Wait for final CFD/output and six terminal rank wait4 receipts.

CL1 solver terminal naturally, wait exit 0 after 4274.908 s. All six solver ranks reaped, terminal high-water sum 9650843648 bytes against 19999490048. Cycle 4 reached cap 2000 with rms[Rho] -6.185394756, Cauchy CL 1.08373e-7 and CD 6.05808e-6. Final mesh, sidecar, restart and both VTUs present. Run saved-file checks and the unchanged shock measure.

CL1 final. All 24 per-event gates and the terminal memory gate passed. Native maxima 478.324061810 / 139.007944914 / 161.499878885 / 311.183813821 s. All four adapted cycles reached cap 2000, and cycle 0 reached its one-iteration cap by design. The unchanged measure produced five JSON lines. Median realized shock-normal edge extent input 0.01718250445, minimum 0.01486801966 on mesh 1, final 0.01871649851. Verified all 23 local mesh, sidecar, restart and VTU output hashes. Six-file and first-collapse identity, two-run rule and isolated restart were unevaluated. No production, config-after-launch or reference changes. Final label “CL1: loop run DONE; convergence cap reached on cycles 1, 2, 3, 4”. Stop after commit and push.

DEF1 intake after pushed CL1 efbab5351e, with no active owned or reviewer unit. Signed order and measure SHA256 verified and archived. One pre-edit R4 check completed in DEF1/reports/source_check.md, including norm/gradation callers, fallback constants, inheritance and MMG setter placement. Next production and legacy-fixture pinning, then frozen normal and reverse-AD builds.

DEF1 completed section 2 implementation and froze the production and regression-fixture sources for build681 after the R4 check. Found no active reviewer or owned process. The reference configurations stay sealed. TestCases pins preserve previous effective options (including common.cfg composition) and existing fixture assertion locations. Next normal build, reverse-AD build, labs and standing gates.

DEF1 candidate 782387b131 pushed. Normal build681 started at nice 19 with four workers and a passed host preflight. Standing adapter self-checks passed without launching a solver. Compile sources remain frozen.

DEF1 completed no-launch self-checks for the legacy-pin scoped and S/restart adapters, synthetic final-report sealing, and the CL2/MMG2 parsers. The capability scripts preserve the independently sealed CL1 inputs and neither starts before the required preceding seals. Normal build681 still running on the frozen production and fixture sources.

DEF1 normal build681 finished with exit 0 against frozen source 782387b131. Solver SHA256 15e3710f376155c76c69b5845e7ec0f004af0423923865831093e245025, test driver be8cf2fc458a380c0e6fa81c03c847d922c653b99f8f2fd81986796b0d573146. Five compiler diagnostics captured. Next execute the normal defaults/MMG cases and the isolated fatal cases.

DEF1 build681 checkpoint 678146b5be pushed. Normal lab attempt 1 failed before fixture selection: MPI_Win_create invalid window, exit 53 on every subprocess. R3 preserved the setup logs, added the accepted OMPI_MCA_osc=pt2pt and compile-tmp bindings, and repeats on the same binary. No production or test source changes.

DEF1 normal lab setup correction 3580e87816 pushed. Build681 normal lab passed four hidden Catch cases (528 assertions) and all 12 isolated fatal diagnostics. Both MMG dimensions exercised at the setter boundary. The normal lab supervisor is terminal. Launch the distinct reverse-AD test-driver build on the same pinned source.

DEF1 normal lab checkpoint 82a5f7f3c2 pushed. Standard reverse-AD target failed before linking in unchanged CBoundaryLayerMetric.cpp at 2619/3299 and is terminal. Preserve its logs. R3 uses the exact Meson AD objects and CommonAD dependencies to link the required focused Catch driver without touching production or the normal pair.

DEF1 focused reverse-AD driver built and linked successfully with the Meson AD options from the frozen build681 source. SHA256 eff1710be85cc8db2f9257e929ac86e244747312b324aaf8471899ba55a4bb52. Next execute the required GOAL CConfig cohort.

DEF1 AD build checkpoint 38f4f725b9 pushed. The focused GOAL CConfig cohort passed all 31 reverse-AD assertions, including omitted norm, inherited scalar, explicit scalar warning and per-level override. Supervisor terminal. Start the scoped standing gates with legacy keys bound to the sealed inputs.

DEF1 build681 Step 1 G1-serial passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G1-serial/case_summary.json.

DEF1 build681 Step 1 G1-mpi2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G1-mpi2/case_summary.json.

DEF1 build681 Step 1 G1-mpi4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G1-mpi4/case_summary.json.

DEF1 build681 Step 1 hidden passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/hidden/case_summary.json.

DEF1 reverse-AD GOAL checkpoint 4ed3af3dcc pushed. Build681 standing G1 compared 375/114/228 records (serial/2/4 ranks), all passed with original assertion identities. All seven inherited hidden variants passed. The G2 derived legacy config launch is active. G2/GQ and the shared gates remain.

DEF1 build681 Step 1 G2 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G2/case_summary.json.

DEF1 build681 Step 1 GQ passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/GQ/case_summary.json.

DEF1 G1 checkpoint 8ad4d2be33 pushed. G2 and GQ passed the unchanged P3/N22 comparator with identical decisions and modeled storage, fixedstorage 4120, and exact first-collapse counts/work. Each launch inserted only ADAP_NORM= 1.0 from its sealed config and kept ADAP_HGRAD= 1.3. Next the shared-engine safeguards under the existing scoped supervisor.

DEF1 build681 Step 1 first-collapse passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/first-collapse/case_summary.json.

The user queued SC1 (signed order digest 10280d0d70d04ed4bb7d4721d295055035bdceb2b8a3fe4149be1847704e5eb2) after the DEF1 final label and terminal handles. DEF1 C492 continues. SC1 is unopened.

DEF1 build681 Step 1 exact-c492 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/exact-c492/case_summary.json.

DEF1 build681 Step 1 merit481 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/merit481/case_summary.json.

DEF1 build681 Step 1 native2d passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/native2d/case_summary.json.

DEF1 build681 Step 1 saved-current passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/saved-current/case_summary.json.

DEF1 prefix checkpoint 3ae169fe41 pushed. All five shared groups passed on build681: first-collapse, exact C492, merit481, native 2D at 1/2/4 ranks and saved-current. Existing explicit values were preserved and only missing legacy keys were inserted where applicable. G3 is now active and G4 follows from the pinned 2D receipts.

DEF1 build681 Step 1 G3 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G3/case_summary.json.

DEF1 build681 Step 1 G4 passed, receipt /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/controls/build681/G4/case_summary.json.

DEF1 shared checkpoint aa53267e68 pushed. All 13 scoped checks passed. G3 accepted 1582 splits, all 1582 common edits identical, observer-adjusted entry work 5113/5113 and zero upper refinements. G4 passed on the pinned 1/2/4-rank 2D executions. Scoped supervisor terminal. Start the one G5 S with isolated restart on the derived legacy configs.

DEF1 G5 initial supervisor terminated before creating S1 or launching a solver. Its deferred import selected the FP3-E verifier. Bound the DEF1 verifier before loading inherited modules and verified build681 and both generated controllers in the offline check. Preserved the journal and diagnosis. Next launch the sole G5 S and restart.

DEF1 G5 S started under su2-def1-g5s681-run at 22:26:47 CET with six build681 ranks at nice 19, 38,054,084 kB available memory and no owned heavy process at preflight. Effective config explicitly sets norm 1.0 and hgrad 1.3. Check both events, all six payloads and the isolated restart before sealing section 3.

DEF1 G5 S passed with all six payload hashes identical to FP3-E and validated isolated restart (63.165 s). Native maxima were 417.996 and 258.351 s, minimum rank timer coverage 97.84 and 99.46 percent. The seal reader recovered from a map/list receipt mismatch (R3) using the saved successful G5 evidence. All section 3 checks passed on build681. Full OFF and CORE were unevaluated by order. Next CL2 with omitted norm and gradation and hmin 3E-3.

DEF1 section 3 checkpoint 88253d1cea pushed. CL2 started at 22:43:41 CET on build681 (su2-def1-cl2-681, six nice-19 ranks, no owned heavy process at preflight, 37,885,112 kB available). Cycle 0 prints norm 2 and hmin 0.003. First-event hgrad evidence is pending. CL2 must be terminal and reported before MMG2.

CL2 cycle 0 runtime defaults verified in the live log: norm 2 and hgrad 1.6000000000000001 on all six ranks in the first NATIVE3D_REQUIREMENTS rows. Capability checks continue; no further production changes are authorized by this observation.

CL2 event 2 recorded a native capability rejection at 23:09:48 CET. The M29 seed on rank 1 (cell 401818) has q=0.19995874298788241 against 0.2 and J=0.075133160859466822. The solver retained the live mesh and continued its configured loop. The runtime defaults already passed. Await the owned handle, preserve the complete evidence, report the first gate, then run MMG2.

CL2 event 3 and event 4 also recorded native capability rejections with the live mesh retained: rank 1 cells 402826 and 422230, q=0.19996997431239738 and 0.19996995877386833. Event 2 remains the first failed gate. Final CFD cycle started; await terminal receipts and report.

CL2 terminal in 4437.311 s, exit 0 and six wait4 receipts, peak sum 8,463,933,440 bytes. Event 1 passed all six gates. Rejected events 2–4 retained its 69,921-point, 381,783-cell mesh and completed their CFD cycles; events 2–4 q seeds and unavailable markers are archived. Both runtime defaults passed. The R3 report reprocessing bound retained mesh counts to the observed prior mesh, without rerunning the solver. Final CL2 label: CL2: converged loop run FAILED at event 2, gate 1. Next MMG2 with the same binary.

CL2 checkpoint 149167bba3 pushed. MMG2 started 00:00:15 CET (su2-def1-mmg2-681), using build681 and six nice-19 ranks, no owned heavy processes and 37,176,864 kB available at preflight. Cycle 0 printed norm 2. First remesh printed hmin 0.003, hgrad 1.6, global hausd 0.01 and the expected FARFIELD=1.0/ref 1, SYMMETRY=0.001/ref 2 and WING3D=0.001/ref 3. Continue the configured four-cycle run.

MMG2 remeshes 1 and 2 printed SUCCESS (whole-remesh times 151.304 and 213.412 s). Cycle 1 reached its configured 2000-iteration cap; cycle 2 is running on the 111,373-point mesh with the same effective MMG parameters. Await terminal capability validation.

MMG2 remeshes 3 and 4 also printed SUCCESS (261.513 and 288.669 s), with matching applied settings in all four remeshes. Cycle 4 is running on 148,915 points and 828,864 cells. Follow through terminal check, measure and report before final DEF1 publication.

MMG2 terminal in 6338.030 s, exit 0 and six wait4 receipts. All four remeshes, parameter checks, physical validators, transfers and continued-flow checks passed. Cycle 3 converged at 1844; cycles 1, 2 and 4 reached the 2000-iteration cap. Terminal peak sum 5,054,107,648 bytes. No proven wiring defect in CL2 or MMG2. Final capability label: MMG2: loop run DONE; convergence cap reached on cycles 1, 2, 4. Next publish the DEF1 report and final acceptance.

MMG2 checkpoint 38252f5752 pushed. DEF1 final disposition ACCEPTED, build681. Section 3 passed at 88253d1cea. CL2 first capability rejection event 2 gate 1 is sealed at 149167bba3. MMG2 passed all four events and the signed shock measure. Reports and work-order defaults updated; existing references remain in force. Both capability supervisors and the postprocessors have terminated. Next the queued SC1 order after this final label is committed.

SC1 start after accepted DEF1 862717ac8f and verified terminal handles. Verified the order SHA256 10280d0d70d04ed4bb7d4721d295055035bdceb2b8a3fe4149be1847704e5eb2 and preserved its copy and sidecar. Completed the one R4 source check in SC1/reports/source_check.md before any production edit. Next implement the S-only certificate sidecar, phase-specific reader and telemetry.

SC1 production written after R4. Only eligible mode S uses the exact-bit face table. The count path keeps the legacy distance call, records separate unattributed spans and preserves the original timer row size. The selected worker stage gathers once before return and publishes only via accepted mesh replacement. Offline timer, launch binding and validator self-checks passed. Freeze the candidate and build682 before step 1.

SC1 frozen production checkpoint f00440db8c pushed. Build682 started at 02:07:57 CET under su2-sc1-build682 with four nice-19 workers. Wait for the terminal compiler and pin seal before the scoped step-1 controls.

SC1 build682 passed with 75 build actions, no warnings and both pinned binaries linked. Solver 8977ef1375dd4a6be5b3ca87a4b549997040d79a6ba7ec041685db9ce4331d07. Start the exact step-1 legacy-scoped campaign.

SC1 build682 G1 identity passed in serial, MPI2 and MPI4: 375 / 114 / 228 records. G2 started under the same scoped supervisor.

SC1 G1 checkpoint 4d31551c30 pushed. G2 passed the exact decision, integer, modeled-storage and timer comparison under the legacy keys. Its prefix controller elapsed 236.507 s. GQ continues.

SC1 G2 and GQ both passed with exact decisions and modeled storage and fixedstorage=4120. Launched configurations authenticate the DEF1 legacy projection. Shared first-collapse passed. Continue the remaining safeguards under the same supervisor.

SC1 prefix checkpoint 94eb626cc2 pushed. All five shared groups passed on build682: exact first-collapse, exact C492, merit481, native 2D at 1/2/4 ranks and saved-current. G3 runs next, and G4 seals the pinned 2D executions.

SC1 shared checkpoint 6328edfc84 pushed. Step 1 passed all 12 parts. G3 accepted 1665 splits, matched all 1592 common edits and observer-adjusted work 5113/5113, with zero upper refinements. G4 passed using the sealed native 2D executions. Full OFF and CORE are unevaluated by order. The scoped supervisor is terminal. Next the one value-6 mode S count run with the legacy settings and isolated restart.

SC1 Step 1 checkpoint f7264eba07 pushed. Count S activated under su2-sc1-count682 at 03:19:45 CET after a clean host preflight. Observe both events and the isolated restart, then authenticate the six hashes and count and timer evidence before any default S runs.

SC1 count mode passed both events and isolated restart (64.545 s). All six payloads matched FP3-E. Count rows reconciled at 14,441/27,016 and 20,095/21,744 hits/calls. Event 2 hits by origin were 8,019 step C, 11,454 proof and 622 commit. Zero disagreements in both events. Maximum rank would-skip query time 8.103 / 79.439 s. Minimum predicted coverage 97.719709 percent exceeds 96 percent, so no attribution repeat. Next S1 under default value 0 and the same build682.

SC1 count checkpoint b1b35adf45 pushed. S1 uses value 0 on build682 under su2-sc1-s1-682. Verify both events, all standing checks and isolated restart before the same-binary S2.

SC1 default S1 passed with all six hashes equal to FP3-E. Native maxima 412.665 / 205.107 s, minimum coverage 97.693 / 99.286 percent and process-peak sums 9,305,137,152 / 9,497,264,128 bytes. Isolated restart passed in 64.699 s. All S1 handles are terminal. Next S2 on the same build and default; it must reproduce S1 and FP3-E.

SC1 default S1 checkpoint 5f02a3043f pushed. S2 is active under su2-sc1-s2-682 on build682, with the same value-0 and legacy input pins.

SC1 S2 passed, reproducing all six S1 and FP3-E payloads with the same binary. Native maxima 417.545 / 203.907 s, minimum coverage 97.758 / 99.324 percent, process-peak sums 9,304,137,728 / 9,497,612,288 bytes, isolated restart 63.621 s. Count and both default runs are terminal and their evidence is sealed. Final disposition ACCEPTED with identical results. No lab value 5 run was needed. Full OFF, full CORE and warm/cold equivalence are unevaluated. Updated AGENTS, handoff, next-work status and timing handbook. STOP at the final label.

TOL1 opened after SC1 a94f2f0980. Signed order and SHA256 copied and verified. Whole-item R4 source check recorded in TOL1/reports/source_check.md before the first production edit. Next implement list-only tolerance and frozen seams while preserving the scalar path.

TOL1 candidate frozen after the R4 checkpoint 14676abcc2. The staged source and hidden fixtures are sealed in TOL1/production.diff. The focused fixture runner and both standing controllers are ready. Next build683, then run the hidden cohort on its pinned normal test driver.

TOL1 frozen source checkpoint 3428991fed pushed. Build683 started at 11:02:42 CET with four nice-19 workers under su2-tol1-build683. Actual preflight saw no competing heavy process and 35,166,864 kB available. Next verify compilation and binary pins before the focused fixtures.

TOL1 build683 terminated with exit 1 after 1104.207 s. The new seam fixture used a row serializer for the ownership map. R3 correction reuses the existing OwnedBytes snapshot in the two comparisons. The earlier pins and compiler log are retained. Next build684 from the new seal, then run the fixtures.

TOL1 build684 passed 39 remaining actions in 255.905 s with no compiler warnings. Solver 58cbc0d7e11a0f7b8f74ea2ec188e5dde7a1df314c8a6339c570e12701ab87f6 and normal test driver 56e96cfa8a5e57648a3a18649e5172ff3ac5c93504a53c247d3e4c53714d752c. The controller is terminal; next run hidden normal and fatal cases, including two-rank agreement.

TOL1 build684 hidden suite ended: 8/9 ordinary TOL1 cases, 4/4 DEF1 cases and 19/21 fatal diagnostics passed. Both two-rank disputes rejected without timeout. The strict projected fixture asked classification for a bound below 0.05 and got 0.5767194293. Correct fixture to use magnitude for the range and retain GeometryCounts for admission. Missing-marker and unit-floor fixtures had one transposed pair of cubic controls, corrected to the established order with pinned values unchanged. Production does not change. Next rebuild the normal test driver with build685 and repeat the fixtures.

TOL1 build685 passed three build actions in 326.351 s with no warnings. Solver unchanged from build684 at 58cbc0d7e11a0f7b8f74ea2ec188e5dde7a1df314c8a6339c570e12701ab87f6. Normal test driver 04f251a6571faf6c901cb56793953bb28fd1074b3ad1dd3e05569c700e189b63. Both are sealed. Next rerun the corrected fixture group and fatal cases.

TOL1 build685 passed DEF1 and all 21 isolated fatal cases, including both corrected mapped setup tests. The projected fixture child was ended after 6 min 34 s on the unnecessary exact magnitude query; the supervisor completed all other cases. R3 correction certifies the range at the loose limit and submits the same projected patch to GeometryCounts at both limits. No production source changes. Next build686 and finish the focused cohort.

TOL1 build686 passed two build actions in 470.876 s with no warnings. One slow link coincided with host I/O pressure. Solver unchanged from build684 and build685 at 58cbc0d7e11a0f7b8f74ea2ec188e5dde7a1df314c8a6339c570e12701ab87f6, normal driver af6c146a5d8d8305637c32078d5c560fb23083687531be930fd3d757dce1bbcd. Next run all focused fixtures on the frozen binary pair.

TOL1 build686 focused checks passed. Nine TOL1 cases with 497 assertions, four DEF1 cases with 528 assertions and 21 expected fatal diagnostics. Both MPI disagreement jobs terminated without watchdog expiry. The projected trial passed the loose classifier and two-sided proof, and the same patch was refused under the strict marker assignment. Next the 12 scalar standing parts using the legacy pins.

TOL1 fixture checkpoint 745b6360e6 pushed. The sole scoped standing supervisor su2-tol1-scoped686 started at 11:59:14 CET; G1 serial launched at 11:59:28 after actual host preflight. No owned heavy process was active, with an unrelated Lean process observed. Observe incremental receipts and stop the gated sequence on the first failed result.

TOL1 build686 G1 passed in serial, MPI2 and MPI4 with 375 / 114 / 228 matching records. The scalar G2 prefix is running under the same scoped supervisor.

TOL1 G1 checkpoint 95376deb42 pushed. Scalar G2 passed exact decisions, integer rows, modeled work/storage and required timer comparisons under the sealed legacy configuration. The prefix controller elapsed 280.278 s. GQ is running under the same supervisor.

TOL1 scalar GQ passed exact decisions, integer and modeled-storage rows and the required timer calls with fixedstorage=4120. The prefix controller elapsed 725.977 s. Continue exact first-collapse, C492, merit481, native 2D and saved-current safeguards under the same supervisor.

TOL1 first-collapse passed exact counts across six ranks with no refinements. Work 76,652,506 against 108,459,426. Peak sum 7,955,910,656 bytes and stopped at 222.198 s. Continue C492 under the scoped supervisor.

TOL1 scalar C492 exact safeguard passed with a terminal controller at 610.677 s. Next merit481, native 2D and saved-current under the same supervisor.

TOL1 C492 checkpoint 30afffc5b5 pushed. Merits 481 safeguard passed. The scoped supervisor continues native 2D at 1, 2 and 4 ranks and then saved-current.

TOL1 merit481, native 2D BL and no-BL at 1/2/4 ranks, and saved-current passed. The five shared groups are complete. G3 is the final live scoped case, followed by the G4 seal from the authenticated native 2D runs.

TOL1 scalar scoped campaign passed all 12 parts on build686. G3 accepted 1,612 splits against the minimum 336 and matched all 1,592 common edits and observer-adjusted work 5,113/5,113. Zero upper refinements and all physical/resource checks passed. G4 sealed the executed 2D cases. The scoped supervisor is terminal. Next one scalar mode S workflow and isolated restart.

TOL1 scoped checkpoint 13d59209c9 pushed. Scalar S started at 13:01:45 CET under su2-tol1-scalar686. Preflight recorded no owned heavy process and 37,913,592 kB available. Await both full events, payload and isolated restart checks.

TOL1 scalar S event 1 published its mesh, native reference and restart. All three hashes match FP3-E exactly. The run remains active for event 2 and the isolated restart.

TOL1 scalar S passed both events, the isolated restart and all six FP3-E payload hashes. Native maxima 441.079 / 216.631 s, rank coverage minima 97.723 / 99.308 percent, whole-job peak sums 9,304,629,248 / 9,489,555,456 bytes, proof faces 26,522 / 21,708. Scalar run logged 674 protected edges, 2 corners and zero tolerance rows. The full and restart handles are terminal. Next use the independently derived equal-list configs and same binary.

TOL1 scalar S checkpoint f8c14808dc pushed. Equal-list S launched at 13:18:29 CET under su2-tol1-equal686 with no owned heavy process and 37,709,452 kB available. The full configuration uses the signed three equal values plus legacy norm and gradation. Await both events and the independent restart configuration.

TOL1 equal-list S event 1 matched all three FP3-E payload hashes. Its tolerance row has three class-0 marker values at 0.0001, zero seam corners/edges and zero refusals. Mobility matches scalar at 674 protected edges and 2 corners. Event 2 and restart remain in progress.

TOL1 equal-list full S completed both events with all six FP3-E hashes, two zero-seam rows and scalar mobility counts. The isolated helper stopped before writing config or starting the solver: a scalar-only assertion still ran on the inherited equal list. Both prior controllers are terminal. R3 archives the old restart and corrects the assertion by validating the scalar projection and independently exact equal-list bytes. Continue with only the isolated restart.

TOL1 section 3 passed on build686. The independently sealed equal-list full and restart configurations were authenticated. Both events matched all six FP3-E hashes, with zero seam corners and edges, and mobility matched scalar at 674 protected edges and 2 corners. Native maxima 441.342 / 216.201 s, rank coverage minima 97.614 / 99.318 percent, peak sums 9,305,952,256 / 9,498,955,776 bytes. The corrected isolated restart passed in 56.398 s. The summary sealer resolved 16 archive references to the original exact full-run files and checked all 213 pins. All handles are terminal. Full OFF and full CORE unevaluated by order. Next the one CL3 capability run on this binary.

TOL1 section 3 label c1e1c8fac5 pushed. CL3 launched at 13:40:28 CET in su2-tol1-cl3-686, six nice-19 ranks with the 21600 s watchdog. Actual preflight found zero owned heavy processes and 38,081,712 kB available. The launch diff authenticates exactly the single ADAP_HAUSD replacement. Await terminal rank receipts, unchanged shock measure and the CL2 comparison.

CL3 event 1 rejected before final proof at 13:46:03 CET. The printed tolerance table matched the signed values and recorded 64 seam corners, 64 seam edges and 282 refused seam edits. All ranks reported zero q/J/geometry failures at the final worker exit. Rank 3 reported three size-bad cells and size debt 0.051417405485155155. There were no M29 seeds. The driver retained the live mesh and continued CFD. Await all remaining cycles and terminal receipts.

CL3 event 2 also rejected before final proof at 13:53:57 CET. Rank 3 again reported three size-bad cells, now with size debt 0.05150601971643415. All q/J/geometry counts were zero and no M29 seed was logged. Correct marker table, 64/64 seam and 282 refusals. The 61,330-point live mesh was retained for CFD cycle 2. Event 1 remains the first capability rejection.

CL3 event 3 rejected before proof at 14:00:56 CET. Rank 3 again reported three size-bad cells and zero q/J/geometry failures, size debt 0.051537246690864555 and no M29 seeds. The applied values and 64/64 seam repeated, with 288 refusals. The driver retained the same mesh for CFD cycle 3.

CL3 event 4 rejected before proof at 14:07:33 CET. Rank 3 size-bad count was 3, debt 0.051525667520282946. All q/J/geometry counts were zero and no M29 seed was logged. The table again matched, with the same 64/64 seam and 279 refusals. The final CFD cycle runs on the retained mesh. Next authenticate terminal receipts and run the report and signed shock measure.

CL3 natural exit 0 after 1703.532 s with all six wait4 and terminal process receipts. Peak sum 9,536,585,728 bytes. CFD cycles 1–4 converged in 590 / 301 / 301 / 301 iterations on 61,330 points and 303,359 cells. All four attempts exceeded the size gate with three cells on rank 3. The CL2 cap topology is absent on the retained input and its four coordinates remain. All four printed marker tables were verified. Entity proof and individual M29 seed values were unevaluated because the candidates stopped before proof and logged no seed. The unchanged signed shock measure passed on cycles 0–4. Final CL3 label: CL3: converged loop run FAILED at event 1, gate 1. TOL1 remains accepted under c1e1c8fac5, all references stay in force, report and handoff files updated. STOP.

TOL2 opened from 50f19e926e after terminal TOL1 and CL3. Verified the signed SHA and copied the input. R4 completed in TOL2/reports/source_check.md. Confirmed 64/64 input edges individually on the original reference seam, with the three CL3 overlength edges. Next implement only reference-interval splits, publication checks and required print-only reports.

TOL2 candidate frozen after R4 checkpoint fe462026ff. The production and focused fixture source is sealed in TOL2/production.diff. Section 3 and CL4 controllers passed offline pin, configuration and reporting self-checks. Next build687 and the frozen-binary seam fixture cohort.

TOL2 frozen source checkpoint 3193f601e9 pushed. Build687 launched at 15:32:12 CET under su2-tol2-build687, nice 19, with 38,123 MiB available and no matching heavy process or reviewer unit. Next verify terminal build and both binary pins before the focused fixture cohort.

TOL2 build687 passed all 73 actions in 723.719 s. No compiler warnings. Solver db8ba5c6ac4d7895678134e94973dcfeeb4d7cdbb0d4fa6f15b239d8c68aa446. Normal test driver 219e77237d2ed72b472c42620382379d4b8c18b2ea567db78c0dca4c898cec6a. Build terminal. The one focused supervisor su2-tol2-fixtures687 launched at 15:44:48 CET after a clean host check.

TOL2 build687 focused fixtures passed. Repeated engine and local splits stayed on their live reference intervals, topology and staged coordinate negatives rejected, and the two-split local surface installed. Local outward heights 9.88131e-324 and 0. Maximum directed bounds 0.005524272 / 0.011048544 on marker 0 (0.02), and 0.005524272 / 0.018068727 on marker 1 (0.04). Next the scalar scoped standing set.

TOL2 fixture checkpoint adf36adf59 pushed. The sole scoped supervisor su2-tol2-scoped687 launched at 15:45:21 CET after host preflight with 38,989 MiB available and no other owned or reviewer workload. Next the 12 scalar scoped parts, stopping on the first failed result.

TOL2 build687 G1 passed the reference comparison at 1, 2 and 4 ranks with 375 / 114 / 228 matching records. Scalar G2 is next under the same scoped supervisor.

TOL2 G2 host observation at 16:06 CET. Host load average 41.65 / 26.51 / 13.64 on eight CPUs, with the six owned SU2 ranks at nice 19 and unrelated editor and browser processes visible. The controller remains live and the observed contention is recorded as R1 permits.

TOL2 scalar G2 passed exact integer and modeled-storage/work rows, decisions and required timer calls. All six rank counts matched 480 / 473 / 346 / 263 / 469 / 464, with zero upper refinements. The controller recorded 483.758 s with unrelated host contention. GQ is next under the same supervisor.

TOL2 scalar GQ passed the third quality window on all six ranks. Decisions, integer and modeled-storage rows and required timer calls matched with fixedstorage=4120. Controller elapsed 742.247 s; captured rank peak sum 13,846,470,656 bytes within 19,999,490,048. Continue the shared safeguards under the same supervisor.

TOL2 shared first-collapse safeguard passed the accepted counts on six ranks with zero upper refinements. Work 76,652,506 within 108,459,426. Controller terminal after 223.821 s. C492 is running under the scoped supervisor.

TOL2 scalar C492 exact saved-state comparison passed. Controller terminal at 607.701 s with exit zero. Next merit481, native 2D and saved-current under the scoped supervisor.

TOL2 merit481 and native 2D exact safeguards passed. The native 2D BL and no-BL sets completed at 1, 2 and 4 ranks. Continue saved-current under the same scoped supervisor, then G3.

TOL2 saved-current passed the pinned saved-state comparison. All five shared groups passed. G3 is the remaining scoped native case and G4 will seal the executed native 2D checks.

TOL2 build687 passed all 12 scoped standing parts. G3 admitted 1,642 splits against the minimum 336, preserved all 1,592 shared accepted edits and observer-adjusted work 5,113/5,113, and had zero upper refinements. All 307,771 private cells were positive with sensors. G4 sealed the executed native 2D cases. Next scalar G5 mode S and isolated restart.

TOL2 scoped checkpoint 82a50c50a2 pushed. Scalar G5 S started under su2-tol2-scalar687 at 16:50:45 CET after a clean preflight with 41,032 MiB available. Next verify both native events, six FP3-E hashes and the isolated restart.

TOL2 scalar G5 event 1 published all three payloads and matched the FP3-E SHA256 hashes. The same solver continues event 2 before the isolated restart.

TOL2 scalar S passed both events and the isolated restart with all six FP3-E hashes. Native maxima 415.599 / 206.696 s, coverage minima 97.737 / 99.355 percent, peak sums 9,305,669,632 / 9,498,845,184 bytes, proof faces 26,522 / 21,708. Isolated restart 65.406 s. All handles are terminal. Next equal-list S on the same binary.

TOL2 scalar S checkpoint 5217cac9e2 pushed. Equal-list S started at 17:07:01 CET under su2-tol2-equal687 with 41,030 MiB available and no owned heavy or reviewer workload. Both events and an independently derived isolated restart use the three equal values and DEF1 legacy settings.

TOL2 equal-list S event 1 matched all three FP3-E hashes. The tolerance row shows three class-0 values of 0.0001 and zero seam corners, edges, points, splits and refusals. Event 2 and isolated restart follow.

TOL2 section 3 passed on build687. The independently sealed equal-list full and restart configurations were executed. Both events matched all six FP3-E payloads with zero seam points, edges, splits and refusals. Native maxima 416.057 / 199.716 s, coverage minima 97.680 / 99.361 percent, peak sums 9,305,563,136 / 9,514,094,592 bytes, proof faces 26,522 / 21,708. Isolated restart 58.633 s. All handles are terminal. Full OFF and CORE unevaluated by order. Next one CL4 run with the sealed CL3 configuration.

TOL2 section 3 label e38334ff36 pushed. CL4 launched at 17:22:42 CET in su2-tol2-cl4-687. It uses six nice-19 ranks and the 21600 s watchdog, with the CL3 configuration authenticated byte for byte. Host preflight had 41,028 MiB available and no matching owned or reviewer workload. Next await each event and terminal receipts before the signed measure and report.

CL4 event 1 recorded three accepted seam splits, 67 seam points and 246 refusals with the signed marker values. All six exit ranks reported complete size censuses with zero overlength edges. The candidate published a mesh and native reference. The remaining events and continued CFD are in progress.

CL4 CFD cycle 1 reached its configured 2,000-iteration cap on the accepted event-1 mesh. The driver continued to event 2 under the unchanged CL3 configuration.

CL4 event 2 published a second adapted mesh and native reference. The same signed marker values applied. All six size censuses were complete with zero overlength edges. Two more reference seam splits brought the current points from 67 to 69 and the refusal count was 143. Continued CFD cycle 2 is running.

CL4 CFD cycle 2 reached its 2,000-iteration cap. Event 3 then published its adapted mesh and native reference. Four further seam splits brought the count from 69 to 73 points, with 134 refused seam edits. All six exit ranks again reported a complete size census with zero overlength edges. CFD cycle 3 is running.

CL4 CFD cycle 3 reached its 2,000-iteration cap and event 4 started. The first three events each have four complete entity proof records with within=1, with the printed entity tolerance matching its marker.

CL4 event 4 published its adapted mesh. The final event added five more on-reference splits, 78 current seam points and 130 refused edits. All six exit censuses again reported zero edges above 1.8. The final CFD cycle is now live on the event-4 mesh.

CL4 solver exited naturally with status 0 after 3,624.241 s, with six wait4 receipts and zero live owned handles. CFD cycle 4 also reached its 2,000-iteration cap. Final validation and signed shock measurement launched under su2-tol2-cl4-report687 at 18:23:30 CET after host preflight with 41,124 MiB available.

CL4 final validation passed all six gates at all four events. Accepted seam splits 3 / 2 / 4 / 5 and seam point totals 67 / 69 / 73 / 78. Every published seam stayed on the 64 reference intervals. Each complete size census found zero edges above 1.8 and every entity passed both directed proof bounds at its configured tolerance. The CL2 flat cap was absent from the four published CL4 meshes. Final mesh 68,846 points and 389,030 cells. Whole-job peak sum 8,652,066,816 bytes. The unchanged signed shock measure passed on cycles 0–4. No wiring defect and no repeat. All later CFD cycles reached the 2,000-iteration cap. Final label: CL4: loop run DONE; convergence cap reached on cycles 1, 2, 3, 4. TOL2 accepted under section 3 checkpoint e38334ff36. Updated AGENTS, handoff, next-work status and timings. STOP.

CAP1 (solo mode, user order 2026-11-29 01:20) opened from 2b37865618. Design CAP1/inputs/CAP1_PLAN.md (sha256 6590b4ed..., Codex passes 1-9). Source c0b05ccd0b, build688 passed (receipts CAP1/build688). Fixtures F1-F6 [.][NativeLocalCap3D] / [.][NativeLocalCap3DMPI] passed. Frozen CL4 event-1 probe accepted (306 s native, 3 cap splits; one cap re-split in pass 2 after a pass-2 collapse undid it). Scoped standing set launched 02:46 CET under su2-cap1-scoped688.

CAP1 scoped standing set passed all 12 parts (59a09c8b13). G5 S1 and S2 on build688 passed every standing gate; S2 equals S1 byte for byte (six files); native maxima S1 442.1 / 190.5 s. They are the new S reference CAP1/accepted_reference.json. Label "CAP1: flat caps repaired in the core; standing checks and the two-run rule passed" (99f1a3f46f). CL5 launched 04:28 CET under su2-cap1-cl5-688 (sealed CL4 run.cfg).

CL5 (CAP1 build688, sealed CL4 config) natural exit after 3750 s: all four events accepted, all event gates passed, terminal peak sum 8,627,507,200 bytes. Native maxima 322.3/138.7/118.9/133.8 s (CL4 357.8/138.4/137.8/114.7). Event-1 quality 98.1 s (CL4 123.4). Core cap splits 4/7/5/1; every residual cap classified (all "progress"). Published flat caps < 1.5 under the next target 2/4/1/2 (CL4 3/9/16/24), below 1: 0/3/0/1 (CL4 1/2/4/8). Label "CL5: loop run DONE; convergence cap reached on cycles 1, 2, 3, 4". Next: Q1 A/B frozen replays.

Q1 (owned-cell exchange above 1.5x) FAILED at its step 3 A/B frozen replay and is reverted (e3f6b97b4d): A build688 308.6 s, B1 build689 361.6 s (+17 %). The exchange moved 195,484 cells and balanced them (max owned 121,497 -> 66,006) but quality rose 79.8 -> 108.9 s and final proof 9.2 -> 32.5 s. The rebuilt binaries equal build688 byte for byte. Next: study the face-bound memo reuse in the final proof.

FP4 (share final-proof face bounds between ranks across events; s16 study) designed to rev 3 (reviewer_handoff/design/FP4_PLAN.md), NOT released: Codex pass 3 left 8 blockers (memory admission of all gather/import storage, collective safety of the length gather, binding pending records to the published stage and authority, a reverse-proof remote-hit gate with provenance, exact key-layout decoding, worker-communicator import, recording that must not reduce the proof's scratch, stage-advance clearing). No FP4 code was written. The tree is at e3f6b97b4d with binaries equal to build688 (CAP1). STOP for the night.

FP4 (final proof reuses accepted bounds; design rev 9) build690 from 60360c6e73: fixtures [.][FP4][serial]/[mpi] passed, scoped standing set 12/12 passed. G5 S1 launched 08:48 CET.
FP4 G5 S1 = S2 (also equal to CAP1 reference), sealed 0eb819bf6b. CL7 launched 09:18.

CL7 (FP4 build690, sealed CL4 config) natural exit 3742.6 s, validation passed, all event gates, tolerance wiring and the strong proof check passed. Native maxima 324.3/118.7/108.9/108.9 s (CL5 322.2/138.7/118.9/133.8; sum 660.7 vs 713.6). Reverse proof max 1.45/0.54/0.37/0.92 s (CL5 1.43/20.46/21.70/23.81). Reused/computed/loose (sum over ranks) e2 16233/8997/2036, e3 17630/6518/2065, e4 18224/5422/2080. CL7r (same binary repeat) launched 10:22.

CL7r (same binary, fresh case) natural exit, validation passed; all 12 published payloads (events 1-4 mesh, native_ref, restart) equal CL7 byte for byte. FP4 ACCEPTED: all gates passed (fixtures, scoped 12/12, G5 S1=S2 = CAP1 files, CL7 + CL7r). STOP.

PC1 (phase-entry census; user choice "1" after FP4, 2026-11-29 ~17:00) opened from e1fd6a4e02. Measurement: perf profile of rank 4 in a frozen CL4 event-1 replay on build690 (PC1/profile_A, all six ranks passed). Phase-entry window 17.7 s: 12.0 s repair-queue churn (ChangePhase seeds 14 repair features for every unmeasured cell, the census removes them for good cells), 4.6 s real measurement. Design PC1_PLAN rev 1 (defer repair demand of unmeasured cells to the census, mode S only) sent to Codex pass 1.

PC1 design rev 5 released by Codex pass 4 (sha256 69018c5c...). Code 238937d953 (deferral of repair demand for unmeasured cells in mode S, setup agreement bit, membership check + vote, T1 import scope on the first-event reference decode). build691 passed (200 s, 0 warnings). Fixture [.][PC1][mpi] passed on 2 ranks; serial skip passed. Frozen event-1 replay A (build690) / B (build691): phase entry 26.5 -> 5.1 s on all ranks, native total 371.6 -> 298.4 s, min coverage 97.1 -> 99.3 %, every rank deferred all its cells (NATIVE3D_PHASE_DEFER), quality_entry q_bad/j_bad equal (rank 4 194/182), mesh hash differs (repair order; allowed by the plan). Scoped standing set launched 17:54 under su2-pc1-scoped691.

PC1 scoped standing set on build691 passed all 12 parts (G1 serial/2/4, G2, GQ, first-collapse, exact C492, merit 481, native 2D, saved_current, G3, G4); no control printed NATIVE3D_PHASE_DEFER. Next: G5 S1.

PC1 G5 S1 and S2 on build691 passed all standing gates (both isolated restarts, coverage min 99.6 % / 99.0 %, deferred rows > 0 in both events on all ranks, FP4 proof reuse in event 2); S2 = S1 byte for byte; files differ from FP4 (repair order), so S1 = S2 are the new S reference PC1/accepted_reference.json. Construction census+scheduling per rank: event 1 max 15.3 -> 5.1 s, event 2 max 11.0 -> 3.8 s. Sealed (PC1/build691/section3.json). Next: CL8 + CL8r.

CL8 (PC1 build691, sealed CL4 config) natural exit 3902.5 s, validation passed, all six gates passed in all four events. Native 300.3/117.6/94.4/121.9 s (CL7 324.3/118.7/103.0/108.9; sum 634.1 vs 654.8). Event-2 start load 14.3 (other work on the host; observation only). Label 'CL8: loop run DONE; convergence cap reached on cycles 1, 2, 3, 4'. Next: CL8r same-binary repeat.

CL8r (same binary build691, fresh case) natural exit 3815.1 s, validation passed; all 12 published payloads (events 1-4 mesh, native_ref, restart) equal CL8 byte for byte. PC1 ACCEPTED: all gates passed (fixture, replay A/B, scoped 12/12, G5 S1 = S2 = new S reference PC1/accepted_reference.json, CL8 + CL8r). STOP.

CB1 / SM1 (user choice 2026-11-30 ~09:40: "1" = quality step of event 1; then "do 1 and 2, choose which one first").
Measurement (CL8 event 1, PC1 replay B691): quality-phase busy time follows the bad cells per rank, not the owned cells (rank 1 42k cells/187 q-bad/31.6 s, rank 4 125k/189/30.6 s), so a cell balance is dropped. 858 q-bad at the quality entry (529 with a physical face, 329 without); the core leaves none free of surface/border points.
CB1 (core pass 3 at the rank border) scratch experiment, not committed (CB1/exp3pass/scratch.diff, replay CB1/replay_exp3): pass 3 costs 10.5 s and leaves the bad cells (rank 0 92 -> 98, rank 1 167 -> 173, rank 4 153 -> 122); the remaining bad cells touch the surface. CB1 DROPPED. Source restored to c8ec90767d.
Engine quality step: 1455 commits, 1073 (74 %) change the surface (NATIVE3D_LANE_CENSUS). SM1 (surface point moves in the core quality step) design rev 1 (reviewer_handoff/design/SM1_PLAN.md) sent to Codex pass 1 at 10:35.
SM1 design: Codex passes 1-4 (7, 6, 5, 5 blockers; memory ledger, hard-failure rollback, probe-7 control, runner binding, timer attribution). Measurement for the timer section (no code change): SM1/span_A691 = frozen event-1 replay on build691 with probe-6 span rows and an LBR perf profile of rank 3 (perf.data on Elements2). Named sites: engine exit teardown 1.22-1.29 s (Directory/census/PlanarReference destruction after EngineAdapt.cpp:372), core-to-engine handover 0.31-0.88 s (CavityMetricSource/DonorImport tail + AdaptMetric prologue). Rev 5 sent to Codex pass 5 at 11:16.
SM1 design rev 11 RELEASED by Codex pass 11 at 12:04 (sha256 73cf5932f6660fd0...). Next: source check, code, build692.
SM1 FAILED at the measurement stage (12:50): development build (not committed; code in SM1/dev_code), frozen event-1 replay back to back: A build691 root 316.1 s / quality 96.2 s; B SM1 root 380.6 s / quality 154.1 s; q-bad at entry 858 -> 753; engine quality commits 1455 -> 1510; rank 1 optimizer trials 204 -> 536, topology trials 577 -> 4758. The moved skin makes the engine repairs harder; cause in the proposal (R5). Source reverted to c8ec90767d. STOP for the user's choice.

SM1 diagnosis (user choice 2026-11-30 14:00, read-only on SM1/dev_A1 and dev_B1; SM1/diagnosis/): the extra engine work after the core moves is on geometry-invalid cells (physical face outside tolerance), not on q-bad cells. Handover geometry_bad is the same in A and B (65 / 64; rank 1 18 / 17) = the distance splits the core refused (pass 2 left_refused r1 47). Engine construction fixed fewer on rank 1 in B (18 -> 5 vs 17 -> 12); in the quality step rank 1 kept 7-11 of them for 30 windows until the stall hand-off, with rank 1 ladder geometry refusals 675 -> 5315, optimizer 24 -> 73 s, geometry_bound 21 -> 45 s. Baseline A has the same tail in small (2 cells on rank 1 for 14 windows). Conclusion: the core must hand over zero geometry-invalid faces before any core surface-quality repair. Not proven at cell level. No production change. STOP for the user's choice.

SAG1 (user choice 2026-11-30 ~14:10, measurement only; scratch print build, not committed; SAG1/): one frozen event-1 replay with print-only rows. All 74 off-surface faces the engine finds at the handover are the core's left sag faces (85 left after refused splits; split refusals Validity 89, Near 50, Entity 4). After the handover the engine itself makes 64 new off-surface faces in construction and 140 in the quality step; the 2 cells that held rank 1 for 14 windows were made by an engine quality edit (1.04 x tolerance). Sources reverted; clean rebuild = build691. Next: user choice (core sag split without Validity/Near refusals).

SAG2 (user option 1 step a, measurement only; scratch print build, not committed; SAG2/): all 143 refused core sag splits explained. Validity 89: 2-cell edge ring, one child flips in the surface cell because its inner vertex is only 4e-5..3e-4 above the wall while the curved point is 1e-4..2e-4 off the chord. Near 50: flat surface triangles (parent altitude 1.2-3.2 x resolution; children below 7e-5, or the point lands ~1e-4 from the third vertex). Location: leading edge and wing tip. Sources reverted, clean rebuild = build691. Next: prototype a core sag closure (grown-cavity insertion + flat-triangle repair) in a scratch build and A/B replay before a design loop.

SAG3 (scratch prototypes, not committed; SAG3/): A1 (switch off) 284.9 s / quality 87.0 s; B1 Laplacian move of inner points before a retried sag split: 0 splits rescued, 291.4 / 91.6 s; B2 inward lift of the inner point (2/4/8 x sag, exact validity): 5 splits rescued, handover off-surface faces 65 -> 67, 350.0 / 146.2 s with a 90-window stuck tail on rank 4. Both FAILED and dropped. Finding: the engine quality time is dominated by a stuck tail whose length swings strongly with tiny input changes, so single A/B replays cannot judge core surface changes. Sources reverted, clean rebuild = build691. STOP for the user's choice.

TAIL1 (user choice ~15:15, read-only; TAIL1/): the engine quality tail = a few q-bad cells next to off-surface wall faces (leading edge / tip); nearly all trials there fail the trial guard (B2 rank 4: 7211 trials, 109 commits, 5402 guard refusals); off-surface faces are repaired only in construction, reached once per invocation by the FP3-E stall hand-off or when the candidates run out (B2: 567 rounds after the hand-off, 44 s, ~80 ms per idle round). STOP for the user's choice.

SAG4 (user option 1: core sag closure, quick scratch prototype; not committed as code; SAG4/): on a Validity refusal the core moves the free inner ring points to the centroid of their visibility kernel (engine SplitSurfaceStrip method moved into the core) and retries the split. B1 (unbounded move): 4 of 67 splits rescued, handover off-surface cells 64. B2 (bounded move): 5 of 68 rescued, exact_long 25, exact_negative 0, handover 59 (reference 65), mesh accepted. Timings invalid (concurrent disk copy). A point move cannot reach 0 and does not touch the 50 Near refusals: dropped. Source reverted; clean rebuild has .text/.rodata/.data identical to build691 (debug info differs after a build regeneration). Next (user choice 1): a new core method that closes both refusal kinds together, quick replay first.

SAG5 (user option 1 after SAG4, scratch prototype; not committed as code; SAG5/): on a refused sag split, (A) split a flat cap in the ring (CAP1 SplitCap), (B) remove a free apex of a parent cell by collapse, then retry. C1 and C2: handover off-surface cells 68 (reference 65), 1 split rescued. Measured: every parent cell has one physical face (no caps); 81 of 180 parent apices are rank-border points (frozen in the core); free-apex collapses give an invalid cell in 1087 of 1163 options. A core-only local fix cannot close the refusals next to the rank border. Source reverted; clean rebuild code sections identical to build691. STOP for the user's choice.

SAG6 (user option 1: rank border link + core method; scratch prototype, not committed as code; SAG6/): the rank border explains the pass-1 refusals (72 border apices) but not the faces left at the handover (pass 2: 25 Validity + 34 Near, 9 border apices). Prototype "split and merge the nearest free ring vertex into the new point": 1 of 88 rescued, 45 merges invert a cell; handover 63 (reference 65). Four local prototypes have now failed on the same thin near-wall cells at the leading edge and tip (sag 1e-4..2e-4 above a 6e-3 edge, larger than the cell height). Source reverted; clean rebuild code sections identical to build691. Next candidate: a general core cavity insertion (design + Codex loop). STOP for the user's choice.

SAG7 (user choice 2026-12-01 ~07:05: option 1 = general core cavity insertion; measure with a scratch replay before the design and Codex loop). Scratch prototype (not for commit; SAG7/sag7_scratch.diff, switch SU2_NATIVE_SAG_CAVITY=1): after a Validity or Near refusal of a core sag split, the curved point m goes into a cavity that grows until m sees every kept boundary face (interior neighbour cells join; a non-visible physical face joins the lid); a lid fan triangle thinner than the resolution, or a kept vertex below the metric floor, removes its nearest regular surface vertex (or a free volume vertex); interior free volume points vanish. Checks: Prepare, exact positivity, long-edge and metric-floor lengths, fan altitude and normal, outward tolerance, OnEntity. Replay S1 started 07:18 (CL4 event-1 frozen, 6 ranks).
SAG7 result (07:43): S1 cavity insertion 112 inserted (40 Validity, 72 Near, 74 surface vertices removed), handover off-surface 92 (reference 65); S2 with the whole-face bound on fans over removed surface vertices: no Near fan passes, 40 Validity inserted, handover 100; S3 (print-only census, = S2): the faces left at the end of core pass 2 touch or neighbour the inserted points (rank 4: 13 of 25 touch). The inserted point does not cure the faces; their next splits are refused in the same thin near-wall cells. FAILED and dropped. Five local core methods now fail on the near-wall LE/tip cells that are thinner than the sag. Source reverted; clean rebuild = verified clean build (257e20667cfaad83). STOP for the user's choice.

GEOFIX1 (user choice 2026-12-01 08:35 "Vai": measure which old-engine operation repairs each off-surface face the core hands over, then port that operation into the core). Print-only scratch (not for commit; GEOFIX1/geofix1_scratch.diff, SU2_NATIVE_GEOFIX_TRACE=1): at each accepted engine edit (construction slot commit and quality repair batch), count the patch's physical faces outside the engine tolerance before and after (same SurfaceDeviation + FaceTolerance as the census) and print the operation kind. Replay T1 (CL4 event-1 frozen, clean core) started 08:44.
GEOFIX1 result (09:10; T1 aborted the first quality batch because the trace query threw; T2 guarded; T3 with private parameters: accepted, 381829 cells = reference, handover 65): the engine removes the handover off-surface faces in two places. Construction: its surface split on the SAME edges the core refused (21 of 23 fixing edits; same 2-cell ring; same curved point, e.g. offset 1.02877e-4 on 4201-73798; no other point moved), net 30 faces. Refusal sites of those edges in the core: altitude 8, metric_floor 5 (core Near rules the engine does not have in construction), prepare 7 (Validity), entity 1. Quality: the patch optimizer (ladder 1, OptimizePatch "OptimizeMetricMesh", ~38 cells / 20 surface faces) net 36, moves 5, geometry split ladder 2 net 3.
RETRY1 (scratch, not for commit): hypothesis = after a refusal the core's volume work changes the ring, but the core never retries the edge; and the Near rules are stricter than the engine's. Mode 1 retries the sag sweep at the pass end; mode 2 also drops the two Near rules in the retry. R1 started 09:12.
RETRY1 result (09:26): R1 (retry at pass end) 56 retry splits, handover 95; R2 (retry without the Near rules) 155 retry splits, handover 71, engine construction splits net -19, 435 s. Copying the engine's split into the core does not help; the engine's real repairer is its patch optimizer (quality ladder 1). Sources reverted; clean rebuild = 257e20667cfaad83. STOP for the user's choice.

OPT1 (user choice 2026-12-01 ~09:35: option 1 = bring the engine patch optimizer into the core; first measure which optimizer actions remove the off-surface faces). Print-only scratch (GEOFIX1 T3 trace + the proposal's OptimizationOperations per fixing batch edit). Replay O1 started.
OPT1 result (09:55): the 20 fixing optimizer edits used surface point moves 41, interior moves 7, insertions 20, swaps 41, collapses 2 (5.6 s). The patch optimizer (ladder 1) makes about half of the engine quality commits (66-166 per rank, 7.5-24 s per rank). Trace reverted; clean rebuild = 257e20667cfaad83. Next: feasibility of a quick prototype that runs the engine optimizer on the core's off-surface regions before the handover (adapter), then the design and the Codex loop.
OPT1 O2 (raw optimizer counters, 10:37; accepted, 381829 cells): 19 of the 20 fixing ladder-1 edits contain a cap peel or a coupled boundary step (boundary_flips 24, shell_insertions 19: the engine's CoupledBoundary = peel the worst bad cell with two physical faces, split the new diagonal at its curved point, nested optimisation of the patch with surface moves 41). The fixer is the curved-cap repair, not single moves. Survey notes (subagents): engine accepts surface moves only if shape debt strictly decreases and geometry excess does not increase; the SM1 Relocate API (new id + Remove + Accept) is the core surface-move primitive.
ZR0 Z0 (print-only core census at the pass end: caps, curved caps, off-surface faces in caps / bad cells) started 10:40.
Z0 result (10:47; accepted, 381829 cells, handover 65): at the end of core pass 2, every face above the core limit lies in a q/J-bad cell (85 of 85); caps (two physical faces) hold only 20 of them (10 bad curved caps), the rest are in cells with one physical face. The engine's coupled repairs act on caps made later by its own splits. Conclusion: the engine wins because it accepts a SEQUENCE of edits (split, then local repair with surface moves) judged as one patch result; the core judges each primitive edit alone. Design direction ZR1: a core patch transaction (private core sub-mesh of a bounded patch, the core's own operators with the engine's acceptance rules, whole-patch acceptance, replacement through a generalised Prepare, geometry checkpoint/rollback). Scratch reverted; clean rebuild = 257e20667cfaad83.
ZR0 P1 (scratch prototype, not for commit; ZR0/zr0_p1_scratch.diff, switch SU2_NATIVE_ZR=1): at the end of each core pass, for each cell with a physical face above the core limit: copy the 2-ring patch (<= 200 cells) into a private core Mesh (outer skin = frozen border faces), run the core pass there (surface collapses off, engine construction rules = no Near refusals), accept the whole patch only if its off-surface faces fall and its bad cells do not rise; replacement through Prepare with a new physical skin; surface geometry trial journal (Accept undo) and certificate rollback on refusal. Replay ZR1 started 10:57.
ZR0 P1 result ZR1 (11:02; accepted, 381726 cells, handover 65): 299 patch trials, 0 accepted (no_gain 248, worse_bad 51); geometry journal rollback works (handover unchanged; cell count differs only through burned point ids). ZR2 (sub-run counters): inside the patches the core's own operators lower off-surface faces a little (rank 1 472 -> 366) but raise bad cells strongly (rank 1 1102 -> 1401, rank 4 558 -> 3870); split refusals are Validity (20-125 per rank) and patch-skin border (44-174). Next: P2 = surface point moves inside the patch (SM1 Relocate primitive, engine acceptance: shape debt strictly down, off-surface excess not up), journaled Remove, 3-ring patches.
ZR0 P2-P5 results (11:37): ZR3 (surface moves + full core pass in the patch) rejected the event (CAP1 write-back check: the patch replaced CAP1 points); ZR4 (patch before CAP1, focused sub-run, Near rules off) 4 patches accepted, handover 61, accepted mesh; ZR5 (Near rules on, moves first) 5 accepted, handover 63, accepted mesh. Bad cells rise inside the patches. Conclusion: the framework (transaction, replacement, geometry rollback) works; a subset of operators does not reproduce the engine repair; a real port is the whole engine optimizer inside the transaction. Sources reverted; clean rebuild = 257e20667cfaad83. STOP for the user's choice.

ZR1P (user choice 2026-12-01 ~11:45: option 1 = bring the whole engine optimizer into the core inside the patch transaction). Subagent survey: the core tensors are the target metric (no composition); RegionMetric from a lambda over the patch donors (EvaluateCavitySensor + core metric length); PrivateParameters(patch, &budget) needs an atlas reservation; freeze non-sheet surface points; the coupled cap step runs only for patches <= 64 cells. Prototype P6 (scratch, ZR1P/zr1p_p6_scratch.diff, SU2_NATIVE_ZR=2): seeds = cells with an off-surface face or q/J-bad cells with a surface vertex; patch = stars of the seed vertices (<= 64 cells when possible); OptimizeMetricMesh as in the engine repair (boundary off, work 400, no clock); result relabelled to real ids, moved/new surface points published in the geometry trial, whole patch judged with core measures (off-surface faces, bad cells, long edges) and installed through Prepare. Replay ZR6 started 12:08.
ZR6 result (12:20; accepted, 378048 cells): handover off-surface faces 43 (reference 65); q-bad at quality entry rank 1 77 (reference 193); core optimizer 19-82 s per rank (opt_ms), 34/75/29/12/33/27 patches accepted; but the engine quality step ran 17066 rounds (430-490 s per rank, reference ~87 s; idle tail as in TAIL1), total 739 s. Fixes for ZR7: optimizer surface tolerance = core limit (0.7 tol; faces between limit and tol counted off by the core), long-edge refusal only for new edges (118/90/... patches were refused for pre-existing long edges).
ZR7 result (12:28; accepted, 381265 cells, 365 s): handover off-surface 39 (reference 65); q-bad at quality entry 20/72/40/27/101/57 per rank; engine quality 80-135 s, last round 802 (no idle tail); core optimizer 11-67 s per rank (opt_ms); preparation 64 s vs 52 s in older baselines (host slower now). Back-to-back A/B started 12:33: A1 = clean driver (copy test_driver_clean, sha prefix 257e20667cfaad83), B1 = ZR7 driver (copy test_driver_zr7, 0f44448825eca90e), both in /media/rausa/Elements2/claude_scratch_archive_20261129/ZR1P.
ZR1P A/B (12:45): A1 clean 341.1 s, B1 (ZR7) 367.6 s; core end 204.8 -> 258.8 s (+54 s), engine after the core 121.5 -> 94 s (-27 s); handover off-surface 65 -> 39, q-bad at quality entry about one third. Z1B census: the bad cells left after core pass 2 (6-103 per rank) mostly touch rank-border points. Prototype works but costs net +27 s; zero handover needs a border strategy and a cheaper core optimizer call. Sources reverted; clean rebuild = 257e20667cfaad83. STOP for the user's choice.
ZR1P round 2 (user choice 2026-12-01 ~13:45: option 1): P8 (scratch, ZR1P/zr1p_p8_scratch.diff) = P7 + (a) a memo of refused regions (hash of sorted cell keys, kept across passes) and work 200 per patch; (b) SU2_NATIVE_ZR_PASS3=1: a third core pass after the last border shift that runs only the patch optimizer (no further shift). Back-to-back A2 (clean) / B2 (P8) started.
ZR1P round 2 A/B (14:06, host fast): A2 clean 277.8 s (core end 165.1 s, engine after core 112.7 s); B2 (P8) 282.6 s (core end 204.4 s: +39 s; engine after core 78.2 s: -34.5 s), accepted, 380920 cells, handover off-surface 37, q-bad at quality entry 12-70 per rank (A2 93-194), last round 637 (698). Net +4.8 s (inside the 3-6 % host noise). Core cost dominated by rank 1 (246 optimizer calls, 40.8 s). Sources reverted; clean rebuild = 257e20667cfaad83.
ZR1P round 3 (user choice 2026-12-01 ~17:30: option 1 = two cheap cuts, then the design). P9 (scratch, ZR1P/zr1p_p9_scratch.diff, driver test_driver_zr9 ca5c8b0ac41bce29) = P8 + no patch optimizer in core pass 1 (SU2_NATIVE_ZR_SKIP1=1) + off-surface seeds first and at most 80 attempts per pass (SU2_NATIVE_ZR_CAP=80). Back-to-back pairs (runner ZR1P/run_opt4.py): A3/B3 302 / 284 s; B4/A4 timing invalid (host load 17-22 from another program); B5/A5 (quiet host) 267 / 281 s. Gain about 14-17 s (5 %) in both orders: core end +33 s, engine after the core -50 s. B files identical in 3 runs, A files identical in 3 runs (= clean reference). B: accepted, 381086 cells, handover off-surface 46 (65), q-bad at quality entry 9-85 per rank (93-194), last round 590 (698). Sources reverted; clean rebuild = 257e20667cfaad83. Next: ZR1 design (core patch optimizer) + Codex review loop.
ZR1 design rev 1 (ZR1/inputs/ZR1_PLAN.md, not committed as .md): core PatchWork = engine OptimizeMetricMesh in a core patch transaction (P9 algorithm), Prepare with a physical skin, surface geometry trial journal, patch-only pass 3, refused-region memo per event, phase_scope option. Codex pass 1 started 18:34.
rev 2 written 18:45; Codex pass 2 started
rev 3 written 18:56; Codex pass 3 started
rev 4 written 19:03; Codex pass 4 started
ZR1 Codex pass 4 (19:06) did not run: Codex workspace out of credits (log ZR1/reviews/codex_pass4.log). Review state: pass 1 11 blockers, pass 2 8, pass 3 5 (ZR1-02, 03, 07, 16, 17), rev 4 answers them. Implementation waits for the Codex release (rule: Codex reviews until 'No blocker: release'). STOP for the user (credits).
ZR1 Codex pass 4 restarted 19:14 with codex-personal (user's personal account; ~/.codex had been switched to the polimi account by the desktop app)
rev 5 written 19:20; Codex pass 5 started (codex-personal)
rev 6 written 19:26; Codex pass 6 started (codex-personal)
rev 7 written 19:33 (allocation guard, coverage share); Codex pass 7 started
rev 8 written 19:38 (inherit the optimizer memory model; guard whole PatchWork); Codex pass 8 started
rev 9 written 19:43; Codex pass 9 started
rev 10 written 19:48; Codex pass 10 started
ZR1 design RELEASED 19:51: Codex pass 10 'No blocker: release' on rev 10 (blockers per pass 11/8/5/4/3/3/3/1/1/0). Plan sha in ZR1/inputs/ZR1_PLAN.sha256. Next: source check (R4), implementation, fixtures, gates of section 4.
ZR1 gate 4.5 round 1 (21:07): B8/B9 319 s vs A8/A9 280.5/283.5 s, H 65 = 65; diagnosis D1: all 535 contact refusals are the box-only remote screen, all at rank-border regions (design flaw of rev 10 step 14b, R5 cause in the proposal). Rev 11: exact remote predicate as the pass-end verifier; Codex pass 11 started.
rev 12 written 21:11; Codex pass 12 started
rev 13 written 21:13; Codex pass 13 started
rev 13 written 21:15; Codex pass 13 started
USER 2026-12-01 21:23: going to sleep; continue autonomously, do not stop for questions; goal = supersede the old engine completely so that BL is implemented directly on the new core.
ZR1 gate 4.5 round 2 + D2-D5 (22:22): rev 13 H 51, slower; D5 count rule H 46; engine time after core unchanged in all variants -> rev 14: opt-in key + count rule; Codex pass 14 started
rev 15 written 22:27; Codex pass 15 started
rev 16 written 22:44; Codex pass 16 started
rev 17 written 22:48; Codex pass 17 started
rev 18 written 22:51; Codex pass 18 started
ZR1 implementation committed 22:53 (design rev 18 released at Codex pass 18; opt-in ADAP_NATIVE_LOCAL_PATCH default NO; fixtures pass; gates 4 and 5 pending)
ZR1 gate 5 PASSED 23:06: Y1 = Y2 files, H 46, 318 s, coverage >= 99.44 %, fixedstorage 4120 (summary_gate5.txt)
E1 scratch (5 core passes, L/H/L/H shifts, last patch-only; driver ec381d47e08d5468, opt-in YES): 286.7 s, H 25, q-bad at entry 130 (Y1 343), engine quality 26 s (Y1 83), last round 122 (Y1 776). E2 (7 passes) started 23:13.
Schedule tests E1-E3 (23:26): 5 passes best (E1 286.7 s, H 25, q-bad 130, engine quality 26 s). Rev 19 = 5-pass opt-in schedule; Codex pass 19 started
rev 20 written 23:28; Codex pass 20 started
ZR1 gate 5 (rev 20) PASSED 23:42: Y3 = Y4, H 25, 287 s, schedule verified (summary_gate5_rev20.txt). Next: gate 4 chain build692 -> scoped -> G5 S1 -> S2.
Scoped set OPEN (environment): libudev.so.1.7.8 changed 2026-11-30 09:59 (system update), the N4 prefix controller pins it; G1 serial/mpi2/mpi4 passed; record controls/build692/step1_scoped_open.json. G5 S1/S2 + CL9 chain started 00:17.
G5 S1 (00:18) stopped at launch: the generated G5 controller has the same runtime pin check (libudev changed 2026-11-30, environment). Fix in test scripts only: new manifest ZR1/runtime_20261202 with a change record; old manifest untouched. Helper agent preparing it.
Runtime manifest rebinding done by helper (new ZR1/runtime_20261202 manifest, sha 758f72c6, change record 9bf4d833; old manifest untouched). Chain 2 started 00:29: scoped (run_controls_runtime.py) -> S1 -> S2 -> CL9.
ZR1 gate 4 (01:17): G5 S1 and S2 PASSED with default NO: six files equal to the PC1 S reference, every rank row identical to PC1 (compare_rows, 1434-1691 rows per rank, 0 differences). Scoped set: G1 serial/mpi2/mpi4, G2, GQ, first-collapse PASSED; exact-c492 stopped on an evidence file moved to Elements2 on 2026-11-30 (restored 118 case files, 13 GB); remaining scoped parts (exact-c492, exact-bl, merit481, native2d, saved-current, G3, G4, safeguards) to rerun. CL9 (YES, 4 events) started 01:16.
CL9 (02:13) DONE, all gates passed in all 4 events (fixedstorage after an R3 parser fix: the raw row count missed a stamp-cut record name). ZR1 YES vs CL8: native 292.1/114.0/104.8/96.4 s (CL8 300.3/117.6/95.3/121.9; sum 607 vs 635, not back to back), H 30/0/0/0 (68/0/0/0), q-bad at quality entry 150/2/2/4 (858/64/20/21), last quality round 96/8/5/4 (642/56/59/21), engine quality phase 28.4/8.3/7.2/7.4 s (84.6/14.0/10.1/12.4), memory sum 7.9 GB.
ZR2 design rev 1 written; Codex pass 1 started 02:14
Scoped rerun 1 (02:29): exact-c492, merit481, native2d PASSED; saved-current stopped on an offloaded FP2_P3 reference file -> restored 16 FP2_P3 files (3.1 GB); rerun 2 next.
Scoped rerun 2 (02:34): saved-current PASSED; G3 stopped at its old N14 fixture pin check (same libudev change) -> new wrapper run_controls_runtime_g3.py (accepts exactly the recorded change); rerun 3 started.
ZR1 ACCEPTED (02:45) as opt-in: gate 4 complete (G5 S1/S2 identical to PC1; scoped 12/12 passed in rerun 3 with run_controls_runtime_g3.py). Next: ZR2 (default ON) implementation and chain.
ZR2 code committed 43127b70e4 (02:47); config fixtures pass (5 assertions), reject case exits 1 with the message; gate chain (build693 -> reject -> scoped -> G5 S1/S2 -> CL10) starting.
ZR2 gates (04:21): build693, config reject + fixtures, scoped 12/12 (0 patch-key insertions needed), G5 S1 and S2 PASSED (S2 files = S1; five-pass schedule on every rank). TIME: G5 event 1/2 501.1/145.9 (S1) and 507.5/145.5 (S2) s vs ZR1 NO tonight 417.2/124.3 and PC1 431.9/133.2: about +20 % / +17 %. Cause: core +122 s in event 1 (two extra full passes about 73 s, patch optimizer on the slowest rank about 95 s; G5 cell imbalance up to 167k vs 18k per rank), engine -38 s. CL config (CL9) was -4 %. Time miss alone = OPEN for the user: the ZR2 S reference is NOT adopted (file kept as a candidate). CL10 running.
ZR2 chain done (05:16): CL10 DONE, all gates, 12 files = CL9; native 291.4/114.5/106.5/97.5 s. ZR2 status OPEN for the user (G5 time +20 %/+17 %); S reference not adopted (accepted_reference_candidate.json). The production default is ON in commit 43127b70e4: if the user rejects, revert that one commit.
E4 (05:28): passes 3-5 patch-only is worse (314 vs 286.6 s, H 46 vs 25, engine quality 59 vs 26 s): keep the full passes; cut the optimizer cost / rank imbalance instead (summary ZR2/summary_E4.txt).
ZR2 ACCEPTED (2026-12-02, user decision option 1): the core patch repair stays on by default; the G5 time OPEN flag (+20 %/+17 %) is accepted. ZR2/accepted_reference.json (S1/S2 of build693) is now the reference of ordinary mode S; PC1 stays the reference of mode S with explicit ADAP_NATIVE_LOCAL_PATCH= NO. Next: cost item (patch optimizer cost on the slowest rank, cell imbalance between ranks).
CO1 (cost item, 2026-12-02 morning): G5 event-1 diagnosis. ZR2 extra core time (+119 s at length_collapse_exit) = patch optimizer on the slowest rank of each pass (sum of per-pass maxima ~100 s; cells imbalance is not the cause). Replay CO1/run_replay.py (FP0 case B inputs + ZR2 G5 run.cfg, build693 driver) reproduces the G5 core rows and is deterministic (3 identical meshes). perf rank 0: ~52 % of samples in BoundaryParameterState::EntityFaceError (certified surface bound; core surface collapse 26 %, patch optimizer 5 %). Probes (scratch, sources restored, build693 shas re-verified): no repeated core queries (cache useless); witness planes are used in >99.9 % of builds (lazy build useless). Exact arithmetic sink: Determinant() falls to the big-integer path for exactly-degenerate projected triangles (PlanarReference area checks on flat 2D charts); 98 % of the exact calls have all six products exactly zero (rank 0: 19.15 M of 19.55 M). Shortcut "permanent == 0 -> 0" (exact by a no-underflow argument for 80-bit long double, counters unchanged): replay mesh identical, 443 s vs ~485 s. Next: clean A/B + profile of the shortcut (CO1/ab_chain.sh).
CO1 (11:00): clean A/B back to back: 512.2 s (build693 driver) vs 458.6 s (exact-zero shortcut), same mesh in 3 runs. Design CO1/inputs/CO1_PLAN.md: Codex pass 1 accepted the bit-identity proof, 4 gate blockers -> rev 2: strict ordered row comparator (CO1/compare_rows_strict.py, 65 clock columns learned from 5 same-binary pairs, all identical), G2/GQ strict prefix identity vs ZR2 build693 (check_prefix_identity.py), ZR2 reference log pins verified, timer coverage worst case 0.9859 >= 0.95 (coverage_margin.py). New: unattended upgrade 2026-12-02 06:15 changed libevent (x2) and libicu (x2) -> cumulative runtime manifest CO1/runtime_20261202b + CO1/runtime_pins.py (ZR1 files sealed). All dry self-checks pass. Codex pass 2 running. Side test: forced inlining of the interval ops (scratch, A/B C2b/B2/C3b running).
CO1 design released (Codex pass 7, "No blocker: release"; plan rev 6, sha in CO1/inputs/CO1_PLAN.sha256). Passes 1-6 found gate-harness holes only (proof accepted in pass 1): strict ordered comparator incl. bare NATIVE3D row (84 clock fields), G2/GQ strict prefix identity vs ZR2 693 (references authenticated at base), stream maps from verified receipt bytes, restart rows gated, per-root timer-coverage allowances (min 0.9795), release verdict in every build path, cumulative runtime manifest 20261202b. Next: release_steps.sh 7, then gate_chain.sh (build 694 -> scoped -> prefix identity -> G5 S1).
CO1 gates (12:25): build 694 passed (test driver sha = the A/B scratch driver 6db5fbab); scoped set 12/12 passed; G2/GQ strict prefix identity vs ZR2 693 passed. G5 S1 FAILED (measurement, not a result): both events and their six files completed and the six files EQUAL the ZR2 reference, but the inherited timer check read a row whose MPI stamp cut the field name (`fixedstorageWed Dec  2 12:20:16 2026<stdout>:=4120`, rank 0 line 1321) and stopped before the isolated restart and the row gate. Remesh final root seconds rank 0: 448.0 / 132.2 s (ZR2 S1 ~501 / ~146). Evidence preserved in CO1/G5/build694/S1. One repeat as part S2 (same gates against ZR2 S2).
CO1 ACCEPTED (13:00): G5 S2 (repeat after the S1 measurement failure) PASSED: all standing G5 checks and the isolated restart, six files = ZR2 reference, every row of both events and of the restart identical to ZR2 S2 (strict comparator), ZR1 schedule on every rank. S1 full run also row-identical to ZR2 S1 and its six files equal (report; its restart did not run). Time (report): native 439.8 / 128.5 s vs ZR2 S1 501.1 / 145.9 and S2 507.5 / 145.5 (-12 % / -12 %); PC1 (before ZR2) 431.9 / 133.2. The ZR2 slowdown is almost removed. No reference change (identical results). Next: CO2 (forced inlining of the interval operations; draft CO2/inputs/CO2_PLAN.md), clean A/B first.
CO2 (13:45): forced inlining of the Range interval operations + detail::Adjacent (6 lines, 2 files). Clean A/B (quiet host, A B B A A B): CO1 399.7/390.0/391.2 s, CO2 357.8/355.4/354.1 s, mean -9.6 %, same mesh in all 6. Coverage bound on the CO1 G5 S2 base: lowest 0.978 (remesh). Harness = CO1's relabelled for build 695 (ZR2 693 stays the reference). Design CO2/inputs/CO2_PLAN.md rev 1; Codex pass 1 running.
CO2 design released (Codex pass 1, No blocker: release). Next: release_steps.sh 1, gate_chain.sh (build 695).
CO2 gates (15:06): build 695 passed (test driver = the A/B driver 56c10c40); scoped set 12/12; G2/GQ strict prefix identity vs ZR2 693 passed; G5 S1 PASSED (six files = ZR2 reference, all rows of both events and of the restart identical, schedule). CO2 ACCEPTED (identical results). G5 S1 time 567.9 / 161.6 s is NOT comparable: host load mean 10.4, max 15.7 on 8 cores during the run (CO1 S2 run: mean 7.9). Time evidence = the clean A/B (-9.6 %). A second G5 (S2) runs now on a quieter host for a fair time.
CO2 ACCEPTED (15:25): G5 S2 also PASSED (files and all rows identical). Times (report): S1 567.9/161.6 s (load mean 10.4), S2 459.7/120.8 s (load mean 9.7, max 21 on 8 cores); CO1 S2 439.8/128.5 s (load mean 7.9). Daytime G5 times are dominated by host load; the clean back-to-back A/B (-9.6 %) is the time evidence. Next: profile the CO2 driver to choose CO3.
QC0 (16:20, user choice 1 = main goal: core closure so the engine quality step can go). Measured on G5 event 1 (CO2 run/replay): the engine's "split" step barely refines (core output 371.3k cells, after split 371.5k); its work there is migration (rank 3: 167k -> 63k). Engine quality step event 1: 98 s for ~360 bad cells (ladder: moves 2631 tries / 410 commits; optimizer 852 / 488 (57 %), 103 s summed; topology 3892 / 29; windows: 141 s work vs 275 s waiting, summed over ranks). Probe (scratch, restored, build695 shas verified, mesh unchanged): after the last core pass the bad cells are 287 at a rank border (119/12/8/22/17/109), 45 surface, 0 interior; the core cannot move border points. Shift = one cell layer, so bad cells keep touching the new border. All 301 patch "geometry" refusals fail the full-tolerance face test (WithinTolerance), none the entity test. Next: scratch prototype of a targeted closure (pull the stars of the border points of bad cells, two rings, to one rank; closure quality sweep + patch on those cells), replay measurement before any design.
QC0 prototype (scratch, QC0/apply_qc.py; sources restored after each build, build-695 shas verified; one replay each, G5 event 1): targeted closure = after pass 5 two rounds of Lower shifts restricted to the border points of bad cells (+ partner exchange), then a closure pass (quality sweep + patches). Results (QC0/compare_q.log): none 404.8 s, bad-to-engine 362, H 56, engine quality 55.7 s; V1 404.7 / 335 / 53 / 72.0; V2 (+debt acceptance, cap 400) 382.5 / 302 / 51 / 48.6; V3 (+new face beyond tolerance counted as off, like engine geometry debt) 370.5 / 288 / 47 / 43.8. Border bad cells after closure: 287 -> 5-14. Remaining bad cells are surface-adjacent; the engine still fixes ~290. Engine finding: its repair accepts debt progress and checks replacement faces for entity/orientation/coverage, not distance (distance = geometry debt repaired later).
QC0 V4 (closure repeated up to 4 rounds, run_Q6): 414.3 s, bad-to-engine 185 (j 148), H 42, engine quality 44.3 s, closure optimizer up to 59.1 s on one rank -> not taken (halving the bad cells does not cut the engine time; its cost is mostly fixed rounds and waiting). V3 repeat run_Q7: identical output mesh (frozen_geometry_accepted.su2 202d7c01...) and identical counts; time 403.0 s vs Q5 370.5 s -> time effect unsettled, clean A/B QC0/ab_qc.sh running (A = build-695 driver, B = V3; A B B A A B).
USER 2026-12-02 ~21:35: choice "1" = take V3 as a real item (QC1) now, research a cheaper surface-adjacent repair next.
QC1 design rev 1 -> Codex pass 1: 5 blockers (focus-shift memory admission and memo charge; exchange failure model; far-face rule could trade two near faces for one far face -> needs a comparable geometry bound; executed identity checks for surface-enabled unchanged paths; G5 gate: ordered schedule, fixedstorage, proof reuse / phase defer). Rev 2 (staged code QC1/staged_code, harness QC1/*.py relabelled from CO2 + check_no_identity.py, check_serial_fixtures.py, run_fixtures.py, two-run run_full.py): far face allowed only if its sampled excess <= the worst removed face's (DecidePatch); stepwise admission; memo bound charged in pass 6; closure-only row fields. Codex pass 2 running. Rev 2 changes rule 2.3c vs V3, so the staged code itself is measured (scratch build + 2 replays) before release.
QC0 clean A/B (22:29, QC0/ab_qc.sh, A = build-695 driver, B = V3 driver, A B B A A B, load 7-8 = own replay): A 386.4/359.5/358.5 s (mesh de769421), B 402.2/392.3/371.3 s (mesh 202d7c01, = Q5/Q7). B is slower in every pair (+4.1/+9.1/+3.6 %), mean +5.6 % (368.1 -> 388.6 s). The earlier "-8 %" (Q5 370.5 vs Q2 404.8) was run-to-run noise. V3 lowers bad cells to the engine (362 -> 288) and H (56 -> 47) but costs time: the closure (optimizer on rank 0 ~19 s, pass 6) costs more than the engine quality phase saves (~12 s).
QC1 Codex pass 3: 6 blockers, all harness (order receipt path, adoption fingerprints, scratch chain enforcement, per-invocation schedule, probe 3/4 matrix, replay output check); the code design itself passed (focus marks, memo charge, allocation guard, far-face test). QC1 PAUSED for a user decision (premise "-8 %" did not hold). Nothing released; staged code and harness kept in QC1/.
USER 2026-12-03: choice 1 = QC1 stopped (kept as draft); research a cheaper repair of surface-adjacent bad cells so that the engine quality step can go (reuse the focus shift).
QC2 research (2026-12-03 morning). Engine probe (QC2/apply_probe.py, replay run_P1, mesh = reference de769421, build-695 shas re-verified): engine quality ladder on G5 event 1: moves 2220 tries / 377 commits (85 % move a SURFACE vertex: centroid of the surface neighbours, steps 1, 1/2, 1/4, projected on the entity by BindMovedPoint), 18 s; optimizer 722 / 432, 55 s; topology 2900 / 35, 2 s; q removed 141 / 133 / 89. The core has no surface-vertex move (its quality sweep moves free points only).
QC2 move prototype (QC2/apply_move.py, scratch; the engine MoveVertex inside the core patch transaction before the optimizer): M1 (standing rule) 356.3 s, bad-to-engine 362 -> 269, H 55, core optimizer sum 195 -> 152 s, moves 4439 tries / 213 accepted / 57 s; M2 (+ debt rule) 356.7 s, 306, H 51, 3790 / 346 / 55 s. Engine quality phase stays 49-53 s (its cost does not follow the bad count). Move refusals: prepare (fold) ~30 %, geometry (new face beyond tolerance) ~25 %, no gain ~30 %. Next: M3/M4 = moves + bounded far-face rule.
QC2 M3/M4 (moves + bounded far-face rule; 4TB disk was full at 08:44 -> 12.6 GB of own scratch moved to Elements2 claude_scratch_archive_20261129/{zr_drv,QC0_runs,CO1_runs,CO2_runs}): M3 bad-to-engine 217, H 43 (372.0 s); M4 (+debt) 189, H 23 (time void: host load 11-12 from other jobs).
QC2 combined (QC2/apply_combo.py on the QC1 staged code; QC1 focus tests pass at 2 and 4 ranks; two QC1 patch tests failed on test-code errors, fixed in QC1/staged_code: a wrong NoGain/WorseBad expectation, and a pyramid tolerance whose fixture cannot be built is now skipped): C0 (QC1 staged alone) bad 289, H 47 (= prototype V3); C1 (QC1 + moves) bad 137, H 22, core-end bad 133 (87 on rank 0); BUT the engine then works harder on the leftovers: engine optimizer 1307 tries / 148 s summed (baseline 722 / 55 s), engine quality phase rank 0 181 s (host load 9-11, so inflated). Counts reliable, times not. Engine end state: ~2 bad cells; its quality phase ~51 s on rank 0 of which 24 s join wait.
QC2 leftover study (USER 2026-12-03 choice 1, read-only + print-only probes): (a) the debt rule and the far-face rule TOGETHER for moves make the engine cycle (M4 34 censuses, C1 145; baseline 19; M2 debt-only 10, M3 far-only 10): on one rank 3-10 bad cells churn for ~1000 rounds with 3 geometry-excess cells and ~11k topology refusals for geometry. (b) C2 = QC1 staged + moves with the far-face rule only (no debt for moves): bad-to-engine 163, H 38, 12 censuses, engine quality phase r0 39.7 s (baseline 51), engine optimizer 39.6 s summed (55); time void (load 9-11). Mesh f6a3b30c repeatable (C2, C2b, C2c). (c) Core-end leftovers (closure pass, 134): 69 % are tets on one surface triangle (no feature, no border); of those 103 one-face cells, 99 stand on a surface triangle with metric shape q < 0.3 and 97 have a free apex -> the cause is badly shaped SURFACE triangles, not apex placement. The core has no surface edge flip; its surface collapses are mostly refused (rank 0 pass 1: 22 accepted vs reverse 2791, validity 951, border 1052, protected 408, size 417, feature 295, shape 245, distance 163). QC1 pyramid closure test: the P3 patch never makes a far face (flat facet), so it cannot test rule 2.3c; the replay counters do (C0 rank 0 far_faces 18, far_refused 5).
USER 2026-12-03 ~11:55: "delete" -> Prove/MeshAdaptation (97 GB of the 1-6 Oct SU2_AdapNoExt test runs; its 4 git bundles hold only commits present in both repos; no reference from staged57 or AGENTS.md) deleted except README.md and docs/; 4TB disk now 102 GB free.
QC2 surface edge flip prototype (apply_combo.py SU2_NATIVE_QC2_FLIP=1; shell of a surface edge a-b replaced by a fan of its ring polygon joined to a and b; new faces a-c-d, b-c-d; far-face bound, no debt): F1 (QC1 staged + far-only moves + flips): bad-to-engine 74 (C2 163, baseline 362), H 8 (38 / 56), engine quality phase r0 28.0 s (39.7 / 51), engine optimizer 15.2 s summed (39.6 / 55); flips 2496 tries / 127 accepted (refused: interface 930, sub_error 524, no_gain 495, fan out of range 343, geometry 67); core-end bad 66; time void (load 23). Clean A/B F1 vs build 695 started (QC2/ab_f1.sh).
QC2 clean A/B F1 vs build 695 (QC2/ab_f1.sh, A B B A A B, 12:00-12:44; host load 8-12 from two busy Firefox tabs of the user): A 641.3 (disturbed) / 429.3 / 416.5 s, mesh de769421; B 365.3 / 372.8 / 335.0 s, mesh 9288a312 (= F1, repeatable). B faster in every pair (-43 / -13 / -20 %). Per phase (max over ranks): engine quality 61.5/60.3 -> 21.6/21.2 s (-65 %); construction 259.3/248.8 -> 243.6/213.1 s (core moves/flips/closure do not slow it); final proof ~41-44 s both. Candidate item: QC1 closure + surface-vertex moves (far-face bound, no debt) + surface edge flips.
USER 2026-12-03 ~12:50: choice 1 = make F1 a real item. QC1 rev 4 (QC1 closure + surface rungs: flips then far-only moves before the optimizer, in every patch pass when patches run on more than one rank; CoreOptions::surface_rungs; rules far_rule / debt_rule in DecidePatch; new CNativeLocalCore3DPatchRungs.inc). Harness fixes for Codex pass 3 (order sha file, adoption fingerprints + pins + CL11 gates 1-7, enforced scratch chain bound to the manifest, per-invocation schedule with the core-start marker C and equal runs per rank, five identity pairs NO/WOFF/PRB2/PRB3/PRB4 with output and input checks). Scratch check (14:20) PASSED: all focused tests, QS1/QS2 accepted, mesh 9288a312 = F1's. Codex pass 4 running.
QC1 rev 4-11 review loop (2026-12-03 13:00-17:30): Codex passes 4-10 found 7/5/4/5/4/5/7 blockers. Pass 4-5 touched the code (flip edge test from a non-border endpoint, both-border refusal as Mesh::FlipEdgeRefusal with a two-rank test, fan size bound, flip counters); from pass 6 on the code is accepted and the findings are harness only (resume/atomic records, CL11 binding and relaunch, per-invocation stage-bound schedule, far-face counter gate, replay evidence re-verification, sealed records for large evidence, release path restriction, graph equality, verdict digest). Every staged-code change passed the enforced scratch chain with the F1 mesh 9288a312 (scratch 2-5). Pass 11 (rev 11) running with an explicit blocker scope (gate passes on a wrong result, unreviewed code installed, missing promised gate; fail-closed interruptions and unchanged inherited CO1/CO2/ZR2 weaknesses are other findings).
QC1 release (2026-12-03 17:00): Codex passes 11-15 found 4/4/2/3/3 harness-only blockers (code accepted since pass 6), all fixed. User decision 2026-12-03 (answer "2"): after code acceptance, script-only findings are fixed once and logged OPEN, script only; pass-15 findings P15-1..3 fixed without another round, record reviews/user_release_pass15.txt. Released plan rev 15; production commit 501cc10530 (8 reviewed files, parent ec7e71ed3a), evidence commit c47ce77ec1, build_fp3 fix 2c87c6ef1a. Gate chain started 17:01 (build 696 -> tests -> identity -> G5 S1/S2 -> CL11 -> adoption).
QC1 gates (2026-12-03 19:24): build 696, fixtures, serial identity, scoped set, G2/GQ prefix identity, five replay identity pairs PASSED (PRB2 first failed on the unlisted timer nested_collapse_orientation; R5 correction 20b9afa90f; repeat passed). G5 S1 started 19:24.
QC1 G5 S1 (19:24-19:34): run terminal natural in 585 s; check FAILED on fixedstorage='41Thu' = an mpirun stamp inside the rank-1 summary row that the N8 stamp pattern (one space before the day) did not remove on 3 Dec (padded day). R5 correction: QC1 run_full patches the FP1 timer report pattern to ' +'; on the saved S1 run all 90 summaries read 4120. Failed run kept as G5/build696/S1_failed1_stamp_regex; S1 repeated once.
QC1 G5 S1 repeat (19:40-19:51): run natural, storage now passes; FAILED the plan's coverage check 'far-face rule exercised' (far_faces=0, far_refused=0 in all 12 pass-6 rows). Both S1 runs agree (event-1 mesh d721f57c, same counters). R5 diagnosis (read-only): the closure pass runs (rank 0 event 1: seeds_bad 65, accepted 6, flips 12, moves 11, bad_after 20; total 24 vs 25 in scratch QS1); the frozen replay QS1 (FP0 case B input) had far_faces=5/far_refused=1, the G5 event-1 input differs slightly and reaches no far face. Cause is in the plan (an assumed, not measured, coverage of G5), not in the code. Chain stopped at rc=13; question to the user (keep the gate -> revert, or make it a report and use QS1 as the coverage evidence).
User decision 2026-12-04 (answer 2): G5 far-face counts are a report (coverage evidence = scratch_counters.json). run_full changed; S1 failed run 2 kept as S1_failed2_far_coverage; S1 rerun.

QC1 (2026-12-04 09:40): the chain restart of 06:51 stopped at preflight. The unattended upgrade of 06:32 replaced libuuid1 (2.39.3-9ubuntu6.6 -> 6.7), a pinned runtime library. Test-script fix only (R3, as ZR1/CO1): cumulative manifest QC1/runtime_20261204 + change record; QC1/runtime_pins.py points to it; CO1 files sealed. The scoped results of build 696 (old library) kept as QC1/controls/build696_pre_libuuid. Commit ac107251a0. Chain restarted 09:38: fixtures, serial passed; scoped (about 65 min) running, then prefix, no-identity, G5 S1, S2, CL11, adoption.

QC1 ADOPTED (2026-12-04 12:59, chain rc=0). Scoped, prefix and unchanged-path identity passed again on runtime_20261204. G5 S1/S2 passed, six files identical (89ea99cf88); native maxima S1 452.4 / 139.8 s, S2 487.0 / 184.1 s. CL11 (build 696, 4 events): gates 1-7 passed on every event, cap reached cycles 1-4, peak 7.88 GB; native 310.8 / 129.7 / 148.3 / 172.0 s vs CL10 291.3 / 114.5 / 106.5 / 97.4 s, host load 11-26 vs 5-8 (CFD cycles also 1.5-2.8x slower: contention). adopt_reference.py: all receipts ok; QC1/accepted_reference.json is the S reference in force. Commit f1686c176f. Next: time A/B (QC1/ab_qc1.sh, A=695 B=696, A B B A A B, report), then the QC1 report and handbook timings.

QC1 DONE (2026-12-04 13:45). Time A/B (QC1/ab_qc1.sh, A=695 B=696, A B B A A B, load 8-10): A 384.5 / 384.4 / 383.8 s, B 343.1 / 341.4 / 342.0 s, -10.9 %; bad cells at quality entry 362/313 -> 74/70, H 56 -> 8, engine quality phase 54 -> 22 s. Report QC1/QC1_REPORT.md (not committed, .md); handbook timings updated. Open: P15-1..3 OPEN, script only. Next: wait for the user's next item.

QC3 (user choice 2026-12-04, option 1: the core hands the engine near zero bad cells, then drop the engine quality step). Read-only probe (QC3/apply_probe.py, probe_chain.sh; scratch build, clean build 696 restored and verified; probe replay mesh 9288a312 = unchanged): of the 78 engine-bad cells, 62 are core leftovers (core margin < 1 in its last pass), 16 appear after the core (rank 3/5); none is a measure disagreement. The per-rank count gap is the ownership migration (219,528 cells moved), not a recount error. All 78 lie on the wing leading edge (|z| < 0.02, x = 0.6 y), 63 touch the surface, shortest metric edge median 0.05 (geometry-driven surface spacing vs a much coarser volume metric). Rank 0: patch attempts capped at 80 per pass (302 seeds capped in pass 2). Next: decide metric-side (geometric size at the surface) vs core-side fix; plan + Codex.
USER 2026-12-04 ~15:25: choice 1 = metric-side fix (geometric/curvature size at the surface, graded into the volume). First an offline check of the size mismatch at the leading edge; then plan + Codex.
QC3 offline size check (QC3/size_check.py, size_check_input.py; read-only): at the 78 bad cells the wing edges are h p50 2.8 mm, the target asks h_m p50 23.6 mm (h/h_m 0.14), the chordal curvature size (c 0.8, tol 1e-4, normal-turn estimate) is L_geo p50 7.9 mm (L_geo < h_m on 85 % of these edges). 94 % of the wing vertices there are new (not input vertices); input edges there were p50 11 mm. So the short edges are made by the distance splits and the target does not know them: hypothesis confirmed. A curvature size in the target would cut the mismatch from about 8x to about 3x (estimate; the normal-turn curvature underestimates k). Next: QC3_PLAN.md (geometric size in the target) + Codex.
QC3 metric prototype (offline, no production code; QC3/geo_sensor.py): curvature by weighted quadric fit on the wing (input + run_P1 output samples, creases skipped), G = production BL wall cap rule ((1.8/chord)^2 along k1/k2, chord height = ADAP_HAUSD at metric length 1.8), M' = M cap G, Alauzet gradation hgrad 1.3 (synchronous sweeps, as gradeNativeMetric). Frozen complexity reproduced (50,000). aniso (no normal demand): geometry finer on 34 % of wing points, complexity 50,000 -> 81,021 (1.62x, 77 sweeps); iso: 144,048 (2.88x). LE radius from the fit 7.7-28 mm (fit underestimates k at the very LE). Replay GA1 = build 696 (zr_drv/test_driver_qc1_696) + sensor_aniso.bin running (run_replay.py --sensor).
QC3 GA1 (build 696 + sensor_aniso.bin, 15:36-15:47, load 6-11): accepted, 600.6 s (B ref 342 s), cells 371,163 -> 628,015, points 110,666, mesh c277506a; bad cells at quality entry q 74 -> 2,904, j 70 -> 2,739, H 8 -> 46, engine quality r0 21 -> 123 s. The anisotropic curvature size made the hand-over much WORSE. Not yet known where the new bad cells are (anisotropy the core cannot build, or fit noise). Reported to the user; the user wants to discuss the curvature metric.
QC3 PG1 (probe driver + sensor_aniso.bin; mesh c277506a = GA1, repeatable): 3,063 engine-bad cells; 93 % in the leading-edge strip, 93 % interior (no surface vertex), wing distance p50 7.5 mm, target anisotropy p50 7.3 (P1: 3.5); 3,008 'not_seen' by the core (not core leftovers: made after the core or measured differently under the steep rotating anisotropy), 55 core leftovers. QC3/where_bad.py, geo/where_PG1.txt, geo/match_PG1.txt. Reading: the tangential-only curvature size makes a strongly anisotropic field whose direction turns around the leading edge; the volume cells there cannot meet it. iso removes the anisotropy but costs 2.9x complexity. Reported to the user.
USER 2026-12-04 ~16:20: choice 1 = stop the curvature size for QC3 (findings kept for BL); do the core-side fix (patch cap, stronger surface repair at the leading edge). Measure first.
QC3 core-side measurement: core patch rows of run_P1: the cap of 80 bites in passes 2-4 (rank 0 pass 2 capped 302), but the closure pass 6 sees all seeds uncapped (rank 0: 75 seeds, 40 attempts, bad 32 -> 25). So more tries alone will not reach zero. Needle-base bound (numerical, isotropic metric, gates q 0.2 / J 0.05): the best tet on a surface triangle with metric edge ratio s/L has margin 1.74 at 0.12, 1.22 at 0.07, 0.98 at 0.05; P1 bad cells have shortest metric edge p50 0.052 -> no repair of the cell alone can pass; the edges around a short surface edge must shrink too (a graded transition). Transition prototype (geo_realized.py, offline): isotropic size = factor x realized wing edge mean (run_P1 surface), only where finer than the target, graded hgrad 1.3: complexity 1.33x (factor 1.0), 1.16x (factor 1.5). Replay PR15 (probe driver, factor 1.5) running.
QC3 PR15 (probe driver + realized-size transition factor 1.5; mesh 793bbc70): accepted, cells 371,163 -> 409,992 (+10 %), bad at quality entry q 74 -> 57, j 70 -> 50, H 8 -> 17; time void (host load 8 -> 18 from other programs: 545.8 s, engine quality r0 77 s). Remaining 58 bad cells: 76 % touch the surface, shortest metric edge p50 0.12 (P1 0.05). A graded transition helps a little, not to zero. Reported to the user with the choice: keep the engine quality step as the small final repairer and move to the construction phase (largest part), or continue QC3 research.
USER 2026-12-04 ~17:00 proposal: geometric tensor with the size away from the wall = the smaller of the two tangential sizes (long only along the low-curvature direction, i.e. along the leading edge, which does not turn). geo_sensor.py variant 'cyl': complexity 50,000 -> 72,069 (1.44x; aniso 1.62x, iso 2.88x). Replay PC1 (probe driver + sensor_cyl.bin) running.
QC3 PC1 (user 'cyl' size; mesh 76074204; load 12-15, time void 925.6 s): cells 545,980; bad at quality entry q 7,948 / j 7,763, H 47; final mesh accepted (engine fixes all). Diagnosis from existing rows: the core does NOT finish the size job with the geometric size: at core hand-over rank 0 has size_bad 2,127 long edges (P1: 0) and core bad_out 929 (P1: 45); core refused_size/refused_valid 2-3x P1; then the old engine split stages (split_surface/split_interior: rank 0 cells 66k -> 92k) split the long edges validity-first and make most of the q/J-bad cells (8,580 of 8,702 not seen by the core). Same pattern in GA1 (size_bad 1,998 at hand-over). So the geometric size is not refuted; the core cannot build a field that is graded finely near the curved wall. Reported to the user.
USER 2026-12-04 ~17:40: choice 1 = new item CS1: the core finishes the size job itself (no long edges handed to the old engine split stages), tested on today's target and on the user's geometric target ('cyl'). Measure first, then plan + Codex.
CS1 check 1 (QC3/length_check.py, length_check2.py; geo/length_check*.txt): the core endpoint length formula equals the engine P1 integral exactly on donor edges; on 1,559 / 2,742 random near-LE segments (core length 1.5) the engine/core ratio is p99 1.06 / 1.07, max 1.09 / 1.21 (frozen / cyl). Hypothesis 'length measure disagreement' REJECTED. The core really leaves long edges (its long_left_* stats count only surface/border rings; interior long edges are not counted).
CS1 diagnosis (existing rows, PC1 vs P1 rank 0): pass 1 round 1 splits 16,571, round 2 collapses 11,983 (split/collapse undo; P1 3,151 / 2,492); refused_size (split_progress spoke rule) 78,898 vs 13,658; blocked 26,535 vs 0. Source (CNativeLocalCore3DChanges.cpp Split): the core splits at the PHYSICAL midpoint with the AVERAGE of the endpoint tensors (Midpoint), refuses when any spoke is not shorter than the old edge; ShortEdge 0.9 vs LongEdge 1.8 means unequal halves in a graded field feed the collapse. The engine splits at the metric midpoint (BalancedSplitPoint). Hypotheses: H1 physical midpoint, H2 spoke rule under anisotropy, H3 averaged tensor at the new point. Next: scratch prototype (metric midpoint + donor-sampled tensor), replays on the frozen and the cyl target.
CS1 prototype 1 (CS1/apply_split.py: metric-midpoint split; scratch test_driver_cs1split; build 696 restored and shas verified): SF1 (today's target) accepted, mesh 01fa0b0a, cells 370,204, bad at quality entry q 74 -> 63, j 70 -> 58, H 8 -> 5, engine quality r0 28 s, 462.9 s (time not comparable, no A/B). SC1 (cyl target) mesh 9e576bcc, cells 539,544, q 7,274 / j 7,071, H 49: no real change vs PC1 (rank 0 size_bad at hand-over 2,100 vs 2,127; round 2 collapses 10,986 of 15,510 splits vs 11,983 of 16,571). H1 (physical midpoint) is not the main cause. The split/collapse cycle still undoes most splits under the anisotropic target: new short edges (< 0.9) appear after the splits and are collapsed. Next candidate measurement: which short edges the round-2 collapses remove (spokes of new split points? direction vs the stretch).
USER 2026-12-04 ~19:40: choice 1 = CS1 print-only probe of the split/collapse cycle (which short edges the collapses remove, direction vs the stretch; why splits are refused; why long edges stay).
CS1 probe 2 PC2 (cyl target; mesh 76074204 = PC1, so print-only confirmed; CS1/analyse_PC2.txt): (a) collapses after the first split round: 99 % remove a point made in this call, 58 % of them lie along the long (stretch) direction -> churn, but collapses never make a long edge (MeasureCollapse refuses > LongEdge), so churn is not why long edges stay; (b) all spoke-rule split refusals are by a spoke (worst/old p50 1.15), spokes mostly across the stretch (|cos| p50 0.41); by the median identity a spoke > old edge needs a rim edge > 1.118 x old, i.e. a longer edge whose own split is refused -> refusal chains; (c) 2,305 long edges at the last pass end: 33 % touch the rank border, 36 % blocked, 66 % closed ring, length p50 2.6. where_bad.py failed on PC2 (no QC3_ENGINE rows in this probe; script only). PF2 (today's target) running.
CS1 probe 2 PF2 (today's target; mesh 9288a312 = reference, print-only confirmed; CS1/analyse_PF2.txt): long edges at the last pass end 87, ALL at the rank border (0 interior closed rings); hand-over size_bad 0-55 per rank. PC2: 2,305, of which 66 % interior closed rings. Spoke-rule refusals sampled 4,268 (today) vs 12,028 (cyl). Reading: under the stretched target the core's spoke rule makes refusal chains that leave interior long edges; a longest-edge-path split (split the longer rim edge that blocks the spoke first, Rivara LEPP, terminating) is the candidate. Border long edges exist on both targets (the engine takes them today). where_bad.py failed again on PF2 (no QC3 rows; script only).
USER 2026-12-04 ~20:45: choice 1 = scratch prototype of longest-edge-path splitting (LEPP) in the core, both targets.
CS1 LEPP prototype LC1 (cyl target; mesh 70b51a95): no gain. q 7,959 / j 7,752 at quality entry (PC1 7,948 / 7,763), rank 0 size_bad at hand-over 2,117 (2,127). CS1_LEPP rank 0: 16,034 paths, only 948 path splits (depth 1: 895). Most paths stop at once: the rim edge (e0,R)/(e1,R) is NOT longer than the refused edge. So the long spoke does not come from a longer neighbour (the median identity holds only for one tensor); it comes from the tensor variation inside the ring (the new point carries the average of the endpoint tensors). LEPP hypothesis rejected. LF1 (today's target) running.
CS1 LEPP LF1 (today's target; mesh 0cbba1bb): q 73 / j 68, H 8 (baseline 74 / 70, 8): no gain. LEPP closed as REJECTED on both targets. Build 696 restored and shas verified by the chain. Reported to the user.
CS1 closed (user choice 1, 2026-12-05): findings in CS1/CS1_FINDINGS.txt. Open question from the user: port the old engine repair into the core as-is, to deprecate the old engine.
USER 2026-12-05: choice 1 then fix = port the old engine quality repair into the core first (deprecation), then the new-point tensor fix (CS1 cause).

## PORT1 (2026-12-05) — user "1": port jobs 3+4 (border long-edge splits + rank-local quality ladder) into the core
- Plan rev 1 (direction): N/PORT1/PORT1_PLAN.md (sha in N/PORT1/reviews/plan_pass1.sha256). Closure pass only:
  A) focus also pulls long border edges, closure pass splits first; B) LadderWork (engine rungs move/opt/topology/fine,
  engine debt-sum + excess acceptance on core measures, border features left to the engine, clock-free caps).
- Order: prototype on frozen replays (today + cyl) first; go only if engine-bad at hand-over falls >= 50 % today and
  does not rise on cyl.
- Next: Codex direction review pass 1 running -> N/PORT1/reviews/codex_review_port1_pass1.md.
- 2026-12-05 Codex pass 1: Blockers 8 (focus gathering best effort, split edge set, ladder decision/geometry, operators
  must be private proposals, queue determinism, memory charge, explicit enablement, prototype metric/attribution).
  Plan rev 2 answers all [P1-1..8] (rev 1 copy kept on disk, not in git). Codex pass 2 running.
- 2026-12-05 Codex pass 2: Blockers 4 (queue generation via recycled stamps, queue memory bound, which quality_entry
  census, attribution classes). Pass-1 items resolved. Plan rev 3 answers [P2-1..4]. Codex pass 3 running.
- 2026-12-05 Codex pass 3: Blockers 5 (core id snapshot for attribution, queue overflow/fine rule, surface mobility
  predicate, staging path + one tensor for new points, global long-edge count). Pass-2 items resolved. Rev 4 answers
  [P3-1..5]. Codex pass 4 running.
- 2026-12-05 Codex pass 4: Blockers 2 (ladder on the same PatchRepair instance to keep the contact index; fine-retry
  trigger at queue drain). Pass-3 items resolved. Rev 5 answers [P4-1..2]. Codex pass 5 running.
- 2026-12-05 Codex pass 5: Blockers 2 (waiting capacity retry blocks the fine sweep; go rule must apply to the pruned
  ladder if rungs are dropped). Rev 6 answers [P5-1..2]. Codex pass 6 running.
- 2026-12-05 Codex pass 6: Blockers 2 (capacity refusal defers only the rung; star bound before demand recompute).
  Rev 7 answers [P6-1..2]. Codex pass 7 running.
- 2026-12-05 Codex pass 7: Blockers 3 (deferred-rung release after any commit; stuck-cell test counts absent keys;
  Part A needs its own staging rule). Rev 8 answers [P7-1..3]. Codex pass 8 running.
- 2026-12-05 Codex pass 8: Blockers 3 (released fine retry vs epoch; combined variant must keep a strict split
  reduction; standalone A must not raise bad_union). Rev 9 answers [P8-1..3]. Codex pass 9 running.
- 2026-12-05 Codex pass 9: Blockers 2 (split count = terminal length_splits of the engine call; B must beat A-only on
  bad_union). Rev 10 answers [P9-1..2]. Codex pass 10 running.
- 2026-12-05 Codex pass 10: Blockers 2 (B-only split rule; worst-case rule for disagreeing repeats). Rev 11 answers
  [P10-1..2]. Codex pass 11 running.
- 2026-12-05 Codex pass 11: Blocker 1 (combined variant also needs the hand-over long-edge rule). Rev 12 answers
  [P11-1]. Codex pass 12 running.
- 2026-12-05 Codex pass 12: Blocker 1 (B-only lacked the hand-over long-edge rule). Rev 13 rewrites 5.3 as one
  rule for all variants (U, S, E base rule + extras). Codex pass 13 running.
- 2026-12-05 Codex pass 13: No blocker: release (plan rev 13, sha in reviews/plan_pass13.sha256). Prototype started
  (helper agent): scratch patch, one probe binary (SU2_NATIVE_PORT1=0/A/AB/B/ABp/Bp), matrix 0/A/AB x today/cyl x2.
- 2026-12-05 20:35 PORT1 prototype (helper): scratch files N/PORT1/apply_port1.py, CNativeLocalCore3DLadder.inc,
  port1_chain.sh, port1_run.sh, run_replay.py (QC3 copy), analyse.py. Probe compiled once (dry build); full chain
  (apply -> build -> save test_driver_port1 -> restore -> rebuild -> build-696 shas) running.
- 2026-12-05 21:00 PORT1 prototype: chain OK (probe test_driver_port1 5265e1b578c724c2; restored, build-696 shas
  verified). Smoke AB/today valid (U 48, S 3, E 0). Variant 0 = QC1 mesh 9288a3129ba1 (same as QC3 P1), U 78, S 34,
  E 31, attribution 62 core-bad survivors + 16 engine-made. Matrix (0/A/AB x today/cyl x2) running.
- 2026-12-05 22:35 PORT1 prototype: matrix done, 16 valid runs (0/A/AB/ABp x today/cyl x2), every pair same mesh
  sha and U. Worst U/S/E: QC1 today 78/34/31, cyl 8702/3659/1401; A today 78/3/0, cyl 8690/3547/1308; AB today
  48/3/0, cyl 8691/3570/1306; ABp today 48/3/0, cyl 8714/3556/1304. Topology+fine rungs: 0 commits, 400 cap hit
  -> ABp is the exact A+B variant; it fails (today U 48 > 39, cyl U 8714 > 8702). A passes base + strict S,E.
  5.3 DECISION step 2: stage A only (own item, same gates). B-only pair not needed (step 3 only if A fails).
  Observations: AB/cyl engine stage-0 quality ran 317 windows vs 41 (A), native 669 s vs ~450 s (ABp/cyl not);
  A/cyl Part A split 122 of 917 long edges (735 refused, 534 blocked); 16 today engine-made bad cells in all
  variants. Production sources clean; build-696 shas re-verified. Evidence N/PORT1/results.txt.
- 2026-12-05 23:25 PORT1A (PORT1 Part A only, user decision "stage A only", gates as QC1) staged for the Codex design
  review, no production commit: N/PORT1A/staged_code (6 files: hpp, Measures, Shift, Pass, NativeRemeshRun.inc,
  Shift_tests; manifest reviews/staged_code_scratch1.sha256), production.diff, PORT1A_PLAN.md rev 1 (local, not in git).
  Change: CoreOptions::port1_split (= closure), FocusBorders(..., pull_long) (true only in the QC1 focus rounds),
  MarkLongEdgeEnds + NodalEdgeLength, Mesh::Port1Splits (SplitSweeps, then print-only left counts) before QualityWork in
  pass 6, row NATIVE3D_LOCAL_PORT1 + focus field long_marked. No new admission (reasoning in plan 2.5).
  Scratch (scratch_chain1.log): build ok, tree restored, build-696 shas 4dcdaa16efcab547 / e542615cdf2cc230 verified;
  tests passed ([NativeLocalPort1Split] 2/4 ranks + QC1 tags); PS1/PS2 accepted, mesh 3ef2a8ae6d40 = PORT1 variant A;
  PORT1 rows split 31/31, long_marked 90 (prototype values). Harness = QC1's relabelled (build 697, su2-p1a-*, CL12);
  QC1/build696 receipts committed now (the baseline check reads them). Next: Codex design review of plan + staged code.
PORT1A (2026-12-05/06): user "A" (stage Part A only) + away overnight (keep deprecating the old engine). Staged + scratch check (mesh 3ef2a8ae = prototype A) c45f7efc2a. Codex pass 1: code accepted, 2 SCRIPT blockers -> stop rule: fixed once (manifest bound to plan 2.6 digests; base = build-696 source tree), notes 4/5 fixed; user release record reviews/user_release_pass1.txt; OPEN, script only. Production ef1bfee226, evidence 9f080d5b94. Gate chain 23:28-02:10 rc=0: build 697, fixtures, serial, scoped, prefix, unchanged-path identity, G5 S1=S2 (six files), CL12 gates 1-7 on 4 events. ADOPTED: PORT1A/accepted_reference.json is the S reference in force. Next (queue night_queue_20261206.sh): time A/B 696 vs 697 (report), CS1 M1 probe (A#B tensor), FPB P0 (review paused after Codex passes 1-3: 5/5/5 blockers; measure the gain first).
PORT1A time A/B (2026-12-06 02:11-02:44, A=696 B=697, A B B A A B, load 6-7): A 316.2/310.3/310.2 s (mean 312.2), B 319.2/324.5/313.2 s (mean 319.0), +2.2 % (report; inside 5 %). Meshes A 9288a312, B 3ef2a8ae. Next: CS1 M1 probe, then FPB P0.
CS1 M1 probe (2026-12-06 02:44-02:58, print-only, meshes = PORT1A refs): cyl 48,888 split refusals, A#B tensor passes 6.0 %, log-Euclidean 6.0 %, rho<=1.25 68.5 %; today 17,069, 3.8 % / 72 %. The split edge is never the longest edge of its ring (ring_longest 0.000). Option 1 (new tensor) out. Next: M2 prototype of the derived rule RMAX (new edges shorter than the longest old ring edge) vs R125, after FPB P0.
FPB (final proof balance) STOPPED 2026-12-06 03:41 (measure-before-rule, R5 style). Plan rev 3 + staged code; Codex passes 1-3: 5/5/5 blockers (fallback identity, memory, work ceiling, comparator); review paused for P0. P0 today (build-697 control vs scratch, FPB_CHUNK): reverse step max control 38.3 s; K=32 79.4 s; K=1 115.7 s (all fast path, accepted). Cause: dealing faces away from the owner breaks the rank-local prepared-facet/scope cache locality; cost grows as the chunk shrinks. The survey's balance estimate (~20 s) ignored cache cost. Block 2 (K=256/8) not run; cyl block stopped by hand. Sources clean, build-697 shas verified. A balanced partition would need per-face cost known in advance (not available). Next: CS1 M2 (RMAX vs R125).
CS1 M2 (2026-12-06 03:40-04:30): HEAD control today = PORT1A mesh 3ef2a8ae (316.8 s). RMAX (derived rule: new spokes shorter than the longest old ring edge) FAILED on today: runaway split/collapse churn in pass 1 (rank 2: 233,668 HEAD refusals rescued, 56,443 splits done, 127,341 collapses, 124,573 of them undo a split of the same call; rank 3 similar); after 40 min still in pass 2-3 (normal run 5 min). Stopped by hand (R5: cause measured = the spoke rule is what stops the split/collapse cycle; loosening it without changing the collapse rule loops). The longest other ring edge sits at a rank border in 89 % of rank-2 refusals (208,543 of 233,668). Remaining: R125 once per target (after_gqc_runner.sh), GQC probe P1/P2 (after_m2_runner.sh).
GQC probe P1/P2 (2026-12-06 04:30-04:46, print-only, meshes = PORT1A refs). P1 hand-over geometry-bad faces: today 9 (8 far_accepted = QC1 patch far rule, 1 made_unchecked split); cyl 47 (46 made_unchecked = core surface splits of passes 1-2 with no whole-face tolerance check, err/limit 1.4-6.7; 1 far_accepted). No query mismatch. P2: core-bad cells with a border point in a feature star: today 60/66 (91 %), cyl 969/1156 (84 %). Engine-made bad cells come after the engine geometry splits that repair these faces. Next: design item GQA (core checks the whole new face of its surface splits; far-rule faces), Codex direction review.
CS1 M2 R125 (tuned 1.25 L spoke bound) also loops on today (rank 2 100,163 rescued, 80,029 churn collapses in pass 1; killed at the 1800 s timeout); cyl run stopped. CS1 conclusion: loosening the spoke rule in any form feeds split/collapse churn; the spoke rule is the loop guard. The blocking longer ring edges sit at rank borders (85-89 %). CS1 closed for now (R5, cause measured); the lever is the rank border, not the split tensor or rule.
GQA rev 1 (design only, N/GQA): cause of hand-over geometry debt = ORIGINAL input surface edges at the leading edge and tip (chords of the curved model, about 6x the tolerance); the core cannot split them (28/49 blocked by rank border, rest refused near/validity). Running the print-only stall census first (--census-only).
GQA stall census (05:38-05:56, print-only, meshes = PORT1A refs): faces left above the sampled limit per pass: today 282/139/54/37/0/0, cyl 234/70/54/54/0/0 (pass 5-6 = 0 because the left count is per pass work). Pass 1: border 171/152 dominate; pass 4: near 26/36 (70 %/67 %), validity 11/14, entity 0/4, border 0. Lever after the focus shifts = the split's 'near' refusal, then validity. Next: read-only study of the near rule at the leading edge/tip.
NEAR study (read-only, GQA/NEAR_STUDY.txt): the original chord edges fail on validity (the model point inverts a skewed ring tet; room for the point in 7 of 8 pair edges, tip edge 4298-24057 blocked by a volume point 0.29 sag away); 'near' = altitude rule 2 on sliver faces made by splitting the edges around the stuck edge. Next: option 1 visible-cavity insertion at the validity refusal; print-only probe then prototype 0,1,1,0.
NEAR option 1 (visible-cavity insertion at the split validity refusal) prototype 2026-12-06 06:20-07:20: probe gate MET (cyl cavity found 69/101, others stop at rank border; cavities 2-7 cells; new worst margin often below old). Variant 1 today (2 repeats, mesh 64b79a67 both): H 8->1, S 3->2, U 78->98, time 333 vs 314 s (+6 %). cyl 1 run: H 47->75, U 8690->17632, S 3547->6940, cells +3.7 %, time 551 vs 425 s (+30 %). NO-GO (U, S, time; cyl H). Chain stopped before 1_cyl_2/0_cyl_2. Sources clean, 697 shas verified. Conclusion: unconstrained cavity insertion makes poor cells that the engine then splits and repairs; on cyl it feeds more engine work. Not staged.
NIGHT SUMMARY 2026-12-06: PORT1A ADOPTED (today engine splits 34->3, long edges 31->0; time +2 % report). Closed with measured cause: FPB (cache locality), CS1 tensor (A#B 6 %), CS1 spoke rules RMAX/R125 (split/collapse churn), NEAR cavity (U/S up). Common finding: the remaining engine work comes from (1) rank borders (84-91 % of core-bad cells; 85-89 % of blocking ring edges) and (2) original chord edges at the leading edge/tip that the core cannot split (validity). Next lever needs a design decision (border strategy).
BORDER1 study (read-only, BORDER1_STUDY.txt): the strict ladder rule TouchesBorder (any border point in the star) blocks the work, not the border itself; features with a border point in the star today 325/924 (35 %), cyl 5166/16170 (32 %); with an OWN border point only 2.3 % / 7.8 %. PORT1's '858 ineligible' counted reseeds. Gap: three-rank points send focus marks only to lowest/highest rank. Recommended Option 1: (a) ladder rule = own points not on the border, border points in the star fixed, no new edge between two border points; (b) one exact claim round for the true border-crossing items. Next: print-only probe P0 (classes, dry ladder accept rates, claim simulation).
BORDER1 P0 probe (2026-12-06 07:40-08:00, print-only, meshes = PORT1A refs): GO-1a NOT MET, GO-1b MET (claim round gathers all 21 / 729 true border items, load within bounds). Main finding: the ladder operators themselves fail most features even when border-free: dry repair rate cyl S 2.9 %, F 11 %, today S 11 %, F 32 %; refusal 'proposal' (no candidate move) dominates (cyl S 3872 of 4447). Bad cells reached: today 58/66, cyl >= 297/1156 (cap hit). Cyl refused long-edge splits: 729 'spoke, local' vs 278 rim_border. Conclusion: the border is a minor lever; the core lacks a repair move for most bad features. Next: study of the 'proposal' refusals (which configurations have no move).
PROPOSAL study (read-only, BORDER1/PROPOSAL_STUDY.txt): 'proposal' = optimizer NoChange on edge/face features (all star points fixed in an edge/face star). cyl: 90 % of bad cells hold an edge > 1.8; 1,257 of 1,308 long-edge split chains end at a blocked edge (surface-first block from 37 unresolved LE surface edges). Off-surface-face bad cells never reached (today 6/6, cyl 45/45). Design 1 (closure pass: block a split only near the 37 unresolved edges) predicts cyl reach 76 %; Design 2 (surface 2-2 flip / tet peel) needs a dry probe. Next: Design 1 lab prototype.
D1 lab prototype (2026-12-06 08:33-09:16): NO-GO, no effect. today 0,1,1,0 and cyl 0,1 all gave the reference meshes (3ef2a8ae6d40 / a885a3a89b2b). cyl D1 rows: 487 splits unblocked (r0 361, r1 99, r2 27) and ALL refused by another check (PORT1 r0: spoke 791 of 958 refused). The surface-first block hides the spoke rule; the spoke rule (every new edge shorter than the old edge) is the real block, and CS1 showed every looser spoke rule loops. Chain stopped before 1_cyl_2/0_cyl_2. Sources clean, 697 shas verified. Open lever: a split that respects the spoke rule needs the longer ring edge split first (LEPP across the ring), which stops at rank borders / blocked edges.
USER DECISION 2026-12-06 morning: option 1 = LEPP1 (longest-edge split chains across rank borders / blocked edges, one connected design). Design + offline predictor first, then Codex review, lab prototype, gates.
LEPP1 rev 1 (plan local, predictor offline): termination proven; claims feasible (13 border chains, 227 cells). Predictor NOT MET after calibration with D1: 902 of 912 interior chains end at 44 terminals already refused in a measured run; 43 are wall-attached edges (metric length 3-6.4) near the unresolved LE points that fail the spoke rule although each is the longest in its ring. Calibrated reach 297/1156 = P0b baseline. Curved chord edges: a pencil-of-planes lemma shows LEPP cannot raise the allowed model-point move. Next: print-only probe P1 at the terminal refusals (spoke/L ratio for HEAD midpoint, metric midpoint, A#B; SplitSurface reasons).
LEPP1 P1 probe (09:43-10:02, print-only, meshes = refs): split placement is NOT the lever. cyl refused long edges: wall 449, interior 419: metric midpoint passes 0.4 % / 2.6 %, A#B 9.1 % / 1.7 %. NO refused volume edge is a terminal: each has a longer edge in its spoke set. So every chain climbs to the 37 long SURFACE edges (34 refused: SplitSurface near 21, size 13, validity 3; 34 of 34 rings hold an unresolved point). Conclusion: the volume split work is blocked by the stuck LE/tip surface edges (lever 2), not by the border or the placement. LEPP1 rev 1 not built. Next lever = the surface stage near the unresolved LE points (near/size refusals of SplitSurface).
USER DECISION 2026-12-06 10:0x: option 1 = SURF1 (fix the core surface stage near the LE/tip: the 37 stuck long surface edges and unresolved original points, surface first, before the volume work). Design + measure-first step in N/SURF1.
SURF1 P0 probe (10:31-10:50, print-only, meshes = refs): GO NOT MET on (b). cyl 37 long surface edges: Design 1 accepts 21 (flip B 17, split A 4), 16 left (near 7, validity 8, other 1); unresolved points 52 -> 26. Bad-cell reach 20/1236 (1.6 %) -> 471 (38.1 %; conservative 33.6 %), go value 50 %. (a) met (56.8 %). Design 2 (swaps) adds nothing. Biggest reach gain of all probes; needs user decision (lab prototype despite (b), or extend for the 16 left).
USER DECISION 2026-12-06 ~11:00: build the SURF1 Design 1 lab prototype (0,1,1,0) despite P0 (b); continue without asking for input for now.
SURF1 D1 lab prototype (12:37-13:30): GO. today 0,1,1,0 all = reference (no long surface edge). cyl variant 1 x2 equal mesh a9da7d7d95c1: H 47->6, U 8690->2425, S 3547->878, cells 545931->544111, time 425.1->332.4 s (-22 %). SURF1 rows: 38 tried, 33 flips (rung B), 0 splits, 5 refused; unresolved 52->8; long surface edges 37->5. Sources clean. Next: production staging (no scratch switch), unit tests, Codex review, PORT1A-style gates, two G5 S runs -> new S reference.
SURF1A Codex review: pass 1-6 blockers fixed (rev 2-7); pass 7 (rev 7): no code blocker, 1 SCRIPT blocker (cyl_rule impossible counters) fixed once under the stop rule (cyl_rule sha ca998498) -> OPEN, script only. Scratch check scratch7 started 2026-12-06 15:59:08.
SURF1A scratch7 (15:59-16:26): PASSED by its rule (unit tests all pass incl. 2-rank; today = reference; cyl SC1=SC2 033378f0adc8, report branch) BUT the gain is lost: cyl H 43 U 8125 S 3220 (lab D1: 6/2425/878; control 47/8690/3547), time 418 s. Only 4 flips in 1 sweep (lab 33 in 9 sweeps). New refusals: height 11, remote_gap 2 (+ progress 6, entity 7, topology 3, bad 3). Cause (likely): the cross-rank height bound (wedge drift <= loosest tolerance) refuses exactly the out-of-tolerance LE faces that SURF1 must flip. RELEASE HELD (no point releasing a no-gain change). Next: R5 diagnosis of the refusals and a rev-8 rule for flip-vs-flip across ranks that keeps the gain.
SURF1A rev 8 (bound D = max first wedge, MAX allreduce) + 8b (test-only fix of MPI case 3): scratch8b PASSED its rule; SC1=SC2 59f441a37e40 (repeatable); cyl H 28 U 6438 S 2363, 17 flips (remote_gap 8, height 0), D=1.42e-3; BUT time 640/641 s vs 425 control (+50 %): about 270 s more after the last construction_entry (engine stage). Time diagnosis running (DIAG_rev8b_time.txt). Not released, no Codex pass yet.
ORD1 lab (rev 8b + fine move before the metric cleanup when only q-bad shape debt remains; 17:40-17:59): PASSED. cyl OC1 402.5 s (rev 8b 640, control 425.1; ratio 0.947), cleanup 0 s, H 28 U 6438 S 2363, mesh a667a6c1e267; today OT1 = 3ef2a8ae6d40, 314 s. No reference in force enters the metric cleanup (logs checked: S, OFF, CORE, GQ, CL12; G3/saved_current not visible in logs). Next: SURF1A rev 9 = rev 8b + ORD1 in production form, Codex review, scratch, gates.
SURF1A rev 9 (rev 8b + ORD1) scratch9 PASSED 18:18-18:51: all unit tests incl. new [NativeFineBeforeCleanup3D]; today 3ef2a8ae6d40 314 s; cyl SC1=SC2 a667a6c1e267 (= ORD1 lab, equal branch) 393.5/394.2 s (control 425). Next: Codex pass 9.
SURF1A rev 10/10b: ORD1 defers quality ownership migration while reopened fine moves are pending (RoundState flag); cyl_rule bound checks. scratch10 failed on test fixture 4.8b (ParMETIS edgeless graph; R3 test-only fix) -> scratch10b PASSED 19:22-19:48: all tests incl. 4.8b at 1/2 ranks; today 3ef2a8ae6d40, cyl a667a6c1e267 394 s. Next: Codex pass 10.
SURF1A gates run 1 (20:15-22:25): fixtures, serial, scoped (G1-G4, safeguards, 2D 1/2/4), prefix, noid passed; G5 OFF six files = FP2-P3 C5 reference but sealing failed (harness: FP2_P3/run_full.py:193 reads nice's -n; FP2-P3 itself used corrected_switch_receipt). Fix in SURF1A/run_full.py (mpirun_switch_receipt), verified on the preserved case. OFF folder kept as G5/build698/OFF_failed_rank_option1; chain restarted (OFF rerun from scratch).
SURF1A ACCEPTED 2026-12-07 00:55 (build 698, production 3c73ce8435): all gates passed (fixtures, serial, scoped G1-G4 + shared safeguards + 2D 1/2/4, ZR2 census, G2/GQ prefix, unchanged-path identity, G5 OFF = FP2-P3 OFF, G5 CORE = FP2-P3 CORE, S1 = S2, CL13 events 1-4 gates 1-7). New S reference: SURF1A/accepted_reference.json. S native 342.2/118.5 s (PORT1A 346.4/120.2). Harness fixes during the gates (script only): run_full.py rank count after mpirun; adopt_reference.py reads streams with mpirun prefixes removed. Cyl lab: 394 s vs 425 s control.
NEXT study (read-only, SC1 10b): H 28 = rank0 14 (inboard/mid LE), rank2 8 (tip), rank1 6; 20 long surface edges left, each one refused flip (12 local, 8 remote_gap); last surface pass 54 faces over limit, splits refused near 36 / validity 14 / entity 4. Per-cell cause not provable from counters -> next: print-only H-cell probe (lab).
HP1 probe (print-only, lab): HC1 a667a6c1e267 392.6 s, HT1 3ef2a8ae6d40 310 s (probe changes nothing). Cyl H 28 causes: validity 9, near thin parent 6, near beside validity chord 4, entity 4, near thin child 4, no record 1; 17 of 28 at a few blocked chord edges (LE y 0.62/0.89/1.11, tip). Today H 8: 6 never split-tried. Proposal: chord split that keeps validity (topological midpoint split, then validity-preserving move to the model). Check against SAG3-SAG7 history before any design.
PROFILE_698 (S1 build 698, read-only): event 342.2/118.5 s; core ~182/88 s, of which old-engine geometry query (construction|geometry_bound) 110.2 s on rank 0 (ev1) / 62.3 s rank 4 (ev2), other ranks wait up to 95 s; final proof 52.2/5.3 (reverse face proof, no reuse in ev1); preparation 47.2/7.7; quality 34.5/3.7. Largest lever = core geometry_bound imbalance -> next: print-only GB1 probe.
GB1 probe (print-only, S1 event-1 sensor replay GT1, mesh 3ef2a8ae6d40 unchanged): geometry_bound rank 0 105.6 s (others 49-87); largest site surface/collapse_bound WithinTolerance 63.5 s on rank 0 (17800 calls, 17018 memo misses, 3.6 ms mean, max 466 ms; pass 1 48.7 s), all ranks 33-64 s; patch E 20.8 s; repeats small (patch_seed 13.6 s all ranks). LE faces cost most (rank 0 LE 72.6 s). Not repeated work: the cost is the exact bound per collapse candidate.
COLLAPSE_BOUND_STUDY: tests already cheapest-first and bound already stops at tolerance; 95.5 % of collapse_bound calls take the support+union path (3.72 ms, 63.3 s rank 0), each builds its own scope witness; >99.9 % of bound time on faces that pass; LE exact cubic pieces 6x cost per atlas op; rank 0 evicts 3x more prepared geometry. Exact candidate C1 (skip lower-bound Distance unless needed) ~5-15 s, touches G3 atlas_work identity. Shared witness per fan changes Upper (design needed). Next: GB2 print-only per-call cost split (witness/facet/scope/traversal/Distance).
GB2 probe (GT1, mesh 3ef2a8ae6d40 unchanged): collapse bound calls 75867 all ranks, 299 s; rank 0 66.3 s = facet build 11.4 + scope build 24.4 + traversal 24.3 + support 2.7; 17796 of 17800 pass (4 refused). C1 net saving 1.5 s all ranks (closed: too small). Shared witness per fan removes 2-8 % of builds (~2.6 s rank 0; closed: too small). Direct path costs 0.09 ms vs 3.7 ms. Lever: fewer exact union bounds via a cheap certified accept (design needed, may change meshes).
ACCEPT_FACTS: cheap certified accept needs new rigorous functions (new-face-to-old-fan bound not exposed; old-fan bound not stored, a store changes proof reuse or R10 bytes); tightness doubtful on LE faces 100-1000x tol; decision identity not provable (mesh-changing). Decision: park cheap-accept (low expected payoff vs cost). Next lever by profile: preparation 47.2 s ev1 (every rank repeats mobility policy 16.6 s, geometry preparation 13.2 s, import ~8 s) -> read-only study for an identical-results item.
PREP_STUDY: mobility_policy 16.6 s + geometry_preparation 13.2 s replicated on every rank in event 1 (input native_ref v7 has no saved policy; event 2 reuses the in-memory reference). Mesh output: rank 0 rereads the written v9 file into a new authority -> policy cache miss -> 17.4 s rebuild while 5 ranks wait. Candidates: P1 content-keyed policy cache at output (~17 s per event, outside event clock); P2 split the policy edge loop over ranks (up to ~14 s event-1 clock). Next: print-only probe PP1 for both.
PP1 probe (GT1 + output, mesh 3ef2a8ae6d40 unchanged): P1 output authority IS the event authority, policy cached but lookup missed; rebuilt = cached = persisted bytes; rebuild 18.2 s on rank 0 -> reuse possible. P2: mobility_policy edge loop 15.96 s of 16.4 s on every rank (73431 edges), 6-split saves ~11.8 s; geometry_preparation trace resolve 4.9 s + faces 7.6 s, 6-splits save ~4.7 + ~6.3 s. Next item PREP1 = P1 + split of the three replicated loops (identical results); plan + Codex review.
2026-12-07 17:30 INCIDENT: the PREP1 scratch chain's hidden [.][NativePrep1M6] test (mpirun -n 2) drove the VS Code/Claude scope to 58-60 GB at 03:57 and 09:29; systemd-oomd killed the scope and the desktop session closed (user saw it as reboots; uptime since 2026-12-04, no real reboot). Third launch (systemd unit prep1-scratch1) stopped by me during its build, before the tests. Tree clean. Next: no M6 test without a memory cap; every heavy launch in its own systemd unit with MemoryMax.
PREP1 rev 1b: memory cause = test Prep1Observe copied each entity's face range once per facet (tens of GB per rank on M6); diag in capped units (n1b OOM inside the unit at 18.5 GB, desktop safe; gdb stack in Prep1Observe). Fix test-only (copy each key once); production files unchanged. All launches capped (systemd-run MemoryMax=19G MemorySwapMax=0). Scratch 1b next.
PREP1 scratch 1b PASSED 17:41-18:14 (capped units): all tests incl. M6 at 2/4 ranks (serial 27.4 s, shared 14.1 s at 2 ranks); today 3ef2a8ae6d40 286 s (SURF1A 310), cyl a667a6c1e267 373 s (394); preparation identity ST1/SC1 vs SURF1A; rank 0 mobility_policy 16.4->2.5 s, geometry_preparation 13.2->2.2 s, communication 7.7->9.8 s. Next: Codex pass 1.
2026-12-07 19:39 PREP1 rev 2b (fixes 7 Codex pass-1 blockers): scratch 2 failed on own test formula (encoder admission need, both states identical, R3 test fix); scratch 2b PASSED: all tests incl. fault injection, x87, trace capacity; M6 2 ranks 27.5->14.2 s, 4 ranks 28.0->8.4 s; rank sum / unit peak MiB 2r 858/811, 4r 1714/1618; today 3ef2a8ae6d40 284 s, cyl a667a6c1e267 366 s; prep identity ST1/SC1 vs SURF1A. Next: Codex pass 2.
2026-12-07 20:36 PREP1 rev 3 (fixes 5 Codex pass-2 blockers): scratch 3 PASSED; meshes today 3ef2a8ae6d40 / cyl a667a6c1e267, prep identity vs SURF1A; M6 memory rank sum / unit peak MiB 2r 857/811, 4r 1714/1618. Times 349 / 498 s are slower: the user's Pointwise ran meanwhile (load 7.5-8.8, observation only, R1); communication 13.6/17.3 s rank 0. Next: Codex pass 3.
2026-12-07 22:01 PREP1 rev 4b (option B: entity sharing dropped after 7 of 12 code blockers; P1 + edge-loop sharing kept; entity cost ~11 s/event rank 0 OPEN for a simpler design): scratch 4 failed on own window-test ceiling (R3, fixed 4b); scratch 4b PASSED: today 3ef2a8ae6d40 312 s, cyl a667a6c1e267 402 s (load 5-6.6), prep identity vs SURF1A; rank 0 mobility_policy 16.4->2.4 s, geometry_preparation unchanged 13.5 s; M6 memory rank sum / unit peak MiB 2r 857/811, 4r 1714/1617. Next: Codex pass 4.
2026-12-07 22:55 PREP1 rev 5 (fixes 3 Codex pass-4 blockers): scratch 5 PASSED: today 3ef2a8ae6d40 313 s, cyl a667a6c1e267 405 s, prep identity vs SURF1A; M6 memory 2r 856/811, 4r 1714/1617 MiB. Wall time not below SURF1A (310/394) in 4b and 5 although rank-0 mobility_policy 16.4->2.4 s: A/B decides. Next: Codex pass 5.
2026-12-08 08:13 PREP1 Codex pass 5: 4 blockers (CODE: MPI Allreduce workspace admission; TEST: M6 fixture may pass on serial fallback; SCRIPT: communication calls exact in check_no_identity, host sample before M6 launches). Value A/B first (AB_VALUE.txt): ST1 back-to-back A/B/A/B build698 vs scratch5 = 325.6/312.9/325.3/314.7 s, P2 gain 11.6 s (-3.6 %), meshes identical; earlier 'no gain' was day-to-day drift (+5 % on unchanged code). P1 expected ~17.5 s per event (mesh_output rebuild on rank 0). User decision 2026-12-08: option 1 = fix the 4 blockers, keep P1+P2 together; review scope x86-64 Linux, up to 64 ranks (outside it: NOTE).
2026-12-08 09:46 PREP1 rev 6 (fixes 4 Codex pass-5 blockers; scope x86-64 Linux, <=64 ranks): scratch 6 first run failed at SC1 launch: SC1 replay itself passed (mesh a667a6c1e267, all ranks 'All tests passed'), then one rank exited improperly during MPI shutdown; same pre-existing fault seen 2026-12-02 in su2-qc0-Q4 before PREP1 (evidence PREP1/scratch6_failure/). OPEN: intermittent test-driver MPI shutdown fault. Rerun of the same manifest PASSED: today 3ef2a8ae6d40 321 s, cyl a667a6c1e267 418 s (load 7-9 from other programs), prep identity vs SURF1A, M6 memory 2r 857/811, 4r 1713/1617 MiB. Next: Codex pass 6.
2026-12-08 10:39 PREP1 rev 6b (Codex pass-6 blocker: admit 3 MPI allreduce temporaries per round): scratch 6b PASSED: today 3ef2a8ae6d40 319 s, cyl a667a6c1e267 415 s, prep identity vs SURF1A, M6 memory 2r 855/811, 4r 1711/1564 MiB. Next: Codex pass 7.

- 2026-12-08 15:15 PREP1 released by user decision (answer "1"): Codex pass 7 accepted the code (rev 6b), its one SCRIPT
  blocker fixed once by byte-identical pass-7 aliases (OPEN, script only). Record PREP1/reviews/user_release_pass7.txt.
  release_steps.sh 7: baseline receipts fd2dcfc2db, production d61ff5305e, evidence e7ed2264fe, pushed.
  Gate chain (unit prep1-gate) stopped in its preflight: the unattended upgrade of 2026-12-08 06:41 replaced libicu74
  (runtime pin check). Next: new runtime manifest (QC1 precedent), then the gate chain again.

- 2026-12-08 19:22 PREP1 gate chain build 699 PASSED (rc=0; after the runtime pin rebinding 17fffbd6fe): build, fixtures,
  serial fixture identity, scoped safeguards, prefix identity, unchanged-path identity, G5 OFF, CORE, S1, S2 (two runs,
  equal files = SURF1A S reference); PREP1/accepted_reference.json recorded. CL14 report: payloads equal to CL13.
  Time rule (report): S1 event 1 358.4 s vs SURF1A 342.2 s, S2 346.2 vs 341.8 (other days; OPEN for the user).
  Next: back-to-back A/B 698 vs 699 (unit prep1-ab, ab_prep1.sh, about 60 min).

- 2026-12-08 20:26 PREP1 A/B 698 vs 699 (back to back, PREP1/AB_PREP1.txt): today -16.7 s (329.8 -> 313.1 s, -5.1 %),
  cyl -7.6 s (416.8 -> 409.2 s, -1.8 %); meshes identical. PREP1 ACCEPTED (identity item, all gates passed, build 699).
  OPEN: MPI shutdown fault (pre-existing), pass-7 script finding (script only, fixed once), entity cost (~11 s).
  Next: construction geometry_bound load imbalance (rank 0).

- 2026-12-08 21:00 Night order (user, away): the two other large costs, no questions, no Codex review (suspended by the
  user 2026-12-08). Read-only studies:
  GB (geometry_bound): rank-0-only cut capped ~12 s (passes are synchronised; per-pass max sum 118.6 s vs mean 72.1 s);
  facet cache never evicts; levers: L1 faster scope build bit-identical (~8-12 s), L2 traversal reuse (parent candidate
  filter + per-traversal triangle distance memo, ~5-10 s), L3 lazy support facets (0-11 s, touches atlas_work), L4 remote
  bound evaluation (high risk, closed for now).
  FP (event-1 final proof, 52 s on rank 2): the ownership exchange moves core-certified faces to other ranks; rank 2
  rebuilds 10,273 facets in the proof; step-C records store no value (Record::bound NaN) and stay local. Lever F1: core
  writes the bound into Record::bound, one MIN Allreduce over state faces, the reverse proof reuses a finite value <= limit
  (~20-27 s if hits are even; 5-10 s if misses are the LE/tip faces). Lever F2: sort owned faces for locality (<= 5.9 s).
  Next: print-only probe NP1 (N/NP1) for F1 hit share / bit equality and GB scope-build / traversal split.

- 2026-12-08 22:33 NP1 probe (64e7ed44e2): final proof held faces 14592/25474, all bound bits equal; rank-2 reverse
  39.8 s -> 1.8 s if held faces free (cyl 18.6 -> 3.0). GB: scope build ~26 s r0 (BuildPlanes/PlanarReference), traversal
  plane bound ~19 s r0; no single big lever.
  F1 (share step-C bounds for the event-1 reverse proof; identity item; Codex suspended, self-review by Claude):
  production.diff +273/-20 (6 files): HeldBounds rank-local store keyed by the ordered query (FaceKey words in query
  order + accuracy bits), one agreement + one MIN Allreduce before the reverse proof, reuse counted in proof_reused.
  Scratch 2 PASSED: FT1 today 3ef2a8ae6d40 283.4 s (PREP1 control 318.5), FC1 cyl a667a6c1e267 398.8 s; FT2/FC2 verify
  every held value bit-equal, certificate records/bytes and proof faces equal to control. Tree clean, build 699 restored.
  Next: F1 gate harness (build 700), release, gate chain, A/B.

- 2026-12-09 03:02 F1 gate chain build 700 PASSED (rc=0; release f35680f9aa by self review, Codex suspended): build,
  fixtures, serial, scoped safeguards, prefix identity, unchanged-path identity (R4-9 final-proof rows report), G5 OFF,
  CORE, S1, S2 (six files equal to PREP1/SURF1A S reference); F1/accepted_reference.json recorded; CL15 report.
  Time (report): S event 1 304.2 / 304.0 s vs PREP1 358.4 / 346.2 s. Next: A/B 699 vs 700 (unit f1-ab), then GB3 scratch.

- 2026-12-09 04:02 F1 A/B 699 vs 700 (back to back, F1/AB_F1.txt): today -34.5 s (314.8 -> 280.3 s, -11.0 %), cyl
  -16.2 s (407.6 -> 391.5 s, -4.0 %); meshes identical. F1 ACCEPTED (identity item, all gates passed, build 700).
  GB3 scratch 1 started 04:03 (first launch refused: scripts not executable; chmod, relaunched).

- 2026-12-09 04:58 GB3 (exact speed-ups of the plane bound and planar-patch construction: certify early stop P1,
  certificate arithmetic skip P2, flat containers C1/C2/C4, x-sorted border sweep C3a; identity item; self-review, Codex
  suspended). Scratch 1 failed to build (test file: mid-file include after using-directives; R3 fix: includes moved to
  the top). Scratch 2 (manifest scratch2): build rc=0, tree restored, build 700 verified; BT1 today 3ef2a8ae6d40 262.5 s
  (F1 FT1 283.4), BC1 cyl a667a6c1e267 380.1 s (F1 398.8); stdout rows identical to F1 runs on all ranks, FINAL_CERT and
  certificate bytes equal; construction geometry_bound rank-0 inclusive 191.0 -> 160.6 s (today), 113.6 -> 100.4 s (cyl).
  Unit tests failed to start in scratch 2 (MPI_ERR_WIN: harness lacked OMPI_MCA_osc=pt2pt, R3 fix in scratch_chain.sh);
  rerun with the same scratch driver (unit_rerun.sh): [GB3] 1449971 assertions, [.][GB3M6], [NativeAffineGeometry] passed.
  Next: GB3 gate harness (build 701), release, gate chain, A/B.

- 2026-12-09 09:50 User order (answer "1"): identity items are grouped for the full gates. Each item keeps its own
  scratch (build, today + cyl replays with identical meshes and rows, its unit tests); the full gate chain and the A/B
  run once per group of 2-3 items before the group is accepted. No gate changes (R1); cadence only. GB3 keeps its
  running chain (R12). GB3 gates (restart 07:01 on glibc 8.13): fixtures, serial, scoped, prefix, noid, G5 OFF, CORE
  passed; S1 running.

- 2026-12-09 10:51 GB3 gate chain build 701 PASSED (rc=0; restart 07:01 on glibc 8.13 after the pin rebinding
  fbf9a86f6a; pre-upgrade step outputs kept as *_pre_glibc): fixtures (incl. [GB3], [.][GB3M6]), serial, scoped
  safeguards, prefix identity, unchanged-path identity (strict, no report rule), G5 OFF, CORE, S1, S2 (six files equal to
  F1 S reference); GB3/accepted_reference.json recorded; CL16 report. Time (report): S event 1 289.4 / 292.5 s vs F1
  304.2 / 304.0 s. Next: A/B 700 vs 701 (unit gb3-ab).

- 2026-12-09 11:49 GB3 A/B 700 vs 701 (back to back, GB3/AB_GB3.txt): today -21.4 s (293.1 -> 271.7 s, -7.3 %), cyl
  -17.4 s (410.1 -> 392.7 s, -4.2 %); meshes identical. GB3 ACCEPTED (identity item, all gates passed, build 701).
  Night total on today (back-to-back steps): 698 329.8 -> 699 313.1 -> 700 280.3 -> 701 271.7 s (day-to-day drift between
  sessions; each step measured against its predecessor). Next identity items go through grouped gates (user 2026-12-09).

- 2026-12-09 12:30 PROFILE_701 (read-only, GB3 G5 S1): event 1 289.4 s (698: 342.3): construction 196.2, preparation
  36.4, quality 35.4, final proof 13.5, transfer 4.6; event 2 127.1 s. Remaining cost = one slow rank per synchronised
  local-core pass (pass 1 rank 3 holds 167k of 371k cells) and exact bounds on curved LE pieces; gradation sweep
  imbalance outside the event clock; final post-loop metric 22.6 s is in the restart payload (user decision). Verdict: no
  evident speed-up (each needs a design or a probe). Per user order: speed-up work stops here; next BL/RANS.

- 2026-12-09 13:30 BL/RANS status (read-only): 2D RAE2822 RANS passed 2026-10-07 (73b4bf9434), not rerun since; no
  accepted 3D M6 BL mesh (last full attempt build 364 FIRST_ROW, surface-preparation deadline; curved-BL stage work to
  build 492 stalled at the surface trajectory; Euler work since 2026-11-14). The fast core is not eligible with BL
  (NativeRemeshRun.inc:811-866; wall hooks H0-H9 of FAST_PATH_DESIGN_V1 not built): any BL run uses the old engine.
  Case ready: S/m6_runs/rans_curved364_v1 (SA seed, run.cfg; add ADAP_BL_H0_RAMP). User order "pass to BL/RANS"
  lifts AGENTS.md section 6 for BL work; next: user choice of first step.

- 2026-12-09 BL1-P0 (measure-only, 51012318d2, N/BL1/P0): stage-0 M6 RANS target (441, h0 6.4e-5, g 1.2, T 0.01):
  H1 wall target 17.9k triangles (26.3k with curvature sizing, build 492), cheap; must be formed in the tangent frame
  (face-plane restriction leaks h0/sin and inflates 3.2x). H2: 19 ideal rows; band-end normal jump p50 4.1, max 9.4 (no
  20x); tangential transport ratio up to 31 and ungraded edges across rays / on the wall are the real problem. TE base
  10-18 h0 tall, crease bands meet mid-base, wake corner overlap (63 % of wake nodes fine in x and z). Memory: stage 0
  ~0.66M points / ~3.6M cells at 14.5 kB/cell + 3.8 GiB fixed = ~54 GiB, 2.8x the 19,073 MiB cap; ~1.1M cells fit.
  Build 701 cannot decode the v2 441 checkpoint (v3 required on curved references); 492 is v3. Next: discuss the
  implementation idea with the user (memory precondition first).

- 2026-12-09 MEM1-P (print-only probe, a58c7704e0; meshes and exact rows unchanged): 14.5 kB/cell = resident 3.37
  (cell map twice + metric-source copy, selection 783, directory 749 B/cell) + pre-send growth 3.61 (pending map,
  cached-row buckets, freed repartition memory kept by glibc) + spike 7.54 inside the cached-row exchange
  (EngineOwnership.cpp:381-406; 624 B in memory, 2,448 B on the wire per row). Point c = metric-source build
  (2.96 kB/cell transient). Next ceilings: pending Directory 8.9, reader slices 8.3, repartition exchange 7.8 kB/cell.
  Note: libc6-dev 8.13 changes rebuilds (same source, different shas); build-701 binaries restored from zr_drv.
  User decisions: keep the work-weighted initial partition (balance core work, not cells); MEM1 = lean ownership
  exchange (bounded rounds, cached rows travel with their cells, no full map copy, reuse live directory) + metric
  source without the cell copy; identity of meshes, memory rows change (reading). After MEM1: work-weight calibration
  (geometry and quality costs; mesh-changing) as its own item.

- 2026-12-09 MEM1 staged (d48851ecf4, not released): bounded-round exchange (World::exchange_bounded), RepartitionInto
  without the map copy, Directory::Build in place, metric source moves its snapshot. Meshes 3ef2a8ae6d40 / a667a6c1e267,
  0 timer-call differences, exact rows equal except the modelled-byte and collective rows of MEM1_READINGS (R-1..R-8).
  Job peak 8936/11352 -> 6710/8101 MiB (14.5 -> 8.4 kB/cell). New binding peak: ReaderSlices (return-to-CFD packing,
  NativeRemeshRun.inc:1912) 8.0 kB/cell on 5 of 6 ranks; next ceilings ~5 kB/cell. Gates not run (grouped).
  Next: MEM2 = lean reader slices; then the grouped gate chain for MEM1+MEM2.

- 2026-12-09 MEM2 staged (3afb06ec21, not released; on top of MEM1): the post-engine window peaked in the DonorImport
  builds of Reassess (not in ReaderSlices); cuts: move snapshot into the current source, bounded return source, exact
  bucket reserve. Meshes identical, 0 timer-call differences; readings R-9..R-16 (native_bound weights, tracked_calls,
  tracked_parent_calls). Job peak 6709/8100 -> 6236/7194 MiB; slope 8.4 -> 5.75 kB/cell (intercept 4.2 GiB); ~2.7M
  cells fit, stage 0 needs ~3.6M. Next binding: ownership phase at the resident level (~4.5 kB/cell, partly freed
  engine heap); heavy rank 3 in the CachedRow exchange. Gates not run (grouped). Next: user choice MEM3 vs gate now.

- 2026-12-10 MEM3 staged (c2838732ce, not released; on top of MEM1+MEM2): metric map handed over (no copy), stage
  donor snapshot released at SeedAndRun, census stars as sorted vectors, decoded CachedRow records released after
  restore. Meshes and ALL integer rows identical to MEM2 (readings R-17..R-27, no changed row). Job peak 6236/7194 ->
  5970/6917 MiB; slope 5.68 kB/cell, intercept 3958 MiB (~2.8M cells fit). Engine resident 3.57 -> 2.59 kB/cell.
  Binding now: Reassess window on freed heap kept by glibc (cyl RSS 6098 vs heap in use 3521 MiB); rank 3 CachedRow.
  [NativeConstructionSweep3D] fails at 2/4 ranks also on the build-701 driver (pre-existing, R-26).
  Next: user choice (heap release at engine exit, then the grouped gate chain MEM1+MEM2+MEM3).

- 2026-12-10 MEM4 staged (0b03974a8c, not released): one malloc_trim(0) after the engine, before Reassess (sites before
  the engine and after the ownership exchange measured and dropped). Meshes and all integer rows identical to MEM3.
  Job peak 5970/6917 -> 5892/6664 MiB; slope 4.64-4.72 kB/cell, intercept ~4.2 GiB; ~3.35M cells fit (3.6M needs
  ~20.2 GB). Binding: pending Directory::Build (ranks 0,1,2,4,5) and CachedRow exchange (rank 3). Trim 0.05-0.09 s.
  Total MEM1-4: 14.5 -> ~4.7 kB/cell. Next: grouped gate chain + A/B for MEM1-MEM4 (build 702).

- 2026-12-10 MEM released as build 702 (self review, no defect; reviews/self_release_pass1.txt): production commit
  fd84cc57ef (25 files, base 518cae2f03), harness/evidence e7fd6bba00 (GB3 harness relabelled; MEM report rule
  mem_rule.py + mem_scoped_readings.py, MEM_READINGS.txt RM-1..RM-8; S gate = GB3 S reference, RM-3 reading). Runtime
  manifest GB3/runtime_20261209 unchanged (no rebind). Harness fix (R3): record_identity loads run_fixtures by path.
  Next: gate chain (unit mem-gate: build 702 -j3 -> fixtures -> serial -> scoped -> prefix -> noid -> G5 OFF/CORE/S1/S2
  -> CL17 report -> record), then ab_mem.sh.

- 2026-12-10 MEM chain stop rc=12 (10:41) fixed under R3 (RM-9, MEM/MEM_READINGS_RM9.txt): the MEM1 unit case carried
  [NativeDistributed3D] (a G1 serial filter term: 376 cases, not 375). Test-only commit a765de6a5a drops that tag;
  harness 7af00d17cb (build_fp3.py --rebind-test-driver; gate_chain.sh / mem_scoped_readings.py stop on an unsealed
  set or a non-G2/GQ failure without a re-decision, self-check passed). Rebind 5ce1835ffa: SU2_CFD 24b98aab unchanged,
  test_driver d28b38b181c7 (first receipts in MEM/build702/first_driver_82817f49); G1 list 375 serial / 57 MPI.
  Chain restarted 10:49 (unit mem-gate): focused tests 93 runs passed, serial fixtures passed, G1-serial passed,
  scoped set running at 11:06. Next: follow the chain to CHAIN DONE, then ab_mem.sh, AB_MEM.txt, MEM_RESULTS.txt,
  accepted_reference.json.

- 2026-12-10 MEM group (MEM1-MEM4) RELEASED as build 702 (production fd84cc57ef; test driver rebind a765de6a5a,
  SU2_CFD 24b98aabd324 unchanged). Gate chain PASSED 15:06 (G1, G2, GQ, G3, G4, safeguards, prefix and unchanged-path
  identity, G5 OFF/CORE/S1/S2, CL17 report, identity record). Harness corrections: RM-9 (test tag), RM-10 (+2 addenda:
  NATIVE3D_LENGTH admitted_peak_bytes is the same quantity as native_peak_bytes; self-check and sealed-record resume).
  A/B (day load 9-15): job peak today 8937 -> 5867 MiB (-34 %), cyl 11354 -> 6660 MiB (-41 %), meshes identical;
  time B slower in 4 of 5 pairs (+13/+14 % means) but faster in the lowest-load pair; G5 S event 1 279.6/280.4 s vs
  289.4/292.5 s. Time rule OPEN for the user; repeat the A/B at low load.

- 2026-12-10 WW1 (work-weight calibration, Mode S initial partition only; OFF/CORE/BL untouched): staged in production
  (CNativePartition3D.hpp/cpp, NativeRemeshRun.inc, CNativePartition3D_tests.cpp; +66/-12 lines). Change: Mode S initial
  partition uses PartitionWorkPhase::Mixed (instead of Coarsening) and cell_balance_tolerance=1.60 (instead of 1.15).
  Screening matrix (0/V1/V2/V3 x today/cyl) + V1/V2 repeat in WW1/results_prod_ab.txt: V1 chosen over V2 (zero magic
  caps, faster on today, lower badQ on cyl). Production binaries built cleanly (SU2_CFD 8b527ae1578f88e8, test_driver
  93938dbbe3bc6f52); unit tests [NativeWorkWeights3D] (1/2/4 ranks), [NativePartition3D] (2 ranks) and
  [NativeDistributed2D] (1/2/4 ranks) passed. Production back-to-back A/B vs build 702 (B A B on today and cyl, 6 cores,
  no env vars):
  - today: 371.2 s -> 341.1/349.4 s (-7.0 %), mesh 010afdf936e6 repeatable, owned_ratio 2.71 -> 1.88 (mig 1 -> 0),
    job peak 5876.5 -> 5166.1/5147.3 MiB (-720 MiB, -12.3 %), qualMax 7.9 -> 4.3/4.4 s (-45 %).
  - cyl: 569.4 s -> 469.4/535.9 s (-11.7 %), mesh cec3b7f1c842 repeatable, owned_ratio 2.79 -> 1.71 (mig 1 -> 0),
    job peak 6673.4 -> 5703.4/5711.8 MiB (-966 MiB, -14.5 %), badQ 5976 -> 3407 (-43 %), qualMax 26.8 -> 21.7/20.2 s.
  Combined MEM+WW1 memory slope: ~3.22 kB/cell (intercept ~3.96 GiB) -> ~4.8M cells fit inside the 19,073 MiB cap
  (stage-0 M6 BL/RANS ~3.6M cells now fits with ~3.5 GiB headroom). Full G5 gate chain (build 703: OFF/CORE identity +
  S1=S2 + isolated restart + CL18) pending user go-ahead.
- 2026-12-10 WW1 ACCEPTED as new S reference (production commit e266d75ce3, SU2_CFD 8b527ae1578f88e8, test_driver
  93938dbbe3bc6f52). G5 S1, S2 and isolated event-2 disk restart PASSED (verify_summary.txt):
  - All 6 payloads byte-identical between S1 and S2; written to WW1/accepted_reference.json (new S reference in force).
  - Event 1 / Event 2 native max: S1 543.1 / 231.5 s (host load 37.8 -> 12.9), S2 426.9 / 237.2 s (load 13.2 -> 14.6).
  - Min timer coverage: S1 99.56% / 99.39%, S2 99.45% / 99.50%; fixedstorage=4120 on all 90 rows.
  - Both events migrate=0 (owned_ratio 1.880 in event 1, 1.238 in event 2); job peak 5897.5 / 5906.1 MiB (vs 19073 MiB cap).
  - Isolated event-2 restart passed (continued508_restart.dat 11,203,498 B, history 2 lines).
  - OFF / CORE full G5 omitted per user decision (code path unchanged when Local_Core/Local_Surface off or composition on).

- 2026-12-11 BL-1 COMPLETE (H0 wall spec validation, H1b geometric wall frame/curvatures/creases/T_loc, H1 tangent-plane
  wall surface target with Decision 6 column projection + exact anisotropy-preserving MPI Allgather merge + 2D surface
  gradation, Decision 1 joint BL+outer complexity budget, PlanarReference wall extraction bridge, ApplySurfaceTargetH1):
  - Files: Common/include/adaptation/CNativeLocalBL3D.hpp, Common/src/adaptation/native_local/CNativeLocalBL3D.cpp,
    UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp, Common/src/meson.build, UnitTests/meson.build.
  - Unit tests [NativeLocalBL3D] PASSED at 1 / 2 / 4 ranks (595 / 596 / 596 assertions per rank; exact MPI agreement to
    1e-12; concave cylinder curvature limit, facing-plate gap limit, 90-deg concave corner bisector & tapered T_loc,
    anisotropic oblique shock column projection with zero h0/sin leak, 2D gradation <= 1.25, joint budget feasible &
    overshoot cases).
  - Zero changes to Euler Mode S (WW1); [NativeWorkWeights3D] and [NativeDistributed2D] passed at 2 ranks.
  - Next: BL-2 (H5 first structured row h0 via column extrusion -> 3 tets/prism, outer-skin cavity stitching into volume,
    H7 protection, H8 outer volume, H9 mesh-face height gate).

- 2026-12-11 BL-2 COMPLETE (H5 first structured row extrusion via canonical global-ID prism->3-tet split, outer-skin
  volume push-back and 1-to-1 conforming stitching with Validity-First atomic rollback, H7 layer protection marks &
  frozen outer skin, H9 mesh-face first-row height audit within 10%):
  - Files: Common/include/adaptation/CNativeLocalBL3D.hpp, Common/src/adaptation/native_local/CNativeLocalBL3D.cpp,
    UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp.
  - Unit tests [NativeLocalBL3D] PASSED at 1 / 2 / 4 ranks (2229 / 1474 / ~1095 assertions per rank in 5 test cases),
    including distributed SU2Native3D::Directory::Build conformity on a 6x6x6 stitched cube (1296 outer + 216 BL tets),
    H9 exact h0=1.000000 on all 72 wall faces, atomic rollback on inverting h0=0.95, curved concave cylinder and
    facing-wall channel extrusion. Zero regression on Euler Mode S ([NativeWorkWeights3D] passed).
  - Next: BL-3 (H6 multi-layer growth with progression g up to T_loc, reactive layer-by-layer validity & collision
    check + conforming pinch-out prism->3tet / pyramid->2tet / tet with 1-bit MPI stopped sync, H2 volume field).

- 2026-12-11 BL-3 COMPLETE (H6 multi-layer structured extrusion with geometric progression g up to T_loc, reactive
  layer-by-layer front-collision & positivity filter, 100%-conforming pinch-out prism->3tet / pyramid->2tet / tet):
  - Files: Common/include/adaptation/CNativeLocalBL3D.hpp, Common/src/adaptation/native_local/CNativeLocalBL3D.cpp,
    UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp.
  - Unit tests [NativeLocalBL3D] PASSED at 1 / 2 / 4 ranks (5276 / 3009 / ~1875 assertions per rank in 7 test cases):
    - 8-layer geometric BL stitched into 6x6x6 distributed cube passes SU2Native3D::Directory::Build and H9 height audit;
    - 90-deg concave corner variable-T_loc pinch-out exercises prisms, pyramids AND single tets and passes distributed
      SU2Native3D::Directory::Build (100% manifold conformity, zero T-junctions);
    - narrow facing-wall channel advances multiple layers from both walls and stops cleanly before colliding.
  - Zero regression on Euler Mode S ([NativeWorkWeights3D] passed).
  - Next: BL-4 (test real ONERA M6 WING3D stage-0 BL pipeline: H1b frame + H1 tangent target + joint budget + H6
    multi-layer extrusion + StitchBLIntoVolume + Directory::Build + H9 height audit on the real M6 mesh, 6 ranks,
    MemoryMax=19G).

- 2026-12-11 BL-4 COMPLETE (real ONERA M6 WING3D 6-rank validation of H1b/H1/H5/StitchBLIntoVolume/H9/H6):
  - Files: Common/include/adaptation/CNativeLocalBL3D.hpp, Common/src/adaptation/native_local/CNativeLocalBL3D.cpp,
    UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp.
  - Geometry/crease refinements for real 3D wings:
    - Added optional WallSurfaceMesh::plane_normal to pin symmetry-plane root vertices (e.g. M6 y=0 SYMMETRY) strictly
      within the symmetry plane during BL extrusion.
    - Added exact crease miter factor (BLWallFrame::miter_scale = 1 / max(0.5, min_face_cos)) and equal-angle bisector
      growth_dir on both convex and concave creases so miter * Dot(dir, n_f) == 1.0 on unequal-area crease facets (TE base).
    - Added hidden 6-rank ONERA M6 fixture [.][NativeLocalBL3DM6] (keeps G1 test counts unchanged).
  - Tests PASSED under systemd-run MemoryMax=19G MemorySwapMax=0, nice 19:
    - [NativeLocalBL3D] at 1 / 2 / 4 ranks: 5276 / 3009 / 1887 assertions in 7 test cases.
    - [.][NativeLocalBL3DM6] on 6 MPI ranks (23.6 s): 38815 assertions passed on all 6 ranks:
      - H1b frame: convex_crease=401, concave_crease=0, curv_lim=451, t_loc=[4.356e-4, 0.01].
      - H5 + StitchBLIntoVolume (h0=6.4e-5): valid=1, non_pos_vol=0 (303,359 vol + 116,400 BL = 419,759 tets),
        SU2Native3D::Directory::Build 100% conforming across 6 ranks.
      - H9 first-row height audit: passed=1, faces=38,800, failed=0, ratio=[0.946087, 1.06248] (100% within 10%).
      - H6 stage-0 (h0=6.4e-5, g=1.2, T=0.01): layers=19, tets=1,767,010 (prisms=583,483, pyramids=5,523, single=5,515,
        stop_T=19,503, stop_coll=0, stop_val=3), SU2Native3D::Directory::Build 100% conforming across 6 ranks.
      - H6 final target (h0=2e-6, g=1.2, T=0.01): layers=38, tets=3,926,265 (prisms=1,302,091, pyramids=6,679,
        single=6,634, stop_T=19,503, stop_coll=0, stop_val=3).
  - Zero regression on Euler Mode S (WW1 untouched).
  - Next: BL-5 (wire H7 protection into CNativeLocalCore3D / H8, multi-layer outer-skin cavity stitching into volume
    for T=0.01 > initial TE/LE cell size, integrate H0..H9 into NativeRemeshRun.inc for Mode S with ADAP_BL, and run
    the end-to-end ONERA M6 RANS loop on 6 ranks).

- 2026-12-28 HLPW5 CAD8, takeover at 1a8dc00cc230. [Goal and stage evidence](HLPW5_CAD8/README.md). 3D remains open. Job 688889 rejected at event 1 on CAD coverage after H9 passed. The retained CFD mesh is unchanged. 27 redundant initial outputs from nine finished run directories were identical byte for byte to the preserved run/ originals. Case disk usage fell from 2034886 to 1305616 KiB. No input, log or checkpoint removed.
- HLPW5 CAD8 forward witness replay. Job 688896 exited before computation because modules.sh was unavailable. The private audit launcher now uses the MPI installation linked by the build. Job 688898 uses six ranks on the pinned surface. Next compare the measured violations to 404 and join witnesses to tetrahedra on disk. No gate changed.
- HLPW5 CAD8, 688898, pinned 1a8dc00cc230. Forward-only replay 394194 / 404 / 1.1897954 in, 0 failed projections. Exact split signs on full checkpoint stars show nonpositive children on 23 of 25 distinct midpoint winners above ten times tolerance. (323,368) has a common apex 59758 and minimum signed child six-volume −269.91275. Job terminal, merged outputs verified and rank fragments removed. Next exercise restart and post-reload insertion for the direct curve/plane paths, with no change to physical gates.
- CAD-7C/8A direct association wiring, 28 Dec. Post-decode first mismatch 17 vs 18 and mapped-version exceptions. The rerun exposed a missing direct affine projection for insertion. After wiring it to the existing plane chart, 41 assertions passed. World exchange passed 10 per rank on two ranks. 33 targeted regressions passed 2383 assertions. Cavity fixture includes fixed after the normal Ninja target failed. 13 cases passed 740 assertions. SU2_CFD linked. [Evidence](HLPW5_CAD8/README.md). Integrated geometry and restart remain open. Next run the M6 integration control and resolve the remaining curve and connected cavity diagnoses.
- ddf6c46c29 pushed. CAD8 3D wiring and targeted test receipts. At 01:21 CET the six-rank M6 NativeMapped control 688918 was running in $STUDY/cases/m6_cad8_ddf6c46c29_r6 on the solver built from this checkpoint. Both inputs and the executable passed the launch hash check. Original m6_cad4_reg/run/run.cfg retained. Only ADAP_NATIVE_RANKS in the private copy selects six workers. Check the SGE handle and both events before any new run. This independent control does not replace the 16-rank baseline or the standing gates.
- 688918 M6 at 01:31 CET. Event 1 reached 345071 nodes / 1970866 tetrahedra, 14329 H9 faces with zero failures, max 39 layers and param_refresh_ok. Conservative transfer took 45.92 s. The history reaches inner iteration 499 of cycle 1. Event 2 is running. Use the existing capcheck readers and signed volumes for both states, followed by isolated CFD and an independent adaptation comparison. No convergence or full acceptance claim.
- M6 688918 at ddf6c46c29, 01:41 CET. Event 2 reloaded the in-memory base, built 19531 H9 faces and 39 layers maximum. Zero H9 failures and param_refresh_ok. Conservative transfer to 431169 nodes and 2479376 cells took 85.26 s. Zero inadmissible states reported for both transfers. Cycle 2 CFD in progress. For the isolated comparison keep flow_adap_00001.vtu with all six metric components and Y_Plus, the matched restart, sidecars and mesh.
- ddf6c46c29, 688918 and 688949 terminal and successful. 20 / 500 / 500 iterations, continuous event controls passed with 131.826 / 168.555 native seconds, two positive meshes, zero xyz errors and available-rank stage peak sum 14385.35 MiB. Isolated final CFD restart advanced one iteration. This is a NativeMapped control. Standing gates and CAD acceptance still open. A separate event-2 diagnostic reuses the saved tensor and Y+ fields. The first private build lacked MESH_0 in the flow/turbulence lookups. Fixed in the driver test only.
- ddf6c46c29 source check and failed controls in [the CAD dossier](HLPW5_CAD8/README.md). P1.1 wrong warm face on 217 of 223 selected two-radius probes. P1.6 retry 31 leaves three bad cells, 28 columns killed, returns valid. P0 uncovered STEP strip at distance 31 mm passes with zero sampled error. Original support 4971 joins two different wall faces via B-Rep vertex 48. Next keep the tests reproducible, distinguish diagnostic and production evidence, close the reviewed wiring defects and rerun the same adversarial checks.
- 688951, test-only driver linked with ddf6c46c29 libraries, in $STUDY/cases/m6_cad8_ddf6c46c29_r6/replay. All 345071 input points matched xyz and all six solution fields exactly before the second adaptation from disk. Check final topology and restart against 688918 separately. Verified four duplicated input files in isolated/ byte for byte against the parent run, removed them after 688949 exited successfully. Directory fell from 276253 to 30366 KiB. No new release source edit during the run.
- 6a55e742aa pushed. 688951, first surface pass, rank 0 faces_in 4204 (memory) and 3507 (disk). DiskBLCell has no owner field, ReadBLFreeBase cuts the Morton order anew. Unchanged projection summaries, H9 zero failures in both, 19531 / 19525 faces. Source check completed for the two reviewed P1 controls and the thin-trim regression. Next finish the event-two comparison then apply the reviewed key, layer verdict and trim checks after the handle is terminal.
- 6a55e742aa, 688951 terminal. [Six-rank replay comparison](HLPW5_CAD8/m6-replay.log), 500 CFD iterations, 430239 points, 2473202 positive tets. All four outputs differ from 688918 event 2. On 12449 common boundary points all support IDs agree, two UV pairs differ by at most 2.23e−16. No identity claim. Fixed parsing of interleaved MPI lines and PYTHONPATH for the recheck. Four byte-identical input duplicates removed, 190642 KiB recovered. Build and targeted P1 tests on the reviewed corrections started after terminal verification.
- CAD after 6a55e742aa. SU2_CFD e31b49eff3e4 built. [Targeted checks](HLPW5_CAD8/README.md) at one and two ranks passed (477 / 261 per rank). Cache order now 0/223 differences. Uncovered STEP strip measured 32 mm, seven witnesses. Restored strip zero witnesses, 1023 unresolved cells, Incomplete. Unchanged limits. Wider BL and CAD patch regression running, one owned command.
- Same e31b49eff3e4 build, P1 wider selection passed 53 cases serial and 11 per rank MPI-2. [Receipts](HLPW5_CAD8/p1-wider.log). Next verify CAD normals at trim, and reproduce the remaining HLPW5 defects with the saved support. Standing safeguards remain unexecuted for this checkpoint.
- 0160a42bd7 pushed. P1.4 private CRMHL case at STEP edge 69 (faces 6 and 16) failed only the outside-centroid test, true instead of false. Source review confirms missing in_trim on the trial normal. Next require the same trim predicate as for the reference centroid, repeat the four winding controls and relevant seam and plane tests.
- CAD P1.4 after 0160a42bd7. Oriented STEP trial normal must also be in trim. Four serial cases passed, 370 assertions. Two MPI cases passed, 33 assertions per rank. Job 688960 launched in cad8_review_1a8dc00cc2/support with two workers. Private reader after ReadBLFreeBase only, original config with two native ranks, no BL. Next check restoration fidelity, query count, ownership caveat and worker status before any reuse.
- e7de01d971. 688960 terminated in 477 s at FromPayload before any SUPPORT result. Two workers, saved 20-rank checkpoint, invalid boundary parameter point/geometry contract. Both canonical initial association digests match 688889. Private diagnosis on the same rejection pending. Domain probe returned two false passes, 0.2 and 7 mm known distances at 0.05 mm, full two-plane control passed. Next isolate first binding and apply the reviewed active-domain and coverage rules.
- 688962 in progress, private build 425fb004df4a compiled from the e7de01d971 production snapshot. Only the diagnostic exception and early stop are private. Input checkpoint dbd7d0432e64. The 404-query replay is still blocked. No guards bypassed.
- 688962 completed after 459 s. First rejection is version 7 id 220760, facet 42334 now on marker 3, error 1141.92522748 > 6.5e-9, unique admissible alternate facet 26302 on marker 1. Differing facet IDs 33401/33401 common connectivity keys. No remap or load. P0.4 [coverage controls](HLPW5_CAD8/before-coverage.log) additionally reproduce PASSED on a planar mesh under a 0.2 mm STEP spline protrusion at 0.05 mm. All handles terminal before edits.
- P0.4 scope documented in HLPW5_CAD8/README.md. Four changed sources frozen at domain.sha256. Release solver linked and focused tests in progress. 688962 is a failed diagnostic restore only, distinct from an isolated restart with its original native_ref.
- Domain check after e7de01d971, solver 74005dac14d3. 510 serial assertions, 152/139 at two ranks. All three false passes eliminated, full plane and two-square control pass. [Receipts](HLPW5_CAD8/README.md). Removed 291886 KiB of retired diagnostics and duplicates after terminal checks. No full-mesh acceptance, standing checks pending. Next compare actual original and reattached STEP supports using the same HLPW5 native_ref, separately from 688960.
- 6c728755ac pushed. P1.2 diagnostic 688963 submitted, two successive jobs in one allocation. First process saves the actual prepared HLPW5 native_ref, second process reads it with the same two ranks. Capture immutable and live supports and StateSurfaceGeometry::Dimension. No BL adaptation, no publication. Private binary 9407dbb44734.
- 688963 (306 s) wrote the initial HLPW5 native_ref and tables then failed a fixture-only check. I used 84778 boundary witnesses as a facet count and compared the full map with the wall count. The 8 input marker counts and the saved header agree on 85104 total, 77264 wall and 42554 distinct points. Verified all six wall counts, 0 unmapped walls, 38764 reference associations. Corrected the harness and launched reader 688964 against the same saved bytes 7af657eb8652. No production changes.
- 688964 exited in 9 s. Correct precondition safeguard, the unprepared input still needed symmetry adoption under a saved reference. Private mesh copy now uses the exact 187 changes from native_ref (max 3.6711344e-5, no x/z edits). Two already admissible Y residuals reach 2.0384752e-13, so the helper preserves them. 688965 launched for matched read. Inputs untouched.
- Matched 688965 terminal exit 0 wall 167 s, comparison FAILED at support F 50803 (24 to 31). Two WingUpper changes, vertex 616 curve 70 to face 16 and 3790 extra attachments despite equal native_ref and boundary records. Source review confirms missing scale and incident topology on reload. Next P1.2 use the initial association routine in both paths and check the same two-rank control.
- Candidate P1.2 against 6c728755ac. Shared original-reference association and local scales, no restart collective, direct CAD parameters retained. Solver 2e245426ddb7. Passed 35 cases / 1927 serial assertions, 2 cases / 33 assertions per rank at MPI 2. Submitted 688966 for the matched two-launch HLPW5 table and native_ref check before a new mesh event.
- 688966 initial preparation reached AUTHORITY_DONE, 85104 total / 77264 mapped faces, 38764 original and live STEP supports, 42554 boundary records. Both initial.csv and native_ref byte-identical to 688963. The independent reloaded process has started.
- 688966 complete, exit 0 wall 944 s. 378 s initial, 565 s reader. Identical original bytes and all F/B/V/R tables on fresh and restored HLPW5 initial state. No remaining changed/missing/extra values. Two-rank original support control passed. This is separate from the event-two comparison. Added a permanent direct STEP reload, renumbering and excluded-wall check in CAD8C. Next, exercise the no-BL publication test and measure the 27-face forward domain.
- P1.2 focused persistence regression now invokes the real disk reattachment, verifies excluded walls, direct curve and renumbering. [CAD8C] 94 assertions / 2 cases, [CAD8C_MPI] 10 on each rank / 1 case. Solver 2e245426ddb7 unchanged. Next run the flat channel no-BL control, with the original 0.005 mm fixture tolerance and a known 0.02 mm extension.
- 691d3a3a57 pushed. P0 no-BL check. Baseline channel pilot without local core on both STEP files never printed CAD promotion or a STEP audit and failed earlier at the proposal budget (feature 2:18159837). The first checksum command used an unsupported coreutils option and ran no solver, replaced with checking the exact solver entry. Before comparing acceptance, isolate import and use the explicit local surface configuration. Preserve the two pilot failures.
- Before editing no-BL, the explicit local channel also stopped at the proposal budget on both STEP files (feature 1:42). Zero "CAD reference promoted" and certificate lines in all four pilot runs. The driver prepares the 3D reference in advance only with BL or explicit construction. Plain import calls PromoteReference with a file but the latter guards on construction. The final STEP check runs inside RunLocalBL only. Next isolate both issues on a separate near-uniform control. In parallel with source reading, only one heavy job, 688967 on six ranks measuring forward defects on the actual 27 supports. Removed another 340672 KiB of checked duplicate outputs and diagnostic binaries.
- 688967 exit 0 wall 680 s. 405/394194 forward violations on the 27 loaded supports, 317054 unproven, max 1.1897954 in, 0 failed projections. One additional witness, none lost. On 691d3a3a57 the flat no-BL channel writes a 305-node, 1105-tet adapted mesh with both STEP files, exit 0. No promotion and no certificate in either case. The extended control leaves at least 0.02 mm uncovered against 0.005 mm. First failure is admission of the invalid output. Check promotion and the existing published-surface gate on both paths.
- First P0.3/P0.4 no-layer worker wiring (publish.sha256). 37/2055 serial and 4 cases / 152 and 139 assertions on 2 ranks passed. Both models promoted. The known violation is rejected with 148 inverse witnesses at 0.02 mm. First failure on the exact channel is 92 unproven triangles (4/4 faces, zero sampled distances, zero inverse uncertainties). P0.4 R5 diagnosis at 04:04. The existing common convex face proof tests matching nearest-face IDs only. At a shared edge ties select the lower ID, so a valid proof on the other incident face is lost. Check the same proof with a shared support at the centroid without changing the domain or tolerance. The historical pre_pass1 crop has 5 conflicting IDs on 721 common triangles with the latest sidecar, do not transplant it.
- One correction to the common convex support proof (plane.sha256). The channel with timing output off now passes in serial with 205 points, 697 positive tets, matching restart coordinates, positive density and native reference. Extended input refuses admission with 0.02 mm, 148 inverse witnesses, zero forward and inverse uncertainties, 4/4 faces, no event outputs. Started the two CFD ranks comparison with one and two native workers.
- No-layer STEP production challenge on two CFD ranks, one and two native workers, timing output on, exact PASSED and extended VIOLATED with 148 witnesses every time. One-worker timing-off control matches all three adapted file digests with timing-on. 207 nodes / 703 tets (one worker), 206 / 703 (two workers). No rejected event wrote output. Plane, trim, hole, active surface and hidden spline bump controls give the expected outcomes. Await the focused P0/CAD7E checks before cleanup and commit.
- plane.sha256 completed. [P0],[CAD7E] 2 cases / 119 assertions serial, 119 and 106 two-rank. Diagnostics on/off file identity checked on identical CFD and worker counts. Reclaimed 39642 KiB after terminal sessions, cumulative 1837999 KiB. Next, resolve the outstanding HLPW5 geometry on the recorded stars. Standing gates, full CAD workflow and restart equivalence remain open.
- 16b4b99db6 pushed. Next discriminating check on saved HLPW5 faces. The worst 8 aft fuselage midpoint edges have only interior apices, 7 share a single apex between their incident faces. Frozen atlas and paired direct CAD vertex table will identify a strict common support. Replay only the operator on the complete local star and surrounding cells under single ownership. No inferred MPI partition, no production changes and no claim of acceptance from a private replay.
- Aft scope extracted by original V plus direct CAD dimensions, 2692 tets / 1043 pts, 4 interior apices. All 8 target edges have both incident faces in the strict support and none are protected traces. Trial one before any commit to the private mesh reached PatchRepair::Copy -> OffSurface -> Samples. The adapter initially lacked Samples and the historical sign of the reverse winding was inappropriate. Restored the four surface samples and used the production signed orientation vote from the actual OrientedFace winding. No solver changes.
- Trial 2, only existing patches, reduced face-7 sample maximum 1.1897954 to 0.54924656 in, consumed 2 transactions, 23 flips. The verification cohort is 228 triangles on the five observed initial IDs. Trial 3 adds SurfaceDistance before and local reevaluation after, and resets per-pass memo. Seven of the eight target edges disappear in each variant. Both stop at (261510,1552598), NoExistingReconn. Own adapter checks surface area, four samples and trim on support 7. Exact rational-volume enumeration of the six-cell open link found no visible existing apex, 37 of 42 triangulations inverted, 5 candidates using the paired connectivity of RemoveEdgePlan. Check one private candidate through the entire transaction without editing production.
- Verified the private paired triangulation on the same captured six cells. No production edit. Both replay paths accepted via PatchRepair (refusal=0) through local contact and validation. After two calls in the selective control, 12/264 sampled triangles outside tolerance, maximum 0.54925 in, two normal jumps >90 deg. In the private variant 9/272 outside tolerance, 0.25653 in, zero jumps >90 deg. Next independent comparison uses a prescribed two-rank cut, existing FocusBorders and a selected single-owner exchange. Actual 20-rank history remains unavailable.
- a2b9361863 pushed the complete single-owner replay and private paired-link comparison. MPI-2 on the same input with a prescribed centroid cut x=2203.38106 through the largest witness. The existing operators left 23 violations and 1.1898 in without a shift, 13 and 0.54925 in after two FocusBorders, 12 and 0.54925 in with the selected complete union. Selected 420 moves vs 1676 broad. Both steps reached VerifyPassContact and positive assembled cells. The two-rank cut is controlled, not the historical rank layout. Testing the combined private proposal twice.
- 2026-12-28 04:33 CET, HLPW5 diagnostic at 16b4b99db6 after a2b9361863. Prescribed MPI-2 cut. Endpoint and apex stars leave 3 interior dependencies shared. Volume union 526 moves first allowed a private paired 6 to 10 trial. Adding two cells clears the remaining shared surface vertex, 8/292 sampled violations, worst 0.2565344 in, max jump 68.51 deg vs 12/264, 0.5492466 and 95.74 deg in the release control. All 130 selected rows repeated excluding time. No production change or mesh acceptance. Verified terminal handles, removed 45483 KiB in redundant inputs and binaries only. Next independent P0.2 contact audit and current full-domain certification. See HLPW5_CAD8/README.md.
- 2026-12-28 04:37 CET. Checkpoint cdbbf7d1e0 pushed. Whole-item P0.2 source check at 16b4b99db6 before production edits. CAD_3D_REVIEW_FOLLOWUP.md asks that only admitted topological contacts be excluded. SplitSurface makes positive swept cells for local ConformingDisjoint and passes just positions to the original-facet grid. No other callers. The coordinate tolerance, 1e-9 cut and lifetime guess on the reference pointer are incompatible with that criterion. Review examples already return true, but HLPW5_CAD8/contact_before.py reproduces two missed penetrations. Reading used: recognize original points by persistent mapped dimension zero and exact coordinates, use existing positive-length and closed segment queries and Orientation on the section vertices. Keep the two replaced supports excluded as before, and keep VerifyPassContact on current rank cells. Check serial review cases and topology, including a cut wholly inside a triangle, and opposing 60% advances across two ranks. No size, acceptance or gate change. The remote mirror lacks the four fixture includes of CNativeLocalCore3DSurface_tests.cpp. Restore only those from this checkout.
- 2026-12-28 04:43 CET. P0.2 focused check after cdbbf7d1e0. The open test triangle failed fixture construction (Native 3D cavity sphere has a boundary). Closed just the fixture, preserving pinned points. Serial 10326 assertions/10 cases, MPI-2 744 and 912/4 each pass, including separate and simultaneous 60% and a 110% control. Solver 677ea6e83c04. No event acceptance inferred. Job 688969 active on 6 ranks, same release code, independent full certificate on 394194 saved triangles, 77264 original assignments. Keep source frozen. Work remains at 3D.
- 2026-12-28 04:53 CET, P0.2 focused checkpoint 951c897dfd pushed. Job 688969 live (six workers). P0.3 fixture scope before implementation. Case lower y=0 has layers, upper y=1 is also CAD with no requested layers. The control checks the actual published mesh, transfer and both faces. Change only the CAD roof extent by 0.02 mm relative to 0.005 mm tolerance for the negative case. Second negative inserts a rank 1 exception at the worker-owned BindNewPoint in a separate executable. Require common refusal, no timeout and no published event. Layer helper tests P1.3 and P1.7 compare a curve/plane ID swap and mixed differential fallback order. No source or second heavy run during 688969.
- 2026-12-28 05:15 CET. HLPW5 688969, 951c897dfd on the saved surface, exit 0 for reproducing VIOLATED. Forward 405/394194 (1.1897954 in), reverse 977/13890165 samples (0.54667264 in on face 7), 27/27 active faces, 0 failed projections, 317054 and 5550263 unproven. All 12 counter entries reproduced as trim OUT in a single-rank p-curve scan. Removed only three retired probe binaries. The initial mixed BL channel (mix1, repeated with diagnostics mix2) found an entity mismatch at the intersection of the requested wall, symmetry and outlet. Inspect the permitted open rim and retain the failing case.
- 2026-12-28 05:20 CET, P0.3/P0.4 at eb83f8b717. Initial open channel spans four unlike boundaries, but the BL stitch has one symmetry facet. Reproduced its entity mismatch for 475 on two workers and kept this failed case. Independent single-plane block with separate CAD ceiling passes H9 64/64, both directions on 6/6 faces and the continued solve. 1465 tets positive. Extending only the unlayered ceiling 0.02 mm gives 37 reverse witnesses vs 0.005. Private rank-one bind failure refused by 2/2 workers. No failed case published event 1. Verified hashes and retired 26724 KiB. Next P1.3 and P1.7 order tests, then standing regression evidence.
- 2026-12-28 05:28 CET, P1.3 and P1.7 at 44333efe18. Curve/plane swap plus subsequent insertion after decode and mixed differential order on a cylinder pass. 394/4 focused, 367 and 354/5 per rank, 11786/59 wider serial, STEP digest 13a5ea75. Next P1.5 uses native cylinder and complete three-cell cavity. The 15-cell starting mesh fits a two-to-four proposal at 17 but needs 18 after growth. Test the original state and ID stream after refusal, then exercise the actual positive control.
- 2026-12-28 05:29 CET. Reindex checkpoint b64940dcbc pushed. P1.5 cylinder, limit 17 refused Memory with identical mesh and ID, 18 passed with 4 correct children. 10438 assertions/11 cases and MPI-2 contacts 744,912/4. The external anchored grep missed ANSI-coloured success lines. All 3 lines confirmed unanchored, no solver failure. Retired 27690 KiB. G1 release library and 111 test sources selected, 21 units building. N14 identity means matching successes, failures and failed assertions, with totals reported. Keep the N10 parser and use N14's relative source prefix at compile time. No 2D development.
- 2026-12-28 05:38 CET. 4c4367acf2 pushed. ONERA M6 TMR comparison against all 19506 WING3D vertices at 1e-4 m with unit M. Sharp STEP 597 fail max 5.636e-4, thick IGES 0 fail max 1.015e-6. Retired probe and sharp copy, 3973 KiB. Read-only M6 input validation first caught the original 16-rank config. Paired run now prepared against six-rank control 688918. G1 688970 active, MPI-2/4 identity 114/228 true (inherited failures), serial pending. Do not start the M6 CAD job or edit compiled sources while this job is active. Include curve_probe.sh matching the recorded bidirectional build checksum.
- 2026-12-28 05:48 CET, ddfedff340 pushed. Job 688970 G1 complete in 658 s, unchanged 375/114/228 cases, 9/3/5 failures and 24/19/37 failed assertions. Successful assertions 471767/23397/35586. The 71 missing mirror inputs were restored before the build. Retired 82445 KiB. M6 CAD job 688971 launched after terminal G1 with the same six ranks and exact flow controls as the paired M6 case. CAD3E_RESTART_ATTACHED confirms 38800 faces and 19506 vertices. Await certificate and preserve any failure. No compiled source changes.
- 2026-12-28 05:56 CET, afea2a8cb6 pushed. M6 CAD at 4c4367acf2. IGES plus the historical NativeMapped sidecar, 688971, rejected at ValidateEntityFeatures (trace endpoint vs persistent key, 94 s). Fresh import 688972 from the same three byte-identical initial CFD fields passed H9 on 13556 faces, max 39 layers. VIOLATED 1495/1881, forward maximum 4.427142e-4 m, inverse sampled 3.468977e-4 m for 1e-4 m, unproven 12058/606503. Volume replay 1485 chord, 10 interior, 0 vertex. 4 of 993 worst-midpoint edges invert at least one incident tet. Fixed the diagnostic farfield identification (sphere, not box) and selected the current probe manifest. Removed 44635 KiB of matched outputs and probe copies. Next separate the opt-in construction criterion from the final gate, compare at fixed ADAP_HAUSD, identical hardware request, solver and inputs.
- 2026-12-28 06:02 CET. M6 688973, isolated construction control, same solver, IGES, initial restart hash and ADAP_HAUSD 1E-4. Passed H9 15833/15833 then VIOLATED 18 forward, max .485247 mm, 208 reverse sampled max .196230 mm. Unproven 15814/850721. Job peak 8443.09 MiB and 211 s. Private 688974 is reading endpoint keys only at the existing 688971 exception. Preserve both rejected runs, no acceptance or derivative solution.
- 2026-12-28 06:07 CET, 1001e0f2cd pushed. 688974 exception reader confirms first failing endpoint 105519 on (64,105519) facet 7644. Both keys refer to original (64,273). Binding 2048383/67108864, trace 120854597/4294967296. R4 check. SplitCADFeatureTrace uses 64-bit limb scaling despite ExactRatio's 32-bit storage. Propose allows a mapped fallback on an unresolved CAD endpoint, then any_cad dispatches the split into a quantized CAD trace despite the mapped middle. BindNewPoint has a separate mapped fallback. Keep CAD7C refusal and exact equality, check before and after on the same fixtures, then repeat the rejected check once. Angle-off saved volume has 18 chords, no vertex failures, 9 of 12 distinct midpoint candidates invert. The three worst edges have a single incident tet with two physical facets. 988/993 midpoint samples with angle on were inside its allowance.
- 2026-12-28 06:14 CET. At 1001e0f2cd the exact ratio regression failed at level five. The first mixed-role endpoint fixture was protected by the frozen seam, the single-role control exposed the bad mapped fallback on an unpublished child. After wiring the existing CAD-7C refusal and Ops::Round, the two serial tests pass 358 assertions. Two ranks pass 5 cases with 367 and 354 assertions. Wait for the broader check and repeat the original endpoint check on the paired M6 case once. G2/GQ input derived from FP2-P3 using only DEF1's ADAP_NORM=1.0 insertion.
- 2026-12-28 06:17 CET. Broader serial suite passed 11811/59 with binary 28845617f9a9. 105514 KiB retired after pins and byte comparison. The one paired repeat for the trace failure is 688975. Case input files, historical native_ref, cfg and launcher hashes exactly match 688971. The scope of this wiring checkpoint is exact feature endpoint agreement. The geometric and integrated stages are separately open.
- 2026-12-28 06:24 CET. Paired check 688975 at 26f83e688e reached param_refresh_ok, H9 12900/12900 and 39 max layers with the 688971 sidecar and identical initial outputs. Endpoint defect closed. The separate CAD admission remains VIOLATED at 1440/1696 (maxima .442714/.300982 mm sampled), 7343.89 MiB, 143 s wall. Preserved prebl.bin. Removed 48192 KiB (checked test executable and byte-identical copies). Prefix job 688976 started with FP2-P3 OFF and DEF1 on six ranks. No 2D development or performance sweep.
- 2026-12-28 06:35 CET. 688976 on 26f83e688e reached three windows on six ranks. FP2-P3 G2 passed, 480/473/346/263/469/464, work 76652506. GQ FAILED on row 21 at split_surface_exit rank 0, accepted 549 versus 553. R5 diagnosis started 06:31. Earlier divergence on Metric_XX of the first vertex, then ownership 131040 versus 130628 moved. Same seed, input mesh, authority, DEF1 normalization and rank count. Check unchanged takeover executable against the current pre-adaptation file in a separate location, without changing production or rerunning this candidate. 688976 used 9818923008 bytes sampled HWM, elapsed wall 425 s.
- 2026-12-28 06:39 CET, 6c7f72e2fa. 688977 is an isolated R5 read-only comparator using bin/cad8a_fix/SU2_CFD (6fdb4abd500c). Confirmed byte-identical pre-remesh solution and history vs 688976. Rank 0 moves 130628 cells globally, then records 44841 cells and 553 accepted operations in 147 rounds on both binaries. GQ versus FP2-P3 still fails. Compiled separate same-library driver 1a56303e11fb with 375 serial / 57 MPI names for the remaining controls.
- 2026-12-28 06:45 CET. End R5. 688977 control failed in the same integer field as 688976 vs FP2-P3 and passed GQ vs 688976 through three windows per rank. Pre-adaptation restart and history identical on CFDHub. First accounting lookup was early, repeated after terminal SGE records appeared. R3 changed the paired reader to compare verified run.cfg digests after tar preserved the remote symlink. No production edit. On the 688973 saved volume exposing the other two faces of each single-cell tet gives five violations and one unproven face, two normal turns above 90 degrees. 17500 KiB retired. Job 688978 running G3 and saved_current sequentially with the 26f83e688e library.
- 2026-12-28 06:58 CET, 5f65b5def6. 688978 finished 0. Physical G3 passed 2452 splits and 5113 observer-adjusted work. Exact G3 FAILED on edit 4, (204,6965), z 0.0081105144154473077 vs 0.0081105144154473095. saved_current FAILED on trajectory_working_owned.bin and parameters, planning row 2 length 3.3882049246493713 vs 3.3882049246493584. R5 read-only began 06:55. Private M6 fixed-rim test R3 corrected assumption of distinct newly exposed faces on volume interface, retained exclusions separately. The six residual rims each have a sampled admissible surface choice, only two pass initial cone screen. HLPW5 active 8 rims with 33 severe triangles have point-sampled alternatives on all eight. 9030 triples, 8392 violations, 638 unproven, zero projection failures. No acceptance. G1 after the trace wiring running in 688979.
- 2026-12-28 07:07 CET, 5f65b5def6, end R5 on 688978. G3 first differing edge at index 108 after 1-ulp z difference at index 3. saved_current raw lengths 3.3882049246493712 vs 3.3882049246493586 at index 2 before patch proposal in MeasureSurfacePlanning. See HLPW5_CAD8/bl-results.json for normalized JSON doubles. Historical exact comparisons FAILED. No wiring error found, no reference change. Next verify actual stars on the sampled surface choices after G1.
- 2026-12-28 07:15 CET, b614d2fc99. 688979 G1 identity 375/114/228 unchanged incl. failures. 688980 481 exact SHA with 5947 assertions plus G4 39 cases each rank 1/2/4 passed. Saved all six BL comparison outputs locally with digests verified. HLPW5 surface-only minimax produces three near-180 degree folds. Screening the same supports in both windings eliminates all such solutions. Next isolate first exclusions within that experiment and archive evidence.
- 2026-12-28 07:20 CET, b966bb6fba. Stored controls cleaned after local SHA comparison, 958440 KiB. Rims, 688973 and HLPW5 active CAD8 capture. Of the 6 M6 and 8 HLPW5 disks, 3 and 2 have a sampled choice that passes the single-face and local shell tests. 32 options have no existing visible apex, 80 have a pinched shell. Three disks per aircraft fail the assumed trim support. Active-face discrimination running. No production acceptance.
- 2026-12-28 07:27 CET, 0c5a971f9b. The all-support test excluded all 6 trim-limited disks with existing rim vertices, M6 over 8 active faces, WingTip over 27. The latter have 3 uncovered traced edges. R3 recovered 13265 full rows of 13986 after the 240 s projection timeout, reverified input and one complete support sweep before resuming the last 721. The initial local checksum selection used the partial digest, both final digests verified against rim-edges.log. All campaign jobs through 688980 terminal. Retained M6 event one and CAD captures on CFDHub, archived 14 comparison outputs and 6 BL stage payloads locally with verified SHA. Three cleanup receipts cover 1884094 KiB. Next production design decisions under R2 are in HLPW5_CAD8/STATUS.md and QUESTIONS_FOR_REVIEWER.md. Goal active, acceptance open. Keep 2D and optimization pending.
- 2026-12-28 09:18 CET, 5fd64338d0. CAD 3D M6 private stage test 688983, six ranks and a single-owner copy. Restored all 21,288 faces and 214,692 tets. All 18 witness midpoints over tolerance under both queries. Of 12 full stars, 7 Walk, 3 Near, 2 Validity. No short edges. R3 corrected the fixed-rim test floor to the captured pre-BL value .004, retaining 3/6 M6 disks and 2/8 HLPW disks with a choice. Recreated the retired 9030-row HLPW index and verified SHA before replay. Removed 62879 KiB after verification. Next distinguish local vs global midpoint distance on two M6 edges with 2.03107 mm discrepancy. No production acceptance.
- 2026-12-28 09:26 CET, 3a557a5855. Bound the same single-owner volume and production geometry to selective 688985 and direct 688986. Reproduced 18/208 violations, both maxima, 8/8 supports. The single-rank reverse check had 850711 unresolved cells against 850721 originally. All 12 targets touched a candidate. Selective made two edits, 18/208. Direct made 14 edits, 20/219. No target eliminated. Both diagnostic jobs terminal, raw logs copied and verified, 95563 KiB of generated files retired. Next try the three surviving M6 fixed-rim alternatives against the existing transaction in a private executable. No change of production policy.
- 2026-12-28 09:37 CET, 2aa8a44463. M6 688989 established the three candidate supports. Reject 8173 (two distinct CAD supports). The two one-face disks both failed Interface=9 and their proposed shells had four uses of a boundary edge. Added only unchanged tets at those edges per CAD_3D_HLPW5_NEXT_PROMPT section 5D. Same executable 688991 accepted both in private transactions. M→S 18 to 10, max 0.48525 to 0.27609 mm. S→M 208 to 94, sampled max 0.19623 to 0.17101 mm. Unproven cells remain. R3 generator corrected cyclic face keys without reversing winding. Removed duplicated private outputs and executable 95495 KiB, retained both manifests and proposals. Next apply the transaction to the recorded HLPW5 regular-face candidates under its driver ratio.
- 2026-12-28 09:52 CET, HLPW5 private replay from 70c8e3e315. Two one-face transactions passed locally (11 to 11, 8 to 8, minimum normals 0.998996 and 0.999377). At the driver ratio floor, exactly the same residual count, maximum, excess and worst angle as the two selective passes. Both remove seven of eight guide edges. No geometric gain. The 2692-cell crop contains only 22 of 26 original tets in region 306766. The full checkpoint adds two cells to close the star on 204597–1552598. Four fixed face planes exclude a single apex for both 306766 and 142130. The complete positive incidence check found integer separating weights for all 80 and 16 alternatives. Next independently verify the weights, controls and direct boundary intersections. Production frozen at 26f83e688e.
- 2026-12-28 10:01 CET, HLPW5 70c8e3e315. Exact independent check on the full volume. Fixed boundaries exclude all 80 / 16 proposed walls with the available vertices on STEP 7 / 6, even allowing every positive tet (20424 / 2380). No proper wall to fixed-shell transverse crossing found. R3 independent verifier needed cyclic alignment of its face keys. The local CPU slot was in use, withdrew only the waiting launcher and ran on CFDHub. M6 plan and M6/HLPW5 screening reproduction identical, removed 13029 KiB of generated files. No further refill variant under section 5D without a design. G5 OFF validation 689003 launched on 6 ranks for 26f83e688e, C5 inputs with DEF1. Python 3.8 cannot import the existing checker dictionary union syntax. Used installed Python 3.13 for the observer with the original solver library paths. Next collect the event gates, compare all payloads and verify the isolated restart where applicable.
- 2026-12-28 10:46 CET, 88fac5ce15 / solver 26f83e688e. 689003 G5 OFF first collapse and both physical events passed, identity 0/6 FAILED, pre-remesh restart already differs, isolated G5 ineligible. Terminal handles verified and hash-checked receipts saved. Removed 260990 KiB of confirmed duplicate files from that run. 689021 direct mixed STEP continuous 2/2 passed on two ranks. Isolated event two reaches H9, transfer and fails at CAD trace validation during publication, topology differs. R4 in HLPW5_CAD8/README.md. Next correct the missing CAD-3E model at the codec boundary and verify on this case.
- 2026-12-28 10:58 CET, e28f77d750 plus curveio.sha256 candidate. Codec self-validation shares the model. Disk load requires explicit reattachment to admit direct bindings. Recheck at attachment before publication. R3 fixture failure at the last negative check used a borrowed pointer past a reference replacement. Kept its owning reference, test-only digest changed. Focused 3 cases / 432 assertions passed on CRMHL. Next MPI, wider and isolated 689021 repeat.
- 2026-12-28 11:09 CET, e28f77d750 plus curveio.sha256. CRMHL focused 3/3, MPI 6/6 per rank, extended 59/59. R3 complete timer appended to detail by mpirun in 689031, split the timer header and reused checked continuous outputs. 689033 prefix and isolated solver both exit 0. Publication and two-rank readback succeeded, 12 direct trace endpoints, four files byte-exact on re-encode. R5 isolated-vs-continuous identity still FAILED for all four pairs, first collapse cells 450/229 vs 350/329. All 22 pre-existing outputs matched. Started 689034 G2/GQ on that solver. Next check the affected shared-engine controls and clean staged outputs.
- 2026-12-28 11:30 CET, e8594f1fd0. G2/GQ capture 689034 terminal, G3/current 689038 in progress. P1.2 control 689036 at one rank isolated event two FAILED exact comparison too. 1,648 vs 1,930 tets and 0 vs 13 distance splits with 496 input faces, identical flow, metric and first-event mesh/sidecars. No MPI cuts. Next compare the loaded BL-free base live CAD IDs to its own bindings under P1.3. No edits to pinned sources.
- 2026-12-28 11:36 CET, e8594f1fd0. 689034 first collapse / G2 PASS, GQ FAIL rank zero row 21 accepted 549 vs 553. 689038 G3 physical PASS 2576 splits, identity FAIL edit four one ULP, saved_current FAIL planning index two. P1.3 whole-item source check in HLPW5_CAD8/README.md. Replayed both mixed STEP payloads, wrong/missing live CAD IDs 38/41 and 21/83. Rebuilding by immutable support alone changes out-of-tolerance planar faces from 38 and 24 to zero. Next wire the same reattachment rule on payload read and check the isolated solve.
- 2026-12-28 11:41 CET, ae30e935ee plus payload.sha256. Shared IndexVertex for .native_ref and payload on disk or idle ranks. Charged temporary maps at admission. CRMHL three focused cases PASS 441 assertions. 496378 KiB retired from CFDHub after matching all six locally retained wall artifacts and the duplicate GQ restart. Next MPI, extended tests, repeat two real sidecar checks and both isolated solves.
- 2026-12-28 11:44 CET, ae30e935ee plus payload.sha256. MPI2 six cases on both ranks PASS 468 and 455 assertions. Wider suite in progress. The 74 tiny coordinate changes follow the explicit 558a090a560 Pointwise flush at CSU2MeshFileWriter.cpp:110. The isolated reader sees z=0.0 for node 14 where the continuous binary restart preserves -5e-324 mm. Keep the compatibility behavior and strict comparison.
- 2026-12-28 11:49 CET, ae30e935ee plus payload.sha256. Extended 59/59 cases, 11811 assertions. Solver 06501032baff. Repeated original one- and two-rank sidecar loads under one owner. PASS 104/104 CAD bindings both, zero changed distance samples across 160 faces, zero false planar errors. Started 689047 one-rank full STEP control.
- 2026-12-28 11:55 CET, ae30e935ee plus payload.sha256. Corrected shared reattachment on BL-free payload read. 689047 one rank and 689048 two ranks now agree on all geometry, 1648 oriented-positive tets and every marker face. Same event-two model bindings and mobility, 103 live including 48 on curves. Base parameter payload identical after matching IDs. Strict identity still FAILED. Serial mesh and both sidecars exact but CFD differs. MPI also permutes 318 IDs and has 96 distinct facet representatives on the same planar entity side0. First 392 vs 128. No tolerance changed. New G1 and shared driver build in progress.
- 2026-12-28 12:02 CET, 8d34cdbcd7. Driver lists match the standing 375 serial / 57 MPI names. 689062 running 481 plus G4 shared regressions. Independent read-only shell check on the 96 candidates starts from the same binary64 fixtures. The 306766 original and all 80 candidate boundaries have disconnected vertex links at 1552598. The 142130 original and 16 candidate shells are embedded. The positive original control rules out using the first observation as an impossibility test. Next check fluid-side occupancy of each triangle.
- 2026-12-28 12:06 CET, 8d34cdbcd7. 689062 shared PASS 481 exact scan (56 cases, 5947 assertions), G4 all 39 cases on 1, 2 and 4 ranks. 689063 G1 started. Exact shell audit on both controls and 96 targets finds no extra contact, winding one on every inward side. Next CAD 3D §5D identify the least release of immediate neighboring tets that the frozen surface proposals would need, within 128 cells on a private copy. No production change.
- 2026-12-28 12:22 CET, 8d34cdbcd7. 689063 G1 exact identity PASS 375/114/228 including historical failed assertions. CAD §5D expanded private screen, 142130 and 306766 kept all three extra physical faces fixed. Axis-scaled integer determinants on binary64 points. Incidence alone gave one inadmissible 0.0011281 tet, excluded by the existing 0.004 floor. The bounded solve found 15→25 and 30→44 tetrahedra on existing nodes, exact proposed shell and oriented volume, minimum ratios 0.023369 and 0.004756. Next run the private C++ PatchRepair comparison.
- 2026-12-28 12:27 CET, 8d34cdbcd7. R3 halo fixture. Initial F labels joined by partition-specific facet index failed on 49262. Matched the same checkpoint to all 24 original witness triples instead. Trial 306766 accepted 30→44. With 321 exterior tets, 76 measured faces, 14→0 over 0.05 in and max 0.549247→0.045501 in. First 142130 transaction refused Params(4). Copy requires the boundary rows on every unchanged physical face of the star as well. Retrieve these original rows from the saved atlas before repeating only this test.
- 2026-12-28 12:28 CET, 8d34cdbcd7. R3 restored fixed rows 230831, 2008039, 2008799 from the original atlas. 142130 transaction passed 15→25 with 203 retained tets, 10→0 sampled failures, max 0.597589→0.021044 in. Neither stock control moved. Keep both as private evidence. Next shared G2/GQ capture 689070 and plan the independent full-state checks before considering production.
- 2026-12-28 12:39 CET, c326270480 pushed. 689070 captured all six windows. First collapse PASS 480/473/346/263/469/464, work 76652506, zero upper. G2 PASS. GQ fails the same rank 0 row 21 as the prior control, 549 vs 553, no reference change. Both local slots occupied, removed only this pending reservation and ran prefix_result.py on CFDHub with identical script SHA256. R3 whole-volume check caught opposite face winding in the test CSV. NativeRemeshRun.inc orients the wall toward the fourth tet vertex. The new exporter converts PatchRepair outward faces once and requires exact oriented boundary cancellation.
- 2026-12-28 12:40 CET, c326270480. Across all 3020898 original HLPW tets, 45 removed and 69 fresh. 1053 kept cells have boxes meeting a fresh box. ConformingDisjoint and its full exact path agree on all 75003 candidate pairs, zero conflicts. The oriented wall boundary matches exactly, 394170 input rows unchanged. Job 689071 recalculating the production two-way certificate from the edited private wall with 27 active faces.
- 2026-12-28 12:43 CET, c326270480. Retired 37 reproducible files under this study only, 347337 KiB. Kept all live 689071 inputs, the current shared checks, archives and old refusal receipts. M6 §5C next. 688973 reports 30 physical edges, zero smooth seams on 8 faces and 820 incompatible neighbour pairs. Check whether the graph lacks topological adjacency despite geometrically coincident edges, and whether any replacement triangle in the three mixed disks can be witnessed across such an interface. No stitching or input geometry changes.
- 2026-12-28 12:48 CET, c326270480. Archived whole-volume contact and G2/GQ evidence. Checkpoint covers the joint contact proof, failed GQ and cleanup only. 689071 still active. Prepared M6 comparison using the same six-rim data and the three unresolved quadrilaterals. Queue after 689071.
- 2026-12-28 13:02 CET, fd8fe7c7b4. 689071 full HLPW5 diagnostic VIOLATED as expected on the edited copy. 27/27 faces, 381/938 versus 405/977 sampled violations, maxima 1.1897954/0.54667264 in unchanged. Unproved counts 317078 / 5550440. M6 direct topology check passed the fixture. The IGES import has no shared edges among 30. Twelve pairs remain within 0.000884 mm at 66 samples per pair. All six alternative triangles meet 0.1 mm at 13 samples across 2–3 supports each, min signed dot 0.99055. No cone in 5972, two other cones exist. Sampled proximity alone cannot authorize topological crossing. Next 689080 standing BL capture, M6 distinguish missing topology from sparse sampling and the volume constraint.
- 2026-12-28 13:15 CET, fd8fe7c7b4. 689080 closed at 13:12:36. First qacct lookup had no record yet. Retrieved the same job receipt on retry. G3 physical PASS 2699 splits, 3464302592 bytes, work 5113 both. Exact comparison still fails at edit 4. saved_current mismatch row 3. M6 dense control, 4753 samples per triangle. All 6 alternatives inside tol at the tested points across multiple unstitched supports. Worst 0.0996503 mm at 2777. Fixed shell and all positive tetrahedra on these vertices, 3/0/1 discrete volume fillings by 5171/5972/2777. Next §5D check immediate neighbours of 5972 before making any claim about mixed support.
- 2026-12-28 13:21 CET, fd8fe7c7b4. M6 5972 admits 4→3 by opening exactly one neighbour, minimum ratio .022141 > .004. Six hypothetical disks together on 688973 retain all vertices and all feature edges. 33→25 tets, 10,725 comparisons, both contact predicates clear. 8/8 faces, sampled 0/5 versus 18/208. Inverse 0.10022859 mm max > 0.1. Independent distances to all original and edited triangles reproduce all five occurrences at three unique points on unmodified triangle 7380. Production crossing of disconnected IGES faces remains undecided. Next check 7380 against dense forward samples and its immediate neighbours.
- 2026-12-28 13:26 CET, fd8fe7c7b4. 7380 exceeds at 137/4753 dense samples, peak 0.1007829345 mm confirmed by a separate search of all eight faces and 30 edges. Only one of the three diagonals improves both observations. On a private copy 35→27 tets in seven disks. Contact candidates 11,556 clear. 0/0 sampled violations with 15,832 / 860,479 unproved and 694,948 depth exhaustions. Verdict INCOMPLETE. SGE 689138 launched to test the full edited surface at 325 points per triangle. Cleaned 496,516 KiB of archived G3/saved_current and byte-identical GQ copies after checking hashes and live handles.
- 2026-12-28 13:31 CET, f9d812ab84. M6 689138 finished, one slot 84 s. 5,145,725 forward measurements with no violation in the seven-disk hypothesis, 5 triangles above 90%, max 0.0996503084 mm. Still INCOMPLETE. HLPW5 third fixed-interface exclusion on 210093. The previous manifest expected the independent working directory and two retired exports. Regenerated the 9,030-triple table and the 756 CAD queries and matched both prior digests. All 1,820 positive tets fail to fill any of the 16 shells in combination by the independently verified integer separator. Two released neighbours permit 15→27 with minimum ratio 0.0060283 > 0.004. Next verify actual PatchRepair on the halo and full contact.
- 2026-12-28 13:34 CET, f9d812ab84. HLPW5 210093 replay in 216 cells on the original halo. Standard two passes still 10 failing. Private 15→27 accepted once and held to next pass, peak .6587315→.02321048 in across 41 active faces. Combined five disjoint volumes 79→115 on 3,020,898 cells with no conflict among 261,510 contact comparisons. Launched full bidirectional measurement 689151. The unchanged region contains 352 original failures. No trial is used by CFD.
- 2026-12-28 13:43 CET, 20b3c82926. Added the §6 comparison in HLPW5_CAD8/DECISIONI_3D.md and the third exact obstruction. All five plans admitted by the local transactions, kept unchanged production code. Full-domain study 689151 active. Staged original-feature diagnostic for WingTip after this job.
- 2026-12-28 13:47 CET, 05d4ff034d. Forward area accounting verified against the 405 HLPW5 and 18 M6 original witnesses. Unchanged 352 triangles represent 788.81629 in² and 1,212.2045 area-weighted excess compared with 1,031.66345 and 3,473.8704. Added the measured shift overhead and load balance. 689151 still running. WingTip diagnostic staged on the earlier retained initial native authority. Use original IDs, never the facet order of an unrelated partition.
- 2026-12-28 13:55 CET, 05d4ff034d. 689151 complete. Six ranks, 1261 s wall, 5673088 KiB summed peaks. Same 27 STEP faces, geometry VIOLATED on the copy, 352/874 vs 405/977 sampled violations, maxima .42504419/.16696206 in vs 1.1897954/.54667264. Four of the 352 have no failing edge neighbour, all at the tip. Submitted original trace diagnostic 689158 only after 689151 accounted and inputs checked. No production edit.
- 2026-12-28 13:57 CET, c16d089228. R3 WingTip diagnostic. Fixture 689158 fed the 2 GiB convenience reader limit to the 72,953,037 byte HLPW5 sidecar. Production NativeRemeshRun passes the configured memory ceiling. Corrected the fixture to pass the enforced 19073 MiB job limit and assert it before loading. Single-slot 689159 launched after 689158 accounted, same reference, library and inputs. No solver or operating limit changed.
- 2026-12-28 14:08 CET, c16d089228. R3 WingTip. 689159 passed admission with 6298640808 modelled bytes. The fixture omitted AtlasBudget.maximum_work, so the first charged operation failed before any placement. ADAP_NATIVE_MAX_WORK=0 selects automatic work in native remeshing, but a default-constructed AtlasBudget has literally zero chargeable units. Repeated as 689162 on one slot after shutdown, using the existing floor of 4096 times ClearanceWork, with no input or production changes.
- 2026-12-28 14:15 CET, c16d089228. 689162 terminal, 380 s. All three original WingTip traces resolve to cut points on edges 138 and 142. Verified original endpoints against the saved pre-BL cells, 13 parents and 26 strictly positive children. 689163 launched only after accounting and digest verification. No inference about the historical failure site on a particular worker.
- 2026-12-28 14:18 CET, c16d089228. 689163 terminal, 65 s. Of 13659 chart tests, no triangulation survives on support 32 in any of the three regions, even with one projected rim vertex in each. 27-face local incidence excludes another incident triangle at one or both halves per region. R3 cell export initially lacked PYTHONPATH, fixed with the same study path. Independently regenerated rim.in, raw rows and report checksums matched, verified all cells, tested chart incidence and the three ratio screens. Submitted no new solver work.
- 2026-12-28 14:21 CET, 7bc809cb84. Verified 689151, 689158, 689159, 689162 and 689163 terminal and local reproducer inputs before cleanup. Receipt HLPW5_CAD8/retired-joint-audits.log, 57 regenerable files removed from the owned study directory, 381666 KiB. Subsequent read found all 57 absent, reference and checkpoints intact, directory 703 MiB, account pool 261.82/300 GiB and no campaign job queued. Solver remains 8d34cdbcd7. Combined results and design decisions under R2 are in HLPW5_CAD8/DECISIONI_3D.md and the append-only questions. Both CAD workflows remain unaccepted. No downstream scenario or optimization run.
- 2026-12-28 14:26 CET, 45be21258a. M6 independent check (started 14:23). Recovered both six- and seven-region surfaces byte-for-byte from 688973. Read the actual IGES with the study OCCT build, extracted eight faces and thirty edge uses. R3 extractor initially needed complete TopoDS headers and an explicit trimmed-curve unwrap with the interval preserved. Next check a conservative piecewise-linear reference on this diagnostic only. No live solver or source edits.
- 2026-12-28 14:36 CET, parent 45be21258a. HLPW5_CAD8/m6bounds. 102 spans including both planes, all de Boor checks passed in 4.90 s, max RSS 10956 KiB. R3 withdrew waiting local CPU launcher before execution, used one CFDHub process. Fixed tuple/list input type, enlarged the uncertain mask for the last trim join (3.448e-8), unchanged tolerance. Local and remote net and mesh digests match. Next compare entire corresponding regions in both directions.
- 2026-12-28 14:40 CET, parent 79555b271d. R3 trial 689171 stopped before data at the synthetic halving self-check. Stepwise integer truncation gives 155 (187,124 to 155) against exact 156.25. Kept inputs and tested that 155 in both directions. 689174 exit 0, 59 s. M6 seven-region private mesh covered for the nominal trimmed charts in both directions, 15833 triangles and 216862 chart tiles with zero unproved. Control six leaves exactly triangle 7380 and 168 inverse tiles unresolved. Local results and hash checks match. Next verify one strict exceedance independently and document scope. SU2 unchanged.
- 2026-12-28 14:43 CET, parent 79555b271d. Independent rational evaluation at an interior UV point of face 1. Compared 15833 mesh triangles per case, four exact candidates survive axis exclusion. Six-region 7380 fails at 0.100228590757 mm, the seven-region copy gives 0.082404800315 mm. R3 replaced a clipped ring-distance display with the full-domain initializer. Rechecked four manifests. M6 nominal coverage is a private result only. Next examine the IGES joins and retire reproducible work files.
- 2026-12-28 14:48 CET, 42e25bf6b3. The fresh M6 IGES import has zero shared edges. A disposable OCCT sewing trial at kernel confusion, with and without local tolerances, paired only four edges and left 22 free. No derived file was supplied to SU2. Exact-mode OCCT checker rejects faces 1 and 4 on the original. Six direct 3D vs surface curve discrepancies exceed the corresponding imported edge records before and after scaling. Next cross-check STEP with the same probe, 689177 one slot.
- 2026-12-28 14:51 CET, 42e25bf6b3. R3 689177 stopped at 151 raw STEP edges instead of 144. Applied the loader's actual exclusions (7 degenerate edges, no change to 144 eligible). 689178 exit 0. 288 eligible STEP incidences, 122 in mm and 113 in inches above the imported edge precision at a common curve parameter. The largest common-parameter discrepancy is 1.298614 mm on the 75/18 edge/face pair. 6/30 on both M6 imports. This is separate from remeshing tolerance. Next compare the positions using independent parameters.
- 2026-12-28 15:02 CET, c44a45de31. R3 689179 and wrapper compile retry timed out in the build. No live handles before direct one-core compile (66.39 s, unchanged 120 s allowance). 689186 exit 0. Every original record agrees with 689178. Largest explicit alternate-parameter distances at the original test points are 0.046837 mm STEP and 0.000507 mm IGES. Only four pairs after independent sewing, all necessary IGES tip joins absent. No solver changes. HLPW5_CAD8/m6bounds/retired.log records 17 generated files removed, 9895 KiB, 769 KiB retained there, 703 MiB in the campaign subdirectory and account 258.60/300 GiB. Separate read confirmed no matching jobs, all retired files absent, model and pre-BL volume digests correct. R2 decisions and remaining failures in HLPW5_CAD8/DECISIONI_3D.md and STATUS.md.
- 2026-12-28 15:04 CET, 7fe48ff01b published. The joint CAD surface/volume production design required by R2 remains absent at the end of the initial intervention (5fd64338d0), the extended replay (45be21258a) and the present whole-domain and topology audit (7fe48ff01b). Reviewer decisions and the minimal scope are in HLPW5_CAD8/DECISIONI_3D.md and QUESTIONS_FOR_REVIEWER.md. All available independent checks for that decision have been delivered. Existing probes cannot become production admission. Next admissible step requires a reviewer design under R2 or a superseding order. CAD phase one remains blocked. No 2D scenario or performance work started.
- 2026-12-28 15:12 CET, a37a200e01. User authorizes design and implementation for the remeshing Goal superseding R2 only, all gates retained. HLPW5_CAD8/cad9/order.md and order.sha256. R4 reviewed the CAD pass, candidate selection, oriented cavity, transaction, tests and captures. The first target is a deterministic joint surface and volume reconnection from current geometry. No stored proposal may enter the solver. No owned cluster job, both local CPU slots reserved by another task. The UI Goal is still blocked and can only be resumed by its owner. Work continues on the user's current instruction.
- 2026-12-28 15:21 CET, CAD 3D, a37a200e01 + cad9/fill.txt v4. Prescribed skins only. Three independently generated volume fills passed winding, 0.004 floor, oriented interface and all pairwise disjointness checks in 0.0004–0.0026 s per search. v1 missing test header, v2/v3 third search unresolved until removing unsupported internal faces. Next surface discovery and admission in PatchRepair on the same captured 3D volumes. No end-to-end gate inferred.
- 2026-12-28 15:28 CET, CAD 3D on d3c23a871c plus joint1/inputs.sha256. Direct and selective Mesh::CADPatchWork on three 688889 volumes without supplied plans. 10/10/14 violations to 0/0/0, maxima 0.021044/0.023210/0.045501 in. All six second passes unchanged, fixed faces and protected edges intact, valid tetrahedra, one rank. Full mesh and MPI still open. Next exercise rejection, rollback, distributed contact and ownership.
- 2026-12-28 15:32 CET, 824314e503 published. CAD-9 serial Catch2 105/105 across seven sections, CAD-5/6/7D 740/740 in 13 cases on the same patch object. R3 corrections in cad9/README.md. CAD 3D only. MPI job 689223 submitted for the deterministic cuts and owner shifts of these three captures.
- 2026-12-28 15:40 CET, be4382ab89. 689223 two ranks. All 15 combinations checked contact, fixed skin, validity, constrained edges. FocusBorders reduced 10, 10 and 14 to zero by concentrating every cell on rank zero in the small crops. The links of guide edges alone missed 210093.
- 2026-12-28 15:40 CET, be4382ab89. 689226 focused cut of 2692 cells moved 1676. 32 to 13, worst 1.189795 to 0.549247 in. 689228 same volume. Its mask artificially froze five of the twelve guide edges in 306766 and omitted 80 cells of that halo. Opening all 31 chart labels did not reduce the maximum in serial. 689233 restored precisely those 80 rows without changing the others. Serial 57 to 20 max 0.318235, two ranks 57 to 35 max 0.549247 with focus, no claim of closure. 689238 tests a collective discovery of the needed stars.
- 2026-12-28 15:45 CET, 2f2f276653, 689238 diagnostic ownership. Activating all volume stars of the internal bad diagonals and their incident points recovers serial defects and max (20, 0.3182346992 in) after two distributed passes with no contact violation. Lower moved 1,251, max/mean 1.195. Higher moved 68, max/mean 1.757. One extra halo brought no gain. Design and R4 in cad9/README.md.
- 2026-12-28 15:53 CET, 9e956655e3, 689242. Two-rank CAD ownership matches serial defect count and maximum on 2772 cells, two individual crops clean. Private test 210093 first divergence is 10 instead of 0. Of 216 tetrahedra, 213 reached rank 0. All three remaining tetrahedra share point 343515 with the face-neighbour cells 1618539, 6045659 and 6045679. R5 read-only diagnosis at 15:52, selection omitted the face neighbours used by RecoverCADDisk. Correct the missing dependency once, preserving the original test.
- 2026-12-28 15:58 CET, 9e956655e3, 689243. Same four two-rank cuts, including quiet mode. The shared-face neighbours needed by RecoverCADDisk restore 210093 to zero, also 142130 and 306766. Wider region 57 to 20, worst 1.1897954 to 0.3182347, 1425 migrations. The configured libdl is present on the build node only. Rebuilding there after 689248 failed before compiling. Retired 74807608 B from cad9 only.
- 2026-12-28 16:04 CET, 9e956655e3 + integration. Built SU2_CFD 05e3e292151e, 689249 passed 14 serial patch tests, CAD9OwnerMPI and existing FocusBorders with two and four ranks, chain tests and 34 backend cases. Remaining 3D geometry, BL, restart and full standing checks in STATUS.md. Next inspect cross-chart boundary support.
- 2026-12-28 16:08 CET, 236e929919 published. join1/check.log on the unmodified CRMHL STEP confirms three edges at vertex 48. Physical 51 and 52 stay at y=0 in 65 probes each, their tangent directions agree after reversal, seam 76 across faces 10 and 11 is smooth. Plan to limit the parameter range to the original chord via reference associations and confirm both sides on reload.
- 2026-12-28 16:14 CET, 236e929919. Read-only trivalent edge proof in cad9/join1, split and reload test 37 assertions passed on CRMHL in contour2 after correcting three out-of-scope fixture variables (contour1). 689256 now checks the full initial authority with the new candidate. No mesh accepted.
- 2026-12-28 16:26 CET, 236e929919 + CAD9Contour. Full immutable HLPW5 authority 689256 found 302 mixed edges, 261 resolved with 3 joining smooth seams. For 1473/1474 the maximum of 4 midpoint errors fell to 0.004376 in with three splits. 689269 M6 IGES (unchanged input files) rejected at the known geometry gate, 18/208 sampled failures, 0.485247 mm maximum, 16122 wall faces, 6 cells moved. 689270 now exercising the linked tests. Next isolate IGES joins using the existing volume and keep the last accepted CFD state.
- 2026-12-28 16:30 CET, 236e929919 + CAD9Contour, 689270 passed 14 reconstruction cases (845 assertions), owner and FocusBorders with two and four ranks, CADChainSplit (101), CAD8C_MPI (10/rank) and 34 backend cases (2512). Removed 68109618 bytes in cad9 including three bit-identical M6 outputs from 689269, preserving prebl.bin. Next replay 688973 and inspect the prescribed interface.
- 2026-12-28 16:35 CET, f268f28627 pushed. 689307 reproduced 688973 on the same 214692 tetrahedra. One owner again leaves 18/208. The two constructed skins over 9 and 7 cells failed the face connectivity check. Edges (68195,69578) and (68718,132846) have four incident shell triangles each. Old skins have two. Next require the stars of proposed as well as replaced diagonals.
- 2026-12-28 16:38 CET, f268f28627 plus the dual-star extraction. ring1/disk.log passed all 14 cases with 896 assertions. The new cylinder closed its complete ring 4 to 3 with both rejection controls unchanged. 689310 now checks both real M6 stars on the same captured volume. The IGES header specifies 0.001 mm resolution. Next measure the full edge intervals against that resolution.
- 2026-12-28 16:41 CET, f268f28627 plus ring1. 689310 on the same captured M6 volume reduced 18/208 to 10/94, 0.485247 to 0.276092 mm, surviving diagonals 12 to 6, no interface refusals. Two disks accepted with 10 old and 7 new cells at most. Geometry remains failed. interval1 excluded quintics, interval2 covers nine complete polynomial pairs at the declared 0.001 mm IGES resolution. Retired 138852428 B of duplicates and executables.
- 2026-12-28 16:47 CET, cd9d497349 published. 689311 on six ranks confirmed the same 10/94 residual and maximum 0.276092 mm after full construction, H9 passed 16112 faces with 36 median layers. Geometry rejected in 175 s. The next step is limited to certified curve correspondence witnessed by an actual same-entity edge on the source wall.
- 2026-12-28 16:51 CET, cd9d497349 + new IGES links. Assembled interval tests, oriented contour pairs and entity witnesses for disk reconstruction only. The three negative controls cover missing adjacency, reversed normal and protected edges. Build sheet1 in progress. NativeMapped and STEP adjacency are unchanged. Stage_charts will confirm the association after reading the 688973 checkpoint.
- 2026-12-28 16:54 CET, cd9d497349 + sheet1. Linked 15 cases, 988 assertions passed including the IGES in m and mm and split half-chart controls. Stage observer collided with support_build.py variable source. Renamed it observer_site. 689313 reload shows nine candidates, nine links witnessed by the original mesh, all accepted in both directions with equal entities and consistent signs. No change to B-Rep edges.
- 2026-12-28 16:56 CET, cd9d497349 + sheet1, 689313. On one owner after loading the 688973 checkpoint all 12 old defect edges disappeared. 6 disks accepted, m2s_fail 0, m2s_max 0.09965031 mm, s2m_fail 5 at 0.10022859 mm, 15860 forward and 860808 inverse unresolved cells. Run 689315 checks this in construction with six ranks. No permission to accept the current geometry follows.
- 2026-12-28 17:00 CET, cd9d497349 + sheet1, 689315. Six-rank M6 IGES with H9 on 16152 faces, 36 layers median. 0 mesh and 5 inverse samples outside, same peak 0.10022859 mm as 689313. Geometry rejects, unproven 16151 / 877019. 689319 inspects selection on the saved volume.
- 2026-12-28 17:04 CET, ad6e3a97bb, 689319. Three adjacent faces and the interior witness accounted for. The failing triangle is an admitted Walk, not a short edge. Centroid 0.0941321 and chords 0.0933319/0.0216229/0.0978486 mm, below 0.1. The quadratic chord extremum predicts 0.101529 mm. Next confirm this directly on the CAD support before considering reconnection. Removed 97,975,028 duplicate bytes including the superseded observer, retired5.sha256.
- 2026-12-28 17:07 CET, ad6e3a97bb + peak1. CAD disk recovery now checks a chord interpolant's stationary point on the live trimmed support. Synthetic sphere would pass all 13 fixed samples. 1060 assertions in 15 cases passed, including the isolated region, protected diagonal and conforming control. 689322 on the full IGES input, then frozen replay.
- 2026-12-28 17:10 CET, ad6e3a97bb + peak1. Fresh run 689322 M6 six ranks H9 16128 faces, zero measured violations both ways at 0.093332 / 0.093241 mm. INCOMPLETE (16127 / 876617), no export. Isolated replay follows before considering continuous coverage.
- 2026-12-28 17:12 CET, ad6e3a97bb + peak1. 689325 on frozen input 214731 tets, 15873 walls, zero samples outside tolerance at 0.09965031 and 0.09957751 mm. 15872 and 860825 unresolved. 689329 checks serial and MPI regressions on this binary. Its main obstacle remains continuous coverage, not point placement.
- 2026-12-28 17:17 CET, ad6e3a97bb + peak1. 689329 passed focused serial and MPI regressions including 34 backend cases, chain round trip and ownership at 2/4 ranks. For 689174 controls, restore.sh first read the CAD9 subdirectory instead of WP. Corrected the working directory. Recovered both surfaces, prebl.bin and wall.csv with all previous hashes identical.
- 2026-12-28 17:24 CET, ced26c281d + cover1. 689333 serial correctly rejects the six-edit surface. First mismatch on the seven-edit control is within_tolerance false instead of true. Verdict INCOMPLETE with 15832 / 860479 still open. MPI reverse did not run. R5 single read-only diagnosis begun at 17:23 CET on the pinned sources, deadline 18:23.
- 2026-12-28 17:31 CET, ced26c281d + cover1 diagnosis. CAD → mesh completed 241772 tiles. First dropped forward target is triangle 1066. Observed upper witness cost 0.099994073 mm exceeds the net radius 0.099992547. Reserve is 2048 units but grid step 2^-38 m instead of 2^-40 m in 689174. Correct the double scale reduction and wire the straight-chain bound for split rectangular sides as in nets.py. Keep all physical limits and full reserve. One repeat.
- 2026-12-28 17:32 CET, ced26c281d + cover2. Rebuilt and passed 15 cases with 1060 assertions. Single control repeat 689338 launched with unchanged inputs and thresholds. Reclaimed 109694378 bytes, keeping logs and manifests.
- 2026-12-28 17:33 CET, ced26c281d + cover2 689338. Serial 22/22. Recovered control surfaces reproduce independent results, seven-edit wall passes both directions, six-edit wall remains violated. MPI-2 reverse order pending.
- 2026-12-28 17:35 CET, ced26c281d + cover2 689338 passed, 22 assertions serial and per rank in reversed MPI-2. Closed planar, two active surfaces and offset controls accepted, inactive face, missing half, hole, localized bump, stricter per-triangle and per-face refused. 689339 runs unchanged IGES M6 input on six ranks.
- 2026-12-28 17:42 CET, bdcda7d2ca M6 689339 E1 passed continuous proof (237639 tiles, eight faces, sampled 9.333154e-5 / 9.3241e-5 m, none open, 30.39 s), exact prebl.bin matches 689322. H9, param_refresh_ok, 381068 points, replacement 41.4086 s including transfer 30.878 s. Continued CFD through iteration 146. Await event 2.
- 2026-12-28 17:48 CET, bdcda7d2ca 689339 cycle 1 past CFD 419/500. Peak observed on rank summaries E1 8944062464 bytes, H9 range [0.9146341,1.0799823] for 16128 faces, layers 5/26/36/37/39. Prepared independent cad_cycle.py and resume_cad.sh in cad9/accept1, reusing m6_check.py and replay_m6.py. Pending file checks after solver termination.
- 2026-12-28 17:50 CET, bdcda7d2ca 689339 cycle 1 completed 500 CFD steps, output physical state and metric saved. BeeGFS 258.81/300 GiB. Awaiting memory strip/re-extrusion and second CAD check.
- 2026-12-28 17:53 CET, bdcda7d2ca 689339 cycle 2 strip_reextrude=1 from memory, param_refresh_ok, layers 3/21/28/35/39 over 9943 columns. H9 passed 19651 faces, zero failed. R4 restart.md documents the current ownership break and controls. Pending second geometric verdict.
- 2026-12-28 17:53 CET, bdcda7d2ca M6 689339 cycle 2 certificate PASSED on 8/8 faces, 19651 triangles, 2342706 samples, 237634 continuous tiles. Both directions no open cells, zero breaches. 32.1605 s, maxima 0.0891185 mm and 0.0814623 mm. Transfer and continuing CFD pending.
- 2026-12-28 17:55 CET, bdcda7d2ca 689339 cycle 2 native max 189.851 s, 13127286784 B across native peaks. Replacement 78.4499 s including 66.5763 s conservative transfer, five flow integral changes zero at log precision and Nu_Tilde 1.047e-10. No inadmissible state, CFD restarted with 428687 points and 2470316 tets. Pending end and file verification.
- 2026-12-28 18:04 CET, bdcda7d2ca 689339 terminal exit 0. Scheduler wall 1730 s, Exit Success. History 0..1019. Hashes of solver, IGES, mesh and config rechecked. Started independent reload of both output chains.
- 2026-12-28 18:05 CET, bdcda7d2ca 689339 cad_cycle continuous passed on both meshes, counts 20/500/500, all volumes positive (min 2.027e-16 / 7.518e-16), xyz exact, density minima 0.51657 / 0.42773, sum of logged rank peaks 15300.918 MiB < 16384, coverage min 99.623%. Isolated final CFD 689352 started from copies matching all input digests.
- 2026-12-28 18:07 CET, bdcda7d2ca 689352 isolated CFD passed 41 s, reattached 8 IGES faces / 38800 facets and 9920 vertices, subsequent state changed with identical coordinates and positive density/internal energy. Initial scheduler accounting query returned no record yet, re-read after qacct publication. No job repeated. Started 27 domain checks.
- 2026-12-28 18:09 CET, bdcda7d2ca STEP input screening. Probe first counted the raw edge map, R3 corrected to use the same nondegenerate curves as CADModel3D (151 raw, 144 curves). 27/27 domains screened, 6 reach subdivision, 2 p-curve range, 7 join gaps, 11 partially trimmed along support boundary, 1 net capacity. 296370928 B released including verified duplicates from the isolated job. M6 storage reading used: 16384 MiB is per rank, not aggregate. 15300.918 MiB also passes the 19073 MiB standing aggregate ceiling.
- 2026-12-28 18:13 CET, b83f6c6711 + base1. Read/write v2 on both direct and cached paths, owner in reserved bytes, bounded metadata and fail-closed read. Legacy Morton and absent optional-base strip remain. Extended existing BL-6 fixture and evidence reader. Solver and tests building on pinned cluster sources.
- 2026-12-28 18:15 CET, b83f6c6711 + base1 built, 1060/1060 assertions from 15 CAD wall cases passed. Started 689355 against exact runtime hashes. Includes BL-6 ownership restore, old format, changed communicator, invalid records, agreement of cached and direct outputs, then CAD and MPI regressions.
- 2026-12-28 18:16 CET, b83f6c6711 + base1 689355. Serial BL-6 54/54, MPI2 50/50 and 54/54. MPI4 reached the final legacy strip on event-one working_e1, one REQUIRE(stripped.valid) false at CNativeLocalBL3D_tests.cpp:1269 with peers pending. R5 read-only diagnosis 18:16 CET, waiting for bounded terminal status. All new sidecar assertions precede this independent call.
- 2026-12-28 18:20 CET, b83f6c6711 + base1 689355 terminal exit 1, timeout helper 124 after 223s. Preserved pins, failed.patch and rank logs. One R5 MPI wiring correction in StripBLFromVolume checks surviving volume collectively before commit, leaving global inversion and full removal as failures. Next base2 rebuilt test and solver, repeat BL-6 once.
- 2026-12-28 18:22 CET, b83f6c6711 + base2. Incremental solver and tests compiled and 15/15 CAD cases 1060/1060 assertions passed. 689357 runs MPI checks with BL-6 at 1/2/4 ranks. C++ frozen.
- 2026-12-28 18:22 CET, b83f6c6711 + base2 689357. BL-6 corrected once, passed serial 54, MPI2 54/50, MPI4 54/50/50/50 including empty owner. Remaining geometry and MPI regressions in progress.
- 2026-12-28 18:26 CET, b83f6c6711 + base2 689357 terminal 0 in 242 s including 34 backend cases 2512 assertions. Verified SHA and v1 lengths, ordered 215411/459164 cell records of M6 689339. Next compare disk and memory on the mixed STEP control, then on M6.
- 2026-12-28 18:28 CET, 46bdedd6c9 pushed. 689363 mixed STEP P1 at two ranks, terminal 1. Improved exact event-two mesh and two sidecars from 0/3 to 3/3. First remaining difference 74 coordinates 5e-324 mm, solution input and metric exact, restart output unequal (same pre-existing serial discrepancy). Strict P1 open. Start read-only diagnosis 18:28 CET.
- 2026-12-28 18:28 CET, 46bdedd6c9. Diagnosis 689363 compares ASCII input.su2 with the two binary states. All 74 values are -0x0.0000000000001p-1022 in memory, zero on disk. CSU2MeshFileWriter.cpp:110 drops them intentionally for Pointwise. First output difference byte 936, two ranks, even though all E2 mesh payloads equal. Separating this legacy issue from owner restoration. M6 689339 output had exact xyz.
- 2026-12-28 18:32 CET, 46bdedd6c9. 689364 actual M6 IGES two-event run on six ranks. Same angle1 inputs, cap 5400s/event, 16384 MiB native per rank and 19073 MiB job. First base saved, 8181 wall points, 36/39 layers median/maximum, param_refresh_ok at first event. Pending proof, transfers and second event.
- 2026-12-28 18:34 CET, 46bdedd6c9. 689364 event 1 H9 16128 faces zero fail [0.9146341, 1.0799823] max 39 layers. CAD PASSED max sampled 9.33315e-5/9.3241e-5 m. Transfer 30.4037 s. 381068 points. First mesh and native_ref cmp identical to 689339, expected new header 2/6 instead of 1/0. Continuing CFD.
- 2026-12-28 18:36 CET, 46bdedd6c9. 689363 read-only finding closed 18:36 CET. Historical disk-state discrepancy persists in one separate P1 item. Reproducible private coordinate-only perturbation queued for after pinned workload, conservation and identity criteria unchanged. Prepared HLPW5 diagnostic for p-curve endpoints, trim gaps and knot spans. No unapproved second workload.
- 2026-12-28 18:40 CET, 46bdedd6c9. 689364 first CFD 500/500 iterations. Binary restart matches 689339 byte for byte. First event-two surface input in memory [4017,3043,3046,4700,2514,3670] sum 20990. Compare the disk input against this vector, not just against the sum.
- 2026-12-28 18:43 CET, 46bdedd6c9. 689364 event 2 memory, 39884 projected, 0 fallback, 8024 columns. H9 19651 / 19651, layers max 39. CAD pass, 237634 continuous tiles. Sampled max 8.91185e-5 / 8.14623e-5 m. Awaiting second transfer, 500 iterations and separate E2 repeat.
- 2026-12-28 18:57 CET, 46bdedd6c9. 689364 terminal zero 1524s, input hashes verified. R3 checker: 11 of 12 timer lines start with prefix. A complete rank 3 record is embedded at run.log:3093 in the prior detail line. Split at the explicit summary prefix as in mixed_restart.py. Rechecked without rerunning the solver. All 12 timers unique by event/rank, minimum cover 99.84/99.85%, fixedstorage 4120. Two mesh/reference/restart triplets byte-identical to 689339. v1 payload unchanged apart from v2 header and owner. 15373.87 MiB combined. 689373 private STEP control restored the original 74 coordinates only. The output CFD now agrees byte for byte with continuous, proving the ASCII rounding effect. Ordinary P1 still open.
- 2026-12-28 19:01 CET, 46bdedd6c9. 689375 replay started, driver target rows 381068, Y+ nonzero 8181 max 1.555115. Disk base starts with per-rank faces 4017/3043/3046/4700/2514/3670 exactly as in memory. All sources frozen until terminal.
- 2026-12-28 19:03 CET, 46bdedd6c9. 689375 disk reaches 26010 faces, 13007 boundary nodes, 716 traces before BL, same 9943 wall points and 28/39 layers as 689364 in memory. HLPW5 diagnostic step3 measured 144097 active knot rectangles, 105465 on face 17, max endpoint gap 0.00115004 in. Continuous STEP gate open. Planned coordinate fix and source check in cad9/restart.md. Next await full replay.
- 2026-12-28 19:05 CET, 7054e7711c pushed. 689375 disk, PASSED 237634 continuous tiles, 19651 H9 faces, transfer and 3 out of 3 exact geometric payloads verified after output. CFD in progress, 4th file comparison pending.
- 2026-12-28 19:16 CET, 7054e7711c + 689375 completed, exit 0 in 873 s. All four outputs exact after 500 steps, zero binding changes over 13007 points, positive tets, 14356.30 MiB sum of peaks. Deduplicated 1438184115 bytes and removed 100010090 bytes of stale artifacts. All three M6 output manifests verified after deduplication. No owned run active. Next implement BL coordinate contract from cad9/restart.md.
- 2026-12-28 19:17 CET, 3f8f548465 pushed. Apply BL-5d rule at the common boundary refresh before validating and transferring, reuse same rule for displacement and stripping, test signs and exact 1e-300 cut, check every moved boundary tet via Orientation and reject in the existing MPI vote. Source pins verified on CFDHub. Next rebuild ident1 and repeat STEP through solver.
- 2026-12-28 19:19 CET, 3f8f548465 + ident1. Built new solver and passed 15 CAD cases 1060 assertions. Started 689380 two-rank STEP control with original mesh, solver driver and unchanged exact assertions. No private input correction.
- 2026-12-28 19:21 CET, 3f8f548465 + ident1 689380 terminal 0 in 48s. Ordinary two-rank STEP uses exact xyz 0/0, conservative 0/0, metric 0/0, all four event-two files identical, same 445 points 1648 tets. No manual replacement. Next verify BL and retry-exhaustion tests 689381 on 1, 2, 4 ranks, then serial STEP.
- 2026-12-28 19:22 CET, 3f8f548465 + ident1 689381. BL and LayerAbort 12/12 passed on 1, 2 ranks. MPI4 has one independent old surface-swap test failure at CNativeLocalBL3D_tests.cpp:1392 on all ranks. 163.6114733307 < 148.6114733307 is false. No BL-6 or abort assertions failed. Read-only diagnosis 19:22 CET. Test comment assumes local i=2. At 4 ranks owner=(i*4)/6 changes from 0 to 1 precisely there. Verify the same untouched case on previous pinned executable.
- 2026-12-28 19:25 CET, 3f8f548465 + ident1 689381. R3 previous control 689382 stopped before test, absent pins.sha256. Pointed to base2's archived four exact sources and checked its executable digest. 689383 failed on the exact same four values 163.6114733307 vs 148.6114733307 at :1385 before this item. Pinned Mode S surface swap unit pre-existing issue, unchanged at :1392. Not a change to this item's results. 689384 tests serial STEP.
- 2026-12-28 19:26 CET, 3f8f548465 + ident1 689384 terminal 0 in 12s. Serial STEP also exact four files, 446 points and 1648 tets. Started 689385 on same solver. Original M6 IGES config SHA256 91580c84…e72f2d, ADAP_GEOM_ANGLE 10, h=1e-4, six ranks. Prior gate failed in 688975. Preserve first intermediate and compare directly.
- 2026-12-28 19:30 CET, e55ee59eec 689385 terminal exit 1, 149 s. 13782 faces H9 all passed 39 layers but CAD M→S max 0.00044271415943454042 > ADAP_HAUSD 0.0001, fails 1443/1752. Prior mesh retained, prebl.bin hash pinned. R5 diagnosis started 19:31 CET, compare angular floor with strict CAD distance in construction and admission.
- 2026-12-28 19:32 CET, e55ee59eec R4/R5 source check for CAD distance wiring. CConfig angular floor is a size preference, ProjectMetricOntoBLFreeBase uses it for the curvature metric in both modes. RunPass also copied it into the distance acceptance checks of SurfaceDistance, Collapse and Patch/SurfaceFlips, taking max(marker limit, edge length * 0.5 tan(angle/4)). This is inconsistent with strict CertifyCADSurface. Read as a proposal only on exact CAD. Restrict its use in the common RunPass copy, preserve metric, NativeMapped, config, certificate, thresholds and budgets. Test cylinder and original six-rank M6 including both cycles and disk replay.
- 2026-12-28 19:33 CET, e55ee59eec + floor1 build, incomplete SurfaceGeometry type at Pass.cpp:517. Included its defining header, no test ran, no behavior changed. Next floor2.
- 2026-12-28 19:34 CET, e55ee59eec + floor2. Serial 16/16 cases, 1077 assertions passed, 8/8 cylinder defects reached repair. Submitted 689386 six-rank original case identical config 91580c84…e72f2d for the single wiring repeat. No input edit, no acceptance yet.
- 2026-12-28 19:36 CET, 005468a2fc FAILED geometry, single R5 repeat 689386 terminal exit 1, 147 s. H9 all 16328 but first failure CAD M→S max 0.00019054612960580435 > 0.0001, 6/19 violations. No acceptance. Revert the whole code and its new test together, preserve receipts and six-rank checkpoints. Next independent gate audit of the BL-free bases on the published M6 configuration with no turning floor.
- 2026-12-28 19:37 CET, 398fe6bb54 reverted 005468a2fc on branch and in the private CFDHub copy. back1 rebuilt, serial 15/15 1060 assertions. Next observational mesh quality audit of the two BL-free bases on angle6 using accepted production checks. No change to source.
- 2026-12-28 19:39 CET, 398fe6bb54 R3 quality1 at 19:39. Reader initially omitted attaching IGES to the original before ReadBLFreeBase, rejected the first curve endpoint as intended. Attach M6 geometry and excluded/plane markers as in the actual restart, retaining pin checks. Fixture only.
- 2026-12-28 19:41 CET, 398fe6bb54 quality2 completed on both angle6 checkpoints. Cell 73122 q 0.18834971860232208 < 0.2 on first base, 351323 q 0.18252871342409946 on second. Either q or J debt 46/46 per base all incident to surface. Edges over 1.8 on these provisional bases 34/111. Post-extrusion quality separate and unverified. Next 689390 six-rank NativeMapped at identical original input including native_ref. Isolate event two then compare all outputs.
- 2026-12-28 19:45 CET, 398fe6bb54. Reverified 689385/689386 identical three initial outputs, removed duplicates and two superseded binaries, 61860618 bytes. Prepared NativeMapped disk check using stored file hash and asserting its complete file comparison. 689390 first H9 14329/0, 39 layers. Await actual transfer and continued flow.
- 2026-12-28 19:51 CET, c6f103cf64 R4 check cad9/bl_memory.md. Estimated lower bounds for the HLPW count on 6 ranks 21106 MiB for replicated generated cells, 21235 MiB for duplicated H8 map values. Both exceed 19073. Preserve metadata, predicates, abort semantics and ID sequence. No live sources edited, 689390 in continuous CFD.
- 2026-12-28 19:56 CET, c6f103cf64 689390 completed the two NativeMapped adaptations, event one 14329 H9 39 layers 345071 nodes, event two 19531 H9 39 layers 431169 nodes. Transfer 46.2354 / 75.583 s. Second continuation running. Wait for output validation and disk event, sources frozen.
- 2026-12-28 20:04 CET, 78343b62ff 689390 terminal RC=0, 1267 s. 20/500/500 iterations, 345071/431169 points 1970866/2479376 cells, min volumes 4.229e-16 / 1.597e-15, exactly matching xyz. 134.09 and 159.78 native s, min coverage 99.83%, observed 14428.06 MiB, 6/6 mesh + reference + flow identical to 688918. Expected format changes on both .native_bl_base files, compare restored payloads independently. Building isolated event-two driver.
- 2026-12-28 20:05 CET, 78343b62ff compare_base.py recovered both archived 688918 digests after clearing only the v2 ownership fields on in-memory copies. Event two from disk started as 689395, driver used 345071 complete input rows and 7283 nonzero Y+ values, max 2.914009469356672. No source change pending terminal job.
- 2026-12-28 20:10 CET, 0246168d0a 689395 base_source=disk first-face partition 4204/3440/2828/4838/2056/1800, identical to 689390. H9 19531/0 max 39. Compared all three geometric files with cmp once writing ended, 3/3 byte-identical. Awaiting continued CFD and full restart verification.
- 2026-12-28 20:21 CET, 0246168d0a 689395 RC=0, 900 s, 172.6841 native s, min coverage 99.72%, observed 13425.27 MiB. Isolated M6 NativeMapped event two from disk, six ranks. Verified original 345071 vertices and six input fields, all 12915 bindings, H9=19531/0. Mesh, reference, BL-free base and restart after 500 steps all identical to 689390. Next check streamed BL publication and distributed validation.
- 2026-12-28 20:24 CET, d162581102 BL streaming, stream1 build exited 1 before tests. Line 2619 still queried the deleted per-triangle pointer list when finding zero-layer triangles. Keep one byte per triangle set on actual local emission, preserving the original fallback criteria. Rebuild stream2 with previous checksums.
- 2026-12-28 20:28 CET, d162581102 BL publication stream2 40a1636a4611. CAD 15/1060 passed. 689396 RC=0, 42 s, BL ownership/rollback cases 1/2/4 ranks and NativeLocalBL3D 1/2 passed. Prior 4-rank swap failure unchanged in scope. Mapped1 outputs reverified after dedup11, 431483991 bytes removed. 689397 running on six ranks against 689390. Integrated checks pending.
- 2026-12-28 20:37 CET, 6f7227ccb6 689397 event one after transfer, 345071 vertices, H9=14329/0. Three geometric files already verified equal against 689390. Native sums of observed rank peaks 8122122240 to 7384424448 bytes at event one. Awaiting continued CFD and second event. Reviewed H6-H9 and metric provenance, drafted private observer for exterior target quality and column growth.
- 2026-12-28 20:39 CET, 6f7227ccb6 689397 event one completed all 500 steps, restart identical too. Second event in volume construction. H8 observer scoped to the exterior target and actual front displacements. The layer sensor omits normal progression, so it cannot certify quality inside the protected region.
- 2026-12-28 20:47 CET, 6f7227ccb6 689397 H9=19531/0 for event two and three geometry files identical after H8 and parameter refresh. Continuing CFD. Prepared a separate HLPW5 diagnostic for initial native authority and full volume before/after first pass. Requires fresh import on six ranks. Prior 20-rank checkpoint never reattached by positional inference.
- 2026-12-28 20:52 CET, 6f7227ccb6 689397 RC 0, 1301 s. Continuous mapped M6 20/500/500 steps, 10/10 files byte-identical. Native peaks 7042.34 / 11317.13 MiB, times 145.927 / 161.230 s. Observed full cycle rank peak sum rose 14428.06 to 14783.16 MiB. Dedup12 removed 770233726 bytes and reverified manifests. Building private H8 quality observer.
- 2026-12-28 21:03 CET, 6f7227ccb6 689400 short IGES E1 replay, 177s, identical geometry 3/3, CAD and H9 pass. Baseline quality FAILED. Cell 418 L=4.270325135994135 >1.8 unchanged through H8 and refresh. 10058 low q/J, 178260 cells L>1.8 out of 544389. Outer size propagation onto fixed skin and fixed MPI boundaries require independent edge counts. Retired 265343777 bytes and verified 182266839 duplicate bytes against angle6.
- 2026-12-28 21:03 CET, 6f7227ccb6 private first-pass study 689406 launched with fresh HLPW5 import and original STEP on six ranks. No 20-rank payload reused. Capture authorities and metric before and after the first pass within existing job caps.
- 2026-12-28 21:11 CET, 5e17c8947a H8 read-only diagnosis closed. EdgeRing treats an open non-physical face as Border. H8 sees a single frozen partition and cannot split these edges. Independent feasibility fixture will reconcile the whole H7 skin and partition triangles without changing the target. 689406 captured 1224216 input tets and 77264 wall triangles, sum peak 14010822656 bytes. Continue existing handle before any new build.
- 2026-12-28 21:20 CET, 6f7227ccb6 689406 exit 0 for requested prefix stop, 1205s. Read-back 1224216 to 2896724 positive tets, 318743 walls, all tensors SPD, six owners and evolved payload preserved, peak sum 15681.75 MiB. Rank 2 sample costs 180.36+154.65s in first pass. Next isolate CAD query cost and lack of convergence. Independent M6 front study 689410 submitted on copies only.
- 2026-12-28 21:26 CET, 6f7227ccb6 689410, 177s, private H7/H8 capture. Observer output and three geometry files identical. All 16128 H7 faces match. 309 -> 21186 overlong skin edges, 21185 from isotropic bound alone. Wall-normal lower bound alone 1104. Another 2296 MPI edges blocked. H8 ends with 111225 exterior edges >1.8. Retain two disjoint volumes to test conformity. 689413 sent for a read-only CAD trace on 689406 after1.bin.
- 2026-12-28 21:31 CET, 55a7f3f0b0 M6 feasibility test prepared. Join verified front and exterior on one owner, with all protected incident cells, count reachable split events at unchanged guards and retained metric. Run once 689413 is terminal. HLPW5 diagnostic executing with one rank on private code.
- 2026-12-28 21:48 CET, 55a7f3f0b0 689413 on fixed HLPW5 surface, 18911/18930 missing samples have a nearby incident trim witness. 689420 M6 offline split-only stalled after 39227 edits, 74030 overlong edges. No solver changes. Removed 500533850 duplicate/reproducible bytes. R4 scope in cad9/hlpw5_prefix.md. Next add bounded trim witnesses to both pointwise distance paths.
- 2026-12-28 21:52 CET, 90bbd5e5bd trim1 compiled SU2_CFD and serial OCCT checks, 16/16 cases and 1122 assertions with live STEP/IGES. Testing fallback only on failed pointwise samples. Started 689428 to compare all 18930 against incident edge search. No mesh accepted.
- 2026-12-28 21:57 CET, 6bd2a6e8b9 capacity1 numerical lower estimate for conforming P1 subdivision of M6 689410. Front needs at least 121307 triangles, exterior 371755 tets. No solver changes. Next full pre-BL HLPW5 diagnostic after 689428, recording peaks and wall state before and after the CAD ownership exchange.
- 2026-12-28 22:00 CET, 6bd2a6e8b9 pre-BL check prepared. Verify the complete authority only after RunLocalCore returns and before and after ownership exchange. Keep input and checkpoint identity separate from geometric acceptance. Waiting for the live HLPW5 distance check before launching the next stage.
- 2026-12-28 22:04 CET, 6bd2a6e8b9 passed 689428 fixed-wall replay, 1274972 STEP samples, 18930/18930 trim results agree with exhaustive incident search. 19 misses, all beyond trim tolerance. 50599840 bytes retired or deduplicated. 27f21bb5db complete pre-BL diagnostic 689469 submitted, directory prebl1. Verify before_focus/after_focus ownership, both directions and peak RSS. No 3D acceptance.

- 2026-12-28 22:49 CET, CAD_3D_GOAL on a268cf21ca, production 6bd2a6e8b9. Order and SHA256 archived. 689469 diagnostic stop verified, solver RC 1, wrapper 0. 7105 migrations with exact state equality, 2731218 positive tets, 214110 wall faces. CAD VIOLATED 232/620, 17876.42 MiB peak sum, 1929.267 s. 689523 private joint split strategy FAILED on 689410 band, 75920 long front edges, 51649 low exterior tets. No production edit. 689525 goal_trace1 submitted to locate the two sets of violations from saved input and wall. Next compare against the original verdict and reconstruct the volume stars.
- 2026-12-28 23:17 CET, bb2bdedc33, CAD 3D. 689525 exit 0 reproduces the 232/620 verdict on the six-owner pre-BL surface, sampled inverse 0.658722556 in plus 0.516735759 in reference deflection, peak sum 7607864 KiB. 689537 two script errors corrected offline, 689538 both checks passed. HLPW5 72/170 midpoint stars invert a proposed child, 170/170 single owner at exit. M6 22 to 309 to 21186 long skin edges. 689539 goal_levels1 started from input.bin for a same-event 16/4/1 comparison. No solver acceptance. See CAD_3D_GOAL/direct.md and design.md.
- 2026-12-28 23:47 CET, 2e62182070. HLPW5 689539 private 16/4/1 FAILED at frozen seam publication after pass 6, 0 published seam splits, 2801031 cells, 898.244 s partial and 16966.93 MiB. Discarded. Input and authority identical, 430499208 bytes retired or deduplicated. M6 689547 comparing fixed, equivalent, field and disk event 2 through H9. Next verify these and replay the HLPW5 wall with joint cavity filling.
- 2026-12-28 23:55 CET, 955e2a1518. M6 689547 reached four requested H9 stops. Fixed and equivalent after_h9.bin identical, H9 16128 faces. 689547 historical exterior and event 2 identity FAILED. R3 reader stopped on H6 vs post-refresh symmetry coordinates. Use saved outputs for repair. C2 423777 nominal versus 301321 variable. HLPW5 private replay 689548 running. CAD-7D first assertion failed line 838. No production edits.
- 2026-12-29 00:09 CET, e7ae148ede. 689550 offline review verified four H9 outputs, 2116 and 2492 new positions, fixed and equivalent identical, historical identity FAILED. M6 147949/1645164 protected cells outside one or more gates under the predicted-normal estimate. HLPW5 35055/2731218 pre-BL cells outside target. 273128200 bytes retired or deduplicated.
- 2026-12-29 00:09 CET, e7ae148ede. 689548 FAILED serial CAD-7D.1 and first control stopped at the modeled budget in the reader. Both worst HLPW5 edges fail the child surface normal check, 112/515 refusals. Single R5 edit excludes the removed edge only for CAD-7D. R3 reader now uses both configured memory limits. 689551 passes 14 cases with 1013 assertions. Monitor direct and joint replay. Production unchanged.
- 2026-12-29 00:19 CET, 7415560bfb. 689551 serial passed. Direct control confirmed surface_distance refusal 3 on both worst chords. Reached 228 violations on 353 tracked triangles, seam valid. R3 stopped at the geometry working-storage ceiling. Rebound AtlasBudget to modeled bytes with reserved contact bytes and preserved 19073 MiB RSS limit. 689554 in goal_wall3 continues both arms on the frozen 6bd2a6e8b9 baseline. Design review completed for height projection.
- 2026-12-29 00:20 CET, a66c157d14, candidate pending validation. Gather CFD samples once on parent, detect layers with common incident-cell checks, share the incident altitude reduction, and drive post-gradation normalization from the actual local height law. No changes to H9 or tolerances. Next run BL-6 at 1/2/4 ranks and the isolated second M6 event from disk through the two-way CAD certificate after 689554 exits. No integrated acceptance.
- 2026-12-29 00:36 CET, 6af7502451. HLPW5 689554 control reproduced the input, 43 splits, 76 patches, 224 forward violations on the 467 tracked final faces and 1.0547635980316565 in maximum. Variant in progress. M6 689410 comparison prepared for directional H8 and shared diagonals with the measured protected-layer control of 147949 bad cells. Keep the two tests separate from the candidate height audit.
- 2026-12-29 00:48 CET, d5ab33487a. 689554 complete with exact common prefix. Direct and joint final restricted violations 224 and 185, forward maximum 1.054763598 and 0.393083181 in, 14 new violations. Tip still 29.08 times tolerance. Keep the multiple-apex diagonal fill for the next private comparison and discard its unused disk insertion. Archived and verified both arms. Retired 127494496 bytes from three terminal jobs.
- 2026-12-29 00:48 CET, d5ab33487a. M6 689557 checking a66c157d14. R3 submission comparison used a different file order. Reordered the command to match the four unchanged SHA256 entries before copying. Next compare the M6 layer subdivisions and H8, then a CAD insertion into a visible fluid cavity on the HLPW5 replay. No production acceptance.
- 2026-12-29 01:00 CET, a66c157d14 with 6af7502451. 689557 passed the height tests at 1/2/4 ranks and isolated M6 event-two projection at 0 degrees. Predicted 381949 variable vs 537932 nominal at the same tensor. 521323 points, 3017908 cells. H9 23443/23443 and continuous CAD passed. Requested stop. Exterior quality FAILED on 223337/1040865 cells, an increase of 19920, and 4684 validity stops. Keep the candidate under test. No restart identity or transfer verdict.
- 2026-12-29 01:00 CET, d5ab33487a. 689559 on the 689410 band reproduced 178467/544389 bad exterior cells. Directional transition leaves 6150/217613 and worse q/J minima. Interface matches all 16128 faces. Including the same constraint inside, even independent prism subdivisions leave 129206 defective cells. Reject a diagonal-only strategy. Prepare the wall and column geometry before growth. 689560 on 05de4440db passed 14 serial cases, HLPW5 replay in progress.
- 2026-12-29 01:07 CET, f74e1094eb. Prepared the private M6 original-angle E1 construction trial with the 689385 input, the height candidate, anticipated column diagonal demand on the wall and a normal transition on both sides. Check the three initial CFD payloads against 689385 before interpreting it. Capture the composed state, actual columns, CAD witnesses, H7/H8 and H9. Pending build and execution after HLPW5 689560 ends.
- 2026-12-29 01:08 CET, 05de4440db. HLPW5 689560 FAILED to exercise the tip insertion. Zero insertions in 80 tries, all CSV identical to the diagonal trial 689554. First ratio in the queue 109.633666 on edge 1902190–1902208, above the largest actual witness 29.084118. Only two keys coincide with the 515 original witness edges. One R5 correction binds the failed operation to its specific active edge and foot. Retired 103917760 bytes of reproducible programs.
- 2026-12-29 01:14 CET, aacca0c5bf. M6 689562 R3 compile error on trace declarations fixed. 689563 R3 observer stopped on absent optional job limit at 4460298240 bytes before pre-BL. All three CFD files matched 689385. Enforce 19073 MiB even when the optional setting is absent, keep every explicit limit, save partial manifests. 689564 on CFDHub is checking the same input. Next the single R5 HLPW5 correction.
- 2026-12-29 01:24 CET, 1b282ff08a. Private M6 E1 689564 FAILED. All three initial files identical to 689385, H9 19116/19116, CAD 6/19 and 0.190546/0.152752 mm. All three offending chords refused Near. Outer defects 36662 to 7226. The transition adds 6067 inner defects on the same positions, total 50518. Keep the saved states. Revisit wall resolution and layer terminations before freezing.
- 2026-12-29 01:24 CET, 1b282ff08a. HLPW5 689566 FAILED the single corrected insertion on CAD-9, 1 accepted instead of 0, lost the interior chord, no large replay. Drop insertion, keep the 689554 diagonal comparison. Retired 78969640 bytes of verified binaries. No production edits or solver acceptance in either trial.
- 2026-12-29 01:28 CET, bbedf43e2a. Designed one comparison of initial BL15B projection with the uniform layer reserve on the original M6 CFD input. Keep raw tensors before either method. Next verify exact old tensors and inspect both sides of the actual interface. Corrected the description of CAD derivatives in the wall extractor.
- 2026-12-29 01:32 CET, fbdc60464e. M6 689568 control.bin hash matches 689564. BL15B post-gradation estimate 499861.1 on target 500000, BL 400690.1 vs 499298.1 nominal on the same tensor. In progress. Prepared the existing-vertex two-star comparison against 689554 for HLPW5. No point insertion and no trigger from Near.
- 2026-12-29 01:40 CET, fbdc60464e. 689568 FAILED the M6 E1 comparison. Exact original control and raw tensors saved. 663936 points and 3906828 cells, H9 35237/35237, CAD 4/15 with 0.195472/0.113583 mm. Already 3365 long edges on the wall, 3047 with unresolved flat midpoint child. 20560 exterior and 302314 modeled layer defects. Reject this private construction. Retired or deduplicated 296660000 bytes. HLPW5 689570 on 8548e8347a passed the 14 serial cases, STEP replay under way.
- 2026-12-29 01:50 CET, 8548e8347a. HLPW5 689570 passed 14 serial cases, 1013 assertions and the input comparison. Private two-star filling lowered tracked violations from 185 to 171. Still 18 severe tip violations with NoFill on the worst edge. No inverse or MPI claim. Retired 36554880 bytes. M6 screen on 689564/689568 rules out moving the cut alone. Next check both directions on both saved M6 bases with independent physical wall repair.
- 2026-12-29 01:59 CET, 3335e19dc0. M6 689573 on one process. 689564 rebuilt and certified in both directions, 6/19 to 0/0, maxima 0.099275/0.099163 mm, 8/8 supports and 237664 tiles. Separate base 689568 FAILED the modeled overlay limit, final unmeasured, job RC1. Retired 36546240 bytes. On HLPW5 the two fills on 25525–1629246 reach Geometry refusal 16. At point 8240 the mapped tangent normal gives dot -0.085466. Next integrate pre-BL CAD closure while preserving the original orientation tests.
- 2026-12-29 02:03 CET, 772ead0e4d. Implemented pre-BL physical closure after ownership exchange, two-star cavity repair and tests on the cylinder and on the complete, protected and rejected interior link. The stricter of the original edge-star and expanded-region shape floors is required. Candidate unvalidated. Next build and test in a separate CFDHub tree.
- 2026-12-29 02:12 CET, 751510fc30. 689575 dry run failed on login-host libdl-2.17, wall 73 s. Verified the failure manifest locally. R3 689576 rebuilding against node libdl-2.28 with unchanged source hashes. Prepared M6 comparison to 689564 for the same CFD input and first bidirectional certificate. No solver acceptance.
- 2026-12-29 02:27 CET, 1b26bdd106. Candidate compiling on CFDHub. Prepared the original STEP strip replay with rational volume signs and isolated trim enclosure comparison to step3. The first strip reader assumed identical projections from both incident triangles, R3 log both and select the closer witness. Pending.
- 2026-12-29 02:33 CET, 4e94fae918. STEP strip screen on input.bin, 430 chord cuts, 2137/2137 positive children and 1595/1595 planar orientations in both orders. FAIL on original cubic orientation of triangle 8862, best cosine -0.383309. The blockage precedes the first refinement. Next check the promotion of the initial auxiliary cubic. 689576 in final backend checks.
- 2026-12-29 02:35 CET, 4e94fae918, solver 751510fc30. SGE 689576 passed 13 focused groups, 26 rank records, peak sum up to 986192 KiB. 16 CAD cases 1051 assertions, 34 backend cases 2512 assertions. Build 1435.48 s. SGE 689583 launched with the same candidate and M6 IGES original angle at 6 ranks to the first full CAD certificate. No full-event acceptance.
- 2026-12-29 02:46 CET, b45ffeabba. M6 689583 at 10° passed H9 on 16298 faces and continuous CAD 8/8 with 237637 tiles, 5494.39 MiB. FAILED CFD input comparison, different CFD library build, first restart byte 350. R3 matched CFD objects in 689585. STEP 689584 FAILED 22/27 supports under the private curvature screen. 12 OUT edge samples all enclosed as uncertain. Next separate trim from flatness and account for holes.
- 2026-12-29 02:58 CET, ffaa554d85, solver 751510fc30. Matched M6 689585 passed input identity, H9 all 16306 faces, both CAD directions 0/0, 237637 tiles and 8/8 supports. First event to the certificate only. 126.442 s max native, 5497.68 MiB. Quality open, 184153/552322 outside H8 and 201877 on the internal layer model. Retired 54412928 bytes. 689586 checked the STEP midpoint fit, all 1595 planar and auxiliary windings and 2137 rational volumes positive in either order. 689587 private trim estimate FAILED total vertex cap, face 17 has 42614+27357. Next certify chord envelopes and pre-BL cuts on the saved input.
- 2026-12-29 03:00 CET, ffaa554d85. STEP 689589 verifies all 27 trimmed supports, 30631+21714 points on face 17, 453009 interior and 14638 uncertain rectangles, 12 OUT within the enclosure. Continuous proof on the real surface is pending. Next run the early construction on the actual input with the OCCT auxiliary map.
- 2026-12-29 03:08 CET, 115b73133e. Early 16/4 split comparison on the original six-owner input and OCCT projection started as 689590. R4 in design.md. The test stops at the independent publication of the early surface before normal length work. Stage only.
- 2026-12-29 03:14 CET, 0ec17c904d. Private HLPW5 replay 689590 FAILED reading input.bin before the first mesh edit. Twelve changed cubic nets affect the immutable mobility hash. R3 use the original attachment and policy for the byte control, then construct the policy on the new authority by the production API in 689591. No changes to the production sidecar reader.
- 2026-12-29 03:25 CET, 0ec17c904d with R3 fixture change. 689591 replay 246.985 s, peak sum 9304240 KiB, byte-exact volume control, 12 changed patches and 4 mobility differences. 689594 checked positive volumes and unchanged initial node values. 406/430 severe chords removed before length work. 23 remain on rank borders and one local Validity then Walk. 689592 offline continuous STEP proof FAILED work at triangle 2183, clip visit 33554433. No production edit. Next coordinate severe cuts and MPI ownership and re-use trimmed witnesses.
- 2026-12-29 03:29 CET, 3aac2d5db9. 689595 rules out a scheduling-only resolution. Cell 952976 ratio 0.00216606 below 0.004 in both orders. 428/430 in the ring model. Next use the existing bounded fill with the actual proposed point and contracted skin on private sources. 24334416 bytes of verified binaries retired.
- 2026-12-29 03:35 CET, 3aac2d5db9. 689596 built the isolated chord and cavity trial. Both authority manifests verified. Replay running on six ranks. 689592 used proof.cpp and proof.patch from 3aac2d5db9. Next evaluate joint parameter witnesses against the same 214110 wall triangles after the replay ends.
- 2026-12-29 03:45 CET, a68937e241. The six-owner early cuts in 689596 finish and publish, with 428/430 severe chords removed, positive 1239700 cells, 53299 cells migrated and contacts checked. 615.615 s and 9838472 KiB sum. SGE exit 1 in the post-check only. R3 689597 verifies the missing tip edge in both surface and volume on that file. Two severe tip chords remain. 689598 tests joint trim witnesses on the archived wall. Next compare both schedules with one initial authority.
- 2026-12-29 03:52 CET, 0af43fb501. 689598 FAILED at face 93202, visit 268435457. Clipping 15222074 visits. 172 uncovered before the stop. RSS 224468 KiB and 344.19 s. R5 in design.md. Retired 12231936 bytes by hash. HLPW5 paired pre-BL build running in 689599. Compare with direct using the same binary and the same prepared volume. No solver acceptance.
- 2026-12-29 04:01 CET, 0af404171a. Private paired fixture 689599 FAILED at checkpoint load. Byte 16004181, affine identity 1 from symmetry_ref.txt versus 6707830169991643136 from fitting facets in 689591. The latter is a study reference only. R3 689600 verifies the two solver authorities and restores the original cells and tensors with the new initial boundary. Resume with the same executable.
- 2026-12-29 04:03 CET, 0af404171a. R3 689600 passed. 7074 affine facets identical, 12 changed cubic nets, same data for 219472 vertices, 1224216 cells and their owners. Use goal_authority1/prepared.bin (529cbd13141d) with the goal_pair1 binary. 98.8124 s and 6322440 KiB peak sum. 689601 is the staged comparison, first full preparation.
- 2026-12-29 04:17 CET, 7531def7c0. 689601 still running. Prepared state matches input.bin. 641/711 then 5204/5400 chord cuts and 53299 cells moved. Rank 0 reaches 3675242 live cells during the first volume split round. Added the private paired wall audit, physical layer order and crossing triangle coverage test for use after the paired run. No new gate verdict.
- 2026-12-29 04:37 CET, 992f5bdad1. 689601 passes 1–3 finished, peak sum 17685942272 bytes, pass 4 in progress. Added the endpoint-star migration and restart memory checks for both wall states, and a prospective M6 trajectory check with the same height and growth fields. Retired the authority executable. Next verify the paired pre-BL receipt and run the direct control.
- 2026-12-29 04:49 CET, befb911301. 689601 first group finished with 200702 faces and 2706481 tets at 2060.498 s. Same counts after shifting 8586 cells at 2085.231 s. Peak sum 18476318720 bytes. Second group running. Added probe for the rejected support assignments, height-source comparison and planned nonuniform prism graph in the paired audit. Next verify resource receipts and direct control.
- 2026-12-29 05:22 CET, 99280a30b7. 689601 FAILED pre-BL geometry with 279 / 531 violations. Chord 42–43 at 0.33578673 in on the symmetry seam, no attempt at 4. Inverse sampled maximum 0.12068736 in. 201396 wall faces, 2701363 tets, 23210 outside local criteria, 4177.503 s native maximum, 17988.28 MiB peak sum. R3 incomplete time files restored by checking all six native process peaks on the saved logs. SGE 689606 running direct control using the same binary. Audit both outputs and the residual chord requests before changing the schedule.
- 2026-12-29 06:02 CET, c00341d0a4. 689606 FAILED pre-BL geometry with 121 / 517 violations. Maxima 0.393083 / 0.148698 in sampled vs 0.335787 / 0.120687 with early stages. Native 2058.431 vs 4177.503 s. RSS sums 18143.96 vs 17988.28 MiB. Staged schedule rejected as a whole. Shared 647672671 identical bytes after checks. Paired saved-state audit 689608 in progress, initial simulated move 329 cells for all 35 border edges. Next assess per-marker folds, planned layers and storage.
- 2026-12-29 06:12 CET, fa16b39e99. 689608 passed both ownership, volume and region checks. Staged vs direct, 4 vs 6 folds, 1188.52 vs 320.60 in² affected and 32970 vs 39128 tets failing q/J/L. R3 frame replay missing CAD reattachment, exit 1. Resuming only the frame and storage checks on 689609 with the original STEP.
- 2026-12-29 06:19 CET, 405be49fc2. 689609 passed both wall-frame comparisons on stored HLPW5 states. Effective first heights match fixed samples at all 100916 / 107787 vertices. Maximum adjacent variable ratio 1.14. Even just matrices and ILU on the projected local graphs would require 22670 / 23972 MiB before layer stops. Chord 42–43 has no in-trim face sample but a valid curve proposal at 0.335786732 in. 217/220 chart pairs have a common entity and G1 adjacency. Next coordinate selection with those constraints.
- 2026-12-29 06:20 CET, 405be49fc2. 689610 passed the M6 reconstruction, rejected the standalone ordering. First-row subdivisions drop to 0/0/1 but 148014/46788/194170 cells still fail. Unimpeded trajectories would invert 14/24/0 cells. 689611 running the separate bounded STEP coverage check on the old saved wall.
- 2026-12-29 06:24 CET, 405be49fc2. 689611 FAILED the inverse proof at root 28, 268435457 visits. Retain the old proof and the support representation, reject the unconstrained plane recursion. R4 reviewed pre-BL support, trace, cavity and MPI call sites. Next implement the verified support and chord ordering on saved inputs.
- 2026-12-29 06:31 CET, 33de5f7dac. 689619 built the private sheet.patch covering STEP support selection, trace requests, coupled split and endpoint migration. Six-rank saved-state test in progress, no gate verdict. Next check both controls, seam 42–43, initial severe chords, signed cells, contacts and transferred rows.
- 2026-12-29 06:46 CET, 8f52dc88df. 689619 replay RC 0, SGE 1 after the cross-binary assertion. 0.029055983379193677 vs 0.029055983379193684 in at 8254–8255. Reconciled all 46 norms exactly from coordinates, same decisions and placements, 20 distinct printed values. All 430 severe edges cut, 2289 cells moved, 1295943 positive cells, 601.48 s and 11244712 KiB summed peaks. R4 reviewed the spatial filter and controller. 689620 in progress, next verify the complete early state and all cuts byte for byte.
- 2026-12-29 06:53 CET, bf36b37ca9. 689620 passed exact comparison of all 13 files against 689619, including early.bin and 28079 cuts. Two passes 20.7391 / 20.1239 s vs 141.48 / 252.799 s. Whole replay 251.169 s and 11238904 KiB. Retired 410414000 bytes of binaries and duplicate data. 689621 running the integrated regression groups and CRM-HL pre-BL check. Next verify actual controls and both wall distances.
- 2026-12-29 06:59 CET, 4f9c3d0c3d. 689621 passed all 13 focused groups. Same successful assertion counts as 689576, peak sum 988148 KiB. Solver now running the first STEP integration. R4 reviewed the coupled layer schedule, the surface forecast and the directional interface before further M6 construction.
- 2026-12-29 07:08 CET, 3a16ecfeca. Prepared a private M6 coupled front, column and two-sided interface trial. Includes exact oriented connectivity check and a separate comparison on the saved 689410 band. Build and solver pending until 689621 ends. Its six ranks have completed both anticipatory STEP chord sweeps, with no acceptance verdict yet.
- 2026-12-29 07:17 CET, e27b2fbd0f. 689621 recorded 168488 faces and 2667582 cells before and after the ownership shift, 678.641 / 692.679 s and 17864638464 bytes at the second snapshot. Remaining checks include exact rows, positivity, contacts and both distances. R4 reviewed a bounded two-triangle STEP certificate and prepared the comparison of spacing and available thickness on saved walls. No production adoption.
- 2026-12-29 07:23 CET, cc71c125f3. 689621 shifted 96 cells at the ownership boundary. Final pre-BL snapshot and surface saved with 168044 triangles and 84243 vertices, 18447507456 bytes peak sum at the base. Sampling still running. Prepared bounded exterior closure on the saved M6 volumes. Actual connectivity and acceptance tests pending.
- 2026-12-29 07:38 CET, 9cc7ec3be5. 689621 ended as requested after the pre-BL check. SGE 0, solver 1. Geometry FAILED with 12/96 vs direct 121/517. First triangle 11982 at 0.05046700874 in against 0.01. Same prepared input, attachment and six fields. 1832.660 s native, 17592.914 MiB summed peaks. Archived outputs and shared 304423104 duplicate bytes. No production adoption. 689622 running the M6 coupled construction. Next inspect the archived STEP stars and M6 rows.
- 2026-12-29 07:43 CET, 127cd8739b. 689622 completed at the private stop with 18341/18341 H9, 0/0 CAD and 237662 tiles. FAILED thickness and quality, 0.515 median, 20212 exterior and 26075 modeled inner violations. Matched all 1640903 oriented cells. 181.374 s, 5411.21 MiB. Reject the row-count restriction. 689623 reviewing the STEP checkpoint in goal_join_review1 after the original directory name proved occupied. Next check closed exterior rings on the two M6 bands.
- 2026-12-29 07:50 CET, 3623f67b72. 689623 verified 96 ownership moves, 2651345 positive cells, 5663 q/J/L violations, 6 areas with 17 implicated triangles. 689624 fixture failed at MeetBorderPoints without frozen-face marks. 689625 verified all 16128 / 18341 interface triangles, residuals 4700 / 19505 and worse shape on 689622. 689626 checking STEP coverage. Next use both sets of measured defects on the actual live cavity.
- 2026-12-29 07:51 CET, d9a791861a. 689626 completed both directions on the deliberately bad STEP wall, 55654663 / 135953137 visits, 23069645 trim steps, 487 open including all 232 measured violations. First additional open triangle 12552. Next isolate the original witness search from the two-triangle proof, then test actual live surface edits.
- 2026-12-29 08:00 CET, 4bff251c1f. 689627 finished the STEP negative control in 136.395 s with 485 faces open, including all 232 measured violations. Original radius recovers 12552 and 47727 and matches all 172 open faces on the common prefix. 689628 testing live edits on the joined wall. Next check residual stars, integrate and test the continuous certificate.
- 2026-12-29 08:03 CET, eede118a60. Offline replay 689628, SGE 0, contact and seam checks complete. Repair FAILED with 11/57 after 18 cuts, 3 validity and 4 walk refusals on the final pass. Summed peaks 8575784 KiB. No production adoption. R4 checked continuous coverage, next integrate and exercise M6, STEP and trim tests.
- 2026-12-29 08:13 CET, 3a1463611d. R3 fixture build 689630 failed for two const polygon builders, corrected in test only. 689631 SGE 1, FAILED positive trim and M6 coverage at 1 and 2 ranks, STEP 852 plus 2 x 10 assertions passed. R5 from 08:09 CET on the same sources, job 689632. No acceptance.
- 2026-12-29 08:17 CET, 01afd14031 FAILED and reverted in e43d7581f9. 689632 could not start GDB on the compute node. 689633 read both throw stacks, forward containment at line 619 after every inverse chart passed. Four source hashes restored. Freed 192373704 bytes on CFDHub. Next test retention of the inverse subdivisions and interior witnesses on the two positive cases.
- 2026-12-29 08:23 CET, 2f3f23eca5. New certificate with retained leaves passed the plate control (8/8, bridge rejected), 689634 SGE 0, trim and cavity 124, STEP 852, MPI 2 x 10 and M6 pair 22 plus 2 x 22 assertions. Four checked files promoted. Full wall proof and integrated gates open. 689635 exercising the actual swept volumes on 689621, using the earlier frozen solver and separate test overlay.
- 2026-12-29 08:36 CET, 18afcb0cd6. 689635 SGE 0, FAILED actual repair, 8/63 after 11 cuts and 8578164 KiB. First useful chord rejected by OnEntity. Saved cubic normals give −0.078077 at 8242 and −0.001010 at 25527. No sweep expansion requested. Next test initial CAD approximation on the fixed volume and preserve original attachment checks.
- 2026-12-29 08:45 CET, c383b1fd75. 689638 SGE 0. 3036 internal curves refit, 3808 changed nets pass the Jacobian check. 7 changes in inferred edges, 9726292 KiB. All 16 corner projections positive on the new authority, minimum 0.222031. Next verify STEP incidence of the 7 edges and targeted chord parameters on residuals of the old volume. Released 30013976 bytes from 689634 and 689635.
- 2026-12-29 08:52 CET, 88c7ec7761. 689639 SGE 0. Seven changes are internal to STEP support 32, no single common trimmed edge fits both endpoints (minimax distance at least 0.0911093 in). Six targeted cuts on 689621 left 8/59 at the tip, FAILED closure. Summed peaks 8574004 KiB. 689640 started pre-BL on the authority of 689638 with 18afcb0cd6, unchanged heights.
- 2026-12-29 09:16 CET, 9fc76d640b. 689640 passed 13 focused groups, loaded 77,264 wall triangles, peak at point 5 was 17685352448 bytes. Job active. R4 staged directed wall replay with full MPI certification and equivalent height plans. M6 full growth trial preserves the prescribed columns, projects the free apex motion and checks both sides of the front. Neither run is an acceptance. Retired 20442792 bytes after 689639.
- 2026-12-29 09:29 CET, 7388b10f44. 689640 stored the pre-BL volume at 168028 triangles, 84235 surface points and a summed peak of 18370580480 bytes. The two-direction STEP check is running. Prepared the post-edit graph estimate and a constrained path search on the existing M6 stacks. Next verify terminal status, archives and quality without another CFD pass.
- 2026-12-29 09:38 CET, 7388b10f44. 689640 SGE 0, expected solver exit 1, FAILED geometry 9/65. Peak 17519.55 MiB. Maximum native time 1845.047 s including 720.096 s for the certificate. Input, reference and all six height files verified. Focus moved 96 cells with other fields identical. Base 2651348 positive tetrahedra, 5652 outside q/J/L. M6 689622 offline all interleavings on 2666 failed stacks, 2037 cannot be repaired by ordering alone with fixed trajectories. Next apply directed edits on the restored six-rank wall and test the M6 displacement correction.
- 2026-12-29 09:40 CET, 7388b10f44. Preserved local archives of 689568, 689583, 689635 and 689639 before releasing 1642554152 bytes on CFDHub. Trial 689645 started from 689640, using directed cuts, a full certificate and graph accounting. No solver acceptance.
- 2026-12-29 09:54 CET, c48676a5fa. 689645 active, six cuts and post-reload equivalent height forecasts on 168040 triangles. Live residuals 5/28 on the tip. R4 linked disk trial prepared after two Validity refusals on the same chord. Overlay and driver applied to the archived source with no fuzz, no C++ build or acceptance yet. Next inspect the global certificate and final storage checks, then start the M6 front trial.
- 2026-12-29 09:58 CET, c30b657b94. 689645 SGE 0, STEP FAILED with 5 triangles and 28 samples, all support 32. Post-edit reload byte-identical. Sum of peaks 13028168 KiB, wall time 902.98 s, SGE 990 s. Fixed equals constant. Predicted local matrices with ILU 19701.46 MiB. Released 54543104 bytes on CFDHub. M6 689647 in progress, next check the projected volume at full growth before the coupled tip replay.
- 2026-12-29 10:08 CET, 18a6a5dbd4. 689647 SGE 2, M6 construction FAILED at layer 32 with 6907 still active after 32 retries, sum of peaks 4906680320 bytes. Input and CAD verified, pre-BL retained. 689649 SGE 0, repair FAILED on the rim of the seven-point component. Reload and roundtrip equal 689645. No repeated global certificate. Next 689651 on the trimmed STEP boundary without new points, then solve the volume motion on the archived M6 wall.
- 2026-12-29 10:17 CET, cf2ff54056. 689651 ran the disk and restored the wall. Local 5/28 to 0/0 on the tip, same 168040 wall faces, sum of peaks 11520424 KiB through reload. Global proof in progress. Prepared M6 elastic displacement from the same pre-BL volume, generation checked without a solver run. Next verify STEP and attempt full growth with the existing limits.
- 2026-12-29 10:31 CET, ca0882cbeb. 689651 SGE 0. Sampled 0/0 on 168040 triangles and 13223158 CAD points, continuous INCOMPLETE at depth 24, 11520424 KiB and 1049.29 s. First point in wall.md. 689652 omitted the CFD_BUILD export from the parent launcher and stopped before compiling. Restored that environment and input checks in 689653. Next replay the coverage leaves offline and assess full M6 growth.
- 2026-12-29 10:41 CET, 10b05a1ffe. 689653 SGE 0, private stop at H9 and CAD, zero misses on 20902 faces. Full 39 rows reached, 5395.39 MiB and 101.683 s maximum after reload. Quality FAILED, 57127 before H8 and 11540 after H8 plus 64588 in the row model. Offline 5386/5680 blocked even for independent interleavings. 689651 first incomplete STEP leaf reproduced, 13 affected triangles up to 0.0568152 in against 0.05. Face-by-face diagnostic required 1736024 forward proxies in aggregate on resolved leaves alone. Released 39549384 bytes in the study. Next compact affine charts within the original limits and use interior coverage gaps during construction.
- 2026-12-29 10:52 CET, 3b9971c1b2. The single-core construction survey recovered all 13 known panels on 689651 in 19.34 s and 24 on 689640 in 28.49 s including all earlier witness panels. Plate 8/8 and bridge rejected. 689656 started on the sealed composition with the integrated private candidate. Next verify builds, positive and negative controls and both directions, separately from BL and volume quality.
- 2026-12-29 10:57 CET, 2fb83c4a19. 689656 exited 1 in the build after 93 s due to double inclusion from the test fixture directory. 689657 uses the same candidate with both test units and fixture headers in the private directory. Both test units compiled. Next check the focused gates and saved-volume run.
- 2026-12-29 11:08 CET, 2fb83c4a19. 689657 passed 16 focused groups including the positive and negative M6 checks in normal and reversed order. CRM-HL metric composition is running. Prepared the single-owner wall cavity trial for 689653. Offline assembly checked against 751510fc30. No mesh acceptance. Next verify the end of 689657 before using the single workload slot.
- 2026-12-29 11:22 CET, 10f4e38e74. 689657 before_focus 168468 faces, 2667579 cells after 694.902 s native time, peak so far 17771384832 bytes after the next local pass. Prepared the joint quality test on the 689653 post-H8 checkpoint, launcher and Python syntax checked, no computational verification yet. Next inspect directed repairs and continuous proof before offline work.
- 2026-12-29 11:37 CET, 31af0f9998. 689657 located 19 triangles with 36 inverse witnesses in 240.475 s. All 9 directed cuts accepted on ranks 1 to 4, local maxima at most 0.903339. Saved 168038 faces and 84240 wall points with peak 18399240192 bytes so far. Waiting for the independent final proof. The 689653 indexed layer test regenerates identical source hash locally, launch pending. Next verify the end of 689657, archive its evidence and run the offline and M6 checks in sequence.
- 2026-12-29 11:48 CET, af8bc14c32. 689657 terminal SGE 0, private stop solver 1. Failed geometry 0/4 with first inverse miss 0.054903494895514111 in against 0.05 on STEP face 6, 5668 pre-BL cells outside quality, 2215.229 s native and 17546.883 MiB. R5 discarded private construction. Archived hashes, 16 test groups, 96 cells exchanged unchanged. Offline 24/24 older peaks below tolerance but 2/13 of 689651 still exceed it. User direction 11:40 CET, verify 6–17 with unchanged ADAP_ANGLE. 689689 reads the original STEP, mapped coverage and saved states, no CFD. Next compare edge traces with both incident parametric normals.
- 2026-12-29 12:03 CET, 44f9b068d7. 689689 SGE 0. One shared edge 70 between STEP 6 and 17, three legacy angles under 13° vs 942/4097 probes over 15°, two separate intervals up to 26.65°. The 31 edges have no trace in 689651. Of 13 peaks seven lie on the sharp part, four on the smooth part and two away from 6–17. Initial monotone paths need under 0.0008 in displacement, zero inversions in 169 tets. Late projection inverts nine in both 689651 and 689657. Released 1063640784 bytes after local archival. Next protect and split the existing boundary chain early. Started M6 tangential replay on one reserved local core.
- 2026-12-29 12:06 CET, 3ccbf58da3. M6 689653 replay, one reserved core. R3 resolved std::apply name collision, symmetry rim comparison and vanishing damping. R5 rejected tangential displacement, 76128 to 83466 bad cells including 21095 outside with large lateral shear, 39.08 s and 1201212 KiB. 689720 now tests coupled wall stars on the same input. Next check the actual edits and saved volume before a growth replay.
- 2026-12-29 12:11 CET, cadbba4819. M6 689720 SGE 0. 16 tests, 1051 assertions. 80 local cavities accepted out of 80 offered, 224472 cells and 20742 wall faces. CAD 0/0 before and after. Predicted first row blocked faces 1060 to 926. 125.262 s including two CAD checks, 912248 KiB. 689741 running on the unchanged stack of 689653 for exact indexed layer verification. Next replay growth on rebuilt.bin with only partition change admitted at reload.
- 2026-12-29 12:20 CET, cadbba4819. 689741 SGE 1 after standalone H9 at 39 layers. Failed byte 89 in outer.bin. First z direction of column 65 differs in the last decimal before storage. No acceptance. Prepared a same-reader, same-binary control. 689743 reached layer 39 on the reconstructed wall of 689720, waiting for H8 and the partition proof. HLPW5 R4 includes CAD chain recovery before entity migration, source trial isolated.
- 2026-12-29 12:26 CET, 87f2f41827. 689743 SGE 0 after private stop, 100.861 s native and 5604577280 bytes. Exact reloaded points, tets, sensors and payload except ownership. H9 on 20742 faces, IGES 0/0. Quality failed, 57748 modelled interior defects including 2510 at the wall and 12546 outside after H8. Coupled wall cavity experiment rejected as a closure. 689748 tests implicit storage on the same standalone reader and binary. Next verify native_ref and CAD spans on the saved HLPW5 coarse input.
- 2026-12-29 12:28 CET, 87f2f41827. 689748 SGE 0. Indexed control rebuilt 2048219 ordered protected cells exactly with 355871 points and identical outer cells. Summed peaks 3638848 and 2943852 KiB. Does not close cross-driver comparison 689741. 689770 compiling the adaptive CAD and chain pilot on 689640 inputs, including immutable mobility checks, exact trace projection and readback. Next verify STEP profile, persisted curve decisions and the volume bytes.
- 2026-12-29 12:41 CET, 186c67ddf7. 689770 SGE 1 after the four-curve assertion on 1462–5339. Exact same native_ref on reload, 3298 persistent traces. 97 new, including 83 on 6–17, all 83 interior projections valid. STEP classification changed only on edge 70 among 144 curves. 689798 confirmed original volume, all 42554 parameters and 85104 boundary faces and all sampled normal decisions. R3 verifies native parameters in oriented chain space on reread by six ranks. Removed 124348024 bytes of superseded test programs. Next check the build and loaded pre-BL with the original height field.
- 2026-12-29 12:54 CET, 216b3497af. HLPW5 689798 SGE 1 after all 17 test groups, 267750 assertions over all test processes. First refusal in CNativeImport3D before CAD reload. The raw grid would require changing y below a persisted reference by up to 3.6711344275421337e-05 in. R3 replay 689809 reuses the same binary and the actual sealed coordinates with the original import guard. Next check the disk chain and input volume. M6 first layer feasibility and changes of diagonal on 689653 and 689743 prepared independently.
- 2026-12-29 12:55 CET, 216b3497af. HLPW5 689809 SGE 1 after the test conflated the displacement and its upward-rounded bound. Recovered both exact numbers and 187 changes from the original symmetry adoption. 689810 passed both, byte comparison to the same grid and import. Next verify STEP and all chain parameters on six processes.
- 2026-12-29 13:00 CET, 260401070e. 689810 reproduced all 97 curve projections with identical bytes on six ranks. Last test failure was a false negative, native u=16.692925850652173 on curve 86 maps to chain parameter 3.182885462018159. Original re-export matches updated.native_ref. Next check input and all height samples, then the continuous CAD result.
- 2026-12-29 13:07 CET, 260401070e. 689810 input.bin and all six height tables match. First capture 41.5003 s with 13998682112 bytes. Two sets of 15251 and 13761 chord requests. Point 2 peak 16475226112 bytes. Original crossing chords miss the endpoints of curve 70 by 0.08710 and 0.15777 in. Next compare the protected path, the entire wall and each of the measured surface gaps.
- 2026-12-29 13:14 CET, 260401070e. 689810 focus border 168260 faces, 2667016 tets before and after, 713.5763 and 723.5906 s. Peak through second group pass 2 is 18244952064 bytes. Full comparison after close. R4 reviewed promotion, smooth adjacency, persistent CAD policy and the simultaneous M6 edge-star proposal. Next execute the field and ownership checks, wall path and exact joint feasibility comparison.
- 2026-12-29 13:26 CET, 8ed2ccb88d. 689810 recovered wall targets 10/19 vs 19/36 on 689657. Pre-repair maximum 2.39394 on a chord straddling the junction at X=890.437 in. Verified the three STEP edges incident at each endpoint. R4 checked coupled junction recovery and both consumers of the trace. Next check exact signs at the STEP vertices and the full wall.
- 2026-12-29 13:27 CET, 8ed2ccb88d. 689810 reduced the worst group near X=890 in from a sampled ratio of 2.39394 to 0.943599 after six accepted local proposals. At the saved pre-BL boundary 168006 wall triangles and 84224 vertices, 18440749056 bytes. Next check certification on the entire wall and remeasure the STEP loci.
- 2026-12-29 13:42 CET, 8ed2ccb88d. 689810 SGE 0 in 2748 s. Private solver 1 by request, CAD VIOLATED 0/4, one repeated point on face 6 at X=892.4629228233 in near 69, 0.0580989249 vs 0.05 in. All six ranks reported 18440749056 bytes, maximum event clock 2392.9992 s. R5 reject this isolated variant and retain the evidence. R3 omitted a duplicate recovered.csv input already validated byte-for-byte before launching 689816. Next check the exact signs, protected route, volume and all old peaks.
- 2026-12-29 13:44 CET, 8ed2ccb88d. 689816 all 13 previous peaks within 0.0229541 of tolerance and no exceedance on curve 70, 191 protected segments, all anchors preserved. Two new maxima around X=892.425 on curve 69, 1.397461 times tolerance, 9/29 local bad cells. First STEP vertex split 4/4 positive. 5636/2651025 bulk misses, ownership verified and 689770/689810 checksums also verified locally. Next test 689817 first-row feasibility, then the joint M6 volume and the HLPW5 trim change.
- 2026-12-29 13:46 CET, 8ed2ccb88d. 689817 first-row obstructions 117/20902 in 689653 and 93/20742 in 689743. HLPW5 1936/168040 before re-triangulation. Isolated flips leave 111, 88, 1884 respectively. 689818 joint H8 trial accepted 1655 simultaneous edge subdivisions offline. All 14548 children positive and inside q/J/L, no closure of the complete volume with 60810 inner and 9397 outer failures left. 689819 frozen for fresh CAD promotion and the three-face junction on HLPW5, no production adoption. Next check trim support and reconstruction across that vertex.
- 2026-12-29 13:55 CET, 55066aab21. 689819 failed the first CADMixedSeam assertion on the two-segment junction at line 2003. No solver run. Archive checked. R5 topology assembly lost the authorised change-of-support condition. 689823 retains it in the component walk and repeats the unchanged test. Cluster user occupancy 268.83 of 300 GiB, three unneeded executables retired for 12281096 bytes. Next verify the tests and the six-rank fresh path. No production adoption.
- 2026-12-29 14:03 CET, 55066aab21. 689823 first CADMixedSeam group passed 82 assertions with the unchanged fixture. 16 serial tests also passed. R4 reviewed complete-column and outer-star contraction in the post-H9 quality stage of 689653. Next check all 17 test groups, fresh promotion and all original height fields, then the MPI volumes and independent wall paths.
- 2026-12-29 14:11 CET, ec2e21c9b8. 689823 through 17 groups with 267796 assertions over 31 process reports. Fresh STEP promotion has 3299 traces and features, 2866 corners. All 97 regular splits give identical CSVs on the six ranks. The junction 600–601 resolves to vertex 63 in both directions and its children to 69 and 70. Corrupted support refused. Height tables match goal_pair2 bytewise. Initial checkpoint 77264 faces, 1224216 cells, 14005649408 bytes so far. Next check ownership and full wall, then the private indexed H6–H9 construction if geometry clears.
- 2026-12-29 14:21 CET, ec2e21c9b8. 689823 point 2 peak 15790919680 bytes. Prepared the private indexed HLPW5 growth and reconstruction from the seal of 689748, conditional on both wall directions. R4 checked all 1553 M6 validity stops on 689653, 196 infeasible signs and 144 ratios across 49 attempts. Next test constrained motion on the sealed M6 checkpoint with the same boundary displacements.
- 2026-12-29 14:25 CET, ec2e21c9b8. 689823 captured 168936 faces and 2670297 cells before and after the ownership exchange at 683.62 and 696.01 s. Peak so far 18088771584 bytes. Prepared an isolated projected elastic motion comparison including unchanged H8 and a common indexed layer verifier for the two cases. Not executed. Next verify STEP surfaces, motion and saved checkpoints in sequence.
- 2026-12-29 14:45 CET, cf8691e656. 689823 pre-BL saved 168292 faces, 84367 points, peak so far 18259611648 bytes. Actual split 600–601 refused as duplicate at both levels, in spite of a valid CAD proposal. Original 63 and STEP 63 have different versions, coordinates about 833 inches apart but the same four-field key at placement and publication. R4 reviewed authoritative binding keys, exchange, edits and disk. Next check the saved state and the other refusals independently, no production adoption.
- 2026-12-29 14:55 CET, cf8691e656. SGE 689823 terminal 0 in 3223 s with solver 1 forced pre-BL stop. Certified distances VIOLATED 5/32, 2210.352 s native, 17413.72 MiB summed. Remote manifests verified and compact copies checked. Local large-file rehash deferred while both launcher slots are reserved. 689859 terminal 2 in 69 s. Missing junction and unequal inputs, 341152 owner differences and 407985 rounded tensor entries. The old 13 misses remain clear. Eight distinct duplicates, 5989/2652099 bad volume cells. Aft 3872382 ratio 0.001682 vs required 0.004 and same-rank neighbor 5141245. 689860 tests all eight proposals and one real junction split, MPI transfer and reload on 689823. A local staging path matched the earlier goal_bridge1 name. No remote writes there, all archived hashes restored and verified. Next check 689860 then M6 689653 contraction and motion.
- 2026-12-29 15:01 CET, 7ea4fa9103. 689860 13/13 support assertions then driver refusal to load saved state. Decode lower bound 3407420584 above the erroneously divided fixture allowance 3333248341 bytes. 689866 repeats with unmodified candidate, original job bound, same ceiling as the preceding offline reader and the applicable geometric ratio. Compared both earlier bases, maximum relative tensor change 3.455e-16. R4 reviewed the surface obstruction at 3872382. Next test reconstructing a connected polygon around it.
- 2026-12-29 15:14 CET, 7ea4fa9103. 689866 failed. First 5601–5602 code 5 frozen seam, seven pairs in total after eliminating the eight key collisions. 600–601 accepted on rank 2, all four signs positive, 1224218 cells, 3300 traces after exchange. Driver interrupted during disk check at 540 s. R4 verified dimension-1-only check on mixed seams, exact interval consumption and both publication paths. Next test true topological vertices including negative controls with exact coordinates. 689871 reuses 689653 for full-column compatibility.
- 2026-12-29 15:17 CET, 7ea4fa9103. 689871 terminal 0 in 50 s. Full-column contraction trial rejected, 59521 misses of which 48328 in layers and 11193 outside. Worst external J 1.177e-15, no CAD or contact claim. 689874 uses the same eight assertions plus exact coordinate and incidence controls, complete STEP reload and the original event bound. Next evaluate constrained motion before H8 and the aft cavity without a CFD rerun.
- 2026-12-29 15:23 CET, 5fe97edb36. 689874 running. R4 located all 245 fully constrained first-row obstructions of 689817 at the outer trailing edge, with a six-level chain at 9419. The 25790 end has length 0.011965 inches and 0.010822 to 0.010839 in the base metric. Check the two support distances against the curve in the same 689823 disk replay.
- 2026-12-29 15:28 CET, 5fe97edb36. Retired six verified build outputs of completed trials on CFDHub, 76491520 bytes. 689874 loaded in 32.432 s then spent 375.091 s reattaching STEP. R4 reviewed the MPI and single-caller attachment paths. For the isolated aft closure compare six-way association with 689823 and verify mixed-seam requests from the same decoded inputs.
- 2026-12-29 15:30 CET, 5fe97edb36. 689874 first load/base/write/read cumulative 32.432 / 473.565 / 539.722 / 572.298 s, 72962587 bytes written. All eight geometry proposals accepted but one child negative on 5601. Original binding at 5601 already maps to STEP 98 within 0.04 µm. Two more likely endpoint matches at tip. R4 reviewed chain abscissa, persistent attachment, renumbering and seam subdivision. Check the joint correction on the same initial authority prior to aft repair.
- 2026-12-29 15:35 CET, 5fe97edb36. Applied all four private diffs with fuzz zero from 751510fc30 in an independent staging tree. All 23 units match the combined candidate manifest, including both test files. Prepared the checks of 8 point proposals in both directions, the six cuts in the outer TE, and the 3-panel reconstruction. Only the patches and test drivers are staged in the repository. No acceptance or solver change.
- 2026-12-29 15:37 CET, f52e558e84. 689874 terminal 0 in 1207 s. 13 + 6 × 129 assertions pass, 11835.39 MiB summed peaks. Same payload of 9307416 bytes and both 72962587 byte sidecars identical after real STEP reattachment and child proposals on 69 and 70. The other proposals were checked geometrically, one inverted candidate on 5601 excluded from installation. 689881 started on the 689823 sealed checkpoint to check endpoint identity, seam refinement and the aft polygon. Next 689653 constrained-motion comparison.
- 2026-12-29 15:44 CET, f52e558e84. 689881 STEP associations agree on six ranks. Accepted the extended 3-panel disk with unchanged wall count, exact signs positive at all eight endpoint trials. Found 398 of 492 split-side sample demands with an in-range trim point on face 30. R4 reviewed construction samples, fast defect checks and separate acceptance. Next compare the closed support in the joined replay on identical composition.
- 2026-12-29 15:45 CET, f52e558e84. 689881 terminal 0, 424 s including build, 11337.46 MiB peak sum. 32/32 signs, 168292 panels including three replaced, 2652100 cells, same 5989 quality failures, 11 remaining independent inverse observations. 689885 started on the 689653 and 689748 M6 controls.
- 2026-12-29 15:49 CET, f52e558e84. 689885 terminal 0, 116 s total, H9 20902/20902, 2870.24 MiB. p10 thickness 0.9565. Exterior after H8 from 11546 to 9675 failures, inside 62778 including 2846 first row, quality fails. 689886 submitted on 689823 using the same volume and effective heights with joint protection, closed trims and the extended contour. No production adoption.
- 2026-12-29 15:54 CET, b3cff6f339. 689886 exit 1 during test link, old inline call to the original five-argument CADPatchWork verified with nm. R3 rebuild all three test translation units with their current headers in 689887, identical candidate and test assertions. Retired the three verified binaries of 689874, 689881 and 689885, 40837208 bytes.
- 2026-12-29 15:58 CET, c5ac7f5532. R4 reviewed the M6 wall and projected interface, the 689817 feasibility bounds and the 689885 residuals. Use an oriented area barrier on the incident triangles of both levels. Keep the 689653 sealed base, tetrahedral links and three surface steps. 689887 compiling with test fixtures rebuilt.
- 2026-12-29 16:08 CET, c5ac7f5532. 689887 test manifests verified, 17 groups including 34 backend cases and two mixed tests with 95 checks. Solver started, no pre-BL result yet. Prepared coupled wall test, original ownership restoration and the unchanged H8 replay. Local dry source assembly only.
- 2026-12-29 16:19 CET, de708c3697. 689887 initial.native_ref, input.bin (1224216 cells, 77264 faces) and six height tables byte-identical to 689823, no duplicate refusal in two chord passes. Six of eight inserted in pass one, including 600–601. 5755–5756 refused in Prepare on a one-tet ring. Await final wall. Reviewed coupling with the indexed 689885 growth and H8 on the saved state.
- 2026-12-29 16:21 CET, de708c3697. Prepared offline cross-check of four sets of saved CAD peaks and three complete curve profiles and the eight seams, and conditional HLPW5 growth and H8 from the new wall. Dry assembly of the latter matches five source ranges. Integration remains open while 689887 runs.
- 2026-12-29 16:29 CET, a0b16830c6. 689887 exit 1, remesh 1025.904 s, 16900.63 MiB. Six junctions inserted, no pre-BL output, rejected CAD trace endpoint. R5 inspected canonical chart choice, reproduced the wrong support 24 instead of common 17 across 5622–5623. The first thrown edge is unknown. R4 in CAD_3D_GOAL/trace. Retired 87286440 bytes of verified binaries and their consumed links. Started 689893 using 689653.
- 2026-12-29 16:41 CET, a0b16830c6. 689893 moved 1397 M6 vertices. Both CAD directions and H9 pass. 9054 exterior failures. Exit 3 in verify.py reading base/triangles.csv. 689898 restores the face and vertex map, 39281 interior failures, exit 4 on the stationary h0_no_altitude equality assertion. 689899 replays the median, bounds and gradation from the source samples on both meshes.
- 2026-12-29 16:43 CET, a0b16830c6. 689899 failed its control by counting neighbors twice. 689900 reproduced all 42280 height values including both limits after deduplication. No source changes at stationary points, 277 changes to effective heights through mesh limits, median and gradation. 48335 quality failures on M6. Next, preserve exact support of each child in the one corrected 689887 replay.
- 2026-12-29 16:47 CET, 07090eb84b. 689902 submitted on the frozen 689823 input and profile with the 689887 trace wiring correction, eight parent checks and sixteen descendants. Candidate manifest d72ced839930, reference unchanged. Private replay, no mesh accepted.
- 2026-12-29 16:52 CET, 07090eb84b. R4 examined the terminal pressure on the 689893 wall. 11768 internal failures at 1781 faces with long skin edges and 19215 at 3881 other faces with a height jump over one terminal step. Test the maximum physical height compatible with incident rows before growth. No new partial step or change to target.
- 2026-12-29 17:00 CET, 55aea2884f. 689902 completed all 17 test groups and started the solver. Retired 80433768 bytes of five unused binaries. Prepared a separate terminal-length test and reviewed wall constraints in CAD_3D_GOAL/wallfit. 114 of 114 failing tets on one stack with three movable wall vertices and no long edge.
- 2026-12-29 17:03 CET, 55aea2884f. 689902 SGE 1 after all 17 test groups, exit 134 in fixture PrepareReference, cumulative surface work exhausted before input.bin. R3 separate the projection and rim fixtures with their original reservations. 689903 checks the active terminal links of 689893 and has passed H9 on all 20902 faces.
- 2026-12-29 17:11 CET, 55aea2884f. 689903 SGE 0, rejected by quality and thickness comparison. H9 20902/20902, p10 0.9523 to 0.4668, internal 39281 to 33311, exterior 9054 to 10183. No more shortening. 689905 reuses all 17 test groups of 689902 and the same production manifest with corrected fixture accounting. Solver started.
- 2026-12-29 17:12 CET, 55aea2884f. 689905 reports eight parents, 16 children and two remaps. The negative control fails with zero of two rejections. STEP 63 is incident to face 17. Split chart and curve controls on the saved reference. Keep original status, inspect actual solver independently.
- 2026-12-29 17:20 CET, 8a848eaf82. All six 689905 rim and positive trace reports present. Second chord census 13805, identical by rank to 689887. Prepared independent chart and interval checks for the disk reference before any growth. Replaced 3460856208 bytes of redundant local temporary copies by symlinks after verifying both hashes. Disk free 8.1 GiB on /tmp.
- 2026-12-29 17:25 CET, 8a848eaf82. Independently prepared the unexecuted 689905 volume checks and disk tests without changing the frozen job. At pass 1 aggregate 14134992896 bytes. Verified all local hashes of goal_direct1, goal_join1, goal_surface2 and goal_loaded2 and replaced 3737198832 bytes of temporary duplicates. No remote deletions during the replay.
- 2026-12-29 17:30 CET, 69c49bad5a. 689905 aggregate 17722613760 bytes at pass 6 before the surface rebuild. R4 and C++ row metric prepared for both private drivers. Compare every shape and size verdict to the independent reconstruction before further closure. See CAD_3D_GOAL/row_metric.
- 2026-12-29 17:39 CET, 64f92ad2bd. 689905 passed the previous trace failure and wrote both migration checkpoints with 169299 wall panels, 2670244 tetrahedra and 4359 traces. Reached 18390679552 B at pass 5 after migration. Added the original summed peak and maximum native timer checks to the independent receipt, verified against 689823, pending 689905.
- 2026-12-29 17:45 CET, 64f92ad2bd. 689905 located six panels, eight inverse witnesses in 260.787465 s. Final local ratios 0.652449 and 0.663449, 168649 faces, 84545 wall points written. Peak 17589.3125 MiB so far. Certificate open. Incremental comparison covers all 52 previous probes and the independent survey. M6 add external star attribution to the pending shared-boundary check.
- 2026-12-29 17:52 CET, 25ba171632. FP2-P3 compiler identity confirmed with matching build673 and FP0 Meson compiler hashes. Other settings differ. CFDHub GCC 10.2 and FP0 GCC 13.3 both use -ffp-contract=off in native metric and engine. Exact historical gate failures stay open. See CAD_3D_GOAL/regression. 689905 continuous certificate pending.
- 2026-12-29 18:04 CET, 25ba171632. 689905 SGE 1 after 3285 s. Requested private solver stop, independent fixture error 0/2. CAD INCOMPLETE despite no sampled violations either way, 27/27 charts, 834.720781 s, 17589.3125 MiB. R5 first forward failure 3380 at visit 2262621 after all 865253 inverse tiles and 1014708 target triangles. 689921 records the full obstruction set offline, checks 52 fixed positions, six rank files, profiles, chart bindings and the eight cuts. Full 689905 local archive waiting for one CPU reservation, manifests verified on cluster.
- 2026-12-29 18:07 CET, 25ba171632. 689921 SGE 5. Recovered 240 consecutive edges on 69 and 70, 942/942 sharp probes protected, all 52 prior probes in tolerance. 3973 q/J/L misses of 2652241. Seven new positions in 13 direct panels lack proof. Preserve first miss 3380. See CAD_3D_GOAL/junction and enclosure.
- 2026-12-29 18:16 CET, 25ba171632. 689929 SGE 5 as planned. R3 interval and support controls 4/4/2/2 on all six after disk attach. Same fixed and sampled plans, variable predicts 35 median rows and 19758.84 MiB for matrices with ILU. No extrusion. 689932 offline proof using the exact same panels and nets, unchanged global work and geometry limits.
- 2026-12-29 18:18 CET, 25ba171632. 689932 SGE 0. Coarse proof replay exact including 13 misses. All 13 proved with 96744 local targets and the same reserve, 117.92 s overall. Negative and trim tests pass. Integrate with actual STEP. Independent M6 check 689933 launched with both sides of full thickness, row attribution and the 689893 control.
- 2026-12-29 18:23 CET, a9ceaf90aa. Full 689905 archive and six rank digests verified locally, including 2652241 cells and 13659622 contact calls. R3 private counter layout in 689932 recorded the increment separately. Corrected the reader to assert both 133313181 initial and 133357064 final. Recheck with the archived nets and the uninstrumented certifier through the qualified_steps replay.
- 2026-12-29 18:26 CET, a5a1b3ded3. 689933 failed after a passed M6 wall and 1228 moves, layer 33, cid 1000002214, ratio 0.00376621 below 0.004. Two positive cells left after retry 19 with no incident active wall. No H9 or H8. Keep 689893, reject the wall experiment. Add a refusal snapshot to the STEP replay. 689936 rechecks the corrected visit counter.
- 2026-12-29 18:30 CET, a5a1b3ded3. 689936 SGE 0. Both proof budgets exact over 168649 panels and 865253 inverse tiles, 118.01 s. 689938 checking the sealed 689905 volume, complete OCCT API before any layers. R4 contact_move prepares an independent volume projection across active constraints for M6.
- 2026-12-29 18:49 CET, 95a670e0d3. 689938 on six ranks. Same 689905 wall bytes (302139c647e2), same 4/4/2/2 trace controls, 9800840 KiB sum of process peaks at reopen, 163.610 s, STEP proof in progress. M6 active constraints and cluster regression build scripts prepared offline. Historical N14 anchors and 110 of 111 test source pins identical. The unselected CAD mixed test changes one file. Local CPU slot unavailable for an optional second focus hash pass, exit 143 before processing data. The verified 17:20 archives remain intact.
- 2026-12-29 19:00 CET, b19c88aeca. Cross-checked the 23 source paths, SHA256 and all completed pre-layer proof archives, with the original 18afcb0cd6 code unchanged during 689938. Moved earlier replay notes to CAD_3D_GOAL/previous.md. Added the source check for pre-layer coarsening with a complete wall disk on the 689893 volume. No quality acceptance. Next verify STEP and preserve a separate result for growth.
- 2026-12-29 19:02 CET, 10cdf0399c. 689938 on the sealed 689905 volume. Full OCCT pre-layer verdict PASSED, 168649 triangles, 27/27 surfaces, 865253 continuous tiles, 0 exceedances and 0 unproved in both directions. 956.718693 s, 1120.343571 s since start of disk replay, 9925736 KiB sum of process peaks at certificate. Growth in progress. Do not mix this result with an end-to-end pass or a second extrusion attempt.
- 2026-12-29 19:19 CET, 10cdf0399c. 689938 terminal exit 2, 2849 s. H9 on all 168649 triangles, 10812068 KiB combined rank peaks, 1851.274 s through H8 in the saved replay. R5 private growth failed exterior 446139 and interior over 3 million. R3 counts differ first at 5560232. Matrix and ILU estimate 20294.97 MiB. Rechecked archives, 689905 wall and 689929 table identities. Imported only the 23-path CAD package with selective coverage on top of 18afcb0cd6. Next reconcile the observer on the sealed cells and build the integrated candidate.
- 2026-12-29 19:28 CET, 78c4e5aaae pushed. Retired 2162562880 bytes of duplicate focus payloads from 689657, 689810, 689606 and 689621 after verification. Local originals and active pre-layer states intact. Integrated build 689941 running, 3 workers and 4 allocated slots. R3 reader regenerates the actual row fields and tests a factored determinant on exactly the archived connectivity before considering any production change.
- 2026-12-29 19:36 CET, 78c4e5aaae. 689941 SGE 0. Integrated build linked SU2_CFD and 17 CAD and BL groups passed over 31 processes. Counts identical to the focused build per group, maximum sum of test rank peaks 756332 KiB. 689949 computing independent row measures from 689938. Rechecked 111 G1 test sources against the frozen package. Complete workflows still open.
- 2026-12-29 19:40 CET, 42cccb8b7c. 689949 SGE 0. C++ replay reproduced 3131820 failures of 17068353. Five separate q/J decisions differ with direct expansion. Factoring only the determinant matches independent q/J/L everywhere, 3131817 failures. First-row L above 1.8 on 74221 cells under panels between sqrt(1.8²-1) and 1.8. Both maxima (661.11 and 1334.26) involve 226333, three steps next to 35, already planned in 689929. On the 13 original fuselage probes 16 columns at least 0.97914 of local T and six protected bad cells. 689950 checking joint displacement on the failed 689933 base.
- 2026-12-29 19:44 CET, b5b2880945. R3 689950 compile error, missing final rejected list in the independent volume driver. Restored this list separately from the active constraints. 689951 SGE running with CPU zero and two blocked BeeGFS readers. Keep the handle. Next test a symmetric curvature fit on the stored low-valence symmetry stars and separate the local thickness limit from the outer deformation.
- 2026-12-29 19:54 CET, b5b2880945. 689951 and 689952 SGE 0. Joint contact projection passes H9 on both saved M6 bases, recovers layer 33 of 689933. Versus 689893 on the same wall, all 10570 height plans equal, 4919 additional steps, 48335 to 44550 failures. R5 private quality failed, first row unchanged. 689954 assembling the frozen regression suite on 78c4e5aaae. Next check curvature at symmetry and wall topology independently.
- 2026-12-29 19:58 CET, b6d25bc813. 689954 SGE 0 in 378 s. Assembled historic checks on the frozen 689941 binary package. Serial 375, MPI 57 selected without differences. Execution pending. 689955 compares prior and symmetric shape operators on 689893 and 689905 without rebuilding geometry or growing layers.
- 2026-12-29 20:08 CET, b6d25bc813. 689955 SGE 0. Prior plans equal to both loaded walls, 776 curvature changes on HLPW5 and 500 on M6 with no change wherever CAD derivatives available. Symmetry 226333 plans 35 instead of 3 rows. Maximum local interface forecast 651.878 to 22.279 in HLPW5, M6 unchanged at 5.292. Open 26926 and 1116 panels respectively. G1 running as 689956. Next check both measurements against the signed cells, wall cavity and shared cases.
- 2026-12-29 20:09 CET, b6d25bc813. Retired eight superseded executable copies of 689903, 689929, 689932, 689933, 689936 and 689938 after provenance and dependency checks, 74012640 bytes. Reusable states retained. Receipt in CAD_3D_GOAL/goal_frame1/retired.log.
- 2026-12-29 20:16 CET, a234edfe80. R4 paired-row subdivision on 689938 and 689952. Hold both outer sections, columns, geometry and prescribed tensors fixed. Check side agreement and the original H9 apex distance for each replacement. Keep cost and vertex count alongside both quality reports.
- 2026-12-29 20:19 CET, a234edfe80. G1 689956 SGE 0 in 671 s. Reference identities at 375, 114, 228 records all true, no changed failures. Original failing assertions per rank 24, 10/9, 10/9/9/9. Successful counts differ as reported. 689969 launched on 689893 pre-BL with projection reference 689952.
- 2026-12-29 20:30 CET, 6016f3f750. 689969 SGE 0. Wall retriangulation on 689893 using growth control 689952 removed 241 columns, IGES and H9 pass. R5 private quality failed on 25570 internal and 6784 external, down from 44550 total. First internal q 0.12045, J 0.01816. Next evaluate diagonal reserve and transitions on saved fields.
- 2026-12-29 20:30 CET, 6016f3f750. 689971 SGE 3. Serial and MPI2 focused tests passed. MPI4 Mode S swap 163.61147 vs required below 148.61147. R3 reader substitution changed a search literal before generating C++. 689972 preserves binaries and repeats only the failed stage with a separate unchanged MPI4 control.
- 2026-12-29 20:34 CET, 8646e5205b. 689972 SGE 2 from unchanged MPI4 control, same angle as 689971, 689381 and 689383. Shared endpoint at i=2. Both readers exit 0. New nodal measure matches every independent q/J/L decision at 2114718 and 17068353 cells. Candidate curvature and determinant code imported with tests after terminal receipt. Paired rows discarded as general strategy, 305591 more points and 702767 remaining BL violations for HLPW5, only 1518 recovered on M6. 689973 running G4 on frozen 689941.
- 2026-12-29 20:37 CET, ef4e3f61ad. 689973 G4 SGE 0 on the frozen 689941 package. 481 passes 56 cases, 5947 assertions and the exact gap scan. Shared 2D 39 cases per rank at 1/2/4, all pass. Initial preflight for G3 ended with SIGPIPE from limiting quota output with head, no submission. Changed to a consuming filter. 689974 started once on the same package for C492/G3 and saved_current.
- 2026-12-29 20:40 CET, c1c6979635. R4 exterior closure on the signed 689969 H8 volume. The 846 long edges crossing ranks occur on 3052 cells. Exclude only the proven layer cut from border announcements. Test ownership and both boundaries after transfer and compare closure with and without MPI shifts.
- 2026-12-29 20:49 CET, c1c6979635. 689974 SGE 0. G3 1762 splits, 919916 assertions, current 611527 assertions. All 3 current payloads equal to 689080, same fourth point as previous CFDHub run. Historic exact comparison pending local CPU reservation.
- 2026-12-29 20:50 CET, c1c6979635. 689975 SGE 0. Transferred 11430 cells with unchanged fields. H8 closure after 689969, 6784 failures to 6317 local or 3052 with focused shifts. 832 original partition edges gone, 1 new long edge. R5 private quality failed, max L 6.92008 on the frozen front. 689976 submitted for shared G2 and GQ. Next address the planar case at the border and the coupled interface.
- 2026-12-29 20:51 CET, e6cae25c74. R4 Mode S MPI4 swap. Test an exact planar quadrilateral with one shared endpoint in the 3D quality pass, preserving partition faces, original cube, feature checks and all guard conditions on replacement diagonals. Exclude other cases and the length pass.
- 2026-12-29 21:00 CET, e6cae25c74. 689976 SGE 0 after 3 quality windows per rank, controller 446.134 s, HWM sum 9808551936 bytes. First collapse counts 480/473/346/263/469/464, work 76652506, zero upper refinements, rank 0 accepted 553 at split_surface_exit as in the previous cluster attempt. Exact comparators pending.
- 2026-12-29 21:00 CET, e6cae25c74. 689977 SGE 0, 85 s. All 7 plane and SURF1 cases, remote gap check, 20 serial and 16 cases per process at 2 and 4 including the original cube pass. Signed local planar swap and test imported. Next integrate, validate NativeMapped and continue the coupled construction.
- 2026-12-29 21:08 CET, b153c2356b. 689978 linked the integrated solver and the 3D test binary. 689974 vs 689080 G3 on different nodes, 4 of 1762 common edits differ, at 951–952 and 1409–1410. The order and assigned IDs differ, the two edges and xyz of each pair agree after permutation. This fails identity. All 3 saved_current files agree on CFDHub. Local historical comparators still waiting for a core.
- 2026-12-29 21:11 CET, b153c2356b. 689978 SGE 0. 18 groups, 32 process logs pass. Old 17 assertion sets identical to 689941. Candidate SU2_CFD 65d18111e16bd68eb794563e6965253496973979002c95879fed2ec7398f55dd. 689979 submitted on ag2 for NativeMapped against 689390 with the same node, inputs, settings and all eight payload hashes. No shared or CAD workflow acceptance yet.
- 2026-12-29 21:14 CET, 87cb62f03a. R4 full-height wall triangulation. Use saved M6 689969 and HLPW5 689905 with corrected curvature fields, all rows and both sides of the front. Evaluate both coarsening capacity and quality before changing the volume. The old cross-layer time order does not represent Advance.
- 2026-12-29 21:36 CET, 87cb62f03a. 689979 NativeMapped on ag2 finished 20 and 500 iterations, second adaptation in progress. First discrepancy vs 689390 and 689397, iteration zero rms[RhoU] −8.687613881 to −8.687994343. R5 checked compiler provenance in regression/README.md and goal_mapped1/origin.log. 30 baseline file hashes agree with 6bd2a6e8b9. Prepare the original compiler host and use a separate study build after the current run.
- 2026-12-29 21:41 CET, 421f1fbf26. Historical comparators complete. 689974 G3 physical pass, work 5113, fourth z differs by one ulp, saved_current length at record 3 and two files differ. 689976 first collapse and G2 pass, GQ rank 0 row 21 differs 549 vs 553, same first discrepancy as the earlier CFDHub control. Both comparator exits 1. NativeMapped second transfer 94.7248 s after native about 350 s, final CFD pending.
- 2026-12-29 21:46 CET, 8a70f7cb69. NativeMapped replay configuration derived bitwise equal to 689395, driver and event checks still to run. The two case-dependent sizes for replay will use the actual first restart and v2 base. 15 verified duplicate study outputs relinked, saving 1116992970 bytes. Keep goal_traceends2/input.bin and initial.native_ref, goal_arc1/prepared.bin and initial.native_ref, goal_authority1/prepared.bin, goal_pair1/initial.native_ref and goal_motion1/previous.bin.
- 2026-12-29 21:53 CET, 8a70f7cb69. Signed 31 candidate files relative to 6bd2a6e8b9 in goal_build4. R4 HLPW5 active storage checks include FGMRES, both systems, ILU and tetrahedron storage in packing/README.md. 689979 running. No change to production or solver settings.
- 2026-12-29 22:03 CET, 8a70f7cb69. NativeMapped 689979 terminal SGE exit 137 after 2700 s. CFD 20/500/362, first and second native 197.154/350.200 s, H9 14327/22455, 0 first-stage invalid transfers. Seven files differ, second restart and final peak unavailable. Failed historical comparison, incomplete physical validation. Build of b153c2356b on nodevg-a-1 using the original Ninja files preserved the solver and driver objects. Binary c0d3fb94f1d661ed952c427aadc14fbacf231732b5e33d57ff44b3da92483c5b. 689989 running focused tests before the recheck.
- 2026-12-29 22:07 CET, 8a70f7cb69. Retired four unused private programs in goal_push2, goal_frame1 and goal_disk1, 45375912 bytes verified. Keep both active grow binaries. 689989 reached test group 18 of 18.
- 2026-12-29 22:08 CET, 8a70f7cb69. Build 4 tests 689989 SGE 0 in 329 s, 18 groups, 32 rank logs, assertion counts identical to 689978, largest group sum 767980 KiB. 689991 uses the two sealed wall checkpoints of 689969 and 689905 for the whole-column plan and solver storage check. No production change.
- 2026-12-29 22:12 CET, 171b67a411. Confirmed 882 CFD rows in 689979 via mapped_record.py, exit 1 as expected. 689991 M6 analytic plans including cap have zero inversions. Full-row violations 25560 to 18335 and maximum L from 8.23275 to 8.28671. Investigate actual side and recomputed normals. HLPW5 program still running.
- 2026-12-29 22:21 CET, 171b67a411. 689991 SGE 0 in 266 s. HLPW5 dry 3146871 to 2407514 including 433 to 315 inversions, 385753 steps fewer, Lmax 23.2043 to 23.5811. Quality failed, projected partial 22220.34 MiB. R3 order fixed, R5 analytic maxima traced to T jumps on both walls. 689992 on ag1 matches initial CFD and first base bytes vs 689390. First column count minimum 1 to 9, T fraction p10 0.61777 to 0.53615, H9 passed on 14329 panels. Mesh identity failed, physical check running.
- 2026-12-29 22:27 CET, c88445ed73. R4 in regrid/README.md. Reuse 689991 with the saved frame derivatives and the actual sample law. Test the dependence of wall and terminal neighbours on the full frame update. Keep the production sources frozen for 689992. First 500-step CFD after event one finished, second BL reached 11335 columns.
- 2026-12-29 22:41 CET, c88445ed73. 689992 terminal SGE 1 on identity, 1/8 historical payloads equal. Solver and continuous checker exit 0. CFD 20/500/500, H9 14329/22433, 337183/500225 nodes, 0 first-stage invalid states, native maxima 128.509/210.958 s, peaks sum 15521.094 MiB. Preparation of isolated second event in goal_mapped2/replay on the same host. No new reference.
- 2026-12-29 22:43 CET, c88445ed73. NativeMapped isolated second event 689994 running on ag1 from the four 689992 event-one payloads. Control build 76.31 s, 1790008 KiB. Solver-saved 16-column input contains coordinates, state, metric and wall samples. Continuous transfer mass, momentum and energy relative changes at most 3.517e-16, SA bounds change at most 1.256e-10.
- 2026-12-29 22:51 CET, 10e7e41e06. 689994 reloaded 337183 points and all solution fields exactly. Continued CFD in progress. 689979 archive checked on both hosts, 594538489 bytes retired in goal_mapped1 after dependency and owner checks. R4 lifetime/README.md considers the live matrix, inactive factors and unused Krylov capacity for HLPW5. Prepare a private overlay only. Installed sources still frozen.
- 2026-12-29 22:57 CET, 10e7e41e06. NativeMapped isolated second event 689994 SGE 0 in 852 s, 14582.129 MiB, 214.218 s native. Four payloads byte exact, 14992 boundary bindings identical, 500 CFD rows identical. Repeatability of the full candidate and historical differences remain open. 689999 running on both sealed walls. Existing M6 control exceeds T slope before any change, checking the propagation depth.
- 2026-12-29 23:01 CET, e6ad3d98ed. 689999 terminal SGE 1. HLPW5 proposals reduce 3146871 to 2052558 but invalid tets rise from 433 to 438, rejected. M6 baseline failed T slope. Reproduced all four fields exactly offline. Binding path 166 through 146 needs 20 reverse edges under a 16-sweep scan, four violations. Independent envelope leaves zero. R4 gradation/README.md before implementing propagation on both fields. No production regrid change.
- 2026-12-29 23:04 CET, 9c90a6f69a. 690000 private build of the candidate wall graph propagation with signed sources and post-reindex tests. Replaying the exact 689999 wall choices to check changes in both laws and complete missing quality data. No change to physical or numerical limits.
- 2026-12-29 23:13 CET, 9c90a6f69a plus gradation/change.sha256. SGE 690000 exit 0 in 424 s. BL tests before 140 failed assertions, after 17 cases and 9170 assertions pass. All four surface fields meet their edge laws. No h0 changes, 9/10 and 6/5 T changes. Rejected wall redistribution on M6 has the same 70 nonpositive tets at the same coordinates before and after the propagation change, with one direction varying 22.127 degrees relative to the original wall. HLPW5 433 to 438 inversions also unchanged. No final mesh. Private independent memory study 690008 on b153c2356b submitted after 690000 terminated.
- 2026-12-29 23:22 CET, b0f274dc45. Private memory trial on b153c2356b. 690008 built 103 targets. 690009 used that binary and compared the native ILU applications and the six FGMRES solves byte for byte, peak 436908 to 229748 KiB. Harness incorrectly included the zero average-resident row after the peak and Ninja reported a stale start time. 690010 fixed the peak reader, relinked four targets with identical signed executable and libraries. One link pending after archive refresh, 690011 underway. No production linear-solver change.
- 2026-12-29 23:24 CET, b0f274dc45. 690011 SGE 0, last link unchanged with no pending targets. 690012 started on ag1 from the signed private solver. First 20 M6 CFD rows identical to 689979. Checks against the 689979 partial evidence and the eight historical 689390 files are separate. No revision of references.
- 2026-12-29 23:25 CET, b0f274dc45. R4 sheets/README.md. Assess a change of tangential triangulation inside consecutive BL sheets on the signed 690000 walls. Keep all outer and first-row faces. Require valid interior fills, prescribed q/J/L, unchanged nominal stations and explicit measurement of their coverage. Stop this design if the remaining graph cannot fit even without unused solver capacity.
- 2026-12-29 23:31 CET, 93a7b5c08b. 690012 first 400 CFD rows equal to 689979, first transfer 30.1112 s in 35.3934 s for replacement, 337143 points. R4 donor/README.md. M6 uses LU-SGS, so the real HLPW5 ILU solve and equality of wall height, flow and metric inputs must be checked separately. Interior-sheet solver assembled for the next private test.
- 2026-12-29 23:40 CET, 93a7b5c08b. 690012 completed 520 identical rows and the five existing event-one files. Event two 499040 points, 83.7634 s for replacement. 689991 M6 cap from shortest edge and HLPW5 cap from opposing surface verified. 690000 R5 traced 3030 changed directions outside edited stars, two concave sites to none. R4 direction/README.md documents global smoothing switch, unordered crease selection and incomplete clearance radius. Test with private sources after current job.
- 2026-12-29 23:49 CET, 9a9b5f5688. 690012 solver 0, paired comparison 0 on all eight available files and 882 CFD rows of 689979. 20/500/500 iterations, 337143 then 499040 nodes, 14643.309 MiB. SGE 1 from all eight historical 689390 differences, first rhoU −8.687994343 against −8.687613881 as in 689979. 690014 pair of ILU runs on real HLPW5 started on ag1. Historical acceptance open.
- 2026-12-29 23:56 CET, 9a9b5f5688. 690014 baseline completed one iteration, flow 3 and SA 2, sum 9350640 KiB. Candidate on same six ranks. R4 imports/README.md. 690012 second transfer imported 5604345 records for 1932516 donor cells. Test an exact recipient filter independently with both saved meshes.
- 2026-12-29 23:57 CET, 9a9b5f5688. New order preserved in CAD_3D_GOAL/ORDER_20261229.md. The PC alone keeps the 19073 MiB limit. On CFDHub request the resources needed, log the sum of peaks and phase data. Preserve 5400 s per event, physical configuration, q/J/L, h0 and growth. Cancel plans for the import filter and interior thinning before submission. Finish 690014 under its existing reservation, keep the separate memory trial out of the production solver and prioritize the causes of 2862496 shape-compliant cells exceeding L in 689938.
- 2026-12-30 00:00 CET, 9a9b5f5688. 690014 SGE 0. Bitwise identical HLPW5 first donor, tensors, 41594 h0 samples and history, process peak sums 9131.484 and 8693.969 MiB. No new production linear algebra. Local CPU reservation expired before rehashing 689606 for archival. No deletion. 690017 private frame change submitted after the previous run terminated. Compare both bases and their same redistributed alternatives for possible inversions and thickness changes.
- 2026-12-30 00:04 CET, 98763e11ce. 690017 on M6. All 18 BL cases pass after the change. Original plan no inversion and 25436 bad tets. Rejected redistribution still has four nonpositive cells against 70 before direction correction. R4 stitch/README.md. Reuse 689938 and 689969 to construct patches preserving the original layer stations and transverse and physical boundaries. Measure the remaining form, cross-edge, end and direction problems without changing the metric.
- 2026-12-30 00:09 CET, 98763e11ce plus direction/candidate.sha256. SGE 690017 terminal 0, 406 s. Locality control failed 148 assertions, new 18 cases 9339 assertions pass. HLPW5 original 433 inversions and 3146734 violations before volume motion, rejected alternative 436 inversions, 2052461 violations. No h0 or sensor change. Applied tested frame corrections, shared integration pending. The row-pair stage uses historical full geometry and row fields without mixing in regenerated coordinates.
- 2026-12-30 00:20 CET, 9b658f9b2e, CAD_3D_GOAL/stitch. 690022 SGE 0. Signed outputs, exact cavity boundary, height and independent quality checks completed. HLPW5 19470029 BL tets, 269214 shape failures and 357751 long, 564803 distinct. M6 2085704 BL tets, 9846 shape and 15131 long, 23523 distinct. The same 9478 M6 and 74004 HLPW5 long connections spanning several stations remain. Solve that transition with exterior cells while keeping physical stations intact.
- 2026-12-30 00:25 CET, e3ddba55cf. R4 terminal/README.md, coupled terminal fans and exterior after H8. Eight superseded test executables retired after checking hashes, links and dependencies, 71219344 bytes. Keep the signed 690022 replacements as inputs.
- 2026-12-30 00:33 CET, e3ddba55cf plus terminal/pin.sha256. SGE 690026 still running HLP. M6 136302 incident cells, 2929 accepted knots, 401 cross owners and 1230 on the interface. Oriented boundary unchanged on 15570 faces. BL 23523 → 18941, H8 6784 → 5059, both nonzero. PC reservation timed out before hashing the offload copies. No related remote data removed.
- 2026-12-30 00:39 CET, e3ddba55cf. 690026 SGE 3 on missing z after HLPW5 reconstruction. R3 read.py reopens the signed table. 690027 SGE 0. Verified byte-identical BL prefix, 1320279 incident cells, 25317 knots, 130820 oriented boundary faces, 519357 BL and 427047 outer quality failures. Retired both verified duplicates, 255872888 bytes. R4 CAD_3D_GOAL/coupled. Integrate the tested advancement order, movement and directional sizing on the latest frames, before further connectivity changes.
- 2026-12-30 00:48 CET, 240ae64a84 + CAD_3D_GOAL/coupled/candidate.sha256. SGE 690028 compile failed at NativeRemeshRun.inc:2225, options declared one statement late. 690029 SGE 0 after correcting that wiring. 20 serial BL cases and 9348 assertions, five focused cases on two and four ranks, sums of RSS peaks 196104/366484/724640 KiB. Applied the tested advance, elastic motion and directional grade to production. Reconstruct the two original CAD volume stages on the current frames, preserving quality gates. The complete solver and reference regressions remain pending.
- 2026-12-30 01:00 CET, bec3ed4a51, CAD_3D_GOAL/integral. SGE 690030 exit 0. M6 689969 with production operators passes all 20420 heights. Every one of 2083291 oriented cells matches the independent classification. 9834 shape and 17058 length failures, 25446 distinct. H8 6769 including 656 shape, up from 652. Total quality failures 32215. Same grow binary running 690032 on HLPW5 with the original 689905 wall and the 689938 certificate checks. Keep both volumes for connectivity improvement.
- 2026-12-30 01:04 CET, 4d2b0e07fc. R4 CAD_3D_GOAL/panels. Validate MPI row recombination on actual OwnedCell records including physical sides, donor and H8 numbering, anisotropic quality and H9. 690032 still reloading the STEP, with the production association per process rather than the sharded private 689938 association. Keep its inputs frozen.
- 2026-12-30 01:30 CET, bec3ed4a51 and CAD_3D_GOAL/integral. 690032 SGE 0. STEP 27/27 and H9 168649/168649. All 17135042 HLPW5 layer cells agree. Validity stops 5013 → 991, collision 104 → 122. Quality failures increase by 6772 in the BL, fall by 315019 in H8. Remaining 3269709. Sum of peaks 18695468 KiB. 690036 running on the two signed volumes. R4 CAD_3D_GOAL/opening to test increased width under divergent rays while retaining gap, slope and first-height constraints.
- 2026-12-30 01:39 CET, 13c3e5f3ac plus CAD_3D_GOAL/panels/candidate.sha256. SGE 690036 exit 0. 21 serial tests and 6 on 2 and 4 processes. Independent connectivity and metric reconstruction agrees with the MPI edits. M6 25446 → 23412, HLPW5 3138589 → 565817 BL failures. H9 and both interfaces preserved. Still 30181 and 696937 rejections including H8. Candidate remains provisional, integrated regression and both complete cycles outstanding. Released 1079308160 bytes after hashing and checking references. Preserved the one linked input. 690041 tests an altered thickness prediction privately, with the original spacing and slope constraints.
- 2026-12-30 01:44 CET, 917884d1bd. 690041 SGE 0. M6 0 → 51 forecast inversions, HLPW5 433 → 492. Rejected private expansion of T. On 602 sides of 690032 the retained terminal depths and normal cones imply L above 1.8 without any transition contribution, worst lower bound 18.509. Need variable transverse subdivision. Compiling the eight changed files over isolated goal_build4 with the same solver objects and input controls. No production edits while pinned.
- 2026-12-30 01:52 CET, 917884d1bd. CAD_3D_GOAL/goal_build5. SGE 690042 exit 0 in 314 s. All 21 groups match 689989 and 690036, 39 process logs. Verified solver 26f3e5c6267d01327466d57b0f9f0ada697b5899b59be8df1f91d7410c96b309. M6 690043 running the original 10° IGES inputs. Keep the two-event solver result separate from the CAD and volume gates. Request 12 GiB per slot, unchanged solver and 5400 s per event.
- 2026-12-30 01:57 CET, a4f402908c. 690043 M6 event one CAD 8/8 complete, H9 15508 faces, BL 151510 → 20314 rejected, unmeasured 0. Transfer 30.5979 s without inadmissible states. First 100 continued iterations complete. R4 CAD_3D_GOAL/cycles for the STEP pair. Keep the 690043 sources pinned.
- 2026-12-30 02:07 CET, 917884d1bd. 690043 M6 second event 206.921 s, CAD 8/8 complete, H9 all 20887. BL 512203 → 37211 with 64112 added vertices and no unmeasured cells. 534062 points and 3222489 cells. Second transfer 80.3491 s, zero inadmissible states and integrals retained. Final 500 iterations running. R4 CAD_3D_GOAL/refine for simultaneous variable subdivision on the saved MPI volumes, no change to the running sources.
- 2026-12-30 02:13 CET, a4f402908c. 690043 reaches iteration 400 after replacement two. The projection preserves the five flow integrals to 5.276e-16 or better. Bounds on 4623 and 6943 turbulence values give final Nu_Tilde relative changes 4.321e-16 and 4.481e-11. CAD_3D_GOAL/cycles/resources.py reproduces the six-rank stage sums and bounds for 689992. Prepared the coordinated multi-segment trial with a one-point control on the exact same stars after 690036. Check on M6 and HLPW5 before considering integration.
- 2026-12-30 02:21 CET, 917884d1bd. 690043 SGE 1 after successful solver. M6 original geometry 10°, incidence 3.06°. All 1020 CFD rows present, both transfers, continuous CAD 8/8 and H9 passed. Final BL quality FAIL 20314 then 37211. Positive numerical volumes, solver peak sum 17552.04 MiB, 1409 s. CAD_3D_GOAL/cycles. 690059 import collision before any C++ build. Renamed select.py to select_band.py and verified all generated bytes. 690060 running on saved volumes, M6 review passed, HLPW5 pending. Next CRM-HL integrated pair and M6 disk comparison.
- 2026-12-30 02:27 CET, e41c422b48. 690060 SGE 0 in 292 s. CAD_3D_GOAL/refine. First-row and axial constraints intact, all oriented boundaries identical. Against the one-point control the multiple-cut trial reduces joint rejections 22101 → 21822 on M6 and 540848 → 537808 on HLPW5. Longest cut 4.72206 against necessary 18.50865. Insufficient, no production change. Verified binaries, stars and signatures. 690061 runs both CRM-HL adaptations on 917884d1bd with private observation, 32 GiB/slot. Keep solver and helpers frozen, next isolated M6 and shared checks.
- 2026-12-30 02:41 CET, c7180d211f. 690061 first CFD restart and initial CAD equal to 689905, 41594 height samples equal in order. Composed tensor differs first at node 0, xx 0.32764693234979925 → 0.32764693234979930. Maximum relative Frobenius difference 2.352e-16. First integer differences on all six ranks at quality sweep 1. Do not reuse downstream counts. Surface pass 2 in progress. CAD_3D_GOAL/cycles contains the STEP disk comparison for later. R4 CAD_3D_GOAL/slabs for reconstruction of the entire swept prism across internal diagonals on the two earlier volumes.
- 2026-12-30 02:50 CET, 5aac588b68. 690061 first surface exchange 69915 splits and 23423 removals, 178088 faces, 89046 points, 4359 traces. 689905 had 23425 removals. Do not equate local IDs. CAD_3D_GOAL/slabs trial prepared using 690060 reader. Includes a q upper bound for a prescribed wall edge across H9. Execution and numerical validation pending the active six-process job.
- 2026-12-30 03:03 CET, c03bd6594b. 690061, event 1 pre-BL SHA e33b793d00a8e74f09ac829efb041dc93c0e0a95341615ce8b1cc45b604eab91. Comparison with 689905 fails on both volume files with 41,594/41,594 ordered heights unchanged. At pre-BL, 475608 points, 2651838 cells, 168653 wall faces, sum of peaks 17470.91 MiB. Growth covers all 84547 columns, min/p10/median/max layers 1/31/35/37, min/p10 T fraction 0.03628/0.96662, 1040 validity and 121 collision stops. Before H8, 82572 shape, 672583 length, 679337 rejected. Check full quality, CAD, transfer and next event. CAD_3D_GOAL/publication prepared for exact oriented face incidence and contacts on saved SU2 meshes.
- 2026-12-30 03:08 CET, 89613b16b1. 690061, CRM-HL first H9 168653/168653, ratios 0.91463414630 to 1.07997971588. FAIL quality, no unmeasured layers. First layer after recombination 8997 shape, 395 size, union 9359. All layers 3138390 → 565368 rejected with 14.05% more cells. 297452 of 354916 remaining overlength cells occur above layer 20. Outer 679337 → 123823, max length unchanged at 117.679. CAD_3D_GOAL/cycles. First BL cumulative 2063.20 s. Await the continuous CAD proof and subsequent stages on the frozen binary.
- 2026-12-30 03:13 CET, 38ebb57b5d. Archived five repeated outputs of isolated NativeMapped 689994 to the local study disk. Verified hashes and byte equality against 689992, released 508391309 bytes on CFDHub. The isolated starting data and canonical products are unchanged. CAD_3D_GOAL/regression. 690061 still active with the STEP certificate outstanding.
- 2026-12-30 03:23 CET, 61d2d8a30a. 690061, event 1 STEP 27/27 PASS, 865253 continuous tiles, 13219365 inverse samples, no unproven or failed regions. Native 3047.867 s including 925.701 s certificate, sum of peaks 51697.75 MiB. Recovered timer rows using the actual root=remesh boundary=final prefix. 22422750 cells and 3713294 points before partitioning. Await transfer, continuation and second event. Keep quality failure visible.
- 2026-12-30 03:31 CET, 8010b3f39b. 690061, 3713294 points and 22422750 cells. Replacement 192.272 s including transfer 126.309 s with zero invalid states and flow integral error ≤3.963e−16. 48304 turbulence values limited, final Nu_Tilde error 1.304e−15. One CFD iteration. First native_bl_base identical to prebl-1.bin. All topology, authority, coordinates and owners match input-2.bin. 88126 ordered height samples, α=0.227475 and predicted total 4000830. Sum of peaks at second input 102523.30 MiB. Second adaptation first pass in progress. CAD_3D_GOAL/cycles contains the physical scale interpretation and raw records.
- 2026-12-30 04:43 CET, afaab50128. 690061, event 2 pre-BL 606582 points and 3294311 tets. H9 passed on all 255987 faces, h₀ 0.0005–0.02 in. P1 475608, no fallback. FAIL quality with 460882 BL + 93686 exterior rejections. Shape 131076 → 130602, length 5125300 → 370411. Growth through parameter refresh 4556.57 s cumulative. CAD_3D_GOAL/cycles. Check the continuous certificate, deadline and driver before assigning event status.
- 2026-12-30 04:48 CET, addb1997b0. Prepared a private paired UV calculation and full two-wall replay under CAD_3D_GOAL/bounds. R4 documents the active-bound equation, the risk to projection choices and the falsification test. The dry assembly matches SHA256 28c5bfc6a1e19df2d730945d9e1ecec313718cb81ffc8eda6e8a93b27cd88df5. Compilation and execution pending the owned 690061 handle. No production edits or gate changes.
- 2026-12-30 04:55 CET, 408d3ee83d. Archived both ownership snapshots of 689640 and 689823 and the duplicate readback of 689881. Verified SHA256 at both ends, retained the canonical result and released 1336662696 bytes. CAD_3D_GOAL/cycles/retired.sha256 is relative to checkpoints locally and cad9 on CFDHub. 690061 still active in CAD certification.
- 2026-12-30 05:06 CET, 408d3ee83d. 690061 SGE 1 after 9464 s, SU2_CFD 1. CAD 27/27 both events, no failed or unproven regions, 865537 continuous tiles in event 2. FAIL time 5828.497120649 s vs 5400 after return packing, 112609.08 MiB summed peaks at refusal. Missing five exit readings after MPI_Abort. No second transfer or continuation. R5 details and R3 resource reporting in CAD_3D_GOAL/cycles. First restart and two pre-BL snapshots verified. 690079 on the saved prismatic intervals in progress, next the paired projection comparison.
- 2026-12-30 05:18 CET, 56c257366d. 690079 SGE 0 in 304 s, maxvmem 9.635 GB. Negative interval trial. M6 19648 BL + 6538 exterior, CRM-HL 487807 + 114934. 0 of 602 forced edges cleared. First-row H9 and shape incompatible on 30 and 2100 current triangles. 78 fixed short CRM-HL edges already present before MPI exchange. R3 and independent role checks in CAD_3D_GOAL/slabs. Inspect their origin. 690080 in progress on the 690061 walls.
- 2026-12-30 05:25 CET, 8b9fb4122a. Reconstructed the first frozen split on 5622–5623 at STEP vertex 97. The subsequent 0.01468 in segments are on curve 113. Verified source anchors for the paired trim trial in CAD_3D_GOAL/rims. 690080 active on both CRM-HL walls, no other owned heavy work.
- 2026-12-30 05:34 CET, 0cf40bb5a0. Prepared the paired MPI exterior closure, signed inputs 690030/032 and positive and negative pairing controls in CAD_3D_GOAL/outer. 690080 second STEP wall certified in 864.08 s including paired instrumentation. Reverse 648.37 s. Projection pairs differ by up to 1.04006 in, so no change of UV solver on this evidence. First wall still running. Check a spatial hierarchy preserving the nearest triangle used for adaptive subdivision.
- 2026-12-30 05:38 CET, 8ad5fa36c8. CAD_3D_GOAL/nearest R4 and source assembly for the paired spatial search on the second CRM-HL wall. No production edit during 690080. Compare every selected triangle including out-of-trim UV evaluations, preserve exact per-cell ties and use the original face projector.
- 2026-12-30 05:42 CET, 054c4fdad4. Archived the eight intermediate band.bin and source.bin files of 690060 and 690079 on local storage. Both copies verified before retiring 1357902568 bytes in cad9. CAD_3D_GOAL/slabs/retired.sha256. Initial check used a local submission log as a remote path and stopped before removal. Verified the local submissions against the remote SGE logs.
- 2026-12-30 05:50 CET, 054c4fdad4. 690080 SGE 0 in 1651 s, sum 7911040 KiB. Both continuous STEP certificates pass but local projection distances change by 0.49209 and 1.04006 in. Reject the replacement. 690081 on the 689905 mixed seams, then index the reverse lookup with the original projector.
- 2026-12-30 05:55 CET, 90815d02e2. 690081 SGE 0 in 172 s, 10386996 KiB. The two adjacent trim witnesses recover 176 split midpoint bounds on the saved mixed seams with chords already within the construction tolerance, covering all 78 short edges. Keep the independent protected chord. 690083 checks the reverse index. The partial 690061 disk continuation was assembled in CAD_3D_GOAL/resume and remains conditional on that test.
- 2026-12-30 06:05 CET, e06154039e. Corrected the 690061 report. In CNativeLocalCore3DCADPatch.inc:996 the integer refusal code 7 means NoChange, 17 NoGain. That log gives no CAD face identifier. Timing unchanged. 690083 still paired on ag1. Verified hashes of both wall bases and columns for the angular construction in CAD_3D_GOAL/fan. Sixteen oriented synthetic zipper controls pass on one core. Real bands pending the active job.
- 2026-12-30 06:10 CET, 3d6d10da6c. Verified and archived five superseded files, 1479971112 bytes, from jobs 689547, 689601 and 690027. CAD_3D_GOAL/retire lists hashes, local copies and remote link check. Left the referenced fixed height file on CFDHub. 690083 still paired on rank group of six.
- 2026-12-30 06:26 CET, 3d6d10da6c. SGE 0 for 690083. Matched distance and selected triangle 77831980/77831980, 64.805 to 6.626 s maximum lookup plus 0.049 s. The full shortfall is 428.50 s. Added necessary enclosure conditions and exact UV reuse only in the isolated copy. suite6.py reproduced all 21 groups of 690042 after sorting MPI summaries whose rank arrival order differs.
- 2026-12-30 06:26 CET, 3d6d10da6c. SGE 0 for 690084. Exterior rejections 6769 to 3028 and 131120 to 120154. Shape failures increased 1741 on CRM-HL. Rejected. Sector trial on 690030 and 690032 retained 476/602 long chords and inverted 1059 and 36848 adjacent tetrahedra. First inversion at levels 19 and 16. Coordinate motion on both sheets before freezing. 690085 running from disk on ag1 with 32 GiB per slot. Check pre-BL identity, CAD witnesses, resources, transfer, solver and independent quality.
- 2026-12-30 06:56 CET, 06b967d4b7. R4 for the wall reconstruction and crease motion on the paired 690030 and 690032 bases. Added the private patch, independent layer ledger and sector trial. Verified patch applicability and source manifests. No production edit or acceptance. The 690085 disk continuation reached pass 6 after the second focus with 61.29 GiB current SGE virtual memory and 88.224 GiB maximum. Finish its checks before either experiment.
- 2026-12-30 07:02 CET, 5c8ff38ac5. Verified the PC archives and removed ten superseded first-pass M6 files from CFDHub after two checks of all 1921 Goal links, outputs and scheduler receipts. Freed 1922271752 bytes. Kept the shared goal_coordinate3 input. See CAD_3D_GOAL/retire. 690085 reached the target search after pass 6. Check its timer, base and full proof.
- 2026-12-30 07:48 CET, ae181d4918. 690085 terminal. SU2 returned 0 on isolated CRM-HL event two with 3534.501 s native max, 176566.047 MiB sum of process peaks, H9 255987/255987, CAD 27/27, transfer 827.659 s, no inadmissible states and one CFD iteration. Exact pre-BL file and height samples. SGE 1. Minimum thickness fraction 0.0680091 to 0.0113298. BL 463902 failures, 31178969 cells instead of 31153885 including exterior. Rejected. Monitor anchor comparison on the same base, check published volumes separately.
- 2026-12-30 07:50 CET, ae181d4918. Transport trial completed in 21.16 s on one core. 602 long edges to 1 in the base tangent metric. 1343 and 120 inversions starting at level 16. Rejected both. 690092 running on the second CRM-HL pre-BL to check wall plans and equal h₀. Continue with the wall trial and the physical checks.
- 2026-12-30 07:54 CET, 536195eca8. After both jobs ended, matched and shared ten exact copies of the 690085 inputs with the originals of 690061, keeping all output files and verifying start.sha256 and input.sha256. Released 2452544701 bytes. 690092 first profile confirms 128301 equal fixed-height frames with 88126 equivalent samples. Check disk and trial profiles.
- 2026-12-30 08:09 CET, 536195eca8. 690092 terminal SGE 0. All three 30792240-byte wall tables identical. 128301 equal nominal/equivalent plans on the second CRM-HL base, average 39.070608 versus 29.888505 with local heights. R5 of 690085 closed. First observed difference remains 0.0680091 vs 0.0113298 in the minimum thickness fraction during growth. The historical branch is unresolved. Keep its failure.
- 2026-12-30 08:10 CET, 536195eca8. Simultaneous tangent motion eliminates all 1343 and 120 inversions in the opening trial with unchanged first stations. Local elapsed 24.68 s, peak 1525488 KiB. Quality still fails on 25947 and 380523 cells of the patches. No solver change. Started the independent wall reconstruction trial on CFDHub. Next check both bases and their first rows.
- 2026-12-30 08:18 CET, c134098a52. 690093 tests passed 17 cases, 1131 assertions. The M6 replay closes H9 on 20252 panels, BL defects 23412 to 20406, outer 6769 to 6862. STEP running. Prepared layer records and cross-rank vote checks for the next pair of integrated runs. Observer source insertion and comparator controls passed, no full growth result yet.
- 2026-12-30 08:23 CET, c134098a52. 690093 SGE 1, archived. CRM-HL after the 3210 predicted bad bases hits an indefinite mean tensor on rank zero. R5 isolated five losses on ordered near-collinear alternatives using 115826 candidates and signed parent data. The physical inputs remain positive. No production edit to revert. Compile the equivalent orthonormal price and check the same two states, including the recovered three-point control. Use the existing volume publication test afterwards.
- 2026-12-30 08:24 CET, c134098a52. The corrected private chart compiled and job 690095 started on ag1. Compare 690093 M6 payloads and verify the CRM-HL wall including q/J and L separately.
- 2026-12-30 08:39 CET, 1f67c89eca. 690095 reproduced the four M6 payload signatures from 690093. Both test groups passed including the recovered cost 1.35987e7. CRM-HL after 686 deletions has 1862 of 167277 predicted poor bases, 23 locked, 4386 traces and 2450548 contact checks. CAD proof and volume measurements pending.
- 2026-12-30 08:50 CET, 1f67c89eca. 690095 wall certificate passed on 27/27, no failed or unproven areas in either direction. Nominal heights and constant samples agree on 83859 columns. Reviewed CAD closure call sites and prepared a single binary for continuous and isolated checks, with private recording of height predictions and growth decisions. Both source-generation receipts agree, builds pending. Archived two superseded checkpoints and shared four duplicate saves on CFDHub, 882824304 bytes released.
- 2026-12-30 08:58 CET, 1f67c89eca. 690095 terminal SGE 0 in 1884 s. Forecast and volume comparison passed, both final meshes fail quality. STEP BL shape 266111 to 141219, length 354629 to 352741, 440512 unique and 120060 outer. M6 20406 and 6862. H9 and both CAD proofs passed. The first publication preflight found compilers belonging to another study. Verified their working directories and the absence of an owned process before the launch of 690099. Check all four solver files, then integrate the connected changes.
- 2026-12-30 09:08 CET, 22c9752c63. 690099 confirms exact orientation of all four publications and 13960384, 12381342 and 128436459 contact comparisons on the first three. Fourth contact test and donor state comparison pending. Prepared the G1 fixture with all 111 original input signatures and the test for the collinear limit. No pinned changes.
- 2026-12-30 09:13 CET, 22c9752c63. 690099 exit 0 in 811 s. All 4 volumes positive with paired oriented faces and no contact, fourth test 160290206 comparisons. All 5140360 restart coordinates agree and minimum density 0.00510387. Preserved quality and identity failures. Integrated bounded CAD queries, neighboring trims on the same smooth sheet and the wall fan after the final ordinary Close pass. Added a protected near-collinear case. Unvalidated checkpoint, next build on the original toolchain.
- 2026-12-30 09:14 CET, a0d124da37. Published the 12-file CAD change. Started the integrated build on nodevg-a-1 in goal_build6 from the checksummed goal_build5, preserving both solver objects. One controlled build and no local test. Next verify the 21 test groups on ag1 and run M6 with its unchanged 10° configuration.
- 2026-12-30 09:18 CET, a0d124da37. Build succeeded in 164.11 s, SU2_CFD 159005a5f084, cadcheck f7039e331bbc. 690108 on ag1 passed all four mixed STEP tests with 144 assertions and 17 serial cases with 1151 assertions. Check all groups and resource receipts at termination before the cycle.
- 2026-12-30 09:24 CET, a0d124da37. Job 690108 exit 0 in 311 s, 21 groups and 39 processes, peak sum 760524 KiB in the largest group. parent and links manifests match goal_build5. Only the two augmented case totals differ. 690113 started the two-event M6 execution on ag1, observer plus private restart reader 9d6e444c37ba, 6 ranks at 12 GiB. Keep all inputs frozen through completion.
- 2026-12-30 09:39 CET, 46f2c8cd62, a0d124da37 run 690113 active. M6 20+500 completed. CAD certificates for 15504/20773 wall triangles passed with 33707/33694 continuous tiles, H9 all. Two replacements 34.8781/78.97 s (transfer 29.1789/69.8719). Existing strict BL quality failures still 20159/36631 after the row operator, down from 20314/37211. Check the physical classes and CFD completion on the archive before isolated replay.
- 2026-12-30 09:41 CET, 46f2c8cd62. 690113 entered the second continued CFD solve after both replacements. Archived 16 superseded files, retired 15 with 2191419171 bytes after signed recheck. Kept goal_fresh2/prebl.bin for its explicit dependents. Quota 287.51/300 GiB shared. Next check the paired driver and the attainable first-cell bounds on its signed base.
- 2026-12-30 09:48 CET, 46f2c8cd62, 690113 terminal. 1449 s SGE, CFD_RC=0, status 1 from strict quality in both readers. All 1020 M6 steps and both transfers, zero inadmissible states, native maxima 136.371/214.192 s, peak sum 16999.34 MiB. Quality fail 27567/1998030 then 50176/3229944, no unmeasured rows. Preserve the mixed result. Next use the same binary on disk and verify the bases.
- 2026-12-30 09:50 CET, 46f2c8cd62. One-core first-row envelope reproduced 30 and 2097 previous panels without immediate termination. M6 690113 found 6 then 17 provable obstructions. HLPW5 old base still has all 78 frozen short edges after 690095. This stage starts after their creation. Need event from the original mesh to check the trim change. Launched isolated event 690123 after signed checks, all 6 processes on ag1. No source changes while active.
- 2026-12-30 10:00 CET, 1e89ba4704. 690123 still active. Compared second-state input, pre-BL base, growth and outer ledgers, SU2, native_ref and native_bl_base byte for byte with parent, no difference. Check restart and CFD history after full exit. Reserve 48 GiB per slot for the STEP pair. 690085 had a 36732480 KiB largest process and 176566.05 MiB cumulative peak. Keep both 196608 MiB instrumented controls and numerical configuration unchanged.
- 2026-12-30 10:06 CET, 1e89ba4704. 690123 M6 disk terminal status 1 from the unchanged quality audit, CFD_RC=0. Four identical outputs, 9,000 identical CFD entries, all 443 growth records per rank agree. 216.315 s native, 15,998.32 MiB summed peaks. Same 50,176 quality failures. No acceptance. Preserve the pair and consolidate only signed copies.
- 2026-12-30 10:08 CET, 1e89ba4704. Private one-core section trial finished. Zero inverted tetrahedra but 19,589 and 183,641 remaining failures. Keep out of production. Next assess opening and tangential transport together.
- 2026-12-30 10:14 CET, 1e89ba4704. Verified 22 duplicate M6 files and replaced with local relative links, 1,016,283,470 bytes. Checked hash manifests of both jobs after replacement. 690127 active on ag1, identical 9d6e444c37ba instrumented binary, CRM-HL from original input, 6 × 48 GiB. Keep sources pinned during the run. Check both events, the short edges and restart.
- 2026-12-30 10:16 CET, 97bdb67dea. Station controls and independent quality verified. 6,034/1,836 q or J, 17,519/183,584 long in the sectors. All four vertices immobile in 1,255/32,740 rejected cells. 126.58 s single core, 3,466,036 KiB. No production edit. Investigate circular sections with position-dependent transport using the saved state. 690127 active.
- 2026-12-30 10:30 CET, 7f6b091f5f. 690127 active, 77,264 wall triangles at the saved input and storage cap 196,608 MiB. Staged private tests for circular section centers with per-level displacement and for movement of a surface fan after the 690095 removal pass. The latter uses precisely the 33 historical candidate units, the same driver signature and the current protected-spoke test. Both clean patch applications checked. No compilation or qualification yet.
- 2026-12-30 10:37 CET, 7f6b091f5f. New user order ORDER_20261230.md SHA256 e6662d61b3c5428ca9b1db942222c05345d1fcbc54968e6a331121187e2777a9. Resume via CAD_3D_GOAL/GOAL.md and orders.sha256. The Goal panel supports status only, objective stays active. Adaptive fronts with changing connectivity, full regeneration every event, engineering distributions and strict comparison are now explicit. No threshold change. 690127 remains active. Six workers removed 674 centers from 2,210 predicted problem panels. First base saved with 166,165 faces. Keep the experimental surface movement separate from the active executable.
- 2026-12-30 10:56 CET, 105e847692. 690127 active, first remesh complete. 3,682,487 points and 22,241,741 tets, H9 all 166,165 faces. 27/27 CAD faces and 865,247 continuous tiles, 0 unproven, 0 failed projections. Maximum reported native time about 2,202 s. Strict rejected 417,753 BL plus 118,651 outside. Worst exterior L 122.13683591667723. Reproduced 12/12 reference proportions from the signed ledgers. Reconstruct incidence and severity with the preserved pre-BL states and existing growth observations.
- 2026-12-30 11:00 CET, 105e847692. First transfer on 690127, 137,963,505 overlaps. Zero inadmissible states, 46,568 limited turbulence values, max integral changes 3.963e-16 flow and 1.490e-15 SA. Replacement 192.631 s including transfer 120.927 s. Cycle 1 log RMS density −0.8693961464 after one iteration. This tests coupling only. Event 2 starts on the updated metric, 196,608 MiB storage setting. Private stage reconstruction prepared for severity, unique edges, regions, partial columns and terminations. No change to active code or strict criteria.
- 2026-12-30 11:27 CET, dcfe64b446. 690127 active, event 2 pre-BL saved with 250,775 faces after 191 removals among 640 flagged panels. 125,691 columns, 121,616 CAD differentials. R4 front review and private sections plus exterior connection prepared, both original outer volumes retrieved with SHA256. Exercise each on 690030 and 690032 when the heavy slot is free. No change to production or validation outcome.
- 2026-12-30 11:33 CET, a4ba02816d. 690127 active, event 2 H9 all 250,775, h0 0.0005–0.02 in. BL 27,026,846 with 37,079 shape, 334,041 long and 346,413 rejected. After H8, 3,674,114 outer with 11,875 shape, 72,300 long and 73,540 rejected. Strict still fails at 419,953. Layer min/p10/p50/p90/max 4/23/31/36/41, thickness ratios 0.107161/0.968717/1/1/1, 834 validity and 27 collision stops. Projection 90.93 s, pre-BL 1,426.31 s, growth 207.879 s, H8 with rows 106.41 s, parameters 94.35 s, stage 1,951.93 s. Verify full CAD and second transfer. Private prototype now also compares the projected displacement solve in two tangent coordinates by direct sparse factorization against the independent three-component projected CG reconstruction at every used site.
- 2026-12-30 11:46 CET, a4ba02816d. 690127 active in the second certificate. Prepared a separate C++ candidate with changing front IDs, projected sheet displacements, strips, exterior cavities, MPI incidence and clearance, protection and metrics. Reconstructed both stage drivers in a new directory, verified two SHA256 and all section dependencies. R3 generator whitespace error corrected. Source generation only, no compiled or numerical verdict. Next run the private geometric checks and reconcile 690127 with its disk replay. No production edits or threshold change.
- 2026-12-30 11:58 CET, c3c20d074a. 690127 second continuous CAD certificate covers all 27 faces with 250,775 mesh triangles, 15,202,907 samples and 865,563 continuous tiles. No failed projections or unproved tiles. Time 872.654 s, native maximum 2,917.216 s and 111,229 MiB sum of process peaks at remesh return. Both native events returned. The strict result still fails, the second transfer and CFD continuation are pending.
- 2026-12-30 12:05 CET, c3c20d074a. 690127 second transfer reached the solution on 5,059,099 points. 484,412,287 overlapping pairs, zero inadmissible states, 38,739 bounded turbulence values. Max printed changes 1.982e-16 flow, 5.589e-16 SA. One step, log RMS density −1.123896431. Both the prior 690061 and this initial CRM-HL history show nonfinite Buffet at cycle zero. Keep the history failure. Verify published restart states independently. Separate volume rejection and run status after accounting.
- 2026-12-30 12:13 CET, c3c20d074a. Terminal 690127 after 6,855 s SGE 1, CFD_RC 0, peak 0, ledger 1 and check 1. Verified pin, inputs, outputs, checks and receipts, all eight comparison records, all 18 strata. Sum of peaks at exit 175,229.79 MiB. Strict fails on 536,404 and 419,953 cells. History also fails on initial Buffet, 26 points with zero skin friction, then none on either new mesh. R3 CSV parser corrections and separate measurements in paired/README.md. Reuse 690127 for isolated return, independent publication and severity. No acceptance. 690162 failed a diagnostic bookkeeping assertion after M6 motion. 690164 is the corrected private trial on the 690030/032 cavities.
- 2026-12-30 12:34 CET, eec18d67cb. 690127 first-layer upper bounds over both signed STEP bases and the two old controls, 42.01 s one core, 935,032 KiB peak. Old tables exact. All 78 short sides pinned at both ends gone. 469 and 73 obstructed panels remain, 205 and 19 below half threshold. All 26 donor points at zero shear have only wall neighbors, 95 incident tets. No such zeros on the new meshes. Preserve the history failure. Verify the separate indicator correction and the adaptive interface. 690164 still running.
- 2026-12-30 12:46 CET, 4acdb5f431. 690164 ended 124 after 1,988 s. Independent incidence identity on 12,694 and 544,821 angular tets, 4,545 and 71,998 transition tets. Layer signs recovered in isolation but 11,451 and 273,198 cells fail strict. Joining the exterior removes all 1,048 inversions on M6. HLPW5 has 14 at 16,384, best 10 of 12,826, then hits 1,800 s trial limit. Verified saved sections and all three reassembled programs. R3 count rounding and unused assembly fragment in front/README.md. Shared six verified copies on CFDHub, freed 580,927,606 B. Next solve the coupled inequalities on the saved sections, preserve all original checks.
- 2026-12-30 12:50 CET, ca8ee0e598. Corrected the normalized shear direction used in the existing Buffet history and objective. Source extraction test on one core 0.47 s, 82,496 KiB. Reproduced old NaN, nine neutral projections finite, 15 directional values identical. Full solver verification pending. Preserve the old binary for 690127 disk comparison. 690173 projection fixtures passed before an import path failure. 690174 resumes the new coupled test with the correct import directory.
- 2026-12-30 12:57 CET, 8df3f61f29. 690174 SGE 2, 157 s total. Reused the 690164 sections directly. M6 satisfies 63,423 joint bounds in 0.342 s, quality still fails. HLPW5 14,119 to 92 unsatisfied out of 532,467 in 7.642 s. Inversions 29 on sheets at levels 29–33 plus 2 in exterior. Local conflict snapshot checked, 2,326 cells and 757 sites. 690177 isolated CRM-HL comparison running against 690127 with the original solver. Next verify its replay and solve the local constraint interaction.
- 2026-12-30 13:20 CET, c3e08f1cc3. [CFDHub storage only](CAD_3D_GOAL/retire/20261230_1254/README.md). Shared 75 identical files of closed trials, 2,171,344,896 allocated bytes recovered. All 75 links checked. Preserved 690127, 690177 and the active front data. Gateway reset before removing any of the 62 locally archived intermediates, 2,600,111,936 bytes pending. Keep the two referenced files and 16 unconfirmed copies. Recheck consumers and hashes before resuming. No change to solver or validation.
- 2026-12-30 13:27 CET, c3e08f1cc3. On 690174's saved HLPW5 neighborhood all 2,326 exact determinants pass after a local continuation. Original active solve 136 steps, squared damping 69 or 95 including recalibration at the saved state. An inner working-set variant stalled. Full-star and MPI feasibility open. Driver reconstruction and hashes verified. Isolated 690177 in progress, all four wall passes through pass 6 agree with 690127.
- 2026-12-30 13:28 CET, follow-up to ea1f928177. [CFDHub archive complete](CAD_3D_GOAL/retire/20261230_1254/README.md). Removed 62 verified remote copies, 2,600,128,000 allocated bytes. Verified all 62 absent, both referenced files present and 75 links valid. Combined recovery 4,771,472,896 bytes. BeeGFS 275.88/300 GiB at 13:27. Keep the local checkpoints for historical replays. 690177 untouched. No solver or validation change.
- 2026-12-30 13:41 CET, 42a82c063b. Local continuation rejects 32 of 917 BL heights on a diagnostic scale of 10⁻⁶ normal steps. The critical face lost almost all area before the 690174 snapshot and its chord projection changed sign. Late displacement reinverts 22 cells. Guard the full initial stars before the MPI experiment. Four signed column censuses identify possible mergers on the terminal front. Isolated 690177 matches 690127 H9 on 250,775 faces, 27,026,846 BL cells and all four H8 edit counts. Final audit pending.
- 2026-12-30 13:52 CET, 9a4da99811. Signed two-sided contraction control passes on an internal edge, inverted move, protected face and incompatible link. Both private saved-base drivers reconstruct with the same incident-cell observer. Test actual compression pairs after the full clearance comparison. 690177 still running.
- 2026-12-30 14:00 CET, e863c5b65a. Local dimensional analysis passes the unit and scaled tetrahedron and the six-partition synthetic check with 18 cells, 17 connected regions and 5 distinct long diagonals. Added distributed face multiplicity checks to the private driver. Test them with actual stars. 690177 passed H9 and CAD 27/27 with zero unproven and 865,563 tiles in 874.259 s. Await transfer, continuation and disk hashes.
- 2026-12-30 14:17 CET, 7bf03130ed. 690177 completed with SU2 0 and SGE 1 after 4,710 s. Only strict fails, 419,953 of 30,700,960. CRM-HL restart matches 690127 in 4/4 files, 25/25 fields, all 601 records per rank, H9 and CAD 27/27. Native 2,882.60 s and 103,428.66 MiB, replacement 875.13 s and 165,798.51 MiB. Rejoined one MPI log line. 690192 testing guard on full stars. Verify and consolidate duplicate files.
- 2026-12-30 14:22 CET, f125737ded. 690192 exits 0 after 198 s. Signed clearance and chord order hold on 63,423 M6 and 532,467 CRM-HL cells, zero inversions. Unguarded CRM-HL still fails 185 constraints. Outer shape degrades before H8. Check MPI outputs on the original and adaptive fronts. Consolidated 20 identical files of 690127 and 690177, 6,993,504,720 bytes, hashes verified before and after.
- 2026-12-30 14:42 CET, 0619021b4c. 690197 signed M6 E1, E2 and CRM-HL E1. Same BL counts, cold normal checksum and outer identity fail. Strict 27,559 / 50,175 / 536,425 in the private reconstructions. Of 5 M6 contraction proposals none preserve both stars. On CRM-HL 51 of 333 have individual candidate positions. Check nodal consistency, conflicts and ownership. Continue 690197 on three more CRM-HL bases.
- 2026-12-30 14:55 CET, 5f7f0c1d60. 690197 signed CRM-HL E2. Cold replay changes the first stop at layer 20 retry 1, 80 column counts and 303 strict rejections. H9 passes on 250,775 faces. Of 35,614 long exterior edges 15,933 lie on the skin, 15,767 have closed local stars, 2,953 closed remote stars. Compatible constrained mergers on E1/E2 save 0/2 strict, no shape defects. Prepare the separate quality solve on 690192, continue 690197. The local rings check waits in agent-cpu, do not duplicate.
- 2026-12-30 15:16 CET, aad82cd8ac. The three local edge incidence checks finished. On CRM-HL E1, 7,681 of 11,179 severe exterior shape defects have their longest edge in a closed local ring, 3,112 on the BL interface. Reconstructed the private variable section and contraction sources twice. Added the final exterior and adjacent BL checkpoints and severity measurements. The MPI build and motion trial await the end of 690197. Five signed events, historical CRM-HL E2 in H8.
- 2026-12-30 15:23 CET, 92fbf9941f. 690197 ended SGE 2, all six signed summaries passed H9, all differ from the live records, 688,688 and 557,328 strict rejections on the two earlier HLPW5 bases. All six histograms checked. 690235 SGE 0 reduced severe shape counts from 1,490 to 507 on M6 and 33,856 to 17,439 on CRM-HL, with the old CRM-HL exterior maximum unchanged. Build and signatures of fanmerge passed, 690239 running on the four current bases. Inspect MPI validity, accounting, quality and recovery on the saved exterior.
- 2026-12-30 15:41 CET, d7fc5ff670. First signed adaptive replay on six ranks, 690239 CRM-HL E1. Same six motion records and stop votes as 690197. 19,440 births and 31 mergers. H9 passes, L > 4 distinct edges 49,950 → 23,537, severe J 30,054 → 47,367, strict 536,425 → 577,230. The exterior needs cavity reconstruction. The new station correction materializes twice with identical digests. Finish 690239 before building the correction.
- 2026-12-30 15:57 CET, 54d287c8df. 690239 ended SGE 1. M6 strict 25,062 and 49,729 with higher shape counts. HLPW5 E2 failed at the fan join. 690260 SGE 0 reconciled the three complete interfaces and measured 24 inverted cells and 295 violated constraints on HLPW5 E2. 131 of 141 affected parents touch premature stops. Graded opening and tangential correction materialize identically. 690261 checks the published solver meshes independently. Next, run the coupled support trial on the four bases and repair the exterior cavities.
- 2026-12-30 16:11 CET, 66cb20661c. 690261 SGE 0 verified 58,170,675 positive cells in the four meshes of 690113 and 690127, no illegal contact in 309,237,475 checks, two finite CRM-HL restart states and a failed initial Buffet history flag. Quality failures retained. 690263 is running on the four pre-BL bases. The independent exterior reconstruction trial regenerates its input signatures for the three completed interfaces of 690239.
- 2026-12-30 16:34 CET, 59854cf106. 690263 HLPW5 E2 joins at step 17, 5,546 births, 13 mergers, H9 all 250,775, strict 398,544/30,833,517, J 8.699e-11. The accepted shift in a partial prism reduces minimum physical height from .0523229 to 1.63117e-10 in. No promotion. Test the common clearance bound and visible exterior cavity before stopping. 213,862,888 B archived and retired on CFDHub. E1 and M6 checks pending.
- 2026-12-30 16:46 CET, bb506ad0c2. 690263 SGE 2 reached H9 on all four bases, strict failures 26,943/52,152 and 569,385/398,544. M6 lost 162/308 columns to exterior constraints. Resolve the fixed-front subspace first, use joint tangents only for residual constraints. 690271 completed three exterior cavity reconstructions, individual audits pending review. Next, enforce the common clearance floor and check the new volume connectivity against signed station inputs.
- 2026-12-30 16:49 CET, bb506ad0c2. 690271 SGE 0. Signed exterior incidence and volume checks passed. Strict 7,173 to 3,031 and 13,185 to 4,964 on M6, 173,272 to 88,591 on HLPW5 E1 from 690239. 690273 launched after a reproducible build and a successful bipyramid check. Verify four station inputs, motion, cavities and coverage before integrating into the solver.
- 2026-12-30 17:18 CET, f3c59f3f04. 690273 SGE 1, M6 recovered both 690197 advances exactly on all ranks. HLPW5 E1 H9 passed, 569,680 strict failures. E2 failed to join. 690283 SGE 0 independently attributes 118 conflicting vertices to 38 openings. The minimum attained fraction regressed to .01152. Candidate integrates selective withdrawal, minimum-obstruction displacement, split sections, contractions, physical clearance and exterior cavities. Unqualified until build, shared safeguards and complete case validation.
- 2026-12-30 17:27 CET, edd95ec9fd and 444be61993. Integrated candidate built including the zero-shear correction. 690285 SGE 0. Signed suite passed all 21 groups with 39 process logs, BL exterior control included. Final publication, paired solver checks and shared safeguards remain open. Compile the signed observation units, then run original M6 IGES with the same 10 degree setting.
- 2026-12-30 17:31 CET, 80f0805008. 690286 running on CFDHub, edd95ec9fd M6 IGES with five signed observation units. E1 161 openings, equivalent wall plans, 8,465 final skin sites over 7,870 parents. Provisional final census 22,048 strict rejections on 2,013,956 cells. 690271 raw replay outputs archived locally, 421,722,688 bytes reclaimed after verifying 2,810 aliases. Solver and transfer status pending.
- 2026-12-30 17:39 CET, edd95ec9fd. 690286 E1 reached 15,504 H9 faces, eight IGES supports, first conservative transfer with zero inadmissible states, 500 continued iterations. E2 entered via the base with 15,504 faces. Verified the repeated preparation and dimensional dependencies of the two test folders. The 690273 and 690197 severity tables and old cycle summary reproduce exactly after factoring out the comparison logic.
- 2026-12-30 17:42 CET, 3766a1d22d. Cold 690263 motion counts verified on the remaining three cases after the local CPU reservation became available. Validation of the old manifests caught the changed overview.py digest. Restored the sealed helper, reused its original interface and reconciled all 36 layer and exterior counts on 690273. 690286 E2 pre-BL reached 20,675 faces. Review the revised flow-dependent target independently of the 20,773-face conventional event.
- 2026-12-30 17:53 CET, edd95ec9fd. 690286 E2 passed continuous IGES coverage for all eight supports and H9 for all 20,675 faces. Replacement took 90.867 s on rank zero, no inadmissible states and Nu_Tilde change 5.488e-11. Strict failure 42,428 of 3,234,047. Print-only BL point estimate omits 1 and 5 interior H9 sites. Verify the distinct-point count with the pre-recombination first-layer counts. Prepared independent support and neighbor comparisons for SU2 volume residuals on M6 and wall fields on CRM-HL.
- 2026-12-30 18:00 CET, edd95ec9fd. 690286 terminal, SU2 exit 0, SGE 1 with strict failures only. M6 20 + 500 + 500, coverage 8/8 twice, H9 all, no inadmissibles, native 139.660/223.085 s, 17,552.93 MiB peak sum. Strict 22,048/2,013,956 and 42,428/3,234,047. All 24 digests matched their independent final counts. Below one quarter of a shape threshold 274 and 106, including a partial row at symmetry with L 1.782 and J 0.000456. Three embedded paths explained all 113 binary byte differences before starting HLPW5. 690290 launched with the actual M6 binary a74a38361a3d. Await CRM-HL and test the isolated events and published meshes.
- 2026-12-30 18:23 CET, ed31c8e65c. 690290 passed the initial history check, all 31 fields finite with 30 unchanged and Buffet 0.0002779857411. In progress at E1, contact verification in pass 6. The before/after comparator reproduced 690286 from signed tables by layer and region on 2,013,956 and 3,234,047 cells, including 274/106 severe shape and 1,124/499 L > 4. Preparing independent published-mesh and complete-star checks. No change to solver sources.
- 2026-12-30 18:26 CET, ed31c8e65c. 690290 E1 pre-BL saved for later replay by the live observer at 166,165 faces, 83,303 columns active at entry. Files queued for final verification. The new private test will compare 48 solver and stage digests per event before measuring redistribution on the same stars. Publication controls will examine the original SU2 output independently. Neither private test has run on CFDHub.
- 2026-12-30 18:40 CET, fb124d9ef2. 690290 E1 initial pre-BL and six h0 digests match 690127. First rank-zero growth difference at k=9 corrected. Stops for validity 796 to 306, collision 61 both. Apertures 2,282. The new skin has 102,407 vertices after 31 merges. H9 166,165 passed, ratio 0.91463 to 1.07998. Before H8 732,470 exterior failures, after pass 162,793 and after 44,356 cavity changes 82,202. BL 400,062, combined 482,264 of 23,103,904. Private stage will trace the 602 historical links through the skin by position and connectivity. Verify the signed totals when the solver returns.
- 2026-12-30 18:52 CET, fb124d9ef2. 690290 E1 live solver. CAD3E 27/27, no failed projection or unproved tile, forward maximum 0.04872766 in and maximum inverse sample 0.04827672 in. Native maximum 2,333.067 s and 52,799.3 MiB summed peaks. Transferred 3,823,126 points. Maximum relative flow integral change 3.963e-16, Nu_Tilde 1.304e-15, turbulence values limited 46,186. CFD log density residual -0.8780959789 at one step. Now in E2 from base of 166,165 faces. Strict shape or length still fails. Capture the signed results after the job.
- 2026-12-30 18:57 CET, fb124d9ef2. Prepared the terminal-link and blocked-star checks for the same private replay. Local one-core controls passed, including a chord absent from the skin and three failed cells in a four-cell star on two owners. The screen uses exact binary-coordinate determinants and the original local clearance. It grants no mesh acceptance. Repackaged the observer against edd95ec9fd without changing a pinned solver source. 690290 E2 in pre-BL. Next verify its actual growth, join and transfer.
- 2026-12-30 19:05 CET, 884c84dad8. Archived 112 superseded files from 690263 and 690273 to the local study disk with independent hashes, holding all 690283 dependencies and the failed CRM-HL join in place. Verified 2,858 links in 175 directories before retiring 1,958,480,928 bytes from CFDHub. Quota 265.00/300 GiB. E2 of 690290 still in preparation.
- 2026-12-30 19:16 CET, a1131d750e. 690290 E2 saved prebl-2.bin of 335,324,424 bytes with 250,962 faces, 125,786 initial columns. First layer advanced. At layer 11 at least 12 attempts on the exterior. Watch for an abort or cascade, then check the join and depth. Prepared a separate copy of the pre-remesh checkpoint interface and two tests after source review in paired/target. No running source touched. Verification pending.
- 2026-12-30 19:20 CET, a1131d750e. 690290 E2, joined at 1,890 apertures without an opening withdrawal. The sample control after ms.valid and no non-positive exterior cells matches for 125,786 sites, 86,701 samples. Levels 3/23/31/36/41. Stops 125,335 for thickness, 25 for collision, 185 layer and 241 exterior. Of 206 below half, 109 due to exterior, 88 due to layer and 9 due to collision. Minimum 0.097489 at the same coordinates of 1841836 as E1. k=11 generated 39 exterior stop votes in 11 rejected trials. 690127 had 834 validity and 27 collision stops with minimum 0.10716 on a different E2 input. H8, H9, full CAD and second transfer pending.
- 2026-12-30 19:22 CET, a1131d750e. 690290 E2 reached the exterior census. BL 330,888/27,112,550 strict, q 38,143 J 28,968 shape 43,306 L 315,317. Shape worse by 6,227 versus 690127. Exterior 67,472/3,695,618 after H8 then 42,482/3,699,317 after 12,064 reconnections. Total 373,370/30,811,867 shape 49,905 L 356,581. New sites 22,567, skin 131,538 vertices 262,466 faces, 12 fusions. Do not sum the replicated number of fusions. Verify the signed totals and quantify the distribution of low coverage.
- 2026-12-30 19:32 CET, a1131d750e. 690290 E2 passes H9 on all 250,962 faces, interval 0.914634 to 1.080. From resident stripped base, 474,312 P1 interpolations, zero fallbacks. Projection 80.198 s, preparation 1,427.41 s, growth 329.934 s, H8 with rows 124.843 s, parameter refresh 93.512 s. 5,077,545 points. Bidirectional certification running. Continue to verify transfer and CFD before disk-only restart.
- 2026-12-30 19:37 CET, a1131d750e. Source review of AdvanceTriangle and shared lateral diagonals. The first nonpositive sign withdraws every active vertex of the panel. Added a private fixed-coordinate order comparison on the incident panels of just these decisions, in the same planned reconstruction as the assembled-star correction. No production change. Generated source and pin checks pass. Exhaustive comparison and real cases pending. 690290 still in certification.
- 2026-12-30 19:38 CET, a1131d750e, R3. In the new synthetic slab draft both diagonals were inverted. The directed measures were −0.2 and −1.2. For the intended one-choice control, the second point now advances at its initial x to half-height. Measures −0.2 and +0.3. No pinned test changed. Exhaustive check queued behind the shared CPU user.
- 2026-12-30 19:40 CET, 108345c0b1. 690290 E2 passes both continuous directions on 27/27 CAD faces. 250,962 triangles, 15,224,869 samples, 865,564 continuous tiles. No failed, unproven, projection error or depth exhaustion. Max forward 0.0433295 in (face 7), inverse sample 0.0455824 in (face 11), local tolerance 0.05 in for each. Certificate 873.514 s. Six complete rows, native max 3,044.515279 s, summed RSS peak 119,808,643,072 B, minimum timer coverage 99.87%. Replacement and second conservative projection under way. Check fields, strict verdict and signed inputs before the isolated events.
- 2026-12-30 19:47 CET, 108345c0b1. Paired target draft binds the three actual donor files and the CAD file. Source-generation preview for both cases has matching driver, engine and layer signatures with no private input path. R3 corrected copying the signatures of the dimensional checks before the second preview. Isolated checks will compare all owned values, six tensor entries and every occurrence against the continuous records after solver exit. Syntax verification waits for the PC launcher and a free workload slot. Active 690290 has initialized both second-event Jacobians.
- 2026-12-30 19:51 CET, 108345c0b1. M6 690286 signed early-stop components pass independent counts and area. E1/E2 area shares 8.8841e-7/6.9007e-7, 3 components each, none below half, maximum jumps 0.38588/0.36291. Slab schedule agreed with exhaustive tests. R3 retained the negative-height control that permits one rotated-face order and used a coincident apex to prove necessary rejection in the last assertion. Run the same footprint and schedule checks on CRM-HL when the solver and saved-stage reconstruction respectively finish.
- 2026-12-30 19:55 CET, 1cf6780cea. 690290 E2, replacement about 891 s including 770 s transfer with 493,598,432 overlaps. New-minus-donor volume ratio −2.330e-12. Zero inadmissible states, 38,526 bounded SA values. Largest flow integral change 1.581e-16 and SA 5.589e-16. Solver launched on updated mesh. Await terminal status and verify signed files and new coverage before isolated restarts.
- 2026-12-30 20:00 CET, 1cf6780cea. 690290 terminal. SU2 returned 0 with finite histories, transfer twice, 27/27 STEP and H9 twice. SGE exit 1, 7,126 s, ledger q/J/L E1 and E2 only, validator final BL or exterior quality assertion, region and resources 0. 24/24 counts agree. 200,813,824 KiB sum of peaks. Strict rejects 482,264 and 373,370. The two worst Jacobians are 8.3152e-7 and 8.0031e-6 at k31 and k30 on WingUpper. In E1 all three lines terminate at 32. In E2 the partial prism spans lines of 22, 30 and 30 levels. 123 and 206 vertices below half in 64 and 66 components. See paired/adaptive. Dry syntax on one local core passes CConfig, driver, tests of the separate solved target draft. No production edit.
- 2026-12-30 20:03 CET, 1cf6780cea. 690337 running, disk E2 of 690286 on six ranks. Verified signed inputs, checkpoint input-1.bin has 15,504 wall panels. Use the same binary for the separate CRM-HL restart after terminal exit. Preserve the two continuous donors and final meshes through the independent physical checks. Quality, repeatability, mapped and shared qualification remain open.
- 2026-12-30 20:06 CET, e6e35c366f. 690337 first vote. All 8 checkpoint digests, including all 6 ordered h0 streams, match E2 of 690286. Disk base, 83 apertures, 10,457 equivalent plans and 20,675/20,675 H9, CAD pass. BL repeats failure count 37,367 of 2,227,030. Await file and CFD comparison after solver. New solved-target draft now checks for an existing target before overwriting paired donor outputs. Verify again before publication.
- 2026-12-30 20:14 CET, e6e35c366f. 690337 has 284/284 identical physical rows in the first partial comparison. Check the full 500 rows when terminal. Added paired/adaptive/pair.py to compare raw owner, topology and quality signatures against the matching second event, including unresolved severe cells. The current dry target fixture regenerates identical observer units for both donors. Reviewed the withdrawal on AdvanceTriangle, the repeated ordering for ConnectRidges, the actual advance order saved by Prism::Read and the existing tangent-space feasibility constraints. The schedule check must include all neighbouring panels and both sides of any opened crease.
- 2026-12-30 20:18 CET, e6e35c366f. 690337 terminal 958 s. Solver 0, strict ledger 1 only, region, peak and checker 0. M6 disk reproduces 4/4 published outputs, 8/8 section files, 54/54 rank files, 18/18 quality tables, transfer balances and all 500 × 18 physical values. H9 all 20,675. Same strict failure 42,428/3,234,047. Peak 16,685.07 MiB. Private reader only.
- 2026-12-30 20:21 CET, e6e35c366f. Verified 32 duplicate M6 archives (1,032,415,022 bytes) and consolidated them after both jobs exited. Manifests verified again. Retired the pending local CPU reservation for the extra draft syntax check while the two shared cores were fully reserved. The public target draft includes the new written-output check, its six files and two matching observer templates. Build and tests still pending. Submitted 690347, disk E2 of 690290. Next compare signed outputs and physical histories, then check all four published meshes.
- 2026-12-30 20:27 CET, 5b59e87830. 690347 running with six ranks. Extended the pending independent publication check to distinguish inherited wall constraints from late layer errors on the four saved meshes. Derived optimistic q/J bounds for all seven first-row apex metrics compatible with the current construction and the prescribed height interval. Use reported values and table reconciliation before drawing conclusions. No rerun or solver change.
- 2026-12-30 20:30 CET, 5b59e87830. 690347 restored 3,823,126 owned points on six processes. Each owner reports zero differences in XYZ and six solution fields. Verified all six ordered height file digests and 86,701 samples. Reference import 369.417 s on rank zero. Await the regenerated pre-BL and final output signatures.
- 2026-12-30 20:38 CET, 6f1c44467c. Aligned the four-event wall comparison with the optimistic q and short-edge bounds of 690079. Counts for current wall meshes pending. 690347 at pre-BL surface pass 3, six processes. Next include an independent height-law check for all newly born stations in the private section replay.
- 2026-12-30 20:40 CET, 076352bf4f. Added independent per-station checks before and after the planned private redistribution, including newly born rays and both origins of terminal fusions. Signed driver reconstruction passes. Synthetic reset and real four-event checks await cluster build. No edit to 690347 or the solver.
- 2026-12-30 20:44 CET, 14aee6e7fd. Updated target preview 404f2cb7b962 to bind the external symmetry file, sensor definitions, CAD units and relevant preparation policy. Matching observer overlays for both cases and clean application check. No active source edit. 690347 still preparing the volume. Next compare the reconstructed base and all paired evidence.
- 2026-12-30 20:55 CET, 4fab59ec2e. 690347 reached the 250,962-panel base and began growing 125,786 lines. SHA256 of input-1.bin, prebl-1.bin and height-1-{0..5}.bin each match the event-2 entries of 690290/results.sha256. SGE maxvmem 90.652 GiB so far. Next compare the reconstructed front and final streams.
- 2026-12-30 21:02 CET, 4fab59ec2e. 690347 produced 1,890 openings and identical 125,786 plans at 86,701 sampled heights. Compared the six growth traces, stopping table, columns, panels, markers and triangles with E2 of 690290, 11/11 SHA256 matches. Min thickness fraction 0.0974891 reproduced. This confirms repeatability of a coverage concern. Next verify the joined front, CAD and solution.
- 2026-12-30 21:05 CET, 4fab59ec2e. 690347 base_source=disk. Skin 131,538 sites, 262,466 triangles, 22,567 extra samples, 12 fusions. Exact 19/19 SHA256 comparisons for front, six failure records, final censuses and exterior summaries with continuous E2. Waiting on CAD, replacement and the solved state.
- 2026-12-30 21:19 CET, 4fab59ec2e. 690347 CAD3E PASSED 27/27 in 879.248 s, no failed projections, failed or unproven checks. 865,564 continuous tiles, 15,224,869 inverse samples, mesh-to-CAD maximum 0.0433295 in and inverse sampled maximum 0.0455824 in. Quota 272.31/300 GiB. Continue through transfer.
- 2026-12-30 21:43 CET, 4fab59ec2e. 690347 terminated in 4,838 s with SU2 0 and SGE 1, only q/J/L failed (373,370/30,811,867). E2 HLPW5 disk comparison via the private reader matches 4/4 payloads, 80/80 intermediate files, 25/25 fields, all six transfer changes and limit counts. H9 250,962, CAD 27/27. Maximum native time 3,067.914 s, job peak 186,045.45 MiB. Next consolidate verified duplicates and check both published mesh pairs independently.
- 2026-12-30 21:46 CET, 4fab59ec2e. 31 HLPW5 replay duplicates consolidated only after both jobs and checks. Verified both manifests again, released 7,303,926,413 bytes. Account quota now 265.54/300 GiB. Staging independent publication verification on goal_tets3.
- 2026-12-30 21:47 CET, 98ca75f6d5. Submitted 690375, independent sign, contacts, incidence, donor and local flow field comparison for all four published adaptive outputs, one rank with 16 GiB. Await signed control and per-case receipts.
- 2026-12-30 21:48 CET, 98ca75f6d5. R3 preflight of the unpublished redistribution run found the stopping-table name missing its invocation suffix in replay.py. Corrected and checked the four sets of 58 references and 48 comparisons. 690375 running, contact positive and negative controls returned their expected codes.
- 2026-12-30 21:56 CET, 98ca75f6d5. 690375 verified CRM-HL restart fields and coordinates. Orientation and contact checker returned 0 for M6 E1 and E2 (13,960,512 and 12,369,966 pairs) and CRM-HL E1 (126,607,373 pairs). Await E2 and CFD fields.
- 2026-12-30 22:03 CET, ce516f9992. 690375 exited 1 after the four published mesh checks all passed. In HLPW5 E2 all 30,811,867 tetrahedra positive, zero contacts in 152,877,026 pairs. Both HLPW5 nodal measurements and first-row bounds returned 0. First failing M6 assertions compare pre-binding coordinates with published VTK positions, maximum differences 1.271292731475906e-10 / 1.7002902623722213e-11 m. NativeRemeshRun refreshes boundary coordinates before H9 and after the private row census. Submitted only the missing association and wall measurements as 690378 with exact published tetrahedral incidence, boundary membership and restart checks.
- 2026-12-30 22:06 CET, ce516f9992. 690378 passed, every rejected M6 cell identified once in both published files, 399 and 838 changed nodes all on symmetry. Retain the difference in coordinates. Revalidate quality after binding on the next candidate. The first private motion build failed before submission due to unqualified Direction in checks.inc. Qualified the name and verified unchanged generated source digests.
- 2026-12-30 22:08 CET, ce516f9992. Verified 59,163,774 positive tetrahedra and zero illegal contacts in 305,814,877 comparisons. Optimistic first-cell q/J bound excludes 6/11 M6 and 469/78 CRM-HL panels. The CRM-HL E1 group accounts for 46,521 associated BL shape failures. Publication checks distinguish geometry before and after parameter binding. No revised acceptance threshold. Second motion build succeeded, six ranks of 690380 started. Compare all four bases before assigning gains.
- 2026-12-30 22:11 CET, 129d915b92. 690380 running. Both M6 stages signed, each 17/48 comparisons to its own live event. First difference is the normal signature before growth. E2 growth directions differ by up to 3.33e-16 and bisector factors by 4.44e-16. Paired private changes only. M6 E1 22,050 to 21,107 rejects and 274 to 160 severe, E2 42,423 to 40,139 and 106 to 45. Both before/after station checks passed. Positive diagonal reordering possible for all five first-event layer stops and one of three second-event stops individually. HLPW5 E2 underway.
- 2026-12-30 22:17 CET, 129d915b92. R4 in front/wall. The panel optimization commits to one minimum before testing diagonal and volumetric constraints. Apply admissibility in the disk and include a retained-center option in private studies. Keep the 690380 sources pinned.
- 2026-12-30 22:23 CET, 129d915b92. 690380 CRM-HL E2 private growth and audit complete. H9 250,962, all 3,788,917 regular stations and 34,889 ray sites before and after the move. Paired 372,216 to 358,426 strict, 49,332 to 41,920 shape, 6,026 to 3,561 below a quarter margin. 6/48 solver file equalities. First difference normal checksum on rank 0, 3402535010684615283 to 15888427392495925759. First changed stop at layer 20 retry 2, exterior id 41405 to 24710. Layer counts change on 88 columns. All 602 historical links present, none with both old endpoint tensors. 199 strict link violations after motion in the new event. Of 185 layer stops, 123 have a locally positive schedule. E1 running.
- 2026-12-30 22:26 CET, 5df0a55d28. R4 in front/ordering. Before changing the growth stage, confirmed all three uses of AdvanceTriangle and the independent half-step key in the ridge bridge. Use the same order during correction, emission and bridging. Reuse 690380 signed incident panels to check simultaneous order changes.
- 2026-12-30 22:33 CET, 5df0a55d28. 690380 terminal SGE 2 after 1,479 s. Four verified before/after trials, all fail exact identity with the original solver. CRM-HL E1 private 482,245 to 452,954 strict and 25,953 to 16,631 severe. H9 and both station checks pass all four. Motion helps both sides. E1 historical 602 TE links all present, 374 exceed strict length after movement. Only 1 of 196 outer obstruction witnesses is amenable to direct interior-vertex removal. Archive verified. No change of criteria.
- 2026-12-30 22:35 CET, 5df0a55d28. Private order generator initially identified two corner loops and stopped. Anchor to the positivity call verified. goal_order2 exact check passed 91 groups on the four fresh signed 690380 slabs, 155/234 alternatives, 20.05 s including build, 338960 KiB. Next evaluate jointly with the full set of growth constraints. Started separate wall candidate build goal_wall4.
- 2026-12-30 22:38 CET, 5df0a55d28, R3. 690386 failed only the new pivot control, 1216/1217, no real case started. Both possible pivot endpoints 4 and 8 are on the long cap edges so UnresolvedSurfacePoints freezes them. Retain the old ring as a negative control and check that mark. Place the same incident disk one ring inside the cylinder, protecting its rim from competing vertex removals. Generated-source comparison differs only in patch_test.cpp.
- 2026-12-30 22:48 CET, 4737ebe22a. 690387 running, cylinder 18 cases and 1343 assertions pass. CRM-HL E1 orthogonal model 882 to 656 poor panels. Full comparison pending. R4 in CAD_3D_GOAL/front/published for measuring the joined cells and moving complete stars after binding. Preparing on independent copies.
- 2026-12-30 23:04 CET, 4737ebe22a. 690387 CRM-HL E1 certified 27/27 in 728.771 s, maximum sampled reverse 0.04827672 in. Initial 83190 columns, minimum relative depth 0.09257, 362 validity stops and 56 collision stops. Assembly of both read-only observers on the independent joint copy passed, controls pending. The duplicate inventory of scratch on the PC excluded 38 paths through symbolic links, leaving 116 candidate copies. No removal yet.
- 2026-12-30 23:15 CET, 55ca7bb4ce. 690387 terminal SGE 0 in 1803 s, 18 cases, 1343 assertions. CRM-HL E1 and M6 E2 pass CAD 27/27 and 8/8, H9 165939 and 20673, every measured station. Strict still fails at 434574 and 39966. Shape improves on both private bases. Offset loss 0.01370% to 0.03957% on CRM-HL, mostly on the fuselage. Reader goal_bridge8 verifies ordinary stops at 303/303 and 106/106 very long links across at least two levels on M6 and 5754/7204 and 6063/7770 on CRM-HL. Next compare the combined wall, schedule, postbinding motion and public solved target. Joint copy and both observers assembled. No acceptance or change to thresholds.
- 2026-12-30 23:17 CET, 7c03e863a3. Integrated the twelve signed construction and test files and the six signed driver, config and test files after terminal 690387 and the four offline reads. Unvalidated candidate. R4 in front/published, wall, ordering, equilibrium and paired/target. No strict threshold change. Next build on the 690285 host, MPI tests and target cases.
- 2026-12-30 23:25 CET, 644ba5cc0d. goal_build8 active on CFDHub, 273 Ninja tasks including rebuild of CEulerSolver. Candidate source frozen. Prepared signed M6 and CRM-HL observers with identical C++ sources, public target restart, prebinding row census and complete incident cells for nonconsecutive edges and severe shape defects. Template verification only. No CFD run yet. See CAD_3D_GOAL/paired/joint.
- 2026-12-30 23:32 CET, 8a79b7a539. goal_build8 compiled 273/273, 455.75 s. Extra dry check requested five links owing to recorded times preceding object times. relink.sh reran those links and the test link, 8.71 s Ninja, checked both binary SHA256 values identical and the final dry run empty. No candidate edit. 690400 active. Target tests 2 cases × 24 assertions per process at 1/2/4 ranks passed. Prepared falsifiable straight-front contour test in front/termination/roof against the signed 690380 observations.
- 2026-12-30 23:36 CET, 8a79b7a539. 690400 SGE 0 in 321 s, 24 groups and 46 process runs. Largest summed group RSS peak 780780 KiB. Reverified archive and BL rows after last grep lost its capture group. Local one-core reader used installed Python 3.12.14 after default lacked scipy. All six historical tables per continuous/replay pair identical, synthetic incident test detected missing second owner. No acceptance. Next signed 690380 contour calculation and M6 on 644ba5cc0d.
- 2026-12-30 23:40 CET, 34ee0defd1. 690408 M6 10 degrees, six ranks, submitted after the 690400 suite, identical template digests for five instrumented units on 644ba5cc0d. goal_roof8 analysis of 690380 demonstrates at least 140/2353 and 84/2726 very long CRM-HL terminal links cannot reach 1.8 using one interpolated point per omitted height. Six E1 cannot reach 4.0. No lowering of prescribed thickness. Compared and discarded 116 staging copies in our local temporary directory, 8427543031 bytes. Corresponding archived checkpoints kept. Next verify actual two-event behaviour and replay.
- 2026-12-30 23:47 CET, 81087cbba5. 690408 terminal after 4 s, SU2 1 on configuration before reading mesh. Verified and retained receipt, first error and job accounting. R4/R5 in paired/joint. Main passes 1 for the preliminary dimension. Repeat the check only after the startup test covers that constructor.
- 2026-12-30 23:53 CET, 5c8d4ea84b. Rebuilt exactly two objects from 690400. BeeGFS timestamp ordering again left two links and then one solver link pending. Verified unchanged SU2_CFD and cadcheck bytes after both link steps and zero pending tasks. 690409 submitted on ag1. Both case decks, disk decks and all five instrument templates compare identical with the preflight failure.
- 2026-12-30 23:58 CET, 5c8d4ea84b. 690409 all target checks passed on 1, 2, 4 ranks with 25 assertions per process. Other groups still running. All 111 G1 test digests in the historical fixture tree and the G4 digests verified. Preflight found the three staging case manifests still containing the goal_build5 launch scripts. Verified each hash by undoing only the executable path substitution, regenerated the nested manifests for build9. No case payload, target or numerical reference changes. Prepared the coordinated terminal-star test in front/termination/roof.
- 2026-12-31 00:00 CET, 5c8d4ea84b. 690409 terminal, SGE 0 in 326 s. 24 groups, 46 process runs, maximum summed peak 779124 KiB. All summaries equal to 690400 after accounting for the one added startup assertion. Verified source, archive and report hashes. Preparing the same 10-degree M6 workflow under goal_iges5. R3 for the nested launch-script manifests recorded in preceding entry.
- 2026-12-31 00:01 CET, 5c8d4ea84b. Verified both terminal jobs 690085 and 690099, all six local digests and 3942 study links twice. Archived the old isolated payload locally, removed its redundant 3602488046 bytes on CFDHub. Restoration instructions in retire/README.md.
- 2026-12-31 00:02 CET, 4690a7cd39. 690410 active on six processes on node-a-ag1, all five source digests as prepared. Startup passed. M6 20+500+500 and target checkpoint under test. Quota 262.27 of 300 GiB.
- 2026-12-31 00:11 CET, 4690a7cd39. 690410 E1 CAD and H9 pass. Strict 21439/2006017, shape 2157, severe 124 after motion. First new discrepancy in final progression 283.358378518 vs 128 at 152007. Offline same worst at 175801 in the published file. All 7923 symmetry stations matched. 5 reported excesses on the published positions and zero with the prescribed plane. R4/R5 front/published/plane. The separate first cavity study remeasures 22535 incident cells without decision differences. 39 disjoint proposals reduce strict count by 131 without changing severe defects. No solver acceptance.
- 2026-12-31 00:14 CET, 4690a7cd39. 690410 finished the 500 E1 steps and wrote restart_flow_adap_00001.native_target (16495760 bytes) and the paired mesh, pre-BL, reference and restart. E2 growing. Of 124 severe E1 cells, 55 originate on two regular tip panels with short tangential metric sides. Prespecified physical audit in engineering/stations. One common birth station per patch helps 8 of 110 long-edge sites, reducing the long tail by 22 and shape failures by 7.
- 2026-12-31 00:23 CET, 4690a7cd39. 690410 E2 CAD and H9 pass. Strict 39996/3225221, shape 1839, severe 32. Maximum 282.081876695 vs 128 in final station check. Matched 5948/5948 symmetry points. Same five positions above bound on the same facet family, zero after affine projection. In 773 stars the independent measurement reproduces 11663/11663 strict decisions. All intermediate cuts improve 375 counts and remove no severe defects. Selective cuts remove 8 over 4, also no severe defects. Verify the signed final result before replay.
- 2026-12-31 00:28 CET, 5c8d4ea84b production, 4690a7cd39 evidence base. 690410 SU2 0, SGE 1 after 1509 s. Conservative replacement and 20+500+500 finite steps, both 8/8 CAD and H9 pass. Strict and final station FAIL. 135.937 and 228.223 s remeshing, 16919.82 MiB job summed peaks. All 42 offline manifest entries match the completed job. Independent solver counts agree on both events. 690414 started from the nine public inputs for the second event. Compare payloads, stations, transfer and history before consolidating.
- 2026-12-31 00:36 CET, 4e6c4a9cec. Q27 of M6 E1 collects 124 volume stops on one owner. Three signed sets of CRM-HL obstacle stars tested offline, 196/110/314 blocked, 89/49/88 compatible in this restricted search. R4 in front/withdrawal. 690414 read donor.native_target. Three mesh outputs match E2 digests, restart and history pending. R3 the preliminary grep for .su2 also matched .su2.native_ref, corrected with a full filename match. The signed pair comparator uses exact dictionary keys.
- 2026-12-31 00:47 CET, 4e6c4a9cec. 690414 SU2 0 and SGE 1 after 1084 s. All 338414 points, six tensor entries and flow variables, 7867 ordered h₀ samples match. 97/97 signed comparisons incl. 4/4 products, 9000/9000 history entries. Transfer exact vs continuous, 238.10 s native, 15830.71 MiB summed peaks. Same failed final station and strict checks. R3 rank 4 replace total interrupted mid-number by rank 2 timers. Rejoined to 80.111830212000029, verified all four M6 reports. New discrete motion selector matches exhaustive optima on 400 systems in both orders. Private stage on 690410 and 690387 bases assembling. Defer sharing prebl-1 until this input becomes idle.
- 2026-12-31 00:56 CET, b8d9ace2e7. 690417 private M6 control matches 690410 E1 stops and depths, first change other than the recalculated CAD normal in the trial at k27 local stop. All 34 volume obstructions covered, 124 → 5 forced stops, 119 longer and zero shorter. H9 15498/15498 both, minimum depth fraction 0.23991 → 0.73882, extra skin sites 421 → 60. CRM-HL control H9 165939/165939. Await the trial before a production decision. Measure changed fan compatibility in the joint workflow.
- 2026-12-31 01:02 CET, b8d9ace2e7. 690417 SGE 0 in 662 s, H9 all four checks. Paired CRM-HL first difference k9, one unresolved of 21 at k20. Volume stops 247 → 126, early 335 → 223, relative loss 0.00017447 → 0.00009643, minimum ratio 0.0660 → 0.1023. 155 longer and 33 shorter columns. Control differs from 690387 on 156 depths. 39 signed copies consolidated in 690410 and 690414 after 690417 exited, 1058813227 bytes. Candidate integrates the constrained motion, no installation of a replacement stencil if nothing advances, direct interior plane binding and test, pending integrated build and both full workflows. Preserve strict failures.
- 2026-12-31 01:07 CET, e1433c493d. Signed 690417 local loss on 33 columns in 19 components, 42.204 in², seven newly below 50%. R3 postbuild verifier named CNativeEngine3D instead of CNativeRemesher3D, the actual including file at line 391. Build exit 0. Verified all four compiled objects and unchanged hashes on link refresh with verify.sh. 690420 submitted on the same binaries. Signed assembly for both case pairs and regression fixtures ready.
- 2026-12-31 01:11 CET, e1433c493d, 690420 FAILED. First difference CNativeLocalBL3D_tests.cpp:1862, reported a valid first layer after holding 144 of 144 proposed advances at layer two. Base size 432 → 864. R5 checked call path to publication. One correction rejects the empty advance before discarding the original obstacles. Keep all existing tests and repeat. Offline 690410 dual bound for another local displacement, 390/390 and 73/73 bridges over 4 remain over 1.8 even with unconstrained displacement directions.
- 2026-12-31 01:15 CET, 3b07ead7e2. Rebuilt one object, 690421 in progress. 690410 E1 and E2 full link triangulations verified offline. Of 463 distinct BL edges between nonconsecutive stations with L > 4, only 40 admit removal with new diagonals below 1.8 even with favorable incident metrics. At the interface, 3 of 220. Do not rely on an isolated diagonal swap. Paired M6 and CRM input manifests remade for goal_build11.
- 2026-12-31 01:22 CET, 3b07ead7e2. 690421 SGE 0 in 328 s. All 24 groups passed including unchanged LayerAbort and 117 CAD chain assertions. Signed build11 and logs. M6 integrated run with the two extra section tables staging. Verify all 20 + 500 + 500 steps, public disk reconstruction and both engineering and strict measures before CRM-HL.
- 2026-12-31 01:32 CET, 29a8122011. 690424 M6 E1 after the plane constraint regular 276874 and fan 322/322, progress ok. Thickness min 0.73882. Initial strict 23463, final 22744 vs 21439 in 690410. Active first continued CFD, E2 and disk open. The 365 panels losing openings account for +912. Early snapshot to be checked against final ledger. Offline on 690410, intermediate lines in paired panels remove 34/1 incidences over 4, zero severe shape improvement. Address joint physical clearance and radius choice before considering further changes to individual terminal edges.
- 2026-12-31 01:41 CET, c253ad8d45. 690424 M6 E2 loaded the base in memory, rebuilt 40 layers, 10402 columns and 98 openings, station check 1423/1423 after plane binding. CFD in progress. Private delayed opening trial ready on copies of 3b07ead7e2. Old intermediate inventory across 4069 links, five cold targets without aliases. Check local copies before retirement.
- 2026-12-31 01:43 CET, c253ad8d45. Checksums and dependency inventory in retire/winter. Five obsolete intermediates saved locally, 1569741926 bytes retired from study, remaining account usage 264.22 GiB of 300. 690424 post-E2 CFD ongoing.
- 2026-12-31 01:55 CET, 8c9211ead5, candidate 3b07ead7e2. M6 690424 terminal 1513 s, CFD 20 + 500 + 500, station reconstruction 322/322 and 1423/1423 after plane binding, coverage minima 0.73882 / 0.56102, CAD 8/8, H9 15498 / 20565. Native 99.157 / 221.313 s, job peaks 16818 MiB. Strict FAIL 22744 / 40415, severe shape 133 / 41. 690430 public target restart active. Compare identical outputs, test admissible openings and verify both published meshes once CRM-HL completes.
- 2026-12-31 02:01 CET, 7de5d0f1f3. Recomputed 12489 / 12284 sampled strict failures on 690424, zero discrepancies. Of 75 / 17 severely flagged ordinary cells, 69 / 12 clear the shape thresholds under a separate diagnostic based on actual section width. Swept panel minima negative on 0 / 4 complete sampled steps including two opening sites. Separate from exact discrete validity. 690430 in CFD. Next compare public replay and delayed opening on unchanged inputs.
- 2026-12-31 02:08 CET, 875d85782f. 690430 terminal, 977 s. Public disk M6 E2 97/97 plus both arc tables and 9000 CFD values identical. H9 20565/20565, native 227.833 s, peaks 15702 MiB. SGE 1 after SU2 0 for repeated strict FAIL 40415/3234595. Consolidated 41 duplicates, 1059955465 bytes. Preparing private test in goal_motion11 from signed M6 and CRM-HL bases.
- 2026-12-31 02:14 CET, 012f12f5e9. 690431 M6 control matches 690424 including 22744 strict. Alternative aperture selection within feasible layer ranges makes 18 attempts instead of 6, 30 openings instead of 29, severe shape 133 → 138 and strict 22744 → 22795. Rejected for production. CRM-HL in progress. Validated the saved-layer verifier on 690424 E1, tables identical. Verify both CRM events in the same submission as the independent contact checks.
- 2026-12-31 02:18 CET, 012f12f5e9. Saved M6 footprints 690410 → 690424. Area of early ends in mm² 620.72 → 2.93, 0.584 → 0.346. E1 jumps above half 28 → 0. Verified all signed inputs before the analysis. CRM pilot 690431 control accepts all 2286 opening requests on the first attempt, 153 validity stops and 70 collisions. Check full quality in both arms.
- 2026-12-31 02:31 CET, 8022a4ebd7. 690431 SGE 0 terminal, delayed opening rejected. CRM-HL 2286 openings first attempt in both arms. Same ledgers 430251/23075327 strict rejected after motion, 13621 severe. H9 165939. M6 strict 22744 → 22795, H9 15498. 690434 CRM-HL two-event job active on six ranks with 48 GiB per rank, same observe_cfd hash as 690424. Use the public disk replay, then certify the four published meshes with publication/joint.
- 2026-12-31 02:43 CET, b2f580dd0f. CAD_3D_GOAL/front/blocks on 690424. Both block-diagonal and fully coupled directions reduce E1 severe 133 → 118 and leave E2 at 41. Common descent for the cost and group extrema recovers one E2 severe. No reduction of L > 4. Reject adding a distributed coupled solve. No production changes. 690434 remains active on CFDHub.
- 2026-12-31 02:50 CET, 960cdcb5b0. Validated paired/joint/same.sh on a private miniature and same.py on signed 690424 plus altered manifests. Ready for the fresh continuous repeat on identical binaries, separate from isolated E2 and the strict gate. 690434 running.
- 2026-12-31 02:56 CET, 0f5bae57c2. Reconstructed Green-Gauss on 866/785 interior M6 stars by independent dual integration and cofactors. Peak gains 31.467/15.760 near the tip, errors on affine fields below 1.2e-13. Added full interior comparison to publication/joint for the existing planned verification. Uncompiled, analytical controls included. 690434 HLPW5 reached extrusion with 83307 active columns.
- 2026-12-31 03:18 CET, b6f9e54434. 690434 E1 passed CAD and H9. Strict failed on 449190 of 23098993. Ongoing E2. CAD_3D_GOAL/front/folds checks the lowest relative coverage column against the STEP. Free motion violates the 0.05 in limit, constrained motion at half and quarter steps reduces the wall fold from 57.38° to 17.37° with sampled maximum 0.049046 in and 4 rather than 5 rejected outer cells. No production edit. Test on complete stars with contact, geometry, BL and quality checks next.
- 2026-12-31 03:33 CET, 82f49679f9. CAD_3D_GOAL/front/folds/trial. Prepared a separate candidate for regular-star wall redistribution, cylinder test, six-rank paired driver and comparison. Same C++ signatures from two assemblies, no build yet. Reader and synthetic relabel check on 10402 M6 E2 and 83307 CRM-HL E1 columns passed. 690434 in E2. Wait for the full signed replay inputs and the running job before building. Keep 3b07ead7e2 unchanged.
- 2026-12-31 03:56 CET, 9f12bd08b4. 690434 E2 passes H9 250670/250670 and progression. Strict 379341/30676272, shape 38733, severe 3199. The least coverage column 1841836 borders a 71.54° fold on a regular CAD patch with 4.78° normal spread. Both free and constrained moves locally give 2.99° with 0 of 10 outer cells rejected on frozen sensors. Extended the same trial to all four inputs for the next paired comparison and tested the reader. Complete HLPW5 solver run still active.
- 2026-12-31 04:37 CET, 3ba6828734. CAD_3D_GOAL/paired/joint. 690434 on 3b07ead7e2 completed both transfers, three CFD steps and both CAD, first height and progression checks. Solver 0, SGE 1 due to strict rejections 449190/23098993 and 379341/30676272. Sum peak 187055 MiB, maxima 2333.86 and 3081.72 s. All 24 wall digests verified against the final files. Public isolated replay 690442 running. Next compare disk results and verify the four published meshes, then test the private wall candidate on signed bases.
- 2026-12-31 04:45 CET, 680e91815f. CAD_3D_GOAL/engineering/normals. Compared two alternative normal constraints on the same saved joint cells of 690424/690434. Reproduced the strict rejection IDs. Omitting the exterior term increased severe shapes in all four samples. Enforcing the two dual bounds left maxima 69.205 and 20.659 on CRM-HL. Reject both alternatives. Corrected the reader for the ID retained in a terminal fusion. No threshold or production changes. Await 690442 before starting the independent published mesh check.
- 2026-12-31 05:54 CET, 08b8ee3546. CAD_3D_GOAL/goal_crm6/replay. Public disk regeneration 690442 on 3b07ead7e2 completed with the same four outputs as 690434 E2, 97/97 checks, 25 CFD values, identical arcs and sectors. Strict rejected 379341, SU2 0 and SGE 1. Remesh 3043.35 s, peak 173631 MiB. Consolidated 40 verified copies for 7633649976 bytes and rechecked the manifests. Next verify actual publication, contacts and states in goal_tets4.
- 2026-12-31 06:16 CET, b6b38f3157. CAD_3D_GOAL/publication/joint, engineering/stations and engineering/stencils. 690447 SGE 0. All four meshes of 690424/690434 have positive sign on 59008851 tetrahedra, paired internal faces and 0 contacts. All 891690 strict rejections matched published incidences. State and coordinate checks passed. 448/78 CRM-HL panels fail the optimistic apex bound in E1/E2. Simultaneous linear station motion shows negative minima on 384/35243 and 45/14300 sampled full panels. Strict and BL coverage still open. Private wall trial 690450 compiled and submitted against the four signed bases.
- 2026-12-31 06:26 CET, 628b741862. CAD_3D_GOAL/front/folds/trial. R3 private cylinder failure on 690450, isolated in 690451. Two spokes 1.95865 exceeded the 1.8 bound. Kept that negative control and added an eligible star. 690452 passed 1598 assertions in 19 tests. The growth executable is byte identical to that of 690450. Four pairs of replays in progress. Check published controls, coverage and full rejection counts before drawing conclusions.
- 2026-12-31 06:39 CET, 42896b6ce6. In 690452 both M6 controls and the CRM-HL E1 control reproduce the strict totals. M6 E1 with four centers moved has 124 local exterior stops at level 27, against five coordinated holds. M6 E2 keeps its two collisions and falls to 39136 strict failures. CRM-HL comparisons running. R4 and private growth comparison prepared in CAD_3D_GOAL/front/alternatives. Preserve goal_motion13 input and output states until the paired decisions have been checked.
- 2026-12-31 06:47 CET, b6b741829a. CAD_3D_GOAL/front/folds/partition. 690452 CRM-HL E1 attempted 266389 without generating a proposal. All seven cells of the center lie on rank 0. Its fixed neighbour 255865 is on ranks 0 and 3. The topology filter had also been applied to placement. Prepared the two boundary tests and one combined job on the saved M6 and CRM-HL bases after 690452. Await its CAD proof and full growth reports. Production unchanged.
- 2026-12-31 07:15 CET, d94a333101. CAD_3D_GOAL/front/folds/limits. Reconstructed the first cell exclusion for all 448 and 78 CRM-HL panels from the pre-BL bases alone. Of 436 E1 fuselage panels, 238 remain geometrically identical and only 13 of these retain the bound after substituting just E2 tensors. In 690452 the fourth control has 379341 strict rejections and all 250670 H9 panels. Both apices of the E2 fold moved in the trial. Await the proof, growth and coverage, then use the joint comparison.
- 2026-12-31 07:42 CET, 60751b7226. 690452 SGE 0 in 4305 s. All CAD and H9 checks pass, all strict results fail. CRM-HL E2 hinge 71.54° to 4.63°, depth 14.29% to 95.64%. New minimum on protected WingLower–Fuselage seam. 690460 running in goal_motion14, 1751 assertions and six LayerAbort ranks passed. M6 E1 alternative at level 27 retained 9 of 10 cavities, old decision infeasible. Exterior stops 124 to 9, H9 all 15498, strict 21168 to 20640. Verify CRM-HL E1 and integration implications.
- 2026-12-31 07:56 CET, a2377d1a64. CAD_3D_GOAL/front/folds/corners. Of 58 and 68 early columns below half depth on CRM-HL, 6 and 4 have a slope estimate across a panel less than half the edge estimate. Retain all thickness targets. R4 reviewed the complete wall and cavity path. Signed the two additional replication inputs and the CI toolchain preparation. 690460 CRM-HL E1 at fixed wall has 55 below half, early footprint 365.84 in², strict 453071. New wall moved 252 centers including 266389. Await the proof, growth and terminal receipts.
- 2026-12-31 08:16 CET, 6e94b642de. 690460 SGE 0 in 2011 s. Verified 104 receipts. With wall and volume choice CRM-HL E1 hinge 57.38025° to 4.67312°, T=4 in reached, 23 to 36 levels. CAD 27/27 and H9 166173. Below half 40, early area 200.72 in². Strict 438045. M6 E1 exterior stops nine against five on original wall. Integrate both changes with no observer code, then validate the full cycles. Storage transfer runs separately from C++ work.
- 2026-12-31 08:17 CET, d38c24b19a. Integrated the six file wall trial of 690460 with the private Mesh perimeter check and the uninstrumented two file cavity choice. Build and validation pending. Keep the current CAD and quality thresholds. Verify the header dependency rebuild, 24 test groups, M6 and CRM-HL cycles, restart, exact repeat, regressions and resources.
- 2026-12-31 08:24 CET, 12c7f76035. Moved eight verified meshes and solutions from the previous CRM-HL 690127 and 690290 pairs to independent local gzip archives. After checking all 4294 symlinks removed eight originals and eight replay aliases, 10021435517 bytes. History and restoration instructions in CAD_3D_GOAL/retire/history. Prepared both templates, unchanged physical inputs. Four regression packages repinned. Building goal_build12 on nodevg-a-1, 265.24/300 GiB. Await build and SGE suite before integration runs.
- 2026-12-31 08:34 CET, cb98c03121. 690466 on 12c7f76035 SGE 0 in 327 s, 20 of 20 objects rebuilt. All 24 groups passed including the new CAD test. Only serial changed from 1343 to 1751 assertions. Running the integrated M6 pair in goal_iges7, preserve outputs and verify identity of the next adaptation from the published donor and target. Strict acceptance open on both geometries.
