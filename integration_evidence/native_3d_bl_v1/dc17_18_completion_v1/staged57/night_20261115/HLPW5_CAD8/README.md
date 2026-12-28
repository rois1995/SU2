# SU2 remeshing goal

[Stato, risultati e decisioni aperte in italiano](STATUS.md)

[User order](order.md) · [SHA256](order.sha256) · [Progress](../progress.md)

1. **Active, 3D.** Finish CAD remeshing on ONERA M6 and HLPW5 TC1. Keep the NativeMapped regression and the standing integration checks. Require the geometric, physical, quality and resource gates of each workflow. Check first heights, requested growth, transfer, continued CFD, two accepted events, and isolated restart against the continuous run. Record wall time, work, memory and reproducibility. A checkpoint replay covers only the stages it executes.
2. **Pending 3D acceptance.** Complete 2D adaptation end to end on a transonic NACA 0012 using its analytic geometry and on RAE2822 with geometry reconstructed from its point set. Use the same physical reference across cycles. Check geometry, validity, transfer, continued CFD and restart.
3. **Pending both acceptances.** Profile the full remeshing pipeline across the validated cases, then optimize measured bottlenecks. Compare equivalent workloads, CPU and wall time, memory, MPI distribution and scaling, mesh and solution quality and regression outcomes before and after each connected change.

## CFDHub, 3D starting point

The case directory is `/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc`. Keep the case inputs, CAD, solver provenance, reference snapshots, original failures, restart chain and current resumable checkpoint. Clean generated diagnostics and superseded run outputs only within the owned study after checking live jobs and preserving relevant evidence. Avoid links from writable outputs to earlier runs. Never rely on file age alone.

Source at takeover is `1a8dc00cc230`. Job 688889 used `run_cad8a_fix/config_aft_fix.cfg`, the original STEP in inches, and `prebl_ckpt_cad8.bin`. It reloaded a pre-BL base, with zero surface construction time in that job. The scheduler reports exit 1 after 1663 s. H9 passed on 394194 faces with height ratios 0.914634 to 1.079996. Columns reached 0/4/24/35/38 layers at min/p10/p50/p90/max. No adapted mesh was accepted. The wall has 404 triangles outside marker tolerance and 931 inverse samples outside tolerance. The sampled inverse maximum is 0.546673 in. Adding the reported deflection gives 1.650342 in. There are also 4501700 unresolved UV cells. The reported aggregate is not an independent proof of coverage.

## Source check and diagnostic scope

- The final STEP check operates on the published surface after parameter refresh. A violation or incomplete coverage rejects the event. The maximum stored point for M to S in the baseline is the triangle centroid even when a midpoint wins. Use the actual query point to reconstruct an edge star.
- The previous independent audit reported 403 failures. Reproduce the production 10+3 sample sequence including the local seed, global face search and trim-edge comparison. Record the winning witness without replacing the production decision. Test the split orientation on the full star before assigning any cause to MPI. The v1 sidecar stores connectivity and boundary labels, while the reader cuts a fresh Morton ordering. Original owner attribution requires a contemporaneous capture.
- Direct affine bindings use version 101. Check their treatment in local surface mobility, feature trace reconstruction, entity hints and restart. For multi-segment curves distinguish a chain coordinate from the native parameter on each edge. Exercise a real insertion after reload and a production ownership exchange. The preceding test only transports a test-specific MPI structure.
- Preserve the standing resource rules for the standing tests. The supplied CFDHub case is a separate diagnostic setup with its own 20-rank configuration. Its limits and actual usage must be reported separately. No production redesign or relaxation of tolerances is implied by these diagnostics.

## Reproduction

In an empty work directory under the case, run `python3 build_probe.py "$STUDY/build"` on the build node. It generates a temporary, instrumented translation unit from the pinned CAD source. It stops after the forward pass, without issuing a certificate. Submit `qsub -terse audit.sge` there once. Verify the job is terminal and all six rank outputs and totals are present before running `python3 stars.py . ../prebl_surface_cad8ab.csv ../prebl_ckpt_cad8.bin 404`. Retain the summary, sorted witnesses and per-edge results. The only synthetic operation is the midpoint insertion to test child signs using the exact rational values of the recorded double coordinates. CAD membership, contact, MPI and published mesh admissibility remain separate checks.

## Forward replay and exact split signs, 28 December

The instrumented forward pass at `1a8dc00cc230` reproduced 404 / 394194 violations with maximum 1.1897954012038439 in and zero failed projections. All 404 face coordinates matched the binary sidecar exactly. [Job 688898](receipt.log) ran on six ranks in 739 s. The scheduler reports 3.664 GB maximum virtual memory. The [first launch](688896.err) exited before running because the modules script was unavailable. The [launcher](audit.sge) now loads the linked MPI directly. The optional OpenIB plugin was unavailable on the single node. [Replay input and output hashes](replay.sha256) include the retained checkpoint and STEP. The diagnostic executable and rank fragments were removed after verifying their merged data.

| Sample class | Triangles outside tolerance | Over ten times tolerance |
|---|---:|---:|
| Vertex | 65 | 0 |
| Chord, vertices within tolerance | 330 | 33 |
| Interior only | 9 | 0 |

Of the 404, 221 are on Fuselage, 27 on WingLower, 61 on WingUpper and 95 on WingTip. The earlier independent audit counted 403 with eight interior cases and 94 on WingTip. The input did not include its individual witnesses to identify the original omission. The [full sample table](witness.csv) gives each winning query and its nearest CAD point. Sample 0 is the centroid, 1–3 are vertices, 4–6 edge midpoints and 7–12 other interior samples. The edge column gives the zero-based local index of the largest midpoint distance.

[Full stars](stars.csv) and [summary](stars.log) cover 238 distinct edges for which a midpoint wins. Of the 25 beyond ten times tolerance, 23 give a nonpositive child in the direct insertion experiment, including all 15 with a single surface apex. The positive exceptions are (551,813) and (591,857). Spot (323,368) has cells 1754962 and 4333740, apex 59758, opposite vertices 256078 and 1877576, minimum signed child six-volume −269.91275049 in³. Its incident normals are 124.35° apart and the alternate diagonal still gives 101.16°. Repartitioning alone cannot make that split valid. Replay the complete local connectivity before selecting any repair. A child sign test neither certifies a repair nor identifies what a rank tried before the snapshot.

## CAD-7C and CAD-8A wiring check before edits

Read the two projections, interval generation and ordering, subdivision, direct binding dispatch, trace reconstruction, collapse eligibility, shared MPI record serialization and reference I/O at 1a8dc00cc230. No change to public file formats, budgets, configuration, CAD tolerances, OCCT search, surface placement gates or mesh acceptance is needed. The direct association types are already serialized.

On the first trial with the original library the new post-decode test failed four assertions. Native edge 17 was recorded where the point is on segment 18. The two query paths have different units. The local feature proposal interprets a chain coordinate as segment number plus oriented fraction. Private insertion passed that coordinate to the first STEP edge as a native parameter. Use the already reviewed local conversion and interval/plane checks for both calls. A resolved mixed seam must still refuse an invalid proposal. Keep interval comparison on the common chain.

The plane trial reproduced the mapped-version exception at mobility, sampling and subsequent insertion. Version 101 survives decoding but the checks introduced for version 100 still let 101 enter mapped facet operations. Use the existing direct-binding predicate for mapped-only operations. Keep OCCT association checks specific to CAD. In the MPI test exercise the actual World record exchange instead of a test-only buffer. This checks transport but does not by itself exercise the complete directory migration.

The [first rerun](chain-after.log) fixed the segment and mapped-version exceptions. It exposed a remaining wiring error on the radial plane edge. Insertion still asked the cubic projector to project onto a purely affine support. The single correction shares the existing affine projection on direct interior splits and movement. Both split paths check that the incident faces belong to the same plane entity. The original authority, seam ownership, and orientation checks remain active. The [original failure](chain-before.log) and the [corrected trial](chain-final.log) use the real CRMHL STEP for a small mixed-role box aligned with the second edge of a chain. Additional assertions check both placement routes, the reversed face and the incompatible entity. No original assertion was dropped. The first serial process received very little CPU on logical CPU 0. Only its main thread was moved to CPU 21 within the launcher's allowance. Subsequent targeted tests ran with MPI binding disabled. The [Ninja build of the cavity test](patch-include-error.log) exposed three header paths outside the test include search path. Using the same relative includes as the adjacent tests fixed the build.

| Executed on CFDHub | Outcome |
|---|---|
| Reload, direct plane, placement, second-segment insert | 41 assertions passed, 1 case |
| Production World exchange, two ranks | [10 assertions on each rank](mpi-two.log) |
| NativeMapped including captured M6 projections, CAD7C, CAD8B and existing CAD8C | [2383 assertions passed, 33 cases](serial-cad.log) |
| CAD patch transactions | [740 assertions passed, 13 cases](patch-summary.log) |

[Reproduction commands](checks.sh) use the STEP environment variable and the configured Ninja objects. [Verified sources](verified.sha256) and [binaries](binaries.sha256) identify the checkpoint. These are targeted checks. Standing G1–G5, the shared-engine safeguards, an isolated restart compared with continuous event 2 and integrated CAD acceptance remain open.

## Topology of the retained pre-BL failures

Run `python3 -B supports.py ../prebl_ckpt_cad8.bin` from the directory with stars.csv and witness.csv. The v9 parameter payload matches all 203836 boundary vertices exactly. The [support table](supports.csv) reports version/dimension/feature, the presence of a protected trace, any surface apex, an existing opposite diagonal, and signed volumes for a bare two-tetrahedron flip. [Summary](supports.log).

- The 65 vertex winners come from just 59 nodes, all dimension 1, version 7 on the single original edge 4971. Its chain ends at 1473 and 1474. Their winning x-coordinates span 192.03935 through 196.99139 in. The multi-segment insertion test does not establish that this pre-BL edge is resolved.
- All eight severe midpoint edges on face 7 have no feature trace, interior apices and absent opposite diagonals. The simple diagonal change has positive child signs at (323,368) but still leaves the 101.16° normal jump. The same change on (368,256078) inverts a child. The shared fan must be evaluated as a connected cavity.
- Of the 15 severe midpoint edges whose nearest sample is on face 32, twelve touch a surface apex. Three are traced. These flags can overlap. A sheet flip is not valid evidence for a protected curve.

## M6 comparison protocol at ddf6c46c29

Use one job at a time in `$STUDY/cases/m6_cad8_ddf6c46c29_r6`. The inputs are from `m6_cad4_reg/run` with six workers in the private control. The CFDHub case uses NativeMapped and a 500000 nominal metric complexity, 20 iterations on the initial mesh and up to 500 on each adapted mesh. It exercises variable first heights, conservative transfer and the strip and re-extrusion path. It does not substitute for the no-BL reference G5 or an M6 CAD run.

1. Verify the input hashes before launching [the continuous job](m6.sge). Confirm a terminal SGE handle and solver exit, both accepted transfers, BL audits and history. Use [the checker](m6_check.py) with the repository's `TestCases/adaptation/capability/capcheck.py` and the local sidecar readers. Check the actual signed volumes, finite state, positive density and internal energy, and coordinate error within 1e-12. Preserve the restart chain. H9 alone gives no q, Jacobian or size verdict.
2. [Restart the final CFD state](m6_restart.sh) in a clean directory, with adaptation disabled and one further iteration. Require unchanged coordinates, finite positive state and a changed conservative field. This tests solver restart only.
3. For the event-2 comparison a normal launch starting with an extra CFD iteration changes the metric. The private [replay driver](replay_m6.py) starts after the cycle-1 solve, from the matching restart. It reads all six double-precision metric components and the wall Y+ field actually exported by CFlowOutput. Require identical input coordinates and conservative/turbulence fields (1e-12 for formatted mesh coordinates). Require every wall sample to be in the direct Y+ branch, since the VTK data alone do not prove the fallback Spalding inputs. Leave the configuration for adaptation and the following 500-iteration solve unchanged. Only the test translation unit is recompiled, in a temporary directory, using the existing release libraries. Check the source pin, hashes, base source and outcomes against the continuous second event. Keep this experiment distinct from an unmodified production restart.

## P1 checks and STEP coverage, source review at ddf6c46c29

Reviewed the production callers, tests and scope in the [review follow-up](../../../../../../CAD_3D_REVIEW_FOLLOWUP.md). The following are hypotheses to check with the pinned code. Discriminating tests are kept separate from release code.

- P1.1. The backend, entity distance and final sample check call ProjectLocal. A normal bypasses the cache. With a null normal, a wide radius may accept L0 on the hint face whereas the narrow radius may reach another valid foot on an adjacent face. The cache line stores the radius but the valid-result hit checks only the distance against the new radius. Compare both radii warm vs cold with the same UV seed and two valid faces. No change to OCCT tolerances, trimming or seam crossing is indicated.
- P1.4. ContainsEntityFace tests the reference centroid for trim. Its other projection onto the incident CAD face for a dim 0/1 endpoint currently tests valid and normal length but does not check trim. EvaluateFace and ProjectOnSpecificFace expose distinct valid and in_trim bits. A negative test using a binding that already fails admissibility does not exercise that branch.
- P1.6. ExtrudeAndStitchBLMultiLayer handles the absence of a local stop and retry exhaustion by switching off the remaining columns. It accepts if any earlier layer was built. RunLocalBL only checks the aggregate result and nonpositive volume count before proceeding with the stitch. Use the same input strip with two normal layers, a genuine physical one-layer thickness and a propagated volume conflict on the second layer. The algorithmic abort must be distinguishable from the physical stop before publishing the replacement.
- P0. The inverse CertifyHausdorff loop drops cells with an outside center at depth two regardless of the corners. A narrow uncovered extension of a planar trimmed face and a fully covered square provide controls independent of NURBS curvature and projection accuracy. A known missing point is a violation regardless of how many other samples pass.

### Executed controls and counterexamples

[Job 688918](m6-job.log) ran on six ranks in 1477 s. [Input hashes](m6-inputs.sha256), [stage excerpts](m6-stages.log), [binary and inputs](m6-source.sha256), [eight output hashes](m6-outputs.sha256), [post-run validation](m6-continuous.log). RANS ran 20 / 500 / 500 iterations, the requested caps. This is a continuation result, with no claim of residual convergence.

