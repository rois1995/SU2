# SU2 remeshing goal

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
