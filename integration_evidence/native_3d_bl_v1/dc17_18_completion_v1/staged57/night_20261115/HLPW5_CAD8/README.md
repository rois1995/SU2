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