| M6 NativeMapped | First adaptation | Second adaptation |
|---|---:|---:|
| Points / tetrahedra | 345071 / 1970866 | 431169 / 2479376 |
| Lowest signed volume | 4.229e−16 | 1.597e−15 |
| Restart coordinate error | 0 | 0 |
| Minimum density / internal energy density | 0.54785 / 116793.2 | 0.43289 / 90645.4 |
| H9 faces / failed | 14329 / 0 | 19531 / 0 |
| Maximum layers | 39 | 39 |
| Native seconds, slowest rank | 131.826 | 168.555 |
| Native sum of process peaks, MiB | 7743.93 | 11837.29 |
| Minimum timer coverage | 99.857% | 99.808% |
| Conservative transfer seconds | 45.92 | 85.26 |

Largest change reported for the five conservative integrals was 3.517e−16, with a second-event change of 1.205e−10 for Nu_Tilde. Neither transfer had an inadmissible state after projection. Sum of the highest observed process peaks across all recorded stage boundaries was 14385.35 MiB. The scheduler reports virtual memory, a different quantity. No final q/J/size reference verdict is inferred from this BL configuration. The final state was copied to an isolated directory and reloaded by the original solver in [688949](m6-isolated.log). One further iteration in 46 s, identical coordinates, changed fields and positive density and internal energy. [Hashes](m6-restart.sha256). The first private event-2 comparison driver failed to compile because the test lookup omitted MESH_0. Corrected the two lookups before submission.

Diagnostics below used the same release library on CFDHub, a single process per test. They passed through the real production predicates.

- [Contour and cache](curve-results.log). Endpoints of the original chord map to edges 51 and 52, adjacent via B-Rep vertex 48. Faces are (5,11) and (5,10). No eligible single edge or per-face chain contains both. The 59 nodes on the mapped polyline therefore need a support spanning two incident wall faces. The validated conversion within one chain cannot resolve this case on its own.
- P1.1 failed for 217 of 223 selected two-valid-radius trials. First reproducer on edge 59 gives faces 7 and 6 cold, but 7 and 7 warm. This is an adversarial set near seams, not a population frequency.
- [P0 trimmed face](trim-before.log). The square control passed. A single additional face extension 32 mm long by 0.01 mm wide also passed despite a verified interior CAD point (63, 0.075, 0) 31 mm beyond the mesh at tolerance 0.05 mm. The measurement returned zero with zero exhausted cells. Run `bash curve_probe.sh trim_probe` with the study root exported as STUDY, from a private test directory. Code 1 is the failed regression.
- [P1.6](layer-before.log). A strip of 72 sheared prisms subdivided into 432 tets produced two valid control layers. Setting the thickness to one layer gave the expected physical stop. Limiting only the two upstream columns started a propagating inversion on layer 2. At retry 31 three bad cells remained, the algorithm killed 28 additional columns and returned success with one layer and 864 cells. Six assertions failed. This tests a real abort without lowering the retry limit.

## Reading used before the P1 and trim corrections

The source review above covers the projection callers, stitch, telemetry and inverse audit. Rechecked the direct-mapped entry and both hit branches, the two global abort sites and the pre-publication check in NativeRemeshRun.inc. The cache's stored max_dist is part of the actual query even on success. A physical column stop can produce a valid prefix. A global positivity retry failure must return before modifying the working mesh. Layer counts and the existing diagnostics stay available on failure. No new fields, tolerances, work limits, timer calls, file format or configuration changes are required.

The comment describing inverse coverage includes trim edges, but the code drops OUT-center cells at depth two without testing their boundaries. Use the STEP pcurves on the face for the required trim witnesses, including both occurrences on periodic seams. Prune fully exterior cells only if their UV box is disjoint from every trim box. An exterior sample cannot prove a violation. Preserve the existing depth cap and report unknown classification as incomplete. This implements the coverage check requested in the review. The separate problem of a whole-domain bound on curved cells and forward triangle interiors remains open.

The event-two comparison uses the original memory and disk paths. The current disk format writes no previous rank and the loader makes new boundary-weighted Morton cuts. Changes to their partition or format have no reviewed design in this order. The first different rank counts are diagnostic evidence only. No causal claim about every subsequent difference follows from them.

## Isolated M6 event two, six ranks, 688951

[Receipt](m6-replay.log) and [input and output hashes](m6-replay.sha256). The [test driver](replay_m6.py) starts at the saved metric boundary and skips the extra initial CFD iteration. It imports the six exported tensor entries and the wall Y+ values. All 7283 nonzero Y+ values were below 5 (maximum 2.914). The driver refuses values needing the Spalding inputs. [Launch](replay_m6.sh) from the parent directory retained the first adapted mesh, both sidecars and the restart. The 345071 owner coordinates and all six flow variables had exactly zero difference. Successful transfer and 500 further CFD iterations, with positive density and internal energy. The driver is for diagnosis only. A production restart with the complete original composed target still needs qualification.

| Matched checks | Continuous, memory | Isolated test, disk |
|---|---:|---:|
| Initial boundary faces, sum | 19166 | 19166 |
| First surface work input, rank 0 | 4204 | 3507 |
| Before BL, faces / vertices / traces | 25826 / 12915 / 754 | 25828 / 12916 / 755 |
| BL maximum layers, H9 failures / faces | 39, 0 / 19531 | 39, 0 / 19525 |
| H8 splits | 32722 | 16581 |
| Final points / cells | 431169 / 2479376 | 430239 / 2473202 |
| Lowest signed volume | 1.5975e−15 | 1.1426e−15 |
| CFD restart coordinate error | 0 | 0 |
| Native seconds | 168.555 | 163.669 |
| Minimum timer coverage | 99.808% | 99.842% |

The projection summaries agree at printed precision. Assignment differs before the first surface pass. The partition change is explained by ReadBLFreeBase, which re-sorts by Morton code without the original owner. The two paths are also subject to timing and ordering effects. Neither this run nor a matching summary isolates their relative effects. Canonicalizing by exact physical coordinates yields 12449 common pre-BL boundary points, 466 memory-only and 467 disk-only. On common points all binding dimensions and support IDs agree. Two coordinates in parameter space differ by at most 2.23e−16. Mesh, native_ref, native_bl_base and final CFD restart all differ. **Identity remains open**. This comparison on NativeMapped cannot establish CAD model reattachment for HLPW5.

The initial log parser counted a later input twice after two MPI outputs interleaved within one line. The final [check](m6_check.py) matches the header up to faces_in and requires the known 19166-face input. The first recheck imported the earlier script from the parent instead of the evidence folder. Fixed the Python path and verified all four output digests before comparison. Four duplicates in replay/ matched the parent byte for byte and were removed after exit. Size fell from 685440 to 494798 KiB. Retain the distinct outputs.

## Corrections on the captured controls

Use [p1.sh](p1.sh) inside the study verification folder with [source digests](p1-sources.sha256). [Binary hashes](p1-binaries.sha256). The new Catch2 cases exercise two different successful cache radii and distinguish retry exhaustion at layer two from a legitimate one-layer output. [Serial](p1-1.log) passed 477 assertions, [two ranks](p1-2.log) passed 261 each. The unchanged 32-attempt abort now rejects the transaction and leaves the input volume in place. The normal two-layer and one-layer thickness controls pass.

Run `bash curve_probe.sh trim_probe` and `bash curve_probe.sh curve_probe` sequentially in the same folder. The [live CRMHL sweep](curve-after.log) gives zero cache-order differences in the same 223 dual-success probes (previously 217). This checks a selected set of seams. The [trim checks](trim-final.log) give the following three outcomes.

| STEP case | Measured maximum (mm) | Exceedances | Unresolved cells | Verdict |
|---|---:|---:|---:|---|
| Fully covered square | 0 | 0 | 0 | Passed |
| Uncovered thin extension | 32 | 7 | 1535 | Violated |
| Extension restored | 0 | 0 | 1023 | Incomplete |

The restored extension is a deliberate guard against reporting OUT points as violations. Its depth limit is still exhausted on the narrow boundary. No proof of the whole trimmed surface or guarantee on CAD curvature follows from these controls. The 688889 figures and M6 runs above predate this change. Their timing and verdicts are historical evidence.

[Wider checks](p1-wider.log) with that same test executable passed 53 cases / 10204 assertions serial and 11 cases / 4375 assertions on each of two ranks. The serial selection included all 13 cavity test cases. The MPI selection exercised the world exchange and BL tests. These are focused regressions. The shared-engine matrix, G1–G5, complete STEP workflows and restart identity have not been accepted.

## P1.4 source check, 0160a42bd7

ContainsEntityFace is used during creation, rebind, local validation, moves and post-BL refresh. For a curve endpoint the current centroid and the reference centroid are projected on the same assigned wall face. ProjectOnSpecificFace records a finite projection independently of the trim state. Only the reference centroid required in_trim. This contradicts the prescribed trimmed-domain check. The fallback can only use normals from inside or on the prescribed face. Affine planes keep their own orientation check. The reference sign, CAD incidence, tolerances, no-CAD path and file layout stay unchanged.

[First difference](orientation-failure.log) on edge 69 of CRMHL between faces 6 and 16. The test puts a triangle perpendicular to the reference so only the signed CAD test can establish its orientation. All three curve projections meet the tolerance. The centroid lies either just inside face 6 or just outside it on the side of face 16. One of four winding decisions was wrong, the exterior projection was accepted on face 6. The earlier opposite-winding test did not discriminate this branch.

Requiring `pr.in_trim` at the single override shared by all these callers passes the [winding and persistence selection](orientation-1.log), 370 assertions in four cases ([CADTrimOrientation],[CAD8C],[CAD7C]), and [two ranks](orientation-2.log), 33 per rank ([CADTrimOrientation],[CAD8C_MPI]). [Changed sources](orientation.sha256) relative to 0160a42bd7 and [rebuilt binaries](orientation-binaries.sha256). The new test uses three distinct points bound within 0.005 in to the same edge. Both orderings on the exterior side now fail and the permitted orientation on the interior passes.

## HLPW5 support at the saved boundary

[Build](support_build.py), [read-only diagnostic](support_check.inc), [scheduler script](support.sge). The independent step starts from the 688889 case config using two workers to respect the concurrent process budget. It runs the original solver import and the pre-BL loader, followed by BeginLocalSurface on the restored reference, entity checks, and probes of the 404 recorded triangles. Each trial calls Place without Accept. The diagnostic forces an exit before the BL stage and prohibits falling back to a new surface adaptation. The scheduler script records the solver status separately from the evidence checks. It does not publish an adapted mesh. Repartitioning must not be interpreted as the original ownership. Query IDs refer to the full 688889 checkpoint. An input or restore mismatch invalidates a comparison.

[688960 failed to restore](support-receipt.log) before any sample. Neither a support audit nor an event. Solver rejected a point in BoundaryParameterState construction, upstream of ContainsEntityFace. The original 20-rank run and the new two-rank run agree on both canonical CAD digests (0xc92de09711c7ae92, 0x60fe01681b3ae6af). ReadBLFreeBase v1 brings a parameter payload to the current mapped reference and uses its facet IDs directly. There is no source facet ID remap at this call. To distinguish an incompatible reference from broken bindings the private --diagnose build replaces only the exception text after the unchanged rejecting predicate, and counts matching sorted original triples. It never uses an alternative support for the load. The original support_build.py is at e7de01d971.

## P0.4 domain and bounds, source check before edits at e7de01d971

[Two failing STEP fixtures](domain-initial.log) and [input generator](domain_probe.cpp). The 64 mm square with a 0.4 mm square hole has a verifiable mesh point 0.2 mm from the nearest trimmed edge. The two planar faces are 3 mm apart and one corner is 7 mm from the only active square. Both erroneously passed at 0.05 mm. The same disconnected mesh with both supports active should pass.

Reading used from CAD_3D_REVIEW_FOLLOWUP.md P0.4 and CAD_3D_HLPW5_NEXT_PROMPT.md section on coverage. The declared domain must apply in both directions. The original CertifyHausdorff uses active_cad_faces only in S to M. The M to S search can hit inactive faces via its local seed (including seam traversal), global AABB search or edge fallback. The inverse uses a two-diagonal midpoint estimate which is not a bound for general curved patches. The forward ten plus three samples can establish point witnesses but cannot alone justify a pass. An unsupported bound means Incomplete unless there is a verified violation.

The production pre-BL diagnostic and final surface validation in NativeRemeshRun.inc supply the domain. The former extracts BL walls only. The latter uses the refreshed boundary. Their expected support lists still need a separate check against physical geometry when an entire CAD face is missing from the associations. The CAD7E order test, synthetic control and external witness probe exercise this same method. Public projection semantics outside the certificate, ABI, payloads, geometry tolerances and limits stay fixed.

Additional print-only mismatch. WorstSample::p always held the centroid even when the recorded forward distance was attained at another point. Carry the winning sample index and emit the same query point that produced the recorded distance. Keep the samples and thresholds. The reported sum of deflection and sampled inverse maximum is an estimate. Label it as such. Apply the existing ball and convex conditions with a single planar straight-sided convex trim or whole-cell enclosure. The installed OCCT 7.8.1 BndLib_AddSurface.hxx specifies exact elementary or pole-based boxes for the listed surface types. Exclude its approximation fallback. Where a bound cannot be shown, keep the diagnostics and return Incomplete unless already Violated. No UV prototype or D2 multiplier in the decision.

## Checkpoint compatibility across worker counts

The [688962 diagnostic](diagnose-receipt.log) completed in 459 s with 2 ranks. The solver returned 1 and the diagnostic harness returned 0 for finding the original rejection. Point 220760 has a legacy mapped binding (version 7, dimension 2). Facet 42334 now names triangle (24180,23382,23160) on marker 3. Its point error is 1141.9252274817459 in vs 6.5e-9 allowed. Evaluating the same two chart coordinates for diagnosis only gives one compatible facet in the rebuilt authority, 26302 on marker 1 with (1982,512,0). Of 33401 surface triples matching an original triangle by vertex IDs, all 33401 carry a different facet ID. No alternative binding was installed. Support queries executed 0/404.

