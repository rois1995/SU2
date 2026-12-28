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