Source check. CNativeImport3D.cpp assigns new f.id from ExscanSum(bindings.size()) plus the rank-local index when no initial reference exists. The optional pre-BL reader applies the disk bindings to that reference. A canonical association digest does not change these local numbers. A saved pre-BL v1 file alone cannot justify cross-partition replay. This differs from a solver restart with the original .native_ref loaded before import. NativeRemeshRun.inc attempts that first and can retain the original numbering. No evidence that this same failure occurs on the latter path. Preserve the refusal and the prior pre-BL snapshot. Do not select supports by a positional guess. Original configuration with the matching authority is still needed for a comparable replay.

## P0.4 results on the linked 74005dac14d3 solver build

The [before](before-coverage.log) and [after](after-coverage.log) controls used the same generated [STEP geometries](domain_probe.cpp). Full unfiltered public projection calls retain their behavior. The certificate now restricts seeds and lower-bound searches to the active set plus its incident edges. Forward witnesses retain their actual location. An invalid support ID returns Incomplete. Unproven counts are distinct from witnessed violations and from exhausted subdivision.

| Test at 0.05 mm | Previous | Current |
| --- | --- | --- |
| Mesh across 0.4 mm square hole in plane | Passed | Incomplete, no false witness |
| Mesh includes second square outside active domain | Passed | Violated, both triangles, maximum 7 mm at x = 71 |
| Both complete planes active | Passed | Passed |
| 0.2 mm B-spline peak missed by all probes | Passed | No pass, no failed projection |
| Plane with missing 0.01 mm wide extension | Violated | Violated, 7 points, 32 mm |
| Same extension restored | Incomplete | Incomplete, zero failed samples, 1023 exhausted cells |

[Serial](domain-1.log) 510 assertions in 7 cases, [MPI-2](domain-2.log) 152 and 139 in 4 cases including the subset communicator. [Thin strip rerun](trim-coverage.log). [Build and launch](domain.sh), [inputs](domain.sha256) and [binaries](domain-binaries.sha256). The forward ball test and whole-patch box enclosures are sufficient conditions. Large curved elements can remain unproven even with zero failed samples. No claim that HLPW5 passes. The old s2m_upper_bound log label changes to s2m_sample_plus_deflection to avoid treating an estimate as a proof.

[Cleanup manifest](retired-files.log). After terminal handles, removed 222331 KiB of retired HLPW5 probe executables, reproducible STEP fixtures and matching 688962 duplicates, plus 69555 KiB of isolated M6 replay executable and derived metric input. The original metric field export, reconstruction script, both distinct M6 meshes, checkpoints and evidence remain. BeeGFS user quota after this step 271.74 GiB of 300, of which study cases account for 3530 MiB.

## P1.2 original-reference control at 6c728755ac

The 20-to-2 pre-BL diagnosis cannot test the isolated native_ref path. To isolate the latter, capture the complete prepared reference, then repeat the same preparation from disk in a fresh process. Both use the same HLPW5 initial mesh, symmetry input, marker list and two ranks. The diagnostic stops immediately after PrepareMobility, before adapting the mesh. Record native_ref bytes, live boundary identities and chart data, StateSurfaceGeometry::Dimension, original facet to STEP maps, and both vertex support tables. Check each table independently, including missing or extra entries. An exact native_ref byte comparison alone cannot establish equal runtime CAD attachments.

Source check. CNativeRemesher3D::PrepareReference and NativeRemeshRun.inc restore through AttachCADToExistingReference. The .native_ref reader restores the authority and mapped parameters. It does not serialize the cached topology. PromoteCADReference performs local scale checks, same-marker topological reassignment, incident-trim checks and canonical deterministic tie breaking. Reload uses only a global centroid projection and fixed distances of 0.001 and 0.05 for every unbound point. Rebind remaps live IDs only. Immutable support is keyed by original vertex feature, while live node numbers can change. Direct CAD bindings carry the persistent dimension, feature and coordinates. A direct affine point must remain on its chart. The reviewed P1.2 requirement concerns the same local tests, including around trailing edges. Do not change admissibility, parameter versions or mesh inputs. A reload cannot introduce a collective on ranks that do not participate.

[688963 initial capture](authority-first.log) wrote initial.csv and SU2 native reference version 9 but exited 1 after the fixture checked the wrong count. The earlier 84778 was a witness count, while the actual input has 85104 facets, including 766 farfield and 7074 symmetry. The full import map includes negative placeholders for non-CAD facets. Only its 77264 positive or zero supports on wall markers should count. Count 42509 is a vertex/face pair statistic. There are 42554 distinct boundary points. Cross-checked the native_ref header, all six marker totals, the recorded setup, 38764 original and live associations and the two hashes. Retained the original failure. The harness now checks all these counts, including the comparison helper's point count, without changing production. Resume the second half from this capture, then rerun the paired check for any candidate correction.

[688964](authority-input-mismatch.log) correctly refused to snap a raw surface underneath the persisted authority. [Matched mesh preparation](matched-mesh.log) changes only the 187 symmetry Y coordinates to the values in the reference. The first helper assumed exact zero at every accepted control. Two residuals already satisfy the plane tolerance and reach 2.0384752e-13. The corrected helper preserves them. All original inputs are unchanged.

[688965](auth-before-receipt.log) completed the paired input check with zero coordinate changes and an identical native_ref round trip. [The independent comparator failed](auth-before.log) on two WingUpper assignments, first facet 50803 changing from face 24 to face 31. Vertex 616 changed from curve 70 to face 16. Both live and original tables acquired 3790 extra associations, including 3694 face associations. The 42554 boundary parameter records and dimensions were unchanged. This isolates a change of CAD authority even before an edit. Acceptance for this control requires identical nonnegative face maps, live and original supports and parameters, live mobility dimensions, and identical native_ref bytes.

Candidate after 6c728755ac. Extracted the existing STEP association into a shared routine. Promotion keeps sharded work, initial parameters and the same cubic construction. Reload runs association on the immutable facets locally, then maps the original support of a retained vertex to its live id, using the explicit binding for direct STEP points. It ignores direct affine and other points without an original vertex binding. Reattachment continues to count only mapped faces in its log. No disk change. The [build and test script](restart.sh) checked [sources](restart.sha256) and linked [executables](restart-binaries.sha256). [Serial](restart-1.log) 35 cases, 1927 assertions. [Two ranks](restart-2.log) 2 cases and 33 assertions each. The two-launch diagnostic 688966 uses this library with the private observer in [PrepareReference](authority_check.inc). The supplied mesh is the symmetry-adopted copy at both launches. Compare the first launch to 688963 as well as to its own disk read. An intentional stop after capture returns 1 for each solver. [SGE script](authority.sge) verifies this exact reason.

[688966](auth-after-receipt.log) completed in 944 s with [two sequential preparations](auth-timing.log) at two ranks. The initial result still matches 688963 in both table and file bytes. [Independent comparison](auth-after.log) and [round-trip hashes](auth-after.sha256) match for all 77264 wall facets, 42554 live parameter records including mobility, 38764 live supports and 38764 original supports. Zero missing, extra or changed entries. The fresh step took 378 s and the reloaded step 565 s, compared to 167 s for the earlier reader that reconstructed different attachments. Node load changed between jobs. The new reader runs original association on every reader rank, which is a measurable cost to retain for the efficiency sweep. No comparison of adapted HLPW5 event two is implied.

The permanent CAD8C regression now reloads the STEP through the public reattachment function, checks the curve after renumbering and verifies that a marker excluded despite touching a STEP curve has no artificial attachment. [Results](restart-focused.log) on [updated test code](restart-test.sha256) include 94 serial assertions in two cases and 10 MPI exchange assertions per rank on two ranks. The solver stayed at `2e245426ddb7`.

## Published domain, separate no-BL check

R4 reading for P0.3 and P0.4. NativeRemeshRun.inc::AdaptWorker calls RunLocalBL only with local core, local surface, physical layers and no construction. With no layers it calls ApplyMetric, which moves the result of AdaptMetricHandover into mesh.working. The two calls to CertifyHausdorff in this file are both inside RunLocalBL. The pre-BL call is diagnostic. The other reads working after refresh, gathers the non-excluded physical triangles and uses the active face assignments and worker communicator. The no-BL route currently reaches neither. The written requirement covers every published CAD surface, including walls without BL, independently of diagnostics. Check both models with the same mesh and parameters, the production solver and no instrumentation. A conformal case must remain admissible. A verified missing strip must prevent publication, including under a worker subset. A missing wall support must stay visible. A marker explicitly excluded by the configuration does not enter the audit.

The control uses TestCases/adaptation/capability meshgen.bump3d with zero bump height and its Euler config. Both channel cases have 1152 positive tetrahedra, 325 points, four plane walls, two open ends, no BL. The first STEP ends at x=1.5. The second continues the same walls up to x=1.52. The test asks whether the last 0.02 mm can be missing at the original 0.005 mm tolerance. The end caps are outside the four wall supports. Confirm the final mesh extent independently. The 5 initial and 2 requested following solution iterations exercise execution only. This control is separate from the standing no-BL workflow.

[Standard engine pilot](channel-before.log) and [local surface pilot](channel-local.log) at 691d3a3a57 each exhausted the default proposal budget before publication. The two STEP files gave the same first failing feature in each mode (2:18159837 and 1:42 respectively). Neither was promoted. The absence of a log line alone cannot establish acceptance of an invalid geometry. CSinglezoneDriver.cpp prepares the reference up front for the BL paths. CNativeImport3D.cpp creates an initial planar reference. NativeRemeshRun.inc::Import sees the file and calls PromoteReference, whose construction guard prevents the actual promotion on the two paths under test. The original sensor-driven pilots stay failed. An independent near-uniform input isolates the publication gate without requiring the same large mesh changes. The first attempt to check an old binary with sha256sum --ignore-missing failed on the node's older coreutils and stopped before the solver. Subsequent launchers verify the specific solver row instead.

[Cleanup](retired-restart.log) after the restart checks removed 340672 KiB. Kept the original reference in authority and both distinct generations of the support tables. Round-trip and fresh copies were compared byte by byte before deletion. The paired test uses its recorded inputs to regenerate these.

R4 reading used. The existing Import call explicitly requests promotion when a file is configured. Make that request effective even if the driver did not create a BL construction callback. Preserve early symmetry fitting. Reuse the published-surface check at the metric handover for the no-BL path. Keep the existing BL check after refresh. Incomplete certification still blocks publication. No extra decisions or worker calls for the no-CAD path. The earlier guard restricted this to construction although the driver calls PrepareReference up front only for layers. Admission uses worker error election before gathering and certification, the same tolerances and the same measures. Initial non-excluded wall markers are the coverage reference. The inverse audit should see the STEP faces of those walls. A missing wall in the mapping or output is incomplete.

For the additional control the same equispaced grid has cell edges 0.25 to sqrt(3)/4 mm. The independent target prescribes a near-uniform field with spacing 0.32–0.33 mm, nominal complexity 90 in a volume of 3 cubic mm. These inputs keep the straight channel close to the target, which isolates whether CAD is consulted at all. No changes to the earlier pilots, proposal/admission limits, quality bounds, or geometry tolerance.

[Forward check on active STEP supports](active-receipt.log), CFDHub job 688967 at 691d3a3a57, six ranks, 680 s. The same exported 394194 triangles and the 27 wall supports of the paired initial reference give 405 sampled violations (331 chords, 65 vertex, 9 interior) and 317054 triangles without a proof. No failed projections. All 404 prior witnesses still fail. Triangle 68 on marker 0 now has a distance of 0.3357867 in to the active geometry at sample 6. The 33 triangles above ten tolerances and the maximum 1.1897954 in remain. See [difference](active-diff.log), [winners](active-witness.csv) and [incident cells](active-stars.csv). This checks the forward direction alone. The older 931 inverse violations are from job 688889 under the earlier code. Do not combine the two into a fresh bidirectional verdict.

[No-layer baseline](channel-baseline-check.log) at 691d3a3a57. SU2_CFD exited successfully and published 305 vertices and 1105 tetrahedra on both channel STEP inputs. The largest exported x is 1.5 mm. Even the convex hull of that output misses the extension by 0.02 mm, four times the requested error. The model was never promoted. Both runs wrote the first adapted restart, mesh and native reference. A successful solver exit alone did not catch the omission.


[First publication test](channel-gate.log) with [source digests](publish.sha256). 37 serial cases, 2055 checks and two-rank 4 cases with 152 and 139 checks passed. Both STEP models were promoted on import, including all 384 wall facets. The extended control is correctly rejected with 148 inverse witnesses, max 0.02 mm. The exact channel is also rejected, as incomplete. Four faces are covered, no sampled violations or inverse uncertainties, 92 unproven mesh triangles. Neither rejected result is an accepted mesh.

R5 diagnosis. CertifyHausdorff breaks ties between adjacent planar faces by face id. A vertex at the common edge can therefore name a different nearest face than its two neighbors. The implementation recognized the required common convex support only if the three returned ids were identical. A shared vertex belongs to both. Test the same sufficient condition by projecting all three vertices on the active convex support of the centroid when the ids differ. Apply the same in-trim check and per-triangle tolerance to each, with no change to measured nearest distances, holes, curved supports, inverse proof or coverage failures. Convex combinations of the three witnesses remain in that face and have error at most the largest of the three distances.

[Scope of the saved stars](scope.csv). With [these inputs](scope.sha256), 716 of 721 common boundary triples have the same facet id. The other five disagree. No old CAD support labels were transferred. The star of the apex for edge (323,368) has 178 incident tets. An upper bound for the connected set with one physical face through that apex is 43. This ignores MPI ownership and face restrictions. A count of 43 does not establish that the patch was available at run time.

## Published STEP domain, no layers

At [the corrected source](plane.sha256) and [solver](plane-binaries.sha256), a conforming channel reaches conservative transfer, writes its mesh, reference and restart, and continues. The known strip is refused before publication. All four walls are active. Open ends are excluded. Both verdicts cover the same 0.005 mm tolerance. The smallest exported signed volume is 0.0026041666666666665 mm³. The output validation independently checks the exact coordinates in the compact restart, positive density and finite points. The flow run is short and does not establish convergence.

| CFD ranks | Workers | Performance report | Published vertices / tetrahedra | Extended STEP |
|---|---|---|---|---|
| 1 | 1 | off | [205 / 697](channel-plane-check.log) | [148 violations](channel-plane.log) |
| 2 | 1 | on | [207 / 703](channel-subset-check.log) | [148 violations](channel-subset.log) |
| 2 | 2 | on | [206 / 703](channel-both-check.log) | [148 violations](channel-both.log) |
| 2 | 1 | off | [207 / 703](channel-quiet-check.log) | [148 violations](channel-quiet.log) |

On the same rank layout the [three files](channel-digests.log) match byte for byte with or without the performance report. At different worker counts the adapted meshes differ. The verdicts and the set of four supported faces agree. In both verbose runs the conforming forward maximum is below 7.08e-13 mm, both directions have zero unknowns and the extension has measured error 0.02 mm. No files for the rejected first event. The [trim and domain probes](plane-controls.log) still refuse the two hidden defects, refuse the extra inactive wall at 7 mm, and pass the full two-square control. The recovered thin extension remains incomplete with 1023 exhausted cells.

Repeat in a new study subdirectory containing channel.sh, channel.py, channel_step.cpp and channel_check.py plus meshgen.py, capcheck.py, common.cfg and bump3d_euler.cfg from TestCases/adaptation/capability. Export STUDY and run `bash channel.sh subset uniform 2 1 YES`, then `python3 -B channel_check.py subset`. Use a new directory name for each row and choose CFD ranks, workers and timing report from the table. The first serial tests used [the original single-rank launcher](channel-pilot.sh) with the default performance setting. Keep the two high-complexity pilot failures distinct. These controls do not establish the curved HLPW5 workflow.

[Focused regressions, serial](plane-1.log) and [two ranks](plane-2.log) use the same release library, planecheck and CRMHL file in plane-binaries.sha256, filters `[P0],[CAD7E]`. Both cases passed with 119 assertions in serial, 119 and 106 respectively on the two ranks. Following completion, [39,642 KiB retired](retired-plane.log) with no running verification handle. This includes raw witness fragments after aggregation and verified duplicate output copies. The archived [inputs](active-inputs.sha256) and [outputs](active-outputs.sha256) of 688967 refer to the unprefixed CSV names inside the active test directory. Both digests match the archived active- prefixed files.

## Remaining chords after the final surface pass

Source check for the next private diagnostic at 16b4b99db6. CAD_3D_HLPW5_NEXT_PROMPT.md, sections 4 and 5, require a discriminating experiment on complete incident cells. A full workflow retry cannot isolate why the initial large error survives with the existing operators. The production mono-apex step only accepts incident cells with one physical face, an interior nonborder apex and a common CAD support. Its region is restricted by features and the initial cell limit. The second stage considers the complete edge star. With 7 of the 8 extreme face-7 midpoint edges sharing an interior apex within each edge pair, test whether the same operator can still act at the saved final state. Select by vertex support and current coordinates, require in-trim projections and constrain outside edges. Compare the input and two successive calls, checking actual edge survival, local distances, partition-cut flags, signed volumes, folded surface angles and contact diagnostics. This is a local single-owner experiment. It cannot reproduce the original MPI cut, qualify remote contacts, prove coverage or publish an adapted mesh.

[Extraction](aft_cells.py) reads the BL-free base and the paired original V rows. For each severe face-7 midpoint, keep the full stars of all vertices incident to either surface apex. The [crop](aft-cells.log) contains 2692 tetrahedra, 1043 vertices and four target apices. All eight edges are free of feature traces and have both incident faces in the strict support. There are 96 faces with a target apex on five facet IDs. Including all triangles on those IDs gives the 228-face measured set. Freeze the other edges and trace chains. Preserve all original sensors. These figures are local to the crop.

[Replay adapter](aft_patch.cpp) calls the linked Mesh::CADPatchWork with or without Mesh::SurfaceDistance. The selective variant uses the error cutoff, the per-pass candidate cache, and the local reevaluation of modified vertices. The adapter projects on the single trimmed STEP support. This excludes migration between supports, the full parameter journal, solver sweeps, other bodies and the original ownership. CAD and cell measurements use the actual STEP coordinates and tensors. Tri13Pt takes the maximum of all 13 points on face 7 and does not issue a continuous Hausdorff certificate. Maximum angle is the angle between neighboring oriented normals on measured facets. The excess is the sum of area times max(0, sampled distance / 0.05 − 1). The checks require Mesh::Check, positive signed orientations, unchanged surrounding faces and protected edges. The local contact index is enabled.

| Same saved cells, two successive calls | Active triangles | Outside 0.05 in | Max in | Excess | Max angle | >90 deg | Mono + multi operator seconds |
|---|---:|---:|---:|---:|---:|---:|---:|
| Initial | 228 | 32 | 1.18980 | 1439.38 | 124.35 | 4 | – |
| [Linked operators](aft-trial3.log), direct | 228 | 13 | 0.54925 | 145.41 | 95.74 | 1 | 0.457 |
| Linked operators, selective | 264 | 12 | 0.54925 | 144.53 | 95.54 | 2 | 0.440 |
| [Private paired link](aft-paired.log), direct | 254 | 10 | 0.25653 | 40.82 | 80.84 | 0 | 0.600 |
| Private paired link, selective | 272 | 9 | 0.25653 | 45.26 | 65.66 | 0 | 0.471 |

Times sum the printed operator rows, excluding driver setup, ordinary splits and independent evaluation. With existing operators, 7/8 severe edges disappear in both variants. Edge (323,368) has length 4.632 in the saved metric and no cut endpoint here. The remaining edge (261510,1552598) has metric length 1.669. Its incident volume consists of six cells. The first joint refusal for it in the selective and direct runs is NoExistingReconn. Repeating with a fresh memo did not remove the defect.

[Rational volume check](aft-link.log) from [link_check.py](link_check.py). All five existing interior choices fail visibility. Apply the paired-tet connectivity of CNativeLocalCore3DChanges.cpp::RemoveEdgePlan to the seven-vertex open rim closed by the new CAD edge. This production method currently requires a closed interior ring. Of the 42 possible triangulations, 37 invert a tetrahedron. Five satisfy orientation, surface incidence, exact sum of volumes, no existing exterior diagonal and the unchanged ratio floor. The first gives 10 cells with minimum ratio 0.0040800. [Its fixed input](link.dat) is used only in a private executable. [Linker script](link_trial.py) inserts [the fixture](link_trial.inc) into a private copy of the translation unit at the failed cone search. This tests that exact proposal through the same downstream transaction, including strict interface, positivity, memory, contact and geometric rejection. Neither the solver nor the release library has a new fallback. No global capability or all-input coverage follows. The remaining 0.25653 in is still 5.13 times tolerance.

First fixture attempt stopped at OffSurface called by Copy because the adapter had not implemented Samples. The earlier opposite winding convention also reported 228 low signed normals. Replaced that convention with the initial 64-vote production rule (64 positive here), supplied all four samples and reset the memo per pass. Use [the input hashes](aft-inputs.sha256) and [build digests](link.sha256). In the study subfolder run `python3 -B aft_cells.py`, then `bash curve_probe.sh aft_patch`. For the private candidate use `python3 -B link_check.py`, then `python3 -B link_trial.py` and `./link_trial "$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"` with the study MPI and OCCT paths. Use the same binary for the two selection modes. Absolute timing comparisons with the 20-rank event would be misleading.

### Ownership on the captured aft cavity

Partition the same 2692 cells by centroid at x=2203.38106 through the largest witness, with 405 cells initially on rank zero. Compare [release operators](aft-m2.log) and two runs of [the private test](aft-paired-j1.log) [on the same binary](aft-paired-j2.log). Counts are for the observed interior triangles after two passes on this crop.

| Ownership before the two passes | Cell moves | Complete on rank zero | Release outside / max in | Private outside / max in | Private largest normal jump / count above 90° |
| --- | ---: | ---: | ---: | ---: | ---: |
| Prescribed cut | 0 | 36/456 | 23 / 1.18980 | 23 / 1.18980 | 124.35° / 3 |
| Two FocusBorders calls | 1676 | 437/456 | 13 / 0.54925 | 13 / 0.54925 | 97.91° / 2 |
| Endpoints and four apices | 420 | 456/456 | 12 / 0.54925 | 12 / 0.54925 | 95.74° / 2 |
| Include incident interior vertices | 526 | 580/580 | 12 / 0.54925 | 12 / 0.25653 | 113.21° / 1 |
| Include opposite surface vertices too | 528 | 582/582 | 12 / 0.54925 | 8 / 0.25653 | 68.51° / 0 |

With the endpoint and apex selection, 204597, 1669558 and 3970801 are interior vertices still shared across the partition. RunCADMultiApexReconnection protects these cells. The private test first reaches the six-cell candidate with the fourth selection. The fifth also removes 1564758 from the shared surface. The two private runs match on all 130 PARTITION (excluding shift_time), DEPENDENCIES, STATE, POST, GUIDE and LINK_OUTCOME rows. The fixture checks the incoming cells, assembled positive volumes and VerifyPassContact. This is a repeatability check on measurements only. The best observed error remains above 0.05 in.

Run `AFT_RANKS=2 bash curve_probe.sh aft_patch` and use the same private build steps as above with two MPI processes. [aft_mpi.inc](aft_mpi.inc) has the complete input on each rank to preselect stars. The selected ShiftBorders costs exclude distributed discovery and agreement. The cut is prescribed because v1 has no owner table. The artificial crop faces used for the FocusBorders meeting are removed before editing. The solver still uses its existing guards and scheduling. Any production extension needs a proof of complete disjoint ownership, a bounded exchange and unchanged validation on the full boundary. [Build hashes](link-mpi2.sha256) and [cleanup receipt](retired-link.log) cover the retired executables and duplicate inputs. The original captured state remains available.

### Swept contact on the replicated reference (P0.2)

[Source before the change](contact_before.py) compiled in a one-worker reservation on pc-rausa. Both review cases already registered contact. [Two other counterexamples](contact-before.log) missed an actual intersection, one after cutting 1e-9 from long incident edges and one from falsely equating a distinct point within 1e-11 to the origin. No new incidence has been inferred for HLPW5 from these cases.

The outward split keeps its exact local cell check and test against the original reference outside the two replaced supports. Only a mapped original vertex with unchanged coordinates can share a simplex. Clip each triangle edge with the existing closed or positive-length segment predicate. When every edge is clear outside the shared simplex, an additional contact must include a plane-section vertex strictly inside the triangle. Test all tetrahedron edges with endpoints on different sides or one on the plane using Orientation. Keeping a weak owner on the grid prevents reuse on a different immutable authority at a recycled address. The original grid cannot observe a simultaneous change on another rank. VerifyPassContact remains mandatory.

[Build and run](contact.sh) with [source](contact.sha256) and [binary](contact-binaries.sha256) digests. The [first test](contact-open.log) supplied an open triangle and PlanarReference rejected it at construction. The corrected fixture closes the wall with a tetrahedron, leaving the two side supports excluded from the focused test. [Serial](contact-1.log) passed 10326 assertions in 10 cases. [MPI-2](contact-2.log) passed 744 and 912 assertions in four cases per rank. Each remote reference query accepts a 60% advance, rejects the 110% control and VerifyPassContact elects the collision between two simultaneous 60% advances. This checks both admission functions. Full SplitSurface, solver and G1–G5 integration remain separate.

### Both directions on the saved HLPW5 surface at 951c897dfd

[688969](bidir-receipt.log) completed the [standalone call](full_cert.cpp) on six workers using the [release library and inputs](bidir.sha256) and [launcher](bidir.sge). The expected **VIOLATED** result in [the log](bidir.out) matches the earlier 405 forward violations on the selected 27 faces. It covers the saved 394194 triangles, without rebuilding a mesh or attempting transfer. The 13890165 reverse samples include duplicates. Of those, 977 exceed the face tolerance. The largest sampled distance is 0.54667264 in on face 7. A sample maximum is a lower estimate of the supremum. The unproven counts remain 317054 triangles and 5550263 CAD cells. Reaching the depth limit 7103528 times is a separate counter.

[The isolated boundary walk](trim_events.py) uses the same STEP, face set, p-curves and classifier. Build with `python3 trim_events.py "$STUDY/build"` in the OCCT/MPI environment, then use the four arguments of bidir.sge with one rank. After parsing the full input it keeps a single triangle and skips the adaptive UV grid. This diagnostic has no mesh verdict. All [12 events](trim-events.log) in the initial trim scan are OUT on faces 9, 12, 13, 14, 15, 18 and 31. This accounts for the complete aggregate called occt_exceptions. No Standard_Failure was observed there. The skipped points are unresolved, with no change to classifier tolerances. [Retired three completed probe binaries](retired-bidir.log), 21580 KiB.

### Mixed BL admission and collective failure on two workers

The [first channel](mix-open.cfg) spans four side boundaries. Its layer rim meets inlet, outlet, symmetry and farfield. The refresh rejects vertex 475 at the outlet on a face referencing a different entity. Confirmed twice with diagnostics. The pre-bind face includes an edge on z=0. The updated point has z=0.0125 mm. The layer stitcher takes a single symmetry facet and slip edge mask (NativeRemeshRun.inc and CNativeLocalBL3D.cpp). This case remains rejected. Relaxing the entity check would hide a physical mismatch.

The [fixture](mixed.py) therefore also uses a block cut into the same structured channel, with its complete open perimeter on one symmetry plane. The other CAD wall is the ceiling. The [STEP generator](upper_strip.cpp) holds the block fixed. [Run](mixed.sh) from the channel directory with separate cases `exact`, `upper`, `fault`, `open` under a fresh base. The last case preserves the original failing geometry. The [fault executable](refresh_fault.py) changes one call site in a temporary translation unit. All release sources stayed frozen at 951c897dfd. Each run used 2 CFD ranks, 2 workers, h0 0.005 mm, growth 1.2, nominal thickness 0.025 mm, Hausdorff 0.005 mm.

[Results and input digests](mix-report.log) at eb83f8b717

| Case | Expected and observed |
|---|---|
| [Half block](mix-exact.sha256) | 66 new bindings, 4 layers, H9 on 64 faces with zero failures, both directions proven on 6/6 CAD faces. Transfer and continued CFD exit 0. 417 nodes, 1465 positive tets, min volume 1.988e-6 and sum 2.75 mm³. Solver coordinates match the mesh, all densities positive. |
| [Roof longer by 0.02 mm](mix-upper.sha256) | Same mesh. Only the STEP path changes. Zero forward violations, 37 reverse witnesses, maximum 0.02 mm on the unlayered part. Refused before event publication. |
| [Rank 1 injected bind failure](mix-fault.sha256) | Same mesh and config as exact. One fault at vertex 15. Both workers refuse the refresh, no certificate or event-one files. No timeout. |
| [Four-boundary rim](mix-open.sha256) | Entity mismatch, 2/2 refuse. This checks safe failure. Construction of this additional geometry remains open. |

The valid event and receipts remain on CFDHub. [Retired](mixed-retired.log) the generator, injected solver and byte-identical initial outputs after checking the actual mesh_out name (26724 KiB).

### ID and traversal order, P1.3 and P1.7

On 44333efe18 the [live OCCT tests](reindex.sh) swapped an original CRMHL curve point with an inserted affine point after decoding the reference. The live association moved, the original lookup and curve parameter remained fixed, and the next plane insertion was unchanged. The CAD-4C title now describes its actual point projection assertions. On a nonuniform cylinder with CAD normals at every third vertex, the fallback fits differed from the mesh-only control. Reversing the index order preserved both curvatures and the local thickness at every physical ID within the stated test precision.

[Focused](reindex-focused.log) 394 assertions over 4 cases, [two ranks](reindex-mpi.log) 367 and 354 over 5 cases each, [broader serial selection](reindex-wider.log) 11786 over 59 cases passed. [Solver digest](reindex-binaries.sha256) remained 677ea6e83c04. These checks cover ID permutation and mixed differentials. The M6 disk event-two comparison remains open.

### Expanded cavity reservation, P1.5

The [test](../../../../../../UnitTests/Common/adaptation/CNativeLocalCore3DSurface_tests.cpp) writes an OCCT cylinder in a unique temporary BREP on POSIX and uses the actual StateSurfaceGeometry. The two original tets would fit a limit of 17. The CAD midpoint crosses the interior face of one neighbour, growing the required cavity from two to three old cells. The test checks the Memory refusal, unchanged serialized mesh, missing overlay entry and unconsumed ID. With the same mesh at 18 cells it accepts, verifies the four boundary triangles and runs Mesh::Check. Both limits are local fixture inputs. Production limits were untouched.

[Build and run](expanded.sh) with [source and fixture digests](expanded.sha256). [Serial](expanded-1.log) passed 10438 assertions in 11 cases. [MPI-2](expanded-2.log) passed 744 and 912 assertions in 4 contact cases on each rank. An external grep anchored at column one returned 1 after the test runner finished because of terminal colour escapes. Unanchored extraction of all three success lines confirmed the runner outcome. The saved excerpts omit terminal colours. [Cleanup](retired-expanded.log) removed both temporary executables after verifying the solver and test binaries (27690 KiB).

## ONERA M6 with direct CAD, 4c4367acf2

The existing WING3D grid has distinct upper and lower trailing-edge points at x=0.8059 m on the root, separated by 0.00113664136 m. The [Turbulence Modeling Resource page](https://tmbwg.github.io/turbmodels/onerawingnumerics_val.html) distinguishes the original blunt trailing edge from the sharp computational variant. For an independent check, retrieve the [thick-edge IGES](https://tmbwg.github.io/turbmodels/Onerawingnumerics_grids/AileM6_with_thick_TE.igs) and [sharp-edge STEP](https://tmbwg.github.io/turbmodels/Onerawingnumerics_grids/AileM6_with_sharp_TE.stp) into the probe directory and verify [hashes](m6-tmr.sha256). The source geometries remain external. This checks compatibility of the SU2 mesh with each representation, without attempting to reproduce the TMR sharp-edge flow study.

The [probe](m6_tmr.cpp) uses [four ranks](m6-tmr.sh) and the existing CAD loader with output coordinates in metres. It compares distances to trim-valid faces and B-Rep edges at every unique WING3D vertex. No registration, scaling beyond units or movement of nodes. [Measurements](m6-tmr.log) at tolerance 1e-4 m

| Input | CAD faces | Vertices over tolerance | p99 (m) | Maximum (m) |
|---|---:|---:|---:|---:|
| STEP, sharp | 11 | 597 / 19506 | 3.17075e-4 | 5.63563e-4 |
| IGES, thick | 8 | 0 / 19506 | 5.49098e-7 | 1.01493e-6 |

All 210 root nodes pass for both models. The full wall distinguishes them. The [cleanup manifest](retired-tmr.log) covers the probe executable and sharp model. The adopted IGES stays in the study.

For [the paired run](m6-iges.sge) use `$STUDY/cases/m6_cad8_iges_4c4367acf2_r6`. The [configuration](m6-iges.cfg) extends the six-rank M6 control with only the CAD file and output unit. The first provenance check detected the older 16-worker config. The [actual inputs](m6-iges-inputs.sha256) reuse the matching six-rank control file, immutable mesh and sidecar, the current solver, and the IGES above. The pre-BL volume is saved for diagnostics. Admission still requires the full bidirectional wall check, two accepted events, transfers, continued flow and restart. Passing the input vertex check does not establish any of these.

## G1 standing identity at 4c4367acf2

[SGE 688970](g1-summary.log) ended with scheduler exit 0 in 658 s. [Runner](g1.sge), [driver](g1_check.py), [reference hashes](g1-refs.sha256) and [input manifest](g1-tests.sha256) pin the release library, selection, N10 comparator and N14 adopted records. The private test build used the same relative Catch2 source prefix as the reference. All three comparisons passed identity. Exit codes from Catch2 reflect the failures also present in N14.

| Report | Cases | Failed cases | Failed assertions | Successful assertions, N14 → current | Catch2 / mpirun exit | Seconds |
|---|---:|---:|---:|---:|---:|---:|
| [Serial](g1-serial.json) | 375 | 9 | 24 | 471650 → 471767 | 24 | 635.645 |
| [MPI 2](g1-mpi2.json) | 114 | 3 | 19 | 23351 → 23397 | 10 | 8.677 |
| [MPI 4](g1-mpi4.json) | 228 | 5 | 37 | 35528 → 35586 | 10 | 10.563 |

Totals count each reporter kind once per rank. Case names, pass or fail and failed assertions match. The counts of successful assertions are informational. The cluster build uses OCCT and MPI with the SU2 file fallback. This run gives no CGNS coverage. During setup the first mirror inventory lacked 71 test inputs. Restoring those inputs and checking the manifest preceded compilation. The retained rank logs and XML are in `cad8_review_1a8dc00cc2/g1`. The [retirement manifest](retired-g1.log) covers the test binary, 21 objects and two temporary inventories after verification. The production binary remains in use.

## ONERA M6 IGES under the strict 0.1 mm gate

The control case with six ranks is `$STUDY/cases/m6_cad8_iges_4c4367acf2_r6`. Suffix `_fresh` uses an independent copy of the input mesh without the old mapped reference. Suffix `_fresh_angleoff` disables the optional angular construction floor alone. [Input digests for the third run](m6-688973.sha256). Solver SHA starts 677ea6e8 throughout. Mesh, IGES and first restart fields are byte-identical across the three cases. The VTU files match in the first two runs only. All three are rejected at event 1. No transfer or CFD on an adapted CAD mesh took place.

| Job | Change | Wall faces | H9 failures | M→S count / max mm | S→M count / sampled max mm | Unproven M / S |
|---|---|---:|---:|---:|---:|---:|
| [688971](m6-688971.log) | Existing NativeMapped sidecar, 10° | — | — | — | — | — |
| [688972](m6-688972.log) | Direct import, 10° | 13556 | 0 | 1495 / 0.442714 | 1881 / 0.346898 | 12058 / 606503 |
| [688973](m6-688973.log) | Direct import, angle disabled | 15833 | 0 | 18 / 0.485247 | 208 / 0.196230 | 15814 / 850721 |

The first run attaches 38800 facets and 19506 vertices, then fails the exact endpoint check in ValidateEntityFeatures before the BL snapshot. Rank 0 already starts with 9712 faces versus 9888 for fresh import. Different input distribution precludes attributing the failure solely to the sidecar. Direct import reports 820 incompatible adjacent pairs across IGES surfaces. Neither run of the direct path has projection failures in the final check. The CAD-to-mesh statistic with deflection added is not a measured distance.

[Forward measurement](m6-wall.log) of the pinned 688972 volume uses [the existing probe](build_probe.py), [the extractor](m6_wall.py), [driver](m6-wall.sh) and [incident-cell check](stars.py). The extractor first treated the outer boundary as a cube. The snapshot actually has a spherical outer boundary, with 2060 triangles at radius 100 m. The 3440 symmetry faces have maximum absolute y below 5e-12 m, compared with at least 2.347e-4 m on the other faces. Corrected the extractor, then pinned the current probe in active/ after discovering the older one predates the winning-sample field. Verified 13556 triangles, 7097 vertices, 1495 forward violations, maximum, unproven count and zero failed projections against 688972. [Witnesses](m6-witness.csv) show 1485 chord violations, 10 interior, zero vertices. On the [993 unique edges](m6-stars.csv) whose midpoint wins, four have a nonpositive child on moving that midpoint to CAD. The worst edge (16174,16296) has two incident tets with one apex, minimum prospective six-volume 3.87e-6 and 3.65° between normals. This static test does not determine the live refusal.

SurfaceDistance and the collapse check compare each sampled chord error with max(0.7 × local tolerance, 0.5 × length × tan(angle/4)). The option also changes curvature sizing in geom_m2d. The paired run measures their combined effect. Removing the construction allowance reduces counts at both gates but increases the worst forward distance. Complete geometric coverage remains open even on the remaining triangles with no violating samples. [Cleanup](retired-m6wall.log) removed 44635 KiB of confirmed duplicate fields, extracted walls and temporary measurements after saving the results.

### Remaining M6 chords after the angular control

[688973 volume replay](m6-angle.log) confirms all 18 forward violations, the same maximum and 15814 unproven triangles. The [12 midpoint winners](m6-angle-stars.csv) are all [chord errors](m6-angle-witness.csv). Nine would invert at least one incident tet at their CAD witness. The three worst have a single incident tet exposing two physical sides. For (4303,23823) near the tip, the chord spans 9.171 mm, the error is 0.485247 mm and the normals are 140.29° apart. Both prospective children invert. For comparison, 988 of 993 midpoint winners in 688972 lie within the 10° construction allowance. Its worst chord spans 76.533 mm and the angular allowance alone is 1.671 mm. This comparison uses each winning sample in isolation. It neither implies admission of its triangle nor reconstructs the live order. The v1 disk sensor field is not a trace of successive metric composition stages.

The paired [driver](m6-wall.sh) uses the [extractor](m6_wall.py) with per-case volume digests. The 688972 source matching m6-wall.log remains at commit 1001e0f2cd. For 688973 the first wall vertex off the symmetry plane in a triangle gives a minimum triangle maximum |y| of 1.68089e-4 m, distinctly separated from the plane at 4.60e-12 m. The 2060 outer faces remain on the sphere. The second probe completed, then its first export lacked the CSVs. Verified the retained files by hash and copied them from wall-688973 before cleanup.

### Exact feature traces with the legacy M6 sidecar

[688974](m6-688974.log) linked a [private exception reader](m6_trace.py) into a [copy](m6-trace.sge) of the failing case. The three initial CFD fields match 688971 exactly. The same guard rejected. On (64,105519) with facet 7644 both keys identify original edge (64,273). The persisted parameter is 2048383/67108864 = 0.03052328527. The trace uses 120854597/4294967296 = 0.02813865361. The rejected endpoint carries mapped version 18, feature 349, dimension 1. The log shows the final neighbors only. It does not show the parent at proposal time.

R4 source check. ExactRatio stores uint32_t limbs. SplitCADFeatureTrace decoded them with base 2^64, while the shared Ops::Round uses the exact enclosure. The [old deep cut](trace-before-focused.log) fails at the fifth fractional cut, immediately after the denominator reaches 2^32. Propose also guarded failed CAD projection only when an interval existed. The trace path then allowed a rounded CAD trace cut even for a mapped middle point. With mixed roles the frozen seam already stops this. The [single-role control](trace-before2-focused.log) reproduces the fallback on a child with unpublished incident faces. The second command ran the full CADChainSplit case because the wrapper uses its third argument as the selector.

Reading used. Follow the CAD-7C prohibition on silently returning to the frozen polyline with a CAD endpoint. Keep a successful CAD curve or same-face proposal. Reject missing CAD support before the mapped proposal in both local geometry and the private insertion path. Only an actual CAD middle uses SplitCADFeatureTrace. Reuse Ops::Round for the retained trace coordinates. The cut quantization, exact comparison, mobility and geometry gates are unchanged. [Current focused tests](trace-after-focused.log) include the corresponding private overlay and verify no point was published after its refusal. [Two-rank tests](trace-after-mpi.log) exercise contacts with the other CAD checks.

[Broader serial suite](trace-after-wider.log) passed 11811 assertions in 59 cases with the [same library](trace-after-binaries.sha256). The previous G1 capture predates this wiring change. [Retired files](retired-m6angle.log) account for 105514 KiB of intermediate probes, the private exception binary, the old test programs, duplicated CFD fields and duplicate measurement fragments. Reference geometry, raw failures and both complete pre-BL volumes remain available. 688975 repeats the old-sidecar endpoint case on the new binary.

[688975](m6-688975.log) was the paired repetition at 26f83e688e. The [pinned solver](m6-688975.sha256) changed, with the [688971 inputs](m6-iges-inputs.sha256) otherwise identical. The initial solution, flow and surface output hashes agree with 688972. The trace check now succeeds, followed by param_refresh_ok, H9 on all 12900 faces and up to 39 layers. The geometric gate then rejected this candidate at 0.1 mm, with 1440 forward and 1696 reverse violations, maxima 0.442714 mm and 0.300982 mm sampled, and 11457 and 608038 unproven. No CAD mesh was released. The paired test isolates endpoint reconstruction. Results on the freshly imported M6 in 688972 and 688973 come from the earlier binary. [Removed](retired-recheck.log) the pinned test executable and three redundant fields after comparing the latter to the retained files of 688972. Kept the volume capture.

### First collapse and quality prefixes on the M6 Euler input

Used [the FP2-P3 case](../FP2_P3/accepted_reference.json) with [DEF1 applied](prefix.cfg), including the explicit norm 1 and existing gradation 1.3. The [SGE launcher](prefix.sge) runs the [bounded capture](prefix.py) with six workers until all ranks emit three quality windows. The controller stops its own MPI handle there. The inner return code records this stop. Both scheduler jobs [finished successfully](prefix-digest-complete.log). Neither was a complete adaptation.

| Quantity | FP2-P3 GQ | CFDHub 688976 at 26f83e688e | CFDHub 688977, earlier cad8a_fix |
|---|---:|---:|---:|
| First metric XX at node 0 | 0.01548994022523332 | 0.01548994039233061 | 0.01548994039233061 |
| Predicted total demand at first ownership evaluation | 768840.43955388432 | 768840.43746460415 | 768840.43746460415 |
| Cells moved | 131040 | 130628 | 130628 |
| Cells on rank 0 just after migration | 44445 | 44689 | 44689 |
| Accepted on rank 0 at split_surface_exit | 549 | 553 | 553 |
| Surface rounds | 146 | 147 | 147 |
| Sampled sum of process high-water marks, bytes | — | 9818923008 | 9803468800 |
| Job wall s | — | 425 | 447 |

**G2 passed, GQ failed.** The [normal comparator](prefix_result.py) reported the expected 480 / 473 / 346 / 263 / 469 / 464, 76652506 units of work, zero upper refinements and exact G2 rows. The [first failed integer field](prefix-review.json) in the GQ check against FP2-P3 is row 21, rank 0, accepted 549 versus 553. The subsequent storage comparison also differs.

R5, read-only diagnosis. The input state already differs upstream of remeshing on the two machines. With matching original seed, mesh and native_ref, the [pre-adaptation fields](prefix-fields.log) differ in 4977 density values by up to 4.44e-16 and in all 61330 XX metric entries. [Field reader](prefix_fields.py). The ownership model reads the edge lengths in EngineOwnership.cpp and the first migration already has different weights and outcomes before surface splitting. This locates the first observed divergence. The contribution of compiler, MPI, arithmetic order and pre-existing source differences remains unseparated.

[Control 688977](control-capture/inputs.sha256) substitutes the earlier cad8a_fix executable for the [688976 executable](prefix-capture/inputs.sha256) on the same compute node. The solver wrote the same history and byte-identical pre-adaptation file in both cases. The older binary fails on the same historical integer field. The [N22 comparison across these binaries](prefix-pair.json) passes both the recorded decisions and modeled storage through GQ, fixedstorage 4120. This rules out a newly introduced difference at this check between these two binaries. Keep the failed FP2-P3 gate open. No rebaseline or production edit.

The first accounting lookup preceded SGE's 688977 receipt. The complete receipt linked above includes both jobs. The control case links its input config to 688976. For the [paired reader](prefix_pair.py) use the identical digest in both verified input manifests, since copying that remote link alone leaves it unresolved locally.

### Two wall triangles of a single M6 tetrahedron

At 688973 the three single-cell edges in the [ordered star list](m6-angle-stars.csv) are the three highest midpoint errors. Both wall faces have the same owning tetrahedron. Its opposite edge already exists inside the volume, so it fails the free-diagonal requirement for an isolated B4.1 replacement. The [private check](m6_one_tet.py) verifies the residual link and both neighboring cells on the opposite sides of the faces with exact signs. It then asks the [same point sampler](m6-one.sh) to compare the two old wall faces with those that would be exposed by removing this cell. No production edit, change to the captured mesh, or new acceptance threshold.

| Edge | Remaining tets on opposite edge | Old maximum mm | Exposed pair mm | Worst normal turn with neighbors |
|---|---:|---:|---:|---:|
| 4303–23823 | 3 | 0.48525 | 0.20988 / 0.21899 | 140.29° to 91.00° |
| 4284–14977 | 4 | 0.27609 | 0.13162 / 0.11414 | 136.27° to 105.06° |
| 7891–7898 | 3 | 0.26778 | 0.03336 / 0.11210 | 126.08° to 53.39° |

[All twelve triangles](one-tet/compare.csv) · [Measured witnesses](one-tet/witness-0.csv) · [Run record](m6-one.log). Five of six exposed faces still exceed 0.1 mm. The sixth lacks a proof over the whole triangle. All three cavities need adjacent faces considered jointly. Preserving final admissibility requires feature, trimming, contact, outer interface and solution-transfer checks. [Cleanup](retired-prefix.log) reclaimed 17500 KiB after retaining the raw volume and a single copy of the pre-adaptation restart.

## Stored-wall guards at 26f83e688e

[Serial controls](bl-control.sge) ran sequentially in job 688978, 635 s on CFDHub. [Input digests](bl-inputs.sha256) for both adopted FP2-P3 cases, [binary and archive](bl-capture/bl-runtime.sha256), [accounting](check26f83/bl-account.log), [comparator](bl_result.py), [results](bl-results.json). The two Catch2 invocations succeeded. The exact comparator exits 1.

* G3 physical checks passed. There were 2,452 positive splits with sensors, no upper refinement, 3,369,488 KiB peak and 5,113 units of observer-adjusted entry work in both runs. Exact identity failed. On split 4, edge (204,6965), point 64072062, identical endpoints, z first differs by one binary64 step, 0.0081105144154473077 to 0.0081105144154473095. Of the 1,592 common edit positions, 1,517 points and 486 edges differ. The first different edge at index 108 is (23740,24289) versus (23991,24113). [Actual trace](bl-capture/g3/nose_target_observation.jsonl).
* saved_current failed. The unchanged ownership file matches. Both final trajectory files differ. On the third of 1,297 rows, the original edge (14982,14983) in active_rank4 has identical positions. Its length first differs at 3.3882049246493712 versus 3.3882049246493586 in the raw logs. The shorter numbers in the comparator are round-trippable JSON decimals. 598 tensor entries and 434 lengths differ. [Actual plan](bl-capture/current/actual_bl_cavity_planning.jsonl).
* R5 source trace. The saved corrections fixture writes the old length from native_actual_surface_trial_context.inc, which calls MeasureSurfacePlanning in CNativeMetric3D.cpp on the imported frozen field before the new patch. The G3 fixture uses PrepareSurface in the checker engine. Neither first difference requires the new CAD local remesher. The historical local build and this GCC 10.2.0 cluster build differ. The evidence locates the first observed divergence and does not isolate a particular compiler operation. No transcription error against the CAD order was identified, no change to the references or to the exact gate. These two historical comparisons remain failed.

## Engine controls after the last curve-trace correction

The 26f83e688e build used the same library as the stored-wall checks. [Selected source digests](trace-g1-tests.sha256) and [G1 accounting](check26f83/g1-account.log) pin job 688979. Identity passed with zero changes in all three tables, [375 serial](check26f83/g1-serial.json), [114 MPI-2](check26f83/g1-mpi2.json), and [228 MPI-4](check26f83/g1-mpi4.json). The historical failures are still present, respectively 9/3/5 failed case records and 24/19/37 failed assertions. The raw Catch2 statuses were 24/10/9. Successful assertion counts are informational under the standing order.

Job 688980 ran the [standing shared checks](shared.sge) on the same library. [Results and accounting](check26f83/shared-result.log) show all 56 cases and 5,947 assertions passed in the 481 group, with the exact p6c_gap_scan.jsonl reference digest. The existing G4 suites passed 39 cases on each rank in serial, MPI-2 and MPI-4. The maximum RSS rows from the MPI launcher are process measurements only. No NACA or RAE campaign started. GQ and both stored-wall identities above remain failed. G5 is unevaluated on this build.

## Fixed-boundary alternatives on the two saved volumes

Private experiment under sections 5–6 of CAD_3D_HLPW5_NEXT_PROMPT.md, at b966bb6fba with production frozen at 26f83e688e. The question is whether changing only the diagonals inside the connected over-tolerance patches suffices. Input M6 is the separate angle-disabled 688973 capture. HLPW5 uses the captured CAD8 pre-BL volume and the active-domain measurement. This is a feasibility study. No candidate entered the mesh.

1. [M6 replay](m6-region.sh) enumerates 48 choices on six disks, with 72 distinct triangles. Three disks have four triangles each. The other three have two triangles each. [Original run](m6-region.log), [corrected geometry replay](m6-geometry.log), [table](six-rims/compare.csv) and [samples](six-rims/witness-0.csv). R3 found an assumption in the trial that the new physical triangles and fixed interface were disjoint. A replacement triangle can already bound a retained neighbor. The first screen reports these exclusions. The subsequent [volume probe](rim_volume.py) cancels the opposite windings and checks the retained neighbor and sign explicitly.
2. [HLPW5 replay](fixed-rim.sh) selects eight disks with all 33 triangles above ten times the marker tolerance. These contain 118 of 405 failures, with 287 outside. [Measurements](fixed-rim.log) cover 9,030 triples on 134 vertices. The [interval recurrence](fixed_rim.py) minimizes the largest sampled error over cyclic triangulations of a fixed rim. It matches exhaustive enumeration on six vertices. Its [eight choices](eight-rims/plans.csv) meet the sampled distance test. The complete [volume and angle check](rim-volume.log) rejects the inference that all are usable. The WingTip choice on 330521 has a normal turn of 179.64° even though its largest sampled error is 0.009786 in. The previous worst fuselage disk 1067 has a candidate with 0.034728 in instead of 1.189795 in and 4.56° instead of 124.35°.
3. [Same-face OCCT control](rim-support.sh) uses the common closest witness face in each disk as a hypothesis. Compare [directed samples](rim_support.cpp) at the centroid, edge midpoints and vertices with the three midpoints and centroid inside trim. Test both signs separately because the saved volume lacks the production vote table. [Per-face votes](rim-support.log) and [all surviving choices](rim-choices.log) use each rim directed by incident tets. The counter checks against explicit enumeration on the small disks. The [reader](rim_choices.py) rechecks coordinates before using the projections.
4. For each admitted triangulation we collect complete stars of the original interior diagonals, orient the shell, check coincident faces, unchanged vertex visibility and the 128-cell limit. Cones to existing vertices require positive exact determinants, the oriented shell-volume sum, the existing shape floor, no conflicting new interior diagonal and equality of boundary face keys. Existing surface neighbors contribute to the maximum normal turn. These checks do not prove global nonintersection, trim coverage throughout a triangle, feature preservation, visibility across ranks, target size, CAD distance everywhere or BL safety.

| Data and disk | Distance-only choices | Consistent face, trim, distance and sign | Passing the local shell test | Remaining limitation |
|---|---:|---:|---:|---|
| M6 8173, 11329, 12982 | 6 | 6 | 3 | One choice per disk at the captured shape floor |
| M6 5171, 5972, 2777 | 3 | 0 | 0 | Trim on the assumed face |
| HLPW5 1067 | 16 | 16 | 16 | Full transaction untested |
| HLPW5 306736 | 7 | 3 | 2 | Normal turn 16.37° in both choices |
| HLPW5 210093 and 142130 | 32 | 32 | 0 | No admissible cone to a shell vertex |
| HLPW5 306766 | 699 | 80 | 0 | Repeated interface edges in the residual shell |
| WingTip 12466, 330521, 330444 | 11,885,804 / 10,404,770 / 120 | 0 | 0 | Trim on the assumed face |

These are counts for the discrete tests on these inputs. A failure to find a cone leaves general tetrahedralization open.

R3 correction on 28 December. The original enumeration in rim-choices.log borrowed a 0.0001 tetrahedron ratio from a historical prototype. The pre-BL driver derives the ratio from the aspect cap. Job 688983 reports 0.004 for M6, and the saved HLPW5 launcher and configuration give the same value. Both use the smaller of this and the old cavity minimum. The adjusted [M6](m6reader/required-ratio.log) and [HLPW5](m6reader/required-hlpw5.log) runs supersede the shell column only. Four options drop out. The same 3/6 and 2/8 disks still have at least one sampled choice. The original HLPW5 comparison CSV had been retired. Regenerating its 9,030 triples with fixed_rim.py recovered its original SHA256 before reusing the 756 cached CAD queries. The earlier aft_patch.cpp fixture remains an experiment at its own ratio.

### Trim and surface orientation across candidate supports

[All-face audit](rim_faces.py) checks all 8 M6 faces and the 27 HLPW5 faces active in the capture on the six disks that had no single-support choice. Each triangle can use a different face and either orientation for this optimistic exclusion test. The [measured rows](rim-edges.log) show no fixed-rim solution on any of the six disks. On M6 each of the three quadrilaterals has vertices bound to two or three different surfaces and zero traced edges. For the only sample-admissible pair in each, the smallest maximum on a single trim-valid support is at least 1.09 mm, versus 0.1 mm required. The WingTip result is different. Edges (8235,8236) and (25525,25526) have two and one triangle/support options respectively within distance and trim, but all have absolute normalized dot at most 0.05. Edge (25523,25524) has none within 0.01 in, with best trim-valid result 0.10405 in. All three are traced. This excludes changing only diagonals under these per-triangle checks, without assuming that crossing an internal CAD seam is physically forbidden.

R3. The first 240 s HLPW projection process completed 13,265 whole rows and part of the next. The recovery script launcher initially broke a shell quote and was corrected before computation. After checking that the process had exited, I pinned the original binary, compared all input rows, discarded only the partial record and remeasured the last 27 complete rows. All 27 matched byte for byte before appending the remaining 721. [Recovery](rim-resumed.log) starts with the incomplete file's checksum. The final output digests appear at the end of [the original measurement log](rim-faces.log) and [the final edge audit](rim-edges.log). The local copy check initially used the incomplete digest. Both final files match the final digests. [M6 data](M6-allfaces.out) and [HLPW5 data](HLPW5-allfaces.out).

For reproduction, work in a new private directory on the same reference captures. Regenerate the two comparison tables using m6_region.py and fixed_rim.py as in their launch scripts. Use the same candidate samples and the exact binary pins in the logs. Run rim_volume.py with aircraft name M6 or HLPW5 and the corresponding checkpoint. Then run rim-support.sh and invoke rim_choices.py with those same arguments. For rim_faces.py add the CAD file, M or IN and the respective active.txt in that order. The component ID uses the first worst triangle in sorted vertex-key order. Ties give M6 labels 12982 and 2777 where the first exploratory log had 12981 and 6250.

### Retention after the checks

No CFDHub case is running for this goal. [G1, G3, 481 and G4](check26f83/retired-controls.log) released 958,440 KiB. [M6 event two](retired-e2.log) released 906,758 KiB. [Private probes](retired-rims.log) released 18,896 KiB. These three receipts alone cover 1,884,094 KiB. The storage pool reported 273.01 GiB of 300 GiB in use by the account at that check. Other workloads share the quota.

The six binary stage outputs are preserved on pc-rausa below bl-capture/g3 and bl-capture/current. The 14 files in [the archive manifest](m6-archive/offline-e2.sha256) are in the local m6-archive directory, with original relative paths. Binaries are deliberately excluded from Git. For a fresh local inspection verify the manifests with sha256sum --check from the corresponding directory. The first M6 event including its fields, the direct CAD pre-BL volumes, STEP/IGES inputs, logs and support evidence remain on the cluster. Run the archived M6 post-processors using the frozen inputs and a working copy of the archive if they require both events.

## M6 single-owner control on the complete IGES checkpoint

On 28 December, [688983](m6reader/ms1/receipt.log) loaded the [688973 inputs](m6reader/ms1/inputs.sha256) on six ranks. The [private hook](m6_support.inc) runs after ReadBLFreeBase and forces a diagnostic stop before publication. Build in an empty subdirectory of the dossier with the four input files and run `python3 -B ../support_build.py --m6`. Record the manifest and submit [m6_support.sge](m6_support.sge). The solver returns 1 for the requested stop. The wrapper checks that reason, hashes, row counts and absent publication. Its exit 0 only records successful measurement.

The six-rank reader restored 21,288 faces including 15,833 walls, eight CAD supports, zero OnEntityFace failures. Rank 0 then read all 214,692 tets through MPI_COMM_SELF. Each edge uses a new private Mesh, the original geometry journal with undo, and one trial through SplitSurface including the metric floor. The requested rank count restores the reference, not the historical migration and decision order. This measures the terminal geometry with each whole star available. It cannot attribute an earlier rank-local decision to a particular cause.

[Reconciliation](m6reader/audit.py) joins the [18 face reports](m6reader/ms1/support.csv) to the [12 independent splits](m6reader/ms1/split.csv) by original triangle and sorted endpoint IDs. Every midpoint is flagged above tolerance by both methods, none is too short. Seven edges give Walk, three Near and two Validity. Two midpoints give 2.21468 mm in Samples and 0.18360 mm globally, a difference of 2.03107 mm. The existence of the defect agrees. The distances require checking the local projection support and trim against the boundary query. Seven Walk results alone do not identify their individual branches.

No new production code or acceptance. [Cleanup](m6reader/ms1/retired.log) removed 62,879 KiB after checking the job handle, output hashes and retained state. Run `python3 -B m6reader/audit.py` from the dossier to verify the retained results.

## Whole-stage comparison on M6

Bind [the private entry point](m6_fixture.hpp) using `support_build.py --m6-stage` with the same four inputs as 688983. The default runs the distance sweep, patch work and a local reevaluation if needed. The [direct control](m6stage/direct/direct.sge) sets M6_DIRECT_PATCH and calls the existing full patch discovery instead. Both pass the separate test for initial counts, maximum, positive cells, eight faces and no failed projections. All three support.csv files and both projection.csv files agree byte for byte within their respective groups.

| Stage | Candidate edges with an endpoint pair on the witness list | Accepted mono / multi | Remaining guide edges | M→S / S→M violations | Unproven M / S |
|---|---:|---:|---:|---:|---:|
| Initial on a single owner | — | — | 12 | 18 / 208 | 15,814 / 850,711 |
| [Selective 688985](m6stage/selective/result.log) | 12 | 0 / 2 | 12 | 18 / 208 | 15,814 / 850,711 |
| [Full discovery 688986](m6stage/direct/result.log) | — | 0 / 14 | 12 | 20 / 219 | 15,812 / 850,726 |

Maximum 0.485247 mm forward and 0.196230 mm sampled reverse throughout. The original six-rank 688973 reverse proof had 850,721 unresolved cells. The 10-cell discrepancy remains open. This test compares the same single-owner input. A candidate is a physical face touching the edge. Membership does not guarantee a transaction on that edge. The distance sweep and re-evaluation made zero splits. The direct control added three tets, failed to reduce either maximum and increased both counts. Keep that variant private.

[Projection detail](m6stage/selective/projection.csv) resolves the seven Walk results into five folded child pairs, one degenerate pair and one missing trimmed local projection. On 23794–62693 and 24143–62699 the incident-face projection agrees with the global trimmed query to 0.18360 mm. Samples gives 2.21468 mm, over ten times as much on the same nominal support. Both tests reject the edge at 0.1 mm. A change of error estimator alone cannot resolve it. [Retired files](m6stage/retired.log) cover the reader executable and two sets of generated CFD input-state outputs verified against 688983.

## Closing the M6 cavity at retained wall neighbors

[Section 5D](../../../../../../CAD_3D_HLPW5_NEXT_PROMPT.md) permits a joint transaction on a private copy and expansion at a measured obstruction. Source check at 2aa8a44463. [m6_plans.py](m6_plans.py) uses the enumerated disks, exact determinant sums and original stable vertex IDs. Retained tetrahedra on a face becoming physical must participate. Otherwise neither their neighbor table nor their physical binding can change. One generation check first compared equal oriented triples starting at different vertices. R3 normalized only cyclic rotations and still rejects reversed triples.

Build [the reader](support_build.py) with `--m6-rim`. Its [private link](m6_rim_build.py) checks both production source hashes and extracts the transaction including Copy, Relabel, Interface, StageSurfaceCells, RemovesFixedPoint, Fits, Prepare, ExactlyPositive, FreshCellsTouch, OnEntityFace and Install. The [fixture](m6_rim.inc) supplies candidate connectivity in place of search. It requires the same incident CAD support, retains fixed edges, uses signed CAD normals, trimmed samples and the pre-BL tetrahedron ratio. The code only runs on private copies. Preserve the reference mesh and metric and change only proposals.dat for the two tests.

| Candidate | [First transaction](m6plans/trial/result.log) | Specific obstruction on the new shell | [Expanded transaction](m6plans/expanded/result.log) |
|---|---|---|---|
| 11329 on 2 | 6 → 4, Interface 9 | Four boundary uses of 68195–69578 | Add two unchanged cells, 8 → 6, accepted, minimum signed dot 0.999686 |
| 12982 on 0 | 7 → 4, Interface 9 | Four uses of 68718–132846 | Add one unchanged cell, 8 → 5, accepted, minimum signed dot 0.999803 |
| 8173 | Mixed supports 3 and 4 | The common-face hypothesis does not hold | Rejected before the transaction |

[Complete the affected edge stars](m6_expand.py) and compare [before](m6plans/proposals.dat) and [after](m6plans/expanded/proposals.dat). Same [688989](m6plans/trial/inputs.sha256) and [688991](m6plans/expanded/inputs.sha256) executable, exact unchanged volume contribution of added cells, identical updated wall faces, bound 0.004. The originals stayed intact. The global wall still has 15,833 triangles. Positive tets 214,692 → 214,687. Surviving guide edges 12 → 6. M→S sampled failures 18 → 10, maximum 0.485247 → 0.276092 mm. S→M failures 208 → 94, sampled maximum 0.196230 → 0.171011 mm. Unproven counts rose from 15,814 / 850,711 to 15,822 / 850,930. The CAD gate still rejects this geometry.

The experiment proves local transaction feasibility for these two supplied plans. A production generator, selection of compatible supports, remote contacts and ownership transitions, BL and all subsequent workflow gates remain open. No hardcoded IDs enter production. [Cleanup](m6plans/retired.log) retained the reader receipts and released 95,495 KiB.

## HLPW5 private volume transactions and exact exclusions

Used the same 2,692-cell snapshot as the earlier aft test. [Generator](m6_plans.py) with `--aft` consumes the STEP support measurements, [plans](aftplans/proposals.dat) and [fixture build](aft_rim.py) use the pre-BL driver ratio 0.004. [Input hashes](aftplans/trial/inputs.sha256) include the original volume, STEP, library and private executable. Each branch starts from the same unmodified volume. [Local trace](aftplans/trial/run.log) uses the captured CAD chart, the recorded wall constraints and the single-owner contact checks. It does not test contacts with a distributed complement.

| Branch | Cells | Active triangles | Outside tolerance | Maximum in | Excess | Worst angle |
|---|---:|---:|---:|---:|---:|---:|
| Original | 2,692 | 228 | 32 | 1.1897954 | 1439.381 | 124.346° |
| Two selective production passes | 2,696 | 232 | 13 | 0.5492466 | 145.413 | 95.745° |
| Supplied disks then one selective pass | 2,692 | 228 | 13 | 0.5492466 | 145.413 | 95.745° |

Both disks passed the C++ transaction on the copy, with minimum signed normal agreements 0.998996 and 0.999377. Seven of the eight tracked edges disappeared on both branches. The alternate connectivity shows no geometric gain here. Edge 261510–1552598 remains. Its full component 306766 extends beyond the crop. Only 22 of 26 cells were present. In the complete checkpoint the edge 204597–1552598 has four surface uses in the extracted shell. Including its two missing incident cells leaves 28 tets and 40 fixed shell faces.

[Visibility test](rim_kernel.py) uses a solver only to choose four faces. The [exact coefficients](aftplans/kernel2.log) cancel the four inward normals with a positive weighted plane offset. No common point can see all four faces, even with zero clearance. The other three tests give no exclusion. A solver warning in the first run concerned an unsupported thread option. The rerun on one CPU without that option reproduced all exact coefficients. [Incidence search](rim_connect.py) takes the same `prebl.bin`, wall witness table, `eight-rims` tables and measurements `HLPW5-support.in` and `.out`. The control reconstructs the original oriented boundary from its positive cells. Any internal face contributes twice with opposite signs. Thus if every positive tet has a nonnegative sum of oriented integer face weights, a shell of negative weight cannot be filled with those vertices. The [independent run](aftplans/independent/all.log) included every positive tet, even those colliding with frozen exterior edges or below the production ratio. Both original controls and all candidate shells are stored locally. No threshold or acceptance decision in the remesher changed.

From this directory on pc-rausa use `~/.local/bin/agent-cpu nice -n 19 python3 -B rim_verify.py`. The [standalone checker](rim_verify.py) needs the small stored data files and the Python standard library. The local reservation was still waiting behind another project, so I withdrew the waiting reservation and ran the same checker on one remote CPU. The first independent comparison treated cyclic rotations of a face as different triangles. I corrected the comparison to choose the smallest cyclic rotation and preserve winding. [Verified results](aftplans/independent/verify.log) and [input manifest](aftplans/independent/verify.sha256).

| STEP face and region | Cells in control | All positive tetrahedra on those vertices | Candidate shells | Weight of old shell | Largest candidate weight |
|---|---:|---:|---:|---:|---:|
| 7, 306766 | 28 | 20,424 | 80 | 3 | −1 |
| 6, 142130 | 14 | 2,380 | 16 | 0 | −1 |

In both cases the minimum positive cell's weight is 0. No proper transverse edge–face crossing between the new wall and fixed shell was detected. That particular check leaves coplanar contact and tangency undecided. The incidence argument does not depend on that check. The exclusions apply only to these sampled candidate walls, these vertices and this exterior interface. At least one of those ingredients has to change. The earlier solver-only result on a single disk was inconclusive. The full integer check supersedes it and places no restriction on the number of tetrahedra.

[Regression check](aftplans/repeat-verified.log) reproduced M6 query bytes and plan bytes with the shared generator. It reproduced every ratio and choice row on both aircraft. The first comparison included the old query-count heading. The corrected comparison uses the same row types on both sides. [Verified cleanup](aftplans/retired.log) removed the private executable and regenerable tables, 13,029 KiB. Study inputs, previous checkpoints and the test records remain available.

## G5 OFF and direct CAD event two on 26f83e688e

[689003](g5-off/account.log) completed both no-BL events. The [first collapse](g5-off/collapse.json) meets the FP2-P3 count and work rules (76,652,506). The [workflow](g5-off/workflow.json) accepted both physical validators, transfers and continued CFD. The [identity check](g5-off/identity.json) fails all six payloads. Event one has 720,988 tetrahedra against 723,137. Event two has 811,210 against 847,464. The first restart already differs before remeshing. Its digest starts with e596a9 rather than 61ebd3. The [field comparison](prefix-fields.log) found density at row 16 changed from 1.224978219665289 to 1.2249782196652892 and metric changes on all 61,330 points. The existing GQ control also diverges with the historical binary on CFDHub. This is a failed identity gate with unisolated cause. The isolated disk checker requires qualified source receipts and was not run on this failed reference. No reference change. [20 files](g5-off/outputs.sha256) retained locally under g5-off/retained and verified at both ends before [reclaiming 260,990 KiB](g5-retired.log).

[689021](channel/continuous2/account.log) exercises the mixed CAD STEP specimen at unchanged 0.005 mm with two ranks, using [5/2/2 iterations and the matched 5/1 prefix](mixed_restart.py). Continuous event one has 417 points and 1,465 tets, event two 445 and 1,648. Four layers, H9 on 64 then 62 walls, both distance directions passed with all six faces covered. The prefix retained byte-identical mesh, reference and BL base. The isolated process restored 12 CAD faces from disk and used the disk base. Four layers, H9 on 68 walls and both distance checks passed before [publication failed](channel/continuous2/isolated/run.log) after the 1,692-tet mesh. The CAD endpoint check rejected the reference. The controller failed. Keep the topology discrepancy open independently.

R3. Sorting the input rows by floating point coordinates shifted 41 matches. [Direct row comparison](channel/continuous2/raw-input.log) independently verified nearest neighbours with runner-up at least 0.00499999999999967 mm away. All 417 rows have identical five flow and six metric components. 74 coordinate entries differ at most one subnormal step, 5e-324 mm. No allowance was added to the controller.

R4 source check for CAD-3E / P1.2 / CAD-8C before edits. CAD endpoint persistence applies to active feature traces. The old CAD8C test exercised a direct point without a trace, CADChainSplit tested the split after decoding. EncodeReference validates by decoding the wire with only the mapped policy source. ValidateEntityFeatures calls CADFeatureEndpointValid which requires a live model. Thus serialization itself rejects valid direct endpoints. Loading from disk builds parameters before AttachCADToExistingReference in both PrepareReference and the native runner. BindingAdmissible and ContainsEntityFace already postpone CAD evaluation in this phase. WithCADAttachment currently just copies and assigns. Reading used for the missing wiring is to validate with the live model during write, preserve structural checks on disk, require the model for direct bindings in solver loads and enforce the deferred point, face and trace checks at attachment before use. Keep ordinary constructors, WithEntityGeometry, Stage, private mutation and the public wire unchanged. Preserve prior checks for wrong incidences and malformed traces, add a traced round trip plus negative controls and repeat the two-rank reproducer once. No new geometry policy, budgets, configuration keys or repartitioning.

## CAD trace publication and disk validation

R3 fixture repair on 28 December. [Initial run](codec-fixture.log) stopped with signal 11. The stack led through the BoundaryParameterState copy in WithCADAttachment. Our final negative control used a borrowed Parameters pointer after assigning a new owner to decoded.original. Retained the original shared pointer until both negative calls returned and checked the lookup before reading its u parameter. The [first](codec.sha256) and [second](curveio.sha256) source lists differ only in the test. The solver digest is identical in [both](codec-binaries.sha256) [builds](curveio-binaries.sha256). No case value, tolerance or assertion removed.

Provenance. The original source pins are [codec-before](codec-before.sha256). Use [curveio.sh](curveio.sh) with curveio.sha256 on the CFDHub study build. A fresh decoder may parse the parametric payload for inspection. The solver only admits a pending direct binding for a configured model. Encoder self-validation checks the active model. WithCADAttachment checks point evaluation, physical face orientation and both ends of each CAD trace, before returning the rebound state. A missing model, out-of-range entity ID or missing non-affine face incidence fails closed. No format, mobility or numerical threshold change.

[Three CRMHL cases in serial](curveio-focused.log) passed 432 assertions. [Six cases on two ranks](curveio-mpi.log) passed 459 and 446 assertions. [Extended checks](curveio-wider.log) passed 59 cases and 11,811 assertions. The new CADChainSplit case publishes both triangles on each side of the split and both child edge traces. It rejects re-encoding an unbound state, null model and the loss of a required non-affine association at either write or reattachment. The new build used no wire change.

[689031](channel/mixcurve/account.log) completed the continuous two-event solve. R3. mpirun appended the rank-one final timer to a detail line. The line-prefix parser counted only three of four complete timers and the harness stopped. Split at the actual timer header, preserving rank, event, completeness, job peak, fixed storage, clock and 95 percent coverage assertions. First copy at e28f77d750. The automatic review blocked a malformed combined shell command containing duplicated submissions before execution. Separated file setup and scheduler submission. Checked the previous solver status, scheduler accounting and all [continuous outputs](channel/mixresume/continuous.sha256) before reusing them. Only the parser differed in the [second input list](channel/mixresume/inputs.sha256). [689033](channel/mixresume/cad8_disk.o689033) ran the prefix and isolated solve once. All three solver exits are zero. The [outer status](channel/mixresume/cad8_disk.e689033) is failure at exact identity.

| Measured event at 0.005 mm | Points / tetrahedra | Layers / H9 faces | Native s | Sum of rank peaks, B |
|---|---:|---:|---:|---:|
| [Continuous, event 1](channel/mixcurve/continuous/run.log) | 417 / 1465 | 4 / 64 | 5.618 | 452763648 |
| Continuous, event 2 | 445 / 1648 | 4 / 62 | 6.285 | 456527872 |
| [Prefix, event 1](channel/mixresume/prefix/run.log) | 417 / 1465 | 4 / 64 | 5.622 | 452579328 |
| [Isolated, event 2](channel/mixresume/isolated/run.log) | 464 / 1692 | 4 / 68 | 5.512 | 458153984 |

All six active faces passed in both directions. Each event transferred and continued CFD. The [fresh-process reader](mixed_readback.cpp) reloads the four references on both ranks with the original STEP and checks every direct association before encoding. The [readback](channel/mixresume/readback.log) reproduced every byte on both ranks. Only the isolated second state exercises direct curve endpoints. It has 10 direct points, 118 traces and 12 endpoint incidences on CAD curves. The isolated file has 219,312 bytes. All 22 [previously available files](channel/continuous2/outputs.sha256) match the corresponding [new run](channel/mixresume/outputs.sha256). The four extra files are exactly the missing reference, BL base, flow and restart. This closes the missing model during publication.

The distinct event-two identity gate stays FAILED. All four output payload comparisons differ. The first paired flow and metric input agrees but 74 coordinate entries differ by up to 5e-324 mm. The first collapse sweep already reports 450 / 229 live cells by rank for memory against 350 / 329 from disk. Rank 0 enters first surface work with 335 faces against 249. The active disk loader rebuilds ownership using the boundary-weighted Morton cut. The v1 format omits original rank, as in M6. These differences precede the encoder and were present on 26f83e688e. No repartition or disk format change is part of the trace correction.

Reproduction with one job at a time in a fresh channel directory. Use [the same driver](mixed_restart.py), [two-rank job](mixed_restart.sge), [input list](mixresume-control.sha256), symlinks to the original mesh and capability/checker, and the original STEP. Have the solver write into empty folders. After terminal accounting, hash all *_adap_* outputs to outputs.sha256 and run [mixed_readback.sh](mixed_readback.sh) with the study compiler and MPI environment. The controller must report exact identity separately from solver success.

### Isolated STEP control at one rank

[689036](channel/mixsingle/cad8_disk.o689036) uses [the same solver and test](mixsingle-control.sha256), one MPI process and the same gates. The prefix matches the first mesh, reference and BL-free payload byte for byte. The five flow fields and all six metric components agree, 74 coordinate entries differ by up to 5e-324 mm. Fresh event one accepted 418 points and 1,470 tets, 64 H9 faces. All runs used four layers. The physical checks, CAD checks, transfer and two subsequent iterations succeeded in both variants.

| Event two from | Native s | Peak B | Points | Tets | H9 faces | Positive minimum volume |
|---|---:|---:|---:|---:|---:|---:|
| In memory | 0.97424 | 232722432 | 446 | 1648 | 62 | 1.98779e-6 |
| Disk | 1.19792 | 233295872 | 491 | 1930 | 84 | 1.62760e-6 |

All four output comparisons failed. A single rank has no ownership cuts. At 496 input faces both ways, the surface pass reports 0 vs 13 distance splits. Keep the two-rank comparison as the integration check. [Retirement receipt](retired-curveio.log) tracks earlier reproducible files removed while preserving the original hashes, inputs and logs.

### Source check for BL-free payload numbering, e8594f1fd0

CAD-3E, P1.2 and the P1.3 permutation test require the live CAD map to use the numbering of the restored boundary, with immutable vertex IDs stable. One contradiction. ReadBLFreeBase passes the final mesh's attachment into FromPayload for the pre-extrusion mesh. The return to idle parents in CNativeImport3D also passes an attachment from another state. FromPayload preserves it unchanged. Rebind remaps the live table and keeps the reference table. AttachCADToExistingReference uses a direct CAD binding where present, otherwise the original feature of a mapped vertex. CADSeed, CADVertexUV, the normal/metric queries and BL wall frame consume the live table by current node ID. The model and the facet associations are shared authorities. The live table belongs to the payload.

Reading used. Compare the same two prefix files using [ReadBLFreeBase](base_probe.cpp) with a map rebuilt by the existing attachment rule. Check the full live map and the four local distance samples per CAD face before and after the load. For a confirmed mismatch, share that rule at the two decode sites, retaining the existing validation, budget checks, non-CAD path and on-disk format. Exercise both numberings with CADChainSplit. Compare the full mixed STEP solve separately. Exact output, storage, actual admission and all other gates stay in force.

[Read-only comparison](base-before.log) on e8594f1fd0. Both payloads restore 250 boundary points, with 104 expected CAD associations and 160 CAD faces. One-rank prefix, first wrong ID 79 loads face 2 in place of edge 0. Of 104 keys, 38 point to a different association, 41 are missing and 41 are extraneous. Two-rank prefix read under one owner, ID 20 loads vertex 2 for edge 8, 21 wrong, 83 missing and 83 extraneous. The reported distances change on all 160 faces, with 38 and 24 planar wall faces exceeding 0.005 mm vs zero in either rebuilt map. Exit code 2 is the failing identity check. A/B uses the same base and unchanged STEP for both arms.

### Shared controls at e8594f1fd0

[689034](checkcurveio/prefix-review.json) reproduced first collapse, work 76,652,506 and G2. GQ fails row 21 at rank zero with 549 vs 553 accepted. [689038](checkcurveio/bl-results.json) meets the physical G3 conditions, 2,576 splits, zero upper refinements, adjusted work 5,113 both ways. Identity fails at edit 4 by one ULP on the last coordinate. The first different edge is edit 109. The saved current planning rows diverge at index 2 of 1,297, both payload hashes differ. Same first differences as the previous build. This is a failure of historical reproduction.

Comparators accept a capture subdirectory so a repeat preserves earlier outputs. Run `python3 -B prefix_result.py checkcurveio` and `python3 -B bl_result.py checkcurveio` from this folder. Both assert after writing the failed results. Local CPU slots occupied. Staged reference copies on CFDHub with repository path substitutions for the two readers, reference paths and comparator root. R3. Missing analyze_B, summarize_samples and G3 stage receipt added from the original directories. Resolved the two surface486 symlinks to their local targets in the pin lookup, keeping both SHA256 digests and all comparisons. Restored complete wall outputs locally, publishing only logs and hashes of the large blobs.

### Payload reattachment and isolated restart on the corrected library

[Inputs](payload.sha256), [previous digests](payload-before.sha256) and [programs](payload-binaries.sha256). The decoded BL-free base and payload to idle parents reuse the same binding rule as STEP reattachment. Both build a fresh live map, sharing the model and keeping the immutable map. The receiver reserves memory for the new index before decoding. The wire format, thresholds, old attachment and the non-CAD reader stay unchanged.

[Build and tests](payload-checks.log) passed for CRMHL serial (441 assertions), 2 ranks (468 and 455) and the wider 59 cases (11,811). The new assertions load a direct curve, swap a plane point and a mapped original vertex, import the original payload with the swapped attachment and check isolation and round trip. [Re-running base_probe](base-after.log) on the original two sidecars matches all 104 keys in each. Zero wrong, missing or extraneous. All 160 CAD faces match their control distances, none outside tolerance.

| STEP case | Continuous event two | Disk before | Disk with restored IDs | Raw event-two bytes |
|---|---:|---:|---:|---|
| [One rank 689047](channel/payone/cad8_disk.o689047) | 446 / 1648 | 491 / 1930 | 446 / 1648 | Mesh and two sidecars identical. CFD differs |
| [Two ranks 689048](channel/paytwo/cad8_disk.o689048) | 445 / 1648 | 464 / 1692 | 445 / 1648 | All four files differ |

Counts are points and tets. Each solve accepted four layers, 62 H9 faces in event two, six CAD faces within 0.005 mm in both directions, transfer and two continued CFD iterations. Both strict comparison jobs exited 1. No case is an acceptance on M6 or HLPW5.

[Coordinate and topology comparison](mixed_identity.py) uses a bijection of exact exported coordinate triples. Every tetrahedron has positive volume, and the tetrahedron multisets and all seven oriented boundary groups agree. [Field comparison](mixed-identity.log) at the same physical points shows zero event-two binary coordinate differences, 0 and 318 changed node numbers. The maximum absolute differences for density were 6.66e-16 and 8.44e-15, for energy 1.75e-10 and 1.83e-9. Even on one rank the transferred CFD restart differs, first byte 952. On input to event two, the flow and metric agree exactly. 74 coordinate values differ by 5e-324 mm, e.g. node 14 from -5e-324 to 0 in z. The Pointwise rule in CSU2MeshFileWriter.cpp at 558a090a560 explicitly flushes coordinates smaller than 1e-300 in magnitude. The measurements do not identify a unique cause of the CFD rounding differences.

[Reopen both end states](mixed_payload.sh) using [the matching MPI size](mixed_payload.cpp). [Results](mixed-facets.log) preserve the failing exit 2. Compare the 297 skin points and 249 base points by coordinate and bind both to the same numbering. All 103 associations, including 48 on curves, have identical dimensions, IDs, parameters and trim status. No mobility differences. These are associations of mapped vertices, zero direct version-100 bindings here. Direct bindings are exercised separately in the CRMHL suite and the older readback. The base parameter payload matches in both cases. The MPI skin still differs on 192 bytes from offset 23080, with 96 different original facet representatives and the same entity, marker, face orientation and binding. The first is facet 392 vs 128 on marker 6, side0. None of these 96 facets maps to CAD. Version 1 drops owner IDs and reads with weighted Morton cuts. The remaining serialization and flow differences stay open independently of the resolved CAD map bug.

Use the saved STEP, two input manifests, driver and original queue script. The serial override is `-pe mpi 1`. Reproduce the comparisons under the MPI and OCCT paths of [payload.sh](payload.sh) from the study working directory. The field reader uses the pinned capcheck in channel. The last readback ran under the temporary basename mixed_facets, SHA256 565a259477ec2730596975f5da2b0ba61bdd587b662e25462f33997c92f1417d. [Removed outputs](checkcurveio/retired-bl-curveio.log) were verified against retained copies.
