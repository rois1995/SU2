# Adaptation timings and computational work

Under the [30 December order](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/ORDER_20261230.md), account separately for preparation, extrusion with changes of connectivity, exterior reconstruction, validation, transfer and continued CFD. The user-supplied reference pairs of seconds for preparation and extrusion are 66.6 and 4.1 then 147.9 and 16.7 for M6, 1,764 and 124 then 3,933 and 303 for HLPW5. They refer to 690113 and 690061. The per-event budget remains 5,400 s.

## M6 IGES and STEP stage checks on CFDHub, 28–31 December 2026

[Integrated CAD and BL checks](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build12/suite.csv) on 12c7f76035. The compiler host took 98.61 s for 20 objects and 8.17 s for a second link. The maximum RSS values were 1,501,620 and 217,836 KiB, respectively, process maxima only. 690466 took 327 s including source and runtime verification. Across 24 groups the largest sum of rank peaks was 781,020 KiB for bl-4.

[Archive of earlier CRM-HL event pairs](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/retire/history/README.md). One CPU, 31.67 s for an incomplete copy, then 280.86 s and 18,528 KiB peak for the successful pass with eight decompressed hashes verified. The final independent comparison and retirement are outside this time.

[Cavity choices and MPI rim](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/alternatives/README.md), 690460 on six processes. Build on the original compiler host took 100.83 s with 1,582,540 KiB maximum RSS. SGE 2,011 s. Cumulative maximum rank times through H9 were 32.66 s on M6 E1, 653.93 s on the original CRM-HL E1 and 1,280.27 s on the adjusted CRM-HL E1. Corresponding sums of process peaks were 3,779,692, 25,875,228 and 26,051,252 KiB. Only the last replay includes the new CAD proof of 725.35 s. Its subsequent growth took 113.76 s, transition 4.51 s, H8 181.25 s and final quality 22.86 s, by differences of rank 0 cumulative timers across barriers. The selector comparison executes both searches. The one-core fold check took 1.94 s and 169,516 KiB. No CFD step is included.

[Thickness slope across a face](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/folds/corners.log) on the four 690424 and 690434 wall meshes took 2.44 s at one core, 148,416 KiB peak. This postprocessing changes no target. The two measured lengths beside the wing junction belong to the same section.

[Private wall placement](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/folds/trial/README.md), 690450 compiled in 137.62 s with maximum RSS 1,548,400 KiB. Failed the new synthetic cylinder in 6 s. Isolated 690451 in 4 s. The [corrected test](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/folds/trial/disk.inc) built in 108.70 s with 1,548,916 KiB and passed 19 cases on 690452. The same growth binary reached H9 on the CRM-HL E1 control in 514.62 s, cumulative peaks 25,957,900 KiB. The four controls through H9 used 33.86, 57.53, 514.62 and 657.49 s, cumulative peaks 3,794,780, 6,111,740, 25,957,900 and 32,691,632 KiB for M6 E1, E2 and CRM-HL E1, E2 respectively. The trials through H9 used 45.83, 73.77, 1,299.75 and 1,534.91 s with 3,865,136, 6,237,108, 25,982,356 and 32,791,684 KiB. These include the bidirectional checks of 8.83, 10.09, 721.68 and 894.90 s after changing the walls. SGE 0 in 4,305 s for the eight replays and tests. The controls match rejection totals and stops, differ in the normal and slip traces. The separate one-core orientation, incidence and ridge checks took 5.28, 1.96 and 1.62 s.

[First cell limits](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/folds/limits.log) on both saved CRM-HL bases of 690434, independently of 690452. The one-core script took 7.30 s to reconstruct the limits, 7.65 s including physical dimensions and common-face areas, 406,436 KiB.

[690447](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/publication/joint/README.md), independent mesh, contact, gradient and state checks of 690424 and 690434. Build on nodevg-a-1 in 28.57 s. Single process on ag1, 989 s SGE. Mesh checks M6 32.63 and 25.84 s, CRM-HL 333.59 and 424.22 s. CRM-HL state check 55.12 s. Nodal and wall checks M6 21.34 and 22.86 s, CRM-HL 6.42 and 8.21 s. CRM-HL level checks 7.53 and 6.81 s. Largest process RSS 3,042,812 KiB, M6 E2 nodal check. Local summary of gradient measurements 0.18 s on one CPU. None of these times are part of the continuous or isolated CFD events.

[690442](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm6/replay/resources.csv), isolated CRM-HL E2 from disk, 4,665 s SGE, SU2 0 and strict failure. Native maximum 3,043.35 s, rank sum 18,256.36 s, minimum coverage 99.876%. Projection 114.13 s, pre-BL 1,379.44 s, extrusion 331.85 s, H8 118.21 s and parameter processing 43.07 s within remeshing. Replacement 885.64 s includes 783.06 s transfer. Remesher modeled 37,435 MiB. Sum of peaks at remesh 102,562 MiB and at replacement and exit 173,631 MiB. Six ranks on ag1.

[Offline normal constraints](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/engineering/normals/README.md) on stored junction cells of 690424 and 690434. One CPU, 0.63 and 0.65 s on M6, 7.27 and 7.87 s on CRM-HL. Maximum RSS 777,184 KiB. File and source verification outside the Python timers. No change in solver inputs.

[690434](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm6/resources.csv), 3b07ead7e2, CRM-HL, six ranks. SU2 finished, both strict checks failed. Accounting reports 7,200 s. Maximum native wall times 2,333.86 and 3,081.72 s, rank sums 14,002.79 and 18,476.27 s, minimum coverage 99.927% and 99.787%. Included [preparation](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm6/cycle.csv) 1,148.59 and 1,415.65 s, extrusion 127.13 and 365.16 s, H8 208.03 and 121.15 s, motion 23.94 and 34.23 s, CAD certification 712.70 and 884.16 s. Nested stages. Replacement 187.71 and 945.25 s includes transfer 115.98 and 789.55 s. Sum of process high-water marks 53,218 and 113,970 MiB at remesh, 77,389 and 187,055 MiB after replacement, 187,055 MiB on exit. Remesher modeled storage 26,634 and 37,435 MiB. Second-event high-water marks include the first solver. Local audit of early stops 3.43 s and 158,780 KiB on one core.

[Local geometry check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/folds/trial/README.md), 690434 E1 and 690424 E2, one CPU. Three placement methods on fourteen CRM-HL tetrahedra including STEP import and projection in 14.30 s, 528,376 KiB. Reverse witnesses in 13.69 s, 433,392 KiB, repeated with a distance control in 14.29 s, 428,744 KiB. Two wall inventories and ID replacement checks in 5.01 s, 164,856 KiB. Independent reads of the stored data, outside solver time.

[690431](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_motion11/measures.csv), private paired growth without final geometric binding. SGE 1,163 s across four six-rank operations, compile 95.12 s separately on one core, 1,553,068 KiB peak. In control and trial order, M6 growth 6.384 / 9.772 s, H8 5.415 / 4.428, reconnection 0.781 / 0.756, movement 1.966 / 1.953, totals through H9 including load 37.706 / 38.088, peaks 3,792,684 / 3,776,260 KiB. CRM-HL growth 121.040 / 120.752, H8 186.481 / 214.317, reconnection 15.880 / 17.789, movement 24.101 / 26.704, totals 518.563 / 549.607, peaks 25,860,788 / 25,866,372 KiB. Phase differences from cumulative rank 0 clocks. No delays triggered on CRM-HL. Reject the approach on M6.

[690424 M6](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges6/resources.csv) on 3b07ead7e2, 1,513 s SGE including CFD and checks. Both strict verdicts fail. Rank maxima in seconds for events 1 and 2, separate phases can overlap. Preparation 65.591 / 152.851, extrusion 6.298 / 18.115, H8 row work 6.258 / 16.822, exterior reconnection 0.716 / 2.002, parameter binding 2.718 / 3.135, movement 1.882 / 2.986, certification 8.851 / 9.869. Remeshing 99.157 / 221.313 s with 99.794 / 99.858% minimum coverage and summed peaks 7,623 / 12,966 MiB. Replacement 36.418 / 100.345 s includes transfer 30.705 / 90.714 s. Six process peaks sum to 16,818 MiB for the whole run. [Sections](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges6/fan.csv) add 60 / 231 sites to the top.

[690430 from disk](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges6/replay/resources.csv), 977 s SGE. Projection 9.689, preparation 157.0, extrusion 18.446, H8 16.310, binding 3.189, motion 2.917 s. Native max 227.833 s, coverage 99.836%, peaks 11,877 MiB. Replacement 100.542 s includes a 91.177 s transfer. Job peaks 15,702 MiB including the 500 CFD steps. Exact outputs, same strict failure. [Early termination areas](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/paired/joint/README.md) on stored M6 outputs from 690410 and 690424, both events, 0.95 s with 68,912 KiB peak on one core. [Combined layer reader](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/publication/joint/README.md) verification on 690424 E1, 1.29 s and 91,528 KiB.

[Two-panel graded insertion](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/termination/lines/README.md) on stored 690410 M6 cavities, both events including the projected edge lengths, 3.39 s on one local core, peak 104,444 KiB. [Aperture comparison](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/openings/README.md) with 690424 E1, 0.56 s, 88,684 KiB. Neither is included in solver times. [Incident stars and ordinary layer sections](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/engineering/stations/README.md) on the saved outputs of 690424 took 1.56 / 1.60 s, peak 91,540 / 98,128 KiB. Checking panel motion across the entire step took 0.84 and 0.85 s for both events of 690410 and 690424 respectively on one local core, peak 98,924 KiB.

[690421](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build11/suite.csv) completed 24 groups in 328 s on 3b07ead7e2. Largest group sum of rank peaks 780,972 KiB, four ranks. One BL object rebuilt on nodevg-a-1 in 50.27 s, maximum compiler RSS 1,540,056 KiB. [Offline link triangulation](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_cavity9/link.log) used the saved 690410 cavities for both events.

[690420](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build10/account.log) exited 1 in 109 s on LayerAbort, 1 case and 6 assertions failed. Build 51.40 s for four objects on nodevg-a-1, largest compiler RSS 1,541,380 KiB. A single link refresh left both checksums unchanged. The postbuild script initially checked the wrong name for the unit including NativeRemeshRun.inc. Verified CNativeRemesher3D.cpp and the three other units on disk.

[Growth comparison 690417](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_motion10/measures.csv) took 662 s on six ranks. Private control then coordinated growth took 4.44 and 6.05 s on M6, 149.43 and 116.63 s on CRM-HL. Growth includes exterior motion and changes of section, excludes frame, input reconstruction and H9. Rank 0 elapsed differences around collective stages. Summed process peaks 3,155.7 and 3,189.6 MiB, 20,203.6 and 20,197.9 MiB. No CFD or quality stage. Use these timings to assess feasibility. Different retry counts and load preclude a general performance claim.

[M6 disk 690414](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges5/replay/resources.csv) used 1,084 s in SGE. Remeshing 238.10 s maximum and 1,428.30 rank seconds, named coverage 99.85%, summed peaks 11,848.23 MiB and tracked storage 7,956.54 MiB. Replacement 80.11 s including 70.74 s transfer. Summed peaks through replacement and at solver exit 15,830.71 MiB. SGE 1 due to the two reproduced violations.

[M6 IGES 690410](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges5/resources.csv) completed 20 + 500 + 500 steps in a 1,509 s job. SGE 1 after the strict and station failures. Remeshing maxima 135.94 and 228.22 s, rank sums 815.47 and 1,369.03 s, named coverage 99.84% and 99.86%. [Nested costs](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges5/cycle.csv) in seconds were 68.57 and 153.83 for preparation, 4.89 and 17.91 for extrusion, 6.34 and 16.76 for row work and exterior, 36.21 and 8.05 for parameters, 1.88 and 3.00 for motion, 8.82 and 9.64 for CAD. Replacement took 35.69 and 80.32 s including transfer 29.91 and 70.50 s. Summed process peaks through remeshing 7,600.46 and 12,902.84 MiB, through replacement 8,827 and 16,919.82 MiB. Whole CFD job summed rank peaks 16,919.82 MiB, tracked native storage 3,055.83 and 7,956.54 MiB. These high water marks include prior stages. The post-run checks use separate processes.

[690408](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges4/account.log) aborted before mesh read in 4 s. [690409](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build9/suite.csv) passed after the configuration fix in 5c8d4ea84b. Total in SGE 326 s. Same 24 groups and 46 process runs with one added startup assertion per target process. Maximum group sum of peaks 779,124 KiB. Target round trips on 1 / 2 / 4 ranks took 2.38 / 5.79 / 1.93 s with 184,448 / 369,388 / 737,808 KiB summed peaks. Build 42.54 s, maximum individual 1,215,592 KiB. Ninja recorded target times behind inputs by 34 and 1 s. The additional links took 8.45 and 7.98 s in Ninja. The original solver and test binary digests match both relinks. Final dry run empty. Staging and manual test links are outside Ninja times.

[690400](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build8/suite.csv), 321 s in SGE, 24 groups and 46 process runs. Maximum group sum of peaks 780,780 KiB. Target round trips took 2.40 / 1.54 / 1.61 s on 1 / 2 / 4 ranks with summed peaks 184,400 / 369,744 / 737,176 KiB. Prior compilation on nodevg-a-1 with three workers took 455.75 s for 273 Ninja tasks. A subsequent Ninja pass confined to five link targets took 8.71 s. Time reported by Ninja excludes copying, the standalone test links and the queue. Maximum process RSS for the two build commands was 1,846,320 and 217,700 KiB respectively, without a measurement of the simultaneous builder total. [Both executable signatures](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/published/README.md) remained identical.

[Interpolation on the terminal skin](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/termination/roof/README.md) from 690380, serial on CFDHub. M6 E1 / E2 took 0.70 / 0.53 s with process peaks 48,836 / 62,076 KiB. CRM-HL E1 / E2 took 1.58 / 1.67 s with 353,032 / 304,928 KiB. Hash verification was separate. At least six identified CRM-HL E1 lines cannot reach L ≤ 4 with a single site at each intervening station on the straight segment.

[690286 on edd95ec9fd](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges3/cycle.csv) took 1,569 s in SGE. The six-rank M6 solver completed, then the strict shape and size checks failed. E1/E2 reached 139.660/223.085 s native maxima. Projection took 0/7.246 s, preparation 67.506/152.628 s, growth 4.924/17.946 s, H8 with rows 6.363/17.544 s, parameter refresh 43.586/7.200 s and continuous CAD certification 8.800/9.837 s. Reconnection nested within the postgrowth work took 0.680/1.974 s. The separate final census took 0.323/0.368 s on rank zero. Minimum timer coverage was 99.84/99.85%. Replacement maxima 38.575/90.868 s include transfer 32.542/81.412 s. Sums of process peaks during remeshing were 7,650.95/12,842.31 MiB with 2,931.95/7,589.93 MiB modeled. Replacement reached 8,928.45/17,552.93 MiB including the solver, job maximum 17,552.93 MiB. The [stage breakdown](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges3/resources.csv) includes nested maxima and cumulative high-water marks.

[690337, isolated M6 E2](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges3/replay/resources.csv) took 958 s. The same 4 files, 500 CFD steps and strict failures recur. Native 216.531 s with at least 99.85% coverage. Projection 9.545 s, preparation 145.366 s, growth 17.241 s, H8 with rows 17.019 s, parameter update 7.263 s and CAD 9.750 s. Replacement 90.675 s includes transfer 81.313 s. Modeled 7,589.93 MiB and summed peaks 12,005.01 MiB at native exit, 16,685.07 MiB for the job.

[690347, isolated HLPW5 E2](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm3/replay/resources.csv) took 4,838 s. Four identical outputs, one identical CFD step and 373,370 strict rejections. Native maximum 3,067.914 s with at least 99.81% coverage. Projection 115.068 s, preparation 1,406.28 s, growth 325.821 s, H8 with rows 124.277 s, parameter update 94.760 s and CAD 879.248 s. Replacement maximum 968.131 s includes transfer 792.967 s. Modeled 34,382.98 MiB, summed peaks 105,660.57 MiB on remesher exit and 186,045.45 MiB for the job. The six-slot allocation was 288 GiB.

[690375 and 690378](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/publication/adaptive/README.md), independent single-process checks. 855 s in the first job. Contact and orientation on the four published meshes took 30.12, 22.25, 307.83 and 392.23 s in M6 then CRM-HL order. Maximum RSS 2,725,540 KiB. CRM-HL state and coordinate inspection took 54.03 s and 2,489,044 KiB. Wall support comparisons took 7.36 and 6.92 s. Initial M6 nodal joins failed on slight boundary coordinate changes. The second job took 35 s and only repeated these two joins with incidence checks, using 1,905,032 and 3,038,344 KiB. No CFD repeated.

[690380](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/equilibrium/README.md) ended with exit 2 after 1,479 s on six ranks. Private bases through H9 took 32.69/60.29 s for M6 and 588.31/623.13 s for CRM-HL, with peak sums 3,675.14/6,027.60 and 25,778.76/32,625.10 MiB. Constrained redistribution within the stages took 1.038/1.508 and 16.642/16.659 s. These times exclude the CFD solver and transfer. They include initialization of the private stage, independent measurements and extra bookkeeping. The four outputs fail strict checks and replay identity with the live solver. The [exact sign test](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_order2/run.log) took 20.05 s with compilation and a peak of 338,960 KiB.

[690387](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/wall/README.md), 1,803 s in SGE, six ranks. Private CRM-HL E1 and M6 E2 reached H9 in 1,617.123 and 75.525 s including a pre-extrusion certificate of 728.771 and 9.842 s. The maximum local wall edit took 15.579 and 0.429 s. Growth with front recovery took 447.504 and 17.195 s including a new round on CRM-HL after withdrawing 50 proposals. Final displacement took 20.790 and 2.143 s. The sums of rank peaks reached 25,805.25 and 6,147.06 MiB. Both stages still fail strict. No transfer or solver. [Four reads of the stored bridges](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/termination/README.md) took 0.57 to 1.82 s each and at most 334,680 KiB. The two paired wall and offset integrals took 10.45 and 1.73 s with peaks 668,180 and 170,932 KiB on one core of CFDHub. File verification is separate.

[690290, CRM-HL](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm3/resources.csv) took 7,126 s in SGE. Solver exit 0. Both strict audits fail. E1/E2 native maxima 2,333.067/3,044.515 s. Projection 0/80.198 s, preparation 1,106.344/1,427.410 s, growth 173.279/329.934 s, H8 with rows 210.538/124.843 s, parameter update 56.632/93.512 s and CAD 714.675/873.514 s. Reconnection 16.378/11.491 s and rank-zero final census 3.119/5.392 s are nested. Minimum coverage 99.92/99.87%. Modeled memory 24,286.76/34,382.98 MiB, summed high-water marks at native exit 52,799.28/114,258.43 MiB. Replacement 191.255/890.692 s includes transfer 119.013/769.847 s and solver initialization 1.606/2.234 s. Cumulative peaks including solver and transfer reach 77,107.18/196,107.25 MiB. The job sums to 200,813,824 KiB under the 6 × 48 GiB request. The [change from 690127](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/paired/adaptive/README.md) includes more section sites and the extra exterior cavity pass. The second donor and metric also changed. These timings measure the instrumented workflows.

The incremental edd95ec9fd build used 67.91 s for Ninja on nodevg-a-1. The separate 690285 suite took 318 s, 21 groups with 39 processes and a largest per-group sum of 760,776 KiB. These costs exclude CFD and solution transfer.

690273 took 1,116 s in the queue allocation including four cold bases and three final audits. After loading and frame construction, growth with the adaptive join took 4.194/16.921 s on M6 and 155.815 s on HLPW5 E1. Transition cost 0.133/0.434/1.926 s, H8 pass 4.406/12.075/181.774 s, contractions 0.038/0.073/0.496 s and recombination 0.458/1.060/5.605 s. Six-rank peak sums through checkpoint were 3,175.348/4,150.887/20,009.527 MiB. HLPW5 E2 failed in the join after frame reconstruction at 164.876 s and 12,010,232 KiB. No CFD or transfer in this job. Independent verification 690283 took 68 s on one cluster core.

690271 took 83 s on the three finished adaptive interfaces of 690239. Rank zero cumulative elapsed times for load, ownership exchange, cavity closure and save were 0.057/0.300/0.754/0.791 s and 0.251/1.348/2.453/2.612 s for M6, then 0.850/3.977/18.508/19.002 s for CRM-HL E1. Six-process sums of resident peaks through save were 1,687,536, 3,334,488 and 8,495,416 KiB. Serial audits added 2.32, 8.03 and 30.06 s with 106,104, 336,908 and 882,600 KiB. Each audit rechecked the original and the reconnected volume. The trial excludes the cost of constructing the front.

690263 took 1,865 s. SGE exit 2 preserves the mismatch with the conventional solver. All four cold events reached H9. M6 E1/E2 reached their exterior checkpoints at 32.404/57.473 s with 3,169.438/4,135.148 MiB summed peaks. Growth took 4.899/20.133 s, the H8 pass 4.628/12.253 s and row recombination 0.441/0.928 s. CRM-HL E1 reached its differential frame at 469.307 s, growth at 621.048 s, H8 pass at 790.037 s, recombination at 799.050 s and the checkpoint at 805.585 s. Its cumulative sums of peaks at frame, growth and checkpoint were 10,548,768, 20,365,064 and 20,440,716 KiB. See the second-event breakdown below. These isolated times include reloading the saved geometry.

690261 completed the four conventional mesh checks in 984 s on one core. Exact orientation, incidence and contact checks took 36.01/31.78 s on M6 and 335.15/451.49 s on HLPW5 with individual peaks 340,852/441,904 and 2,019,228/2,716,096 KiB. Checking both HLPW5 states took 72.37 s with 2,467,916 KiB. These checks ran in sequence outside the solver.

690263 on HLPW5 E2 took 397.777 s through reference and base reconstruction, 403.909 s through the frame, 679.216 s through growth and the adaptive join, 683.214 s through the transition, 812.891 s through the H8 pass, 815.521 s through merging, 825.858 s through H8, 842.237 s through recombination and 859.614 s through the exterior checkpoint. These are cumulative readings on rank zero. Summed process peaks at frame, growth and checkpoint were 12,031,300, 23,840,056 and 24,247,200 KiB. Independent movement and minimum-height reports took 2.19 s at 118,632 KiB on one local core and 1.57 s at 12,576 KiB on CFDHub.

690239 took 1,502 s with SGE exit 1. M6 E1/E2 reached the exterior checkpoint at 31.936/54.315 s including 4.316/17.103 s growth, 4.747/12.413 s H8 pass and 0.442/0.936 s row recombination. Sum of peaks 3,204.801/4,198.082 MiB. HLPW5 E2 reached the frame at 393.877 s with 12,035,664 KiB, then failed at the join. The process peaks at failure are missing after MPI abort. SGE maxvmem 22.876 GB measures virtual memory. The independent single-core check 690260 took 35 s. Its full failed-star reconstruction took 8.67 s with 130,124 KiB peak, followed by three interface checks in 1.61/17.11/5.02 s, maximum 875,008 KiB.

690239 CRM-HL E1 measured 388.866 s through CAD reload and frame, 121.956 s growth with fans, 1.925 s transition, 192.495 s H8 pass, 0.487 s contraction, 2.869 s further H8 and 5.602 s row recovery. Reached H9 at 720.157 s and wrote the exterior at 720.733 s. Sum of peaks 19,978.254 MiB on CFDHub. Subsequent serial analysis 32.36 s, 641,016 KiB. On 690197 the same base needed 107.776 s for growth and 105.385 s from transition to H8. The exterior is the main increment and regresses in shape. These checks omit solver and transfer.

690197 used 3,327 s for six signed replays of the saved BL-free bases on six ranks. All passed H9. SGE exit 2 records mismatches against the solver. Elapsed times are cumulative from the standalone driver and exclude the CFD workflow. The sum of per-process high water marks in KiB is separate from the sequential Python analysis.

| Base | Read and reattach s | Through frame s | Through extrusion s | Through transition s | Through H8 s | Through row recovery s | Through heights s | Peak sum KiB | Analysis s and peak KiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| M6 E1 | 21.830 | 22.164 | 26.009 | 26.366 | 31.036 | 31.484 | 31.945 | 3,176,668 | 1.45 and 72,004 |
| M6 E2 | 22.820 | 23.303 | 39.447 | 40.144 | 52.417 | 53.357 | 54.021 | 4,076,024 | 1.57 and 95,576 |
| CRM-HL E1 | 386.676 | 390.728 | 498.504 | 504.834 | 610.219 | 616.103 | 621.931 | 17,945,712 | 31.63 and 599,704 |
| CRM-HL E2 | 507.754 | 515.123 | 723.670 | 732.051 | 829.257 | 838.881 | 849.249 | 23,058,016 | 23.63 and 510,880 |
| Earlier CRM-HL E1 | 431.958 | 436.511 | 563.709 | 568.183 | 677.528 | 684.227 | 690.911 | 18,469,964 | 33.34 and 743,220 |
| Earlier CRM-HL E2 | 438.296 | 445.447 | 701.546 | 709.710 | 837.925 | 850.618 | 862.060 | 23,389,844 | 31.30 and 640,156 |

The cold replay has different normal checksums and exterior cells from the live solver. Compare timing and quality on matching inputs and drivers.

The one-core guarded check 690192 took 198 s on ag1 with 1,554,416 KiB Python peak. Control and guarded solves took 0.288 and 0.397 s for M6, 118.964 and 21.076 s for HLPW5. The control failed on HLPW5. These times exclude H8 and prism recombination. 690235 used one core for 43 s on the same stars. Four constrained quality sweeps took 1.697 and 12.403 s, within 2.50 and 15.96 s checks at 77,996 and 384,316 KiB peak. The separate MPI driver for 690239 built in 60.44 s with 1,313,036 KiB peak.

The subsequent physical height, unsuccessful late displacement, linearized bound and corrected fixed-face checks took 0.46, 2.13, 0.60 and 0.50 s respectively on one core. The signed-column compression census over four events took 2.34 s and 161,764 KiB peak RSS. The synthetic two-sided contraction took 0.11 s and 33,168 KiB. Extraction from MPI output remains unmeasured. After extraction the three outer ring checks on M6 E1 and E2 and HLPW5 E1 took 1.34 s total on one CPU, with 205,472 KiB peak RSS. The shared synthetic dimensional analysis took 0.77 s and 64,968 KiB on one core.

The [local conflict study](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/README.md) on 2,326 saved cells used 2.36 s for the linearization check, 2.72 s for the comparison with a failed working set, and 2.86 s for the two active-only checks including exact determinants. One core, peak RSS 67,148 KiB. These timings exclude the launcher wait and do not estimate the cost of the full solver.

The sparse projection of 690174 required 0.342 and 7.642 s on 63,423 and 532,467 constraints respectively. These times are inside 74.54 s of the two-case driver including section and star I/O, validation and reporting, at 1,517,052 KiB peak RSS. The full job took 157 s on one ag1 core. The first job 690173 stopped after the controls on a Python import path error. The second exited 2 with 92 HLPW5 violations. The changed support and additional outer constraints preclude a direct speedup claim against 690164.

The [section trial](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/front/README.md) on one ag1 core used 158.82 s for both offline BL checks with 3,166,176 KiB maximum RSS. Joining both exteriors ran into the private 1,800 s deadline on CRM-HL, with 1,303,392 KiB maximum RSS. SGE 690164 took 1,988 s including compilation, verification and these nested measurements. These are private replay costs.

The offline first-row bound check on both signed STEP bases and two earlier controls took 42.01 s and 935,032 KiB on one local core. These are separate from solver costs.

The first remesh of 690127 on ag1 took about 2,202 s and 51,274 MiB summed process peaks at return. Preparation took 1,127.81 s, extrusion 112.82 s, H8 with recombination 111.12 s, parameter refresh 61.29 s and certification 719.04 s. The maximum replacement time was 192.67 s including 120.95 s transfer. Event 2 has finished the layer stage in 1,951.93 s including 90.93 s projection, 1,426.31 s preparation, 207.88 s growth, 106.41 s H8 with rows and 94.35 s parameters. The certificate passed in 872.65 s. The second native maximum was 2,917.22 s and the sum of peaks was 111,229 MiB. Second replacement took 860.71 s including 757.92 s transfer. The [stage maxima](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm2/resources.csv) use the maximum for each label across ranks, which may differ from the root log. Minimum coverage 99.9248% then 99.8796%. Cumulative peak sums 74,089.78 then 175,229.79 MiB at replacement. The last figure is also the exit sum. Total 6,855 s SGE, SU2 returned 0, the job exited 1 on quality and initial history checks.

The [offline section test](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/stations/README.md) used 126.58 s and 3,466,036 KiB peak on one core, including compilation. The two samples took 13.92 and 106.62 s with reconstruction and measurement included. Rejected for quality.

[690177](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm2/replay/resources.csv) used the second CRM-HL input from disk. SGE 4,710 s on ag1. Native maximum 2,882.60 s, minimum coverage 99.89%, tracked storage 31,109.99 MiB and summed peaks 103,428.66 MiB. Reported projection 113.322 s, preparation 1,349.43 s, growth 199.336 s, H8 with rows 104.271 s, parameters 94.237 s and certificate 874.259 s. Replacement took 875.128 s including 773.662 s transfer. Summed peaks 165,798.51 MiB at replacement and exit. The strict result is unchanged.

[690123](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges2/replay/resources.csv) took 901 s on ag1 from the isolated M6 input. Native maximum 216.315 s, minimum coverage 99.85%, tracked storage 6,776.26 MiB and summed peaks 11,913.81 MiB at native return. Replacement took 80.563 s including 70.990 s transfer. Final summed peaks 15,998.32 MiB. The same four files and CFD values reproduce the failed quality result.

[690113](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/paired/README.md) took 1,449 s SGE on ag1 for M6 at 10° with 20+500+500 CFD steps. [Recorded maxima and sums](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges2/resources.csv) give 136.371/214.192 s native with 7,583/12,726 MiB summed rank peaks. Rank 0 nested BL 120.142/195.146 s including 66.605/147.937 pre-BL, 4.080/16.721 growth, 5.004/13.682 H8 and row work, 43.560/8.399 parameter work. CAD certificates 8.855/10.482 s. Replacements 34.879/78.972 s including transfers 29.179/69.872. Peak sum at exit 16,999.34 MiB. Both volumes still fail quality. Separate [single-core area and height check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/limits/README.md) took 13.75 s and 719,252 KiB peak.

[690108](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build6/suite.csv) passed the 21 groups of a0d124da37 in 311 s on ag1. Largest sum of peaks within a group 760,524 KiB. Compilation on nodevg-a-1 took 164.11 s including 97.85 s for Ninja. Its 1,234,068 KiB maximum is a process high water mark and the simultaneous worker sum was not measured.

[690099](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/publication/README.md) verified all four published volumes on one process in 811 s SGE. M6 files 30.19 and 22.60 s, STEP first and isolated second 310.94 and 395.55 s. Peak RSS 2,755,096 KiB during the second STEP test. The additional check of coordinates and thermodynamic admissibility took 33.66 s. Offline costs are separate from the event timers.

[690095](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/orthogonal/README.md) took 1,884 s SGE on ag1. Cumulative rank-zero seconds since the start of each replay are below. The wall step includes the operator and the repeated score. Joined includes contact checks and reconstruction. Frame follows the continuous CAD proof. Row replacement follows the exterior H8 pass. H9 includes the first-height check. The peak sums in KiB are from all six processes for each sequential case. No solver matrices or transfer in this test.

| State | Base | Wall | Joined | Certified | Frame | Grown | Transition | H8 | Rows | H9 | Peak sum KiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| [M6](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_ortho1/m6/run.log) | 25.361 | 25.880 | 30.890 | 43.495 | 44.221 | 48.933 | 49.418 | 55.471 | 55.791 | 56.065 | 3,466,028 |
| [CRM-HL](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_ortho1/hlp/run.log) | 454.893 | 487.752 | 535.238 | 1,498.888 | 1,505.420 | 1,655.968 | 1,661.716 | 1,800.450 | 1,806.118 | 1,811.237 | 18,458,164 |

[690093](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/footprint/README.md) took 500 s SGE, exit 1. M6 reached the saved base at 25.223 s, wall edits at 25.720, contact and rebuild at 30.464, proof at 42.664, frame at 43.241, growth at 47.773, transition at 48.219, H8 at 54.391, rows at 54.705 and height verification at 54.898. Cumulative six-rank peak sum 3,461,232 KiB. STEP reached the saved base in 433.262 s with 9,790,768 KiB then failed the forecast. Only one final RSS receipt was written during the MPI abort. [Offline reconstruction](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/gram/README.md) took 1.44 s and 374,424 KiB on one core.

[690092](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/anchors/README.md) took 1,021 s SGE on ag1. Initial distributed geometry to wall plan took 158.613 s, serial disk attachment and frame took 443.818 s, accelerated disk attachment and frame took 402.217 s. The respective six-rank peak sums up to each frame were 11,446,744, 12,183,552 and 12,142,684 KiB. No volume growth in these times. [Tangent motion](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/untangle/README.md) took 24.68 s on one local core including controls and input checks, 1,525,488 KiB peak, 51 and 11 iterations. Quality failed on both patches.

[690085](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/resume/README.md) on ag1 took 5,094 s SGE and 3,534.50 s maximum native time with 99.9055% minimum timer coverage. Compared with 690061 event two, surface preparation 3,932.71 to 1,901.21 s, full CAD 1,181.73 to 942.31 s. Wall frames and growth remain under review. The paired wall files agree and the cell counts differ. [Measurements](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_resume1/replay/resources.csv) include replacement 928.93 s with 827.66 s transfer. Sums of process peaks were 104,413.72 MiB at remesh, 120,694.29 MiB at geometry return, 176,566.05 MiB at replacement and exit. Different driver, instrumentation and host load. For the isolated [sector test](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/sector/README.md) on one local core, 21.16 s and 539,364 KiB peak including input checks. [First-row experiments](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/footprint/README.md) use the saved bases of 690030 and 690032 with 690036 as the layer control.

[690084](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/outer/README.md) ran in 100 s including both exterior controls and checks. Rank zero spent 0.240 and 2.468 s on two exchanges and 0.287 and 24.464 s on the following pass on M6 and CRM-HL. Sums of process peaks were 1,779,640 and 8,406,180 KiB. [Sector construction](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/fan/README.md) on the saved columns took 8.50 s on one local core, peak 377,672 KiB. It failed orientation.

[690083](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/nearest/README.md) paired 77,831,980 reverse lookups in 1,290 s on six ranks. Sum of peaks 5,899,812 KiB. The maximum query time fell from 64.805 to 6.626 s with 0.049 s for indexing. The sum saved over ranks is 312.47 s. Paired certificate elapsed time 1,274.71 s includes both lookups, 477.08 s forward and 661.77 s reverse overall. The 428.50 s second event deficit remains larger than the entire scan.

[690081](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/rims/README.md) took 172 s SGE, 167.30 s to the last MPI checkpoint, six ranks and 10,386,996 KiB sum of peaks. The test reattached the STEP model, walked the old seam trees and checked both bounds on the retained wall.

[690080](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/bounds/README.md) took 1,651 s SGE, six ranks, 7,911,040 KiB sum of peaks. Paired local projection and full STEP certification took 768.32 and 864.08 s for events 1 and 2, including reverse checks of 589.40 and 648.37 s with waits. No integrated speed claim.

[690079](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/slabs/README.md) took 304 s SGE, maxvmem 9.635 GB, one serial process. Offline assembly 17.50 and 224.89 s includes first-row bounds. Interval solve 0.66 and 12.89 s. Reconnecting entire prisms left 26,186 and 602,741 rejected cells. No integration.

[690061 second BL](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/growth2.log) on the same six processes, 4,556.57 s cumulative on rank 0. Projection 76.02 s, surface preparation 3,932.71 s including 615.802 s for the CAD target search, extrusion 303.20 s, transition, H8, row reconnection and observation 133.94 s, parameter refresh 93.74 s. Savings of 5,125,300 → 370,411 overlength BL tets at the cost of 593,530 points. H9 passed on 255,987 faces. Both BL and exterior quality failed. The sum of cumulative peaks at pre-BL was still 102,523.30 MiB. [Second certificate](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/native2.log) passed in 1,181.73 s. Return packing 77.51 s on rank 0. [Deadline failure](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/refusal.log) at 5,828.497 s maximum, 34,968.017 s summed. Tracked 31,208.49 MiB, sum of six cumulative peaks 112,609.08 MiB at rejection. MPI abort left five exit peaks unavailable. No second transfer. SGE exit 1 after 9,464 s.

[690061](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/cycles/README.md) first CRM-HL event on 917884d1bd. Saving the composed input and the resulting pre-BL snapshot took 0.252 and 0.874 s on rank 0. The sums of cumulative process peaks at these boundaries were 13,359.13 and 17,470.91 MiB. The surface inverse search reported 243.911 s for eight witnesses. The [rank 0 BL record](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/growth1.log) gives 2,063.20 s including 1,763.72 s pre-BL, 124.21 s growth, 109.13 s for the transition, H8, row reconnection and observation together, and 58.13 s for parameter refresh. The [complete native phase](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/native1.log) took 3,047.867 s maximum or 18,286.705 s summed, including 925.701 s for certification of 865,253 tiles. Minimum timer coverage 99.94465%. Sum of process peaks 51,697.75 MiB including the earlier solver, versus 21,712.34 MiB summed tracked storage. The [replacement](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/cost1.log) took 192.272 s including geometry 61.129 s, geometric checks and wall distance 3.261 s, solver initialization 1.545 s and transfer 126.309 s including supermesh 115.2 s. The sum of cumulative peaks reached 75,345.18 MiB after transfer, 75,864.4 MiB after mesh output, and 102,523.30 MiB at the [second composed input](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/compare-base2.log).

[690060](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/refine/README.md) took 292 s SGE, one serial process at a time. Compile 7.95 s, M6 assembly 16.43 s and HLPW5 assembly 207.89 s. Single and multiple cuts including independent checks took 1.02 and 1.06 s for M6, 11.35 and 19.92 s for HLPW5. Of these the multiple-cut operator took 0.606 and 16.417 s. The largest process RSS was 10,155,176 KiB during assembly. 690059 stopped after 4 s on a Python import conflict. [The separate observer build](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crm1/compile.log) for 690061 used 68.23 s and 926,040 KiB maximum on the login host.

[690043](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_iges1/resources.csv) M6 IGES, 10° geometry, 917884d1bd. SGE 1,409 s, SU2_CFD success, BL quality check failed. The three CFD blocks took 8.753, 338.880 and 520.607 s. The two adaptations took 173.132 and 305.474 s. Native maxima 128.778 and 206.921 s, six-rank sums 772.557 and 1,241.232 s, minimum coverage 99.85%. Within native, pre-BL took 65.252 and 143.421 s, extrusion 3.789 and 15.873 s, H8 with layer recombination 4.993 and 13.126 s, parametrization 36.471 and 8.195 s. Replacement took 36.044 and 89.638 s including 30.598 and 80.350 s of transfer. Cumulative peak sums in MiB were 7,390.93 and 12,664.27 at native exit, 8,616.63 and 17,552.04 after replacement and 17,552.04 at solver exit. Tracked native bytes reached 2,734.39 and 6,742.02 MiB. Overlapping scopes must stay separate.

[690042](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build5/suite.csv) used 314 s SGE for 21 groups on ag1. The largest sum of process peaks in any group was 761,848 KiB. The separate incremental build took 168.24 s on the login host including 106.04 s of Ninja. The build tool reported 1,787,748 KiB as its largest individual peak.

[690041](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/opening/README.md) took 168 s SGE on a single process including the 26.88 s build. M6 and HLPW5 offline column plans and all cell checks took 14.06 and 124.57 s with peaks 384,320 and 2,410,128 KiB. No volume push or CFD. Both plans were rejected.

[690036](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/panels/README.md) took 416 s SGE. The private compile took 96.48 s. Wall tests took 3.79, 1.64 and 1.84 s on 1, 2 and 4 processes with peak sums 196,304, 367,176 and 724,756 KiB. M6 and HLPW5 independent reconstruction took 20.73 and 249.45 s on one process. The six-process checks took 1.444 and 13.034 s including input, comparison and H9. Replacement took 0.341 and 4.595 s within these checks. Peak RSS sums were 2,256,108 and 11,904,404 KiB. These times exclude growth, H8, transfer and CFD.

[690032](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/integral/README.md) took 1,868 s SGE. The six HLPW5 ranks each repeated the full STEP association. Restore took 492.848 s vs 163.610 s with the private distributed reader of 689938. Cumulative times reached 1,478.652 s at certification, 1,484.011 s at frame setup, 1,611.513 s at growth, 1,616.128 s at transition, 1,619.246 s at H9, 1,623.598 s at the row check, 1,624.355 s after saving and 1,735.402 s after H8. The sum of peak RSS readings grew from 9,786,820 KiB at restore to 9,913,864 at certification, 17,955,364 at growth, 17,958,796 at H9 and 18,695,468 on disk export. The independent single-process check took 122.52 s and 3,187,108 KiB. No transfer or CFD at this boundary.

[690030](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/integral/README.md) took 91 s SGE. The M6 replay took 39.656 s after a 33.33 s compile. Cumulative phase times were 26.944 s at restore, 27.685 s after frame construction, 32.404 s at growth, 32.860 s at transition, 33.053 s at H9, 33.513 s at the row check and 33.601 s after saving. H8 includes its checks and output. Sum of six peak RSS readings grew from 2,927,532 to 3,455,140 KiB. The independent pass took 13.54 s and 498,484 KiB. No CFD or transfer in this job.

[690028 and 690029](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/coupled/README.md) ran for 40 s and 36 s. The first compilation stopped at the engine. After the declaration fix, compiling and linking the engine took 27.70 s. Serial BL tests used 2.96 s and 196,104 KiB. Five focused tests took 1.30 and 1.07 s on two and four ranks, with peak sums 366,484 and 724,640 KiB. The times exclude MPI startup.

[690026 and 690027](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/terminal/README.md) ran for 187 and 189 s. M6 assembly took 13.86 s at 579,592 KiB and the checked operation 0.96 s at 163,140 KiB. HLPW5 assembly stopped at 162.93 s on a reader error. The repeat took 173.28 s at 3,343,680 KiB, then 6.37 s at 876,380 KiB for the operation and checks. The C++ stages inside those times took 0.574 and 4.792 s. These stages each used one process.

[690022](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/stitch/README.md) used 231 s including build, I/O and independent checks. The serial M6 replay used 15.75 s and 643,708 KiB peak RSS. HLPW5 used 203.38 s and 3,787,856 KiB. These are separate processes run successively. No CFD or exterior mesh work is included.

[690017](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/direction/README.md) took 406 s including builds and test binaries. Single process wall plans with quality checks took 29.20 s for M6, 314.05 s for CRM-HL. Peaks 331,496 and 2,360,512 KiB. Neither plan includes volume deformation.

[690012](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/lifetime/README.md) on ag1 took 1,354 s. Native maxima 130.945 and 199.678 s, replacements 35.393 and 83.763 s including conservative transfers of 30.111 and 75.817 s. Through remeshing, rank peaks summed to 6,843.77 and 10,490.20 MiB. Final sum 14,643.31 MiB. Paired files match. Historical identity failed. [690014](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/donor/README.md) took 660 s for two HLPW5 driver builds and initial solves. RSS at handoff fell from 8,745.55 to 8,014.87 MiB, sum of peaks from 9,131.48 to 8,693.97 MiB. Both are private studies. From 29 December 23:57 CET, reserve the measured resources needed on CFDHub. The PC alone keeps the 19,073 MiB cap.

[690008 to 690011](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/lifetime/README.md), separate build from b153c2356b. The 103 Ninja steps took 218.25 s with three workers. Relinking the same binary after the timestamp check took 34.61 and 20.90 s. ILU and FGMRES fixture wall times 1.66 and 1.85 s, single process peaks 436908 and 229748 KiB. No speed claim.

[689999 and 690000](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/gradation/README.md) took 240 and 424 s on CFDHub. In 690000 the private build took 56.28 s, M6 and HLPW5 wall planning and row checks took 30.52 and 327.39 s with peaks 343000 and 2319376 KiB respectively. All stages ran serially. The latter timings include the full independent row census with NumPy. Neither measures solver adaptation time.

[689991](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/packing/README.md) took 266 s on one slot. Planning and independent full-column checks took 24.76 s for M6 and 228.52 s for HLPW5. Process maxima reported by time were 385,788 and 2,418,204 KiB. Checks used the sealed wall and thickness data without another CFD pass. Both quality checks failed. The HLPW5 matrix and flow basis estimate fell from 25,134 to 22,220 MiB. It excludes geometry, halo copies and transfer.

[689989](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build4/suite.csv) repeated the 18 groups on ag1 in 329 s. Backend tests took 150.69 s. Largest sum of process peaks in one group 767,980 KiB. Separately, the 49 Ninja steps on nodevg-a-1 took 206.56 s, excluding the build tree copy and focused test link. The maximum RSS of a compiler child was 1,786,712 KiB. Cumulative peak for the three build workers unavailable.

[689992](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_mapped2/status.log) on ag1 completed 20, 500 and 500 iterations in 1,388 s including checks. Maximum native times of 128.509 and 210.958 s, minimum coverage of 99.877% and 99.879%, sums of native process peaks of 7,109.65 and 11,933.04 MiB. Replacement took 36.956 and 83.943 s, including transfer of 31.524 and 75.414 s. Sum of six final process peaks 15,521.09 MiB. Final SGE status 1 from the comparison with 689390 after the wall frame change. The continuous checker passed. Disk replay [689994](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_mapped2/replay/stages.log) reproduced its second event in 852 s, 214.218 s native, 99.892% minimum coverage and 81.147 s replacement including 73.111 s transfer. The job peaked at 14,582.13 MiB across six ranks. Different hosts, build targets and meshes prevent a speed comparison with 689979.

[689979](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_mapped1/stages.log) on ag2 stopped at the 2,700 s SGE wall limit after 20, 500 and 362 CFD iterations. Native maxima 197.154 and 350.200 s. Minimum coverage 99.753 and 99.770%. Sums of native rank peaks 7,105.42 and 11,835.66 MiB. Mesh replacement 50.210 and 117.979 s including transfer 36.557 and 94.725 s. The last observed sum of peak RSS through mesh output was 15,983.67 MiB. Final rank peaks unavailable. The scheduler records virtual memory separately. No end-to-end pass.

[689978](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/regression/README.md) linked the incremental update in 62.17 s. Total job time with source copy and 18 test groups was 543 s. Backend tests took 163.38 s. The largest sum of process peaks in one group was 764,880 KiB.

[689974 and 689976](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/regression/README.md) used 689941. G3 took 551.23 s and saved_current took 89.43 s. The six-rank prefix took 446.13 s with 9,808,551,936 bytes summed over the sampled peaks. FP2-P3 first collapse used 76,652,506 units of work. G2 passes. GQ, G3 identity and saved_current fail.

[689977](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/pivot/README.md) built and tested exact planar swaps in 85 s, with a maximum per-suite sum of rank peaks of 770,836 KiB. The unchanged four-rank BL suite passed all 16 cases per rank.

[689973](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/regression/README.md) took 119 s on 689941, including 101.74 s for 481 and 3.73, 4.10, 4.71 s for the shared native checks on one, two and four ranks. MPI launcher maxima alone do not measure summed peaks.

[689971 and 689972](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/condition/README.md) took 131 and 177 s on the scheduler. Candidate build 51.55 s, reader 5.99 s. Cell replay including the paired row experiment and independent check took 15.54 s and 586,536 KiB on M6, 142.97 s and 3,462,772 KiB on HLPW5. Serial readers, no CFD or new geometry. Both jobs have nonzero statuses as documented.

[689955](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/shape_fit/README.md), same executable on M6 and HLPW5. Six-rank reload through comparison 27.305 and 460.808 s, sums of process peaks 2,943,836 and 9,788,348 KiB. Of these times 26.383 and 451.861 s are spent through base load. HLPW5 uses the full per-rank restart association versus sharded association during the 162.274 s load of 689938. Separate Python checks 1.12 and 9.28 s. Scheduler 531 s. No growth or new certificate.

[689951 and 689952](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/contact_move/README.md), two M6 disk replays on six ranks. Times through growth and save 33.788 and 33.244 s, separate H8 with the frozen control 51.395 and 49.958 s. Sums of rank peaks 2,946,940 and 2,944,072 KiB. Scheduler 114 and 115 s. BeeGFS blocked before the first start. The counts after H8 still fail on both sides.

[689969](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/resample/README.md) reused the growth executable of 689952. Serial wall phase 126.044 s and 913,856 KiB, including IGES before and after at 45.264 and 44.295 s and disk retriangulation at 1.953 s. Six ranks through save 33.100 s, separate H8 with control 49.335 s, sum of peaks 2,936,096 KiB. Scheduler 319 s includes builds and independent checks. Quality failed on 32,354 cells.

[689975](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/focus/README.md) applied one closure pass on the saved H8 exterior. Local only 0.204 s, 1,345,352 KiB summed peaks. With two focus shifts and an additional snapshot 0.605 s, 1,677,448 KiB summed peaks. Both wall times exclude the initial reload and final snapshot. Build 19.99 s, input control 1.61 s, audit 6.15 s, scheduler 44 s. No layer growth. Residual exterior failures 6,317 and 3,052.

[689949](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/recount/README.md) checked the original and factored C++ shape measures against 17,068,353 stored protected cells in 140.97 s at 3,183,604 KiB on one process. Regional joins ran separately in 2.98 s at 740,168 KiB. Scheduler 159 s. The replay used existing volume and geometry results throughout.

[689941](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_build2/suite.csv) compiled the 78c4e5aaae candidate in 333.09 s with three build workers, including the solver link. The build tool reported 1,833,332 KiB for the largest process. The scheduler measured 790 s including setup, frozen inputs and 17 test groups. The largest measured sum of test process peaks was 756,332 KiB for BL at four ranks. Backend tests ran for 154.51 s. These are isolated build and test measurements.

[689938](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/qualified_steps/README.md) read the sealed HLPW5 wall on six processes. Reopen took 163.610 s, with 162.274 s through the base load. The complete OCCT certificate took 956.719 s, cumulative elapsed 1,120.344 s. The sum of six rank peaks at this point was 9,925,736 KiB. Both directions passed over 27 surfaces and 865,253 inverse tiles. The original 689905 verdict took 834.721 s and was incomplete. Different cluster load and the extra restricted enclosure both contribute to the elapsed difference. The separate offline 118.01 s is not additive. This stage time does not include original construction.

On the same replay the frame finished at 1,125.51 s, growth at 1,330.462 s, transition at 1,340.100 s, row checks at 1,342.066 s, save at 1,343.045 s and exterior H8 at 1,851.274 s. Rank 0 H8 took 98.620 s, rank 4 took 507.144 s. The sum of rank peaks reached 10,812,068 KiB. Independent serial checks followed MPI, with 3,172,316 KiB and 2,101,440 KiB peaks. Scheduler wall time 2,849 s includes preparation, compilation and verification. Exit 2. Quality failed, with 446,139 exterior cells outside the limits and a three-count discrepancy in the protected rows. The estimated 20,294.97 MiB for CFD matrices with ILU uses the resulting graph and excludes solver storage beyond those matrices.

[689936](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_countproof1/run.log) reproduced both directions on the sealed STEP nets and 168,649 wall panels in 118.01 s. One process, 221,248 KiB. The selective second tree used 43,883 extra forward visits for a total of 133,357,064. This corrects the observer layout of 689932 (117.92 s, 221,176 KiB).

[689933](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wallfit/README.md), M6 IGES at 10°. Scheduler 329 s. Wall replay 131.270 s on one process (915,548 KiB), including 4.964 s for the 1,228 moves. Six processes reached the frame in 26.065 s with 2,942,020 KiB combined. Growth failed at layer 33 after 20 outer deformation trials. Incomplete peak records after MPI abort.

[689905](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_traced1/receipt.log), HLPW5 solver through the pre-BL. Scheduler 3,285 s with build, maximum native 2,767.381 s, sum of six process peaks 17,589.3125 MiB. Nested defect location 260.787 s, final certificate 834.721 s. Reached the private stop with 13 unresolved forward panels, no sampled violations. Independent test expected two invalid supports but saw zero. [689921](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_traced1/coverage.log) surveyed all 168,649 panels offline in a job of 208 s. [689929](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_steps1/run.log) checked the corrected fixture on disk, scheduler 347 s with build. Reattachment 67.04–69.56 s per process, elapsed through plan 167.822 s including reattachment. Sum of peaks at the plan 9,796,460 KiB. No extrusion. See [the storage forecast](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_steps1/storage.log).

[689887](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/trace/README.md), HLPW5 rejection before wall output. Scheduler 2,088 s including build, rank 0 remesh 1,025.903 s, maximum native 1,025.840 s, summed process peaks 17,721,597,952 bytes (16,900.63 MiB). The actual rank logs include the failed event. [689893](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/balance/README.md), M6 private stage. Scheduler 294 s including build. Serial wall 128.166 s including 4.513 s of edits and both CAD checks, 915,296 KiB. MPI cumulative through base, frame, growth, transition, save and both H8 runs 26.950, 27.404, 39.646, 40.156, 40.245 and 59.009 s. Summed peaks 2,945,400 KiB. The checks on saved files took 33, 9 and 11 scheduler seconds. [689903](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/exits/README.md) took 110 s including compilation. Cumulative MPI times at base, frame, terminal plan, growth, transition, save and both H8 runs were 26.432, 26.943, 27.031, 33.722, 34.293, 34.406 and 61.201 s. Summed peaks 2,943,212 KiB. 689902 took 884 s through 17 groups and a fixture failure. No full event timing.

[689885](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_motion1/compare.log), M6 at 10°. Scheduler 116 s. Cumulative rank 0 time to base 28.131 s, frame 28.570 s, growth 34.879 s, transition 35.409 s, save 35.507 s and both H8 runs 55.738 s. The separate layer verification took 12.48 s. Peak sum 2,939,124 KiB. H9 passed, final quality failed.

[689881](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_contour1/run.log), replay of 689823. Scheduler 424 s. Rank 0 cumulative attachment and base read 151.892 s, eight endpoint pairs 152.205 s, trim queries 155.430 s, rebuilt state 207.504 s, restored state 245.230 s, directed check 246.443 s. STEP association across six ranks 61.11–62.58 s inside the load, compared with 375.091 s in the single-caller path of 689874 on other hardware. Peak sum 11,609,560 KiB. The reported modeled field is an allowance in the offline driver, separate from RSS and the 19,073 MiB gate. No CFD or full certificate.

[689874](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_trimvertex3/run.log) finished in 1,207 s including the build. Replay through both writes 958.047 s. Rank 0 first load 32.432 s, full CAD reattachment 375.091 s, base read 66.042 s, checks through the first write 66.157 s, reread 32.576 s, second CAD reattachment 336.369 s, child proposals 0.205 s and final write 49.175 s. The six [peaks](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_trimvertex3/results.sha256) sum to 11,835.39 MiB. These are elapsed intervals in a test of saved geometry. No flow solution or adaptation timing claim.

[689871](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_shell1/run.log) took 50 s including the build and 35.84 s of user CPU for one offline M6 reconstruction, peak 1,551,900 KiB. Quality rejected. [689860](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_trimvertex1/account.log) failed during initial decoding in 247 s including build, 2,283.93 MiB summed for the six replay processes. [689866](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_trimvertex2/account.log) took 758 s including build and the 540 s replay timeout. Seven mixed-seam failures on each rank. Peak receipts incomplete. Neither driver measures a whole event.

[689823](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_fresh2/archive.sha256) took 3,223 s including build, 17 test groups and fresh CRM-HL promotion. Maximum native time 2,210.352 s with a forced stop before extrusion. Nested times include 242.910 s for targeted repair and 684.822 s for the failed bidirectional check. The six [process peaks](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_fresh2/processes.log) sum to 17,413.72 MiB. No timer-coverage claim for this diagnostic. 15,254 and 13,811 early chord requests produced 14,781 and 13,253 insertions. Eight distinct support collisions at both levels. The [independent wall check](integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_newlinks1/archive.sha256) in 689859 took 69 s with an exit status of 2. The vertex is absent and the initial state differs in partition and tensor rounding. No timing comparison at equal input with 689810.

[689819](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_fresh1/archive.sha256) took 278 s through compilation and one failed assertion on the three-surface junction. No solver launch. 689823 changed the component traversal and passed the same 82 assertions.

[HLPW5 689798](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_creased1/archive.sha256) took 695 s in SGE through compilation, 17 test groups and early rejection of a persisted reference on the raw grid. The abort before remeshing left one of six process peaks. No event RSS claim. [689809](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_loaded1/account.log) took 14 s through a failed comparison before solver start. Both checks concern the fixture. The same program is reused with the adopted symmetry positions. [689810](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_loaded2/disk.sha256) reproduces the six projection files, the native reference and the input volume. Capture 41.50 s against 16.54 s in 689657. Before and after redistribution 713.58 and 723.59 s. These are elapsed times from remeshing entry, with the cumulative maxima reaching 17,815,314,432 bytes at the second snapshot. The [closed private stage](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_links1/receipt.log) took 2,393.00 s maximum across the ranks, including 233.03 s for target collection and 806.07 s for certification. SGE 2,748 s includes the driver and checks. The sum of six process peaks was 17,586.47 MiB. Certification failed at four repeated inverse samples. The offline checks in 689816 took 68 s including a 20.33 s scan of all 27 trimmed patches. In 689817 the wall feasibility experiment took 45 s. In 689818 the combined volume proposal and exact check took 14.66 s in an 18 s job. These are isolated stage costs, with no speedup claim or accepted mesh.

[HLPW5 689770](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_crease1/run.log) took 617 s in SGE and 538.96 s for one serial process including STEP, rebuilding the policy, writing and reading the volume. Peak 2,923,152 KiB. Failed the single-curve test on the four-member chain.

[M6 689748](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_layers2/verify.log) took 112 s in SGE. The expanded and indexed replays took 36.614 and 37.785 s including 26.798 and 28.697 s through base loading. Summed peaks 3,638,848 and 2,943,852 KiB. Exact reconstruction of 2,048,219 protected cells on the common reader. No CFD allocation in either measurement.

[M6 689743](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_rebuilt1/review.log) took 385 s in SGE, including 100.861 s maximum native time (605.084 s summed), after loading the saved wall. Sum of process peaks 5,604,577,280 bytes. H9 and CAD passed, quality failed.

[M6 689741](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_layers1/run.log) reached H9 and wrote the standalone stack in 35.818 s with a summed peak of 2,933,192 KiB. Failed binary comparison against the full driver from 689653.

[M6 689720](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_compact1/run.log) took 188 s in SGE, including 125.262 s for the single-owner wall replay. The 80 edits took 2.860 s. Initial and final IGES checks took 45.385 and 44.928 s. Peak RSS was 912,248 KiB. No layer growth ran in this check.

[M6 tangential replay](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/tangent/shear4/run.log) on one reserved local core took 39.08 s after compilation with a 1,201,212 KiB peak. Thirty sweeps reduced the objective but increased failed cells by 7,338 and distorted the columns. Rejected.

[CRM-HL seam replay 689689](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/junction/README.md) took 717 s in SGE, including 646.684 s for the single-rank STEP comparison, reattachment and four surface inventories, with a peak of 2,732,396 KiB. No CFD. The [archived duplicates](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_surface2/offloaded.log) released 1,063,640,784 bytes on CFDHub. The two retained meshes have the original hashes.

[CRM-HL 689657](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_surface2/receipt.log) took 3,088 s including the build and controls. The native maximum was 2,215.229 s, sum 13,291.321 s across six ranks, summed CPU 13,209.655 s and sum of peak RSS 17,546.883 MiB. The 240.475 s interior survey and 813.119 s final proof are included. Before and after the ownership exchange the elapsed times were 694.902 and 704.834 s. The private stop followed a failed geometry check with four inverse samples beyond tolerance. No BL or transfer ran.

[CRM-HL construction probes](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/survey1/run.log) used one reserved local core and the 144,098 saved CAD domains. The 689651 wall took 19.34 s and 45,044 KiB. The 689640 wall took 28.49 s and 45,048 KiB. This isolates inverse witness extraction. Neither figure includes the direct proof, OCCT conversion or the solver.

[M6 elastic displacement 689653](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) took 280 s in SGE, including compilation and separate review. Maximum native time was 101.683 s after reload, 610.029 s summed. The 67.464 s BL phase includes 7.908 s extrusion, 10.861 s H8 and 44.258 s parameter work. The separate CAD check took 32.165 s. Six process peaks sum to 5,395.39 MiB. The saved wall bypassed preparation. H9 and CAD passed, quality failed. The independent column search took 11.86 s on one reserved local core.

[CRM-HL trimmed rim 689651](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 1,154 s in SGE and 1,049.29 s per process, about 6,295.74 s summed. Assembly took 129.342 s from startup, reconstruction ended at 171.752 s, reload at 199.258 s and wall planning at 203.898 s. The nested CAD check took up to 844.756 s, including the incomplete continuous proof. Six RSS peaks sum to 11,250.41 MiB. No layer extrusion or CFD.

[M6 full growth trial 689647](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) stopped at layer 32. SGE took 266 s including build, maximum native time 81.196 s, summed time 487.140 s, sum of peaks 4,679.38 MiB. [Linked tip replay 689649](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) could not close the fixed rim. SGE took 256 s including build, rank maximum 182.479 s and summed peak 10,488,552 KiB. No further full certificate ran on the unchanged volume.

[CRM-HL six directed edits 689645](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 990 s in SGE. The six processes reported 902.98 s each, about 5,417.88 s summed. Cumulative elapsed times were 130.75 s to attach, 179.31 s to rebuild, 207.26 s to restore, 212.03 s through the three height forecasts. The STEP certificate took another 689.73–690.33 s per process, 4,141.37 s summed. The sum of peaks was 13,028,168 KiB. The separate one-process graph estimate took 5.62 s and 673,616 KiB. The tip failed with 5 triangles and 28 samples.

[Revised import 689640](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 2,602 s in SGE including build and tests. The slowest solver process reported 1,845.047 s including 720.096 s for CAD. Sum of rank times 11,070.250 s, sum of peaks 17,519.55 MiB. The two focus captures at 694.761 and 704.692 s bracket a change in 96 owners including capture overhead. STEP failed on 9 triangles and 65 inverse samples. [M6 archived column search](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) took 5.94 s and 216,880 KiB on one local core. Fixed trajectories left 2,037 stacks with no admissible order.

[CRM-HL directed splits 689639](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 296 s in SGE, 228.486 s including geometry attachment. The last census started at 14.832 s within the repair. Sum of peaks 8,574,004 KiB. Six cuts left 8 forward and 59 inverse failures in the local test on 689621.

[CRM-HL reference 689638](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) took 249 s in SGE, 220.273 s in the program, including at most 145.172 s through CAD promotion. Summed peaks 9,726,292 KiB. Of 3,043 candidate edges, 3,036 changed and all 85,104 nets passed positive Jacobian checks. The experiment ends after rereading the initial volume. 689639 checked the STEP incidence of all seven changes.

[CRM-HL replay 689635](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 367 s in SGE, 286.154 s in the program, including 147.952 s to attach the geometry and 24.194 s for local edits and witness checks. Summed peaks 8,578,164 KiB. The repair left 8 forward and 63 inverse samples over tolerance.

[CAD coverage 689634](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md), SGE 214 s on node-a-ag1 with 38.49 s compilation. Trim and cavity 1.68 s, STEP 109.19 s and MPI 1.44 s, M6 pair 37.14 s serial and 24.55 s reversed on two ranks. Summed process peaks 195132, 986596, 348196, 492208 and 696660 KiB. All five groups passed. Timings include driver startup and the plate test uses a separate B-Rep.

[CAD coverage integration 689631](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md), SGE 215 s including 40.38 s to compile. STEP 109.01 s and 1.44 s on two ranks passed. Trim 3.66 s and M6 34.47 s serial, 23.99 s reverse on two ranks failed. Respective summed peaks 197416, 489620 and 695272 KiB. No time comparison on the incomplete proofs.

[HLPW5 offline edits 689628](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 331 s in SGE, 266.093 s including 121.663 s for attachment and 39.394 s for the 18 cuts and final local scan, 8575784 KiB summed peaks. The final check still found 11 forward and 57 old reverse violations.

[STEP coverage 689627](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) completed both directions on the failed 689469 checkpoint in 136.395 s of computation and 140 s in SGE, 226412 KiB peak on one process. Reverse visits fell from 266487544 in 689598 to 55654663. Forward visits 135947794, trim work 26286243. The 485 unproved faces include every measured violation. These figures exclude solver sampling and CAD attachment.

[HLPW5 integrated wall 689621](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 2,516 s in SGE on node-a-ag1 including compilation, 13 regression groups, CFD and the requested pre-BL stop. Load averages at solver launch were 79.62, 84.50 and 81.72. Native maximum 1,832.660 s, sum 10,995.939 s across ranks, CPU 10,940.397 s. The input snapshot at 15.438 s and the two ownership snapshots at 678.641 and 692.679 s use cumulative time. Nested chord maxima were 16.658 and 14.961 s. The certificate took 669.166 s, leaving about 1,163.5 s outside that call. Summed process peaks 17,592.914 MiB equal the job report. Geometry failed with 12 forward and 96 reverse violations. The stop precedes layer construction, full timer accounting and publication.

[HLPW5 two early passes 689619](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 687 s in SGE, including build. Replay 601.48 s, 11,244,712 KiB summed peaks. Nested times include STEP reattachment at 104.884 s, then passes of 141.48 and 252.799 s including contact and geometry exchanges. Peak rank times for chord work were 138.208 and 247.545 s on rank 2. The first exchange moved 2,289 cells. The cross-binary norm assertion failed after the replay. Independent arithmetic and volume checks ran separately.

[Spatial selection 689620](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 342 s in SGE and 251.169 s in replay, including 108.738 s to attach STEP. Both passes together took 40.863 s vs 394.279 s on 689619. Their slowest rank spent 17.353 and 14.802 s on chord work. All 13 compared outputs agree byte for byte. Summed peaks 11,238,904 KiB. Both ran on node-a-ag1 with different concurrent activity.

[HLPW5 progressive preparation 689601](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) failed CAD in both directions. SGE 4,498 s, native maximum 4,177.503 s, 17,988.28 MiB summed peaks. Nested times include 2,060.498 s through the first surface group, another 24.733 s through the second ownership snapshot, and 752.533 s for certification. The early exchange sent 52,237 of 53,299 cells to rank 0. The matched direct control 689606 also fails CAD. SGE 2,360 s, native maximum 2,058.431 s, 18,143.96 MiB summed peaks. It took 781.383 s to the first group snapshot, another 10.664 s to the second and 763.424 s for certification. Phase coverage on the instrumented binary is insufficient for acceptance. Offline audit 689608 took 422 s including build, 104.865 and 113.213 s for the two projections (3,665,052 and 3,673,300 KiB summed peaks). After restoring the STEP attachment, 689609 took 460 s including 429.012 s through both frame comparisons. The sum of process peaks was 10,689,900 KiB. M6 column check 689610 took 69 s with one process, peak 866,864 KiB. STEP 689611 took 153 s, peak 63,612 KiB, and exhausted the inverse work limit at root 28.

[HLPW5 initial cuts 689596](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 669 s including the build, 615.615 s including reattachment, 9,607.88 MiB summed peaks. Nested pass maxima 10.187 and 16.150 s include contact verification and the first includes 53,299 migrating cells. Audit 689597 took 9 s. These use fitted planes. The first paired job 689599 stopped on a mobility mismatch in 360 s. Restoring the configured plane in 689600 took 98.8124 s including the sidecar checks, 114 s with build, 6,322,440 KiB summed peaks.

[HLPW5 coarse surface 689591](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 272 s on six ranks including build, 246.985 s in the replay and 9,086.17 MiB summed peaks. The nested wall sweeps took up to 4.700, 3.788 and 3.572 s respectively at factors 16, 4 and 1, the last for measurement only. Independent review 689594 took 11 s. [Offline coverage 689592](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) took 138 s on one rank. It failed the trim work limit. The joint trim witnesses of 689598 take 344.19 s in a 348 s job and exhaust the forward visits after 93,202 faces. These runs precede full pre-BL preparation.

[M6 projection 689557](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/heights.md) took 435 s including build, short tests and the partial isolated second event. Native maximum was 220.052 s, sum 1,320.149 s and peak sum at the audit 9,828.79 MiB. Remesh timer coverage was at least 99.889%. [M6 transition 689559](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) took 99 s. The separate target and layer calculations took 10.93 and 48.54 s. H8 rank maxima were 14.466 and 4.379 s for control and directional inputs, with peak sums 1,442,820 and 1,302,488 KiB. These use different tensors. Quality failed in both. M6 689564 at 10 degrees took 301 s including build and audit. Native maximum was 104.214 s and sum 625.146 s with 5,529.55 MiB summed peaks. Nested pre-BL 69.433 s, growth 8.016 s, H8 7.232 s, parameters 10.447 s and certification 5.818 s. Minimum remesh coverage 99.82%. CAD and quality failed. M6 689568 on the same initial input took 533 s including 109.06 s for offline checks. Native maximum 269.565 s, sum 1,616.848 s, peak sum 7,122.38 MiB. Normalization 17.128 s, pre-BL 144.367 s, growth 24.617 s, H8 52.771 s, parameter update 10.416 s, certification 12.396 s. More than twice the pre-H8 exterior cells and much worse quality. HLPW5 689566 stopped at the CAD-9 assertion after 51 s including build.

[M6 coupled forecast 689622](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) took 359 s in SGE, including the private build and independent audit. Load at solver launch on node-a-ag1 was 60.13, 65.91 and 74.44. Native maximum 181.374 s, sum 1,088.130 s, summed process peaks 5,411.21 MiB. The 147.151 s BL interval includes 66.397 s for the base, 5.624 s for extrusion, 64.783 s for H8 and 9.440 s for parameter update. CAD took another 31.134 s. The H8 interval rose from 14.998 s in 689585 with both the field and the front changed. Geometry and H9 passed. The layer schedule failed its physical and volume checks.

[M6 689585](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) restored CFD identity at 10°. SGE 305 s including build, first certificate and offline checks. Native maximum 126.442 s, sum 758.581 rank seconds, minimum remesh coverage 99.9028%, peak sum 5,497.68 MiB. Pre-BL 61.433 s, extrusion 7.457 s, H8 14.998 s and parameters 9.318 s within 94.030 s of BL. CAD 30.528 s. [STEP charts](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) took 14 s in 689587 and 18 s in 689589 including compilation. The latter used 365,052 KiB for the largest process. [Tip fit](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 3.57 s in 689586, 205,528 KiB.

[M6 689583](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) took 270 s on CFDHub, including the observer build and first certificate. Native maximum 130.743 s and sum 784.359 rank seconds, remesh coverage at least 99.8868%, peak sum 5,494.39 MiB. Pre-BL 64.155 s, extrusion 7.653 s, H8 15.678 s and parameter work 9.715 s within the BL stage. CAD 30.638 s. CFD inputs differ from 689564. [STEP 689584](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) took 13 s including build, 364,996 KiB maximum for the largest process, with five unresolved supports.

[Candidate build 689576](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/design.md) took 1,705 s on CFDHub, including 1,435.48 s for the single-worker rebuild. All 13 focused groups passed. The largest sum of rank peaks was 986,192 KiB. No adaptation time is inferred from this job.

[M6 689573](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/transition.md) ran for 220 s, ending on the second base's modeled memory check. First base 95.65 s including 16.29 s for the initial certificate, 1.81 s repair and 44.16 s for the successful continuous proof. Second base 29.28 s initial certificate. One rank, peak RSS 911,488 and 1,159,336 KiB in two successive processes.

[HLPW5 689570](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) ran for 647 s including build, 585.49 s in the single-rank STEP replay. Distance and repair took 61.09 and 50.16 s within that time. Peak RSS was 4,100,644 KiB. Two-star filling leaves 171 tracked violations and 18 above ten times tolerance on the tip. Same inputs and forward subset rule as 689554.

[HLPW5 689560](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 656 s including build, 602.79 s in the single-rank STEP test. Distance took 66.94 s and repair 40.66 s. Peak RSS was 4,103,452 KiB. No new point passed insertion. The M6 trial harness stopped in 689562 after 32 s in the build and in 689563 after 141 s before pre-BL. Neither measures remeshing performance.

[HLPW5 689554](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) took 1,539 s for one build and two sequential single-rank runs. Direct and joint elapsed times were 728.89 and 740.54 s, including CAD association. Distance took 59.10 and 62.06 s, repair 40.70 and 44.19 s. Peak RSS was 4,103,400 and 4,100,112 KiB. No full coverage or transfer.

[Offline review 689550](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/heights.md) took 51 s on one core. Height, exterior and layer checks took 14.74, 14.83 and 11.06 s in series. Maximum individual RSS was 559,404 KiB. Historical identity failed. [HLPW5 689548](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/wall.md) stopped after the initial surface measurement. The control process used 3,049,668 KiB over 577.87 s including CAD association. SGE took 642 s with compilation and tests. The second control in 689551 reached SurfaceDistance and stopped at overlay admission, taking 747.87 s and 4,102,724 KiB. SGE took 820 s. Neither measured joint repair.

[M6 height comparison 689547](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/heights.md) on six ranks took 619 s for the build and four consecutive runs with requested stops after H9. Maximum partial native times were 52.651, 50.759, 50.735 and 154.980 s, rank sums 315.739, 304.264, 304.269 and 929.723 s. Peak sums were 5,267.80, 5,273.73, 5,039.35 and 9,739.81 MiB. Second-event projection took 9.79 s, pre-BL 88.95 s, extrusion 22.03 s, H8 23.11 s and refresh 7.90 s on the reporting rank. No certification or transfer. Initial offline check failed on the symmetry refresh.

[STEP progression 689539](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/levels.md) failed before the first ownership exchange. SGE 1,265 s, maximum partial remesh 898.244 s and peak sum 16,966.93 MiB. The longest local pass was the first one back at full resolution, 290.48 s. The 22.77 s of distance work include 14.97 s of sampling, each a maximum. No final certification ran.

[STEP replay 689525](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/goal_trace1/measure.log) on six ranks took 1,469 s including build, reference reconstruction, witness output and two measurements. The initial forward-only scan took 110.955 s. Both directions on the saved pre-BL surface took 833.686 s. Summed process peaks at that boundary were 7,607,864 KiB. It reproduced 689469. [Offline analysis 689538](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/direct.md) took 9.62 and 1.58 s on one core for the two separate inputs. No solver performance comparison follows from this replay.

[HLPW5 pre-BL 689469](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/prebl1/stages.log) ran for 2,206 s on six ranks. Maximum timed remesh 1,929.267 s, minimum coverage 99.9850%, including 766.865 s of bidirectional certification. Snapshots before and after the ownership shift were at 750.391 and 761.276 s, including I/O. The first-pass rank maximum for distance work fell from 228.508 to 22.997 s, with sampling nested at 180.362 and 14.974 s respectively. The populations changed. Sum of peaks at the diagnostic stop was 18,744,782,848 bytes (17,876.42 MiB). No BL or transfer ran. Geometry failed.

[M6 joint split replay 689523](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CAD_3D_GOAL/m6_transition/replay.log) on one rank took 27.14 s of 48 s including the build, peak 1,371,068 KiB. It exhausted the cell allowance with 75,920 long front edges.

[NativeMapped regression 689390](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/mapped1/check.log), six ranks. The maximum native rank times were 134.094 and 159.776 s. The lowest timer coverage was 99.83%. Conservative transfer took 46.235 and 75.583 s, included in replacement. The sum of observed rank peaks was 14,428.06 MiB. Total job time including flow was 1,267 s. [Isolated event two 689395](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/mapped1/replay/check.log) took 900 s including 500 flow iterations. The maximum native rank time was 172.684 s with minimum coverage of 99.72%. Transfer took 78.537 s within replacement. Observed rank peaks summed to 13,425.27 MiB.

[Local BL staging 689397](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/bl_memory.md), same six ranks and ten identical output files. The two native peak sums fell from 7,745.86 and 11,894.91 MiB to 7,042.34 and 11,317.13 MiB. The sum of observed rank peaks across the full run rose from 14,428.06 to 14,783.16 MiB. Native times were 145.927 and 161.230 s with at least 99.86% timer coverage. Transfers took 46.809 and 74.974 s. The job took 1,301 s. These results establish output identity with lower native peak sums. Whole-run memory and wall time remain higher in this pair.

[H8 quality check 689400](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/quality_h8.md) took 177 s with a single post-transfer iteration on six ranks. Event one reproduced all three M6 IGES geometry files of 689364. Exterior quality failed on 178,467 of 544,389 cells. This duration is excluded from production comparisons.

[HLPW5 prefix 689406](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/hlpw5_prefix.md) used 923.55 s through the first ownership exchange and volume snapshot on six ranks. Rank 2 spent 180.36 s in distance samples and 154.65 s in collapse samples, nested respectively in 228.51 and 327.55 s. The first core pass took 857.20 s including wait. Recorded peak sum was 15,681.75 MiB before BL. Event timing and acceptance are still open.

[HLPW5 689413 and M6 689420](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/hlpw5_prefix.md) are private measurements. HLPW5 fixed-wall replay took 851 s on one rank including reload. Repeated specific-face queries took 32.44 of 87.11 s. The separate [M6 transition experiment](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/quality_h8.md) took 49 s and stopped with 74,030 overlong edges. Rechecking all 18,930 trim witnesses in 689428 took 607 s including setup and reload and left 19 unresolved samples. The 851 and 607 s jobs have different diagnostic work.

[Original M6 angle of 10 degrees](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/README.md#distanza-assoluta-dal-cad-sul-caso-m6-a-10). Both six-rank jobs ended at the CAD check, after 149 and 147 s. The [separate read-only audit](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/quality2/cpu.log) of the two saved bases took 68.89 s on one process and peaked at 655,040 KiB. It does not enter the solver timings.

[689364](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle6/checked.log) used six CFDHub ranks with 46bdedd6c9. Events 1 and 2 took 136.953 and 168.233 s at the slowest native rank. Minimum timer coverage was 99.84% and 99.85%. [Stage records](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle6/stages-checked.log) give the nested pre-BL times 60.48 and 76.73 s, extrusion 6.84 and 18.83 s, outer repair 10.91 and 18.29 s, parameter refresh 15.56 and 7.00 s, geometry 30.39 and 32.04 s. The second projection took 5.75 s. Transfers took 30.40 and 64.24 s. The job took 1,524 s including CFD. The six rank peaks at logged boundaries sum to 15,373.87 MiB. Both mesh/reference/solution triplets match 689339. Different loads prevent a performance claim. [689375](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle6/replay/check.log) repeated the second event from disk. Native time 195.897 s, timer coverage 99.79%, summed peaks 14,356.3 MiB. All four files agree after 500 further iterations.

[Mixed STEP disk restart](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/restart.md) reproduces the four second-event files after boundary coordinates are normalized before validation. Memory and disk native times were 0.943 and 1.036 s on one rank and 6.308 and 6.350 s on two ranks. These small cases exercise I/O and transfer correctness.

[689339](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/README.md) runs M6 IGES on six ranks. Event 1 took 156.235 s at the slowest native rank. The minimum exclusive timer coverage was 99.623%. The first native summary reports 8,944,062,464 bytes across the process peaks. Within the event, root logged 65.71 s before BL, 7.56 s of extrusion, 12.09 s in H8 and 19.33 s updating bindings. CAD verification took 30.39 s including 237,639 tiles. Mesh replacement then took 41.41 s including 30.88 s for conservative transfer. These times overlap the enclosing phases. The angle setting is 0 and the length tolerance is 0.1 mm throughout the comparison. Event 2 took 189.851 s native, minimum timer coverage 99.705%, 13,127,286,784 B summed native peaks. Root reports 7.41 s projecting the metric from the incoming solution, 86.46 s preparing the new base, 20.19 s extrusion, 22.15 s H8, 8.25 s parameter update and 32.16 s to check the second wall. The replacement took 78.45 s including 66.58 s for transfer. The scheduler reported 1,730 s for the 20/500/500 CFD workflow. The sum of the six largest individual process peaks observed in the stage and native logs is 15,300.918 MiB. The standing job ceiling is 19,073 MiB. The configured 16,384 MiB is per rank. Isolated final CFD 689352 reloaded the eight IGES faces and advanced by one iteration in 41 scheduler seconds.

[Two-rank cut, 689243](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/owner2/owner.log). On 2,772 cells, 1,425 moved and max/mean ownership was 1.320. Maximum rank time was 1.555 s for selection and migration with reporting on. Both ranks together counted 1,217,232 bytes in this phase, including messages to themselves. These are small, contended runs and cannot estimate savings for a full event. The previous two untargeted shifts left 35 defects at 0.54925 in, the new exchange left 20 at 0.31823 in. See the [failure and correction](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/README.md) on a separate cut with 216 cells.

[689269](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle1/outcome.log) failed the same M6 IGES tolerance on six ranks. Its 170 s of scheduler wall time includes 4.59 s in the geometry audit. No transfer or continuing CFD was attempted. [689256](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/real1/projection.log) read the entire HLPW5 authority and checked the three newly supported original edges in 414.76 s on one process. This includes loading and construction and cannot isolate a split cost.

[689307](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/m6stage1/selective/result.log) and [689310](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/m6stage1/ring/result.log) on 688973 each made 3,170 OCCT projections during multi-apex reconstruction on one owner. The nested timings of 0.296 s and 0.258 s include 18 disk attempts. Two disks now pass the interface check. With verified IGES curve pairs, [689315](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle3/receipt.txt) used 150 s of queue-accounted wall time including 98.14 s in the BL stage (60.88 preparation, 6.65 extrusion, 10.31 H8, 15.43 parameter update) and a separate 5.19 s CAD check. [689322](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/angle4/receipt.txt) with the interior probe used 152 s including 98.87 s in the BL stage and 5.11 s in the CAD check. The events failed geometry. Timing excludes downstream transfer and restart. [689338](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/proof2/cad9_cover.o689338) ran the positive and negative M6 wall controls through the integrated certifier in 57.01 s serial and 43.90 s on two ranks in reversed order. Times include import and checking of both surfaces.

[Automatic selection with joint surface and volume repair](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/joint1/run.log) took 0.035, 0.057 and 0.095 s in the existing multi-apex phase with selective seeds, including both operators on the affected rank. The combined build and six serial replays took 96.81 s. GNU time reported 686056 KiB peak for a process. These figures do not measure the full job or a change in end-to-end speed.

[CAD cavity volume check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/cad9/fill.txt) on one worker on nodevg-a-1 used 0.0004–0.0026 seconds per bounded search on three pre-BL regions with the replacement surface supplied. These times exclude CAD surface selection, independent verification, communication and admission.

[689174, M6 independent check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6bounds/README.md) used a single slot. The seven-region copy took 27.95 s wall and 42,388 KiB peak process RSS for both directions. The six-region control took 28.24 s and 42,796 KiB. SGE reports 59 s and 176.848 MB peak virtual memory for the combined batch including compilation. The untimed import and separate 4.90 s exact conversion are outside both comparisons. These timings measure the M6 proof fixture only.

The input audits ran on one slot. [689178](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6bounds/two/account.log) completed in 32 s. The wrapper build of 689179 and one compile retry timed out at 120 s. [Direct compilation](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6bounds/match/direct.time) took 66.39 s. [689186](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6bounds/match/complete.log) took 57 s including both imports and alternate parameter checks. Peak virtual memory 385.676 MB. The different build paths and disk contention preclude a performance comparison.

Six ranks restore the pre-BL M6 state. One owner runs the patch trials on the complete volume. Native maximum rank time includes the in-process observations. SGE wall includes setup and shutdown. Memory is the reported sum of the six rank peaks. See the [dossier](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/README.md) for scope and reproduction.

| M6 job | Wall s | Max native s | Job peak bytes | Observation |
|---|---:|---:|---:|---|
| 688983 | 64 | 15.031 | 4443582464 | Exact split checks on 12 edges |
| 688985 | 87 | 37.635 | 4718985216 | Selective pass left 18 forward and 208 reverse failures |
| 688986 | 89 | 37.488 | 4713558016 | Direct pass left 20 and 219 |
| 688989 | 85 | 37.859 | 4724121600 | Two pinched shells and one mixed support excluded |
| 688991 | 83 | 37.137 | 4741201920 | Two transactions passed locally, leaving 10 and 94 |

The 28 December HLPW5 [neighbour search](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/neighbors-bounded.log) took 4.76 s for the two discrete proposals on one pinned CPU, peak 545720 KiB. Each C++ replay includes OCCT loading and two passes on each branch. The first [comparison](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/replay.log) took 63.56 s including compilation and both cases. Face 6 initially refused missing fixed parameters. Its [corrected replay](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/vol6p/trial.log) took 18.03 s plus 23.04 s separate build. These times exclude earlier wall enumeration and MPI handoff. No production speedup follows. Preparing both proposals on the complete HLPW5 snapshot, compiling the diagnostic programs and checking 75,003 contact pairs took 18.85 s and 417640 KiB peak on one CPU. Bidirectional certification is separate.

HLPW5 [single-process replay](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/trial/run.log) took 20.70 s and 558420 KiB peak for both branches combined. Neither branch closed the local 0.54925 in defect. The [full incidence test](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/independent/all.log) took 4.75 s and 380856 KiB peak. These measurements do not establish an integrated speedup.

## Shared-engine checks at 26f83e688e, 28 December 2026

Independent SGE jobs on CFDHub, with cases executed sequentially inside each job. Wall clocks include launcher and verification time. The test timings are separate from solver event budgets.

| Job | Wall s | What ran | Outcome |
|---|---:|---|---|
| [688978](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/check26f83/bl-account.log) | 635 | G3 about 547 s and saved_current about 83 s | Physical G3 passed with 2,452 splits. Both historical exact comparisons failed. |
| [688979](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/check26f83/g1-account.log) | 653 | G1 serial 627.35 s, MPI-2 9.11 s and MPI-4 11.68 s | No change to historical case and failure tables. |
| [688980](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/check26f83/shared-result.log) | 117 | 481 group 102.32 s and G4 at 1/2/4 ranks 3.80/3.77/4.82 s | Exact 481 payload, all 39 G4 cases on each rank passed. |
| [689003](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/g5-off/workflow.json) | 2096 | G5 OFF native 1089.004 / 612.183 s, coverage 98.819 / 99.219%, proof SUM 66780 / 58364, summed peaks 9794879488 / 12508659712 bytes | Physical checks passed, 0/6 reference matches |
| [689021](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel/continuous2/account.log) | 39 | Mixed STEP continuous 6.040 / 6.759 s, summed peaks 453611520 / 457539584 bytes | Continuous passed, isolated second event failed at reference write |
| [689031 and 689033](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel/mixresume/cad8_disk.o689033) | 16 + 17 | Same STEP control after the codec correction. Native 5.618 / 6.285 s, prefix 5.622 s, isolated 5.512 s. Maximum summed peak 458153984 bytes. | Three solver exits 0. Isolated reference readback byte-exact on each rank. Four cross-path identities failed. |
| [689034](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkcurveio/prefix-review.json) | 490 | First collapse work 76652506, six ranks, 9808785408 B | G2 passed, GQ identity failed |
| [689036](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel/mixsingle/cad8_disk.o689036) | 11 | One rank STEP, native 0.988 / 0.974 s vs isolated 1.198 s, peak 233295872 B | H9 passed, event-two identity failed |
| [689038](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkcurveio/bl-results.json) | 636 | G3 physical 2576 splits, 3459698688 B. Saved current 1355030528 B | Both exact comparisons failed |
| [689047](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel/payone/cad8_disk.o689047) | 11 | STEP one rank, corrected live index. Native 0.922 / 0.921 s vs 1.012 s isolated, peak 232783872 B | Identical mesh and both references, CFD identity failed |
| [689048](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel/paytwo/cad8_disk.o689048) | 30 | STEP two ranks. Native 5.407 / 6.089 s vs 5.205 s isolated, peak 457347072 B | Same mesh after renumbering. Strict identity failed |
| [689062](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkpayload/shared-account.log) | 121 | Shared checks on 8d34cdbcd7 | 481 passed in 56 cases and G4 in 39 cases on 1, 2 and 4 ranks |
| [689063](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkpayload/g1-account.log) | 676 | G1 serial, two and four ranks | Case and failed assertion tables match historical reference |
| [689070](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkpayload/prefix-review.json) | 513 | Six ranks, first collapse and prefixes | G2 passes, GQ rank zero 549 vs 553 |
| [689071](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/paired/bidir.out) | 1298 | HLPW5 private joint edits, 1275.60 s audit, 5654028 KiB summed peaks | VIOLATED, 381/938 sampled failures |
| [689080](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/checkpayload/bl-results.json) | 650 | G3 physical pass at 2699 splits, peak 3464302592 B | G3 identity fails at edit 4, saved_current at row 3 |
| [689138](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6second/account.log) | 84 | One slot, 75.91 s in the denser M6 control, 189932 KiB peak | 5145725 samples without a measured violation. The separate [seven-disk bidirectional audit](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6second/m6free/witness/cert.log) took 22.52 s and 457552 KiB and remains INCOMPLETE |
| [689151](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/five/bidir.out) | 1261 | HLPW5 five private proposals, 1246.59 s audit, 5673088 KiB summed peaks | VIOLATED, 352/874 sampled failures on 27 active faces |
| [689158](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/tip_initial/account.log) and [689159](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/tip_retry/account.log) | 21 + 548 | One-slot fixture setup failures, reader ceiling then missing surface work allocation | No placement measured |
| [689162](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/tip_active/account.log) | 380 | Single-slot reload and projections 360.88 s, 974772 KiB. Pre-BL star check 4.24 s, 415848 KiB | Three trace cuts, 26 positive child signs |
| [689163](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/tip_chart/account.log) | 65 | 13659 support queries in 59.33 s, 581580 KiB | Zero qualifying triangulations on face 32, before and after each cut |

[Private HLPW5 case 210093](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/face6west/vol6p/trial.log) took 18.17 s including both alternatives and initialization, peak 558452 KiB. [Five-disk assembly](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/aftplans/five.log) took 19.85 s and 421204 KiB maximum process RSS including compilation of the probes and 261510 pair checks. These are preparation costs outside the solver.

G3 reached 3,369,488 KiB peak and saved_current 1,322,748 KiB, both single process. MPI launcher measurements do not measure summed per-rank peaks. The [private patch study](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/rim-choices.log) tested 72 and 9,030 distinct triangles on M6 and HLPW5 respectively. Those probes do not establish an end-to-end speedup. The [active-domain HLPW5 check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/bidir.out) took 1,292.7 s on six workers, for the captured surface only.

## M6 direct IGES diagnostics, 28 December 2026

Six ranks with a 0.1 mm final geometric gate. Each reported job peak equals the sum of the six rank peaks. Stage times are nested in the event and do not account for the whole wall clock. The initial solution file matches across the four runs. The first three used the same solver. The fourth repeated the first case with the corrected trace logic. All failed admission at different stages.

| Job | Wall s | Max native s | Pre-BL s | Extrusion s | H8 s | Refresh s | CAD check s | Job MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [Old reference](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-688971.log) | 94 | 47.649 | — | — | — | — | — | 4210.48 |
| [Direct, 10°](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-688972.log) | 169 | 120.214 | 71.467 | 8.093 | 12.295 | 13.822 | 3.673 | 7461.94 |
| [Direct, angle disabled](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-688973.log) | 211 | 155.671 | 81.292 | 8.994 | 14.418 | 28.983 | 4.609 | 8443.09 |
| [Old reference after trace fix](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-688975.log) | 143 | 98.311 | 59.051 | 6.767 | 10.896 | 11.216 | 3.519 | 7343.89 |

## M6 NativeMapped control, 28 December 2026

Six ranks at ddf6c46c29 completed the two-event RANS control in 1477 s. [Stage log](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-stages.log) and [file checks](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-continuous.log). The driver measured 191.46 / 272.76 s for adaptation, including 131.83 / 168.56 s of native work and 45.92 / 85.26 s of conservative transfer. Pre-BL surface work (85.72 / 100.46 s), extrusion (6.86 / 16.18 s), H8 (13.54 / 20.00 s) and parameter refresh (11.21 / 8.50 s) are nested. The first and second 500-iteration solves took 357.33 / 614.67 s. Minimum native timer coverage was 99.86% / 99.81%. The largest sum of per-rank peaks observed across stage logs was 14385.35 MiB. The machine was shared. No speed comparison with other rank counts is intended. A separate isolated CFD step from the final mesh took 46 s wall.

The [isolated event-two diagnostic](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/m6-replay.log) ran on six ranks in 973 s including 500 CFD iterations. Native time was 163.67 s, including 94.00 s pre-BL, 16.40 s extrusion, 9.90 s H8 and 9.08 s parameter refresh. Conservative transfer took 77.23 s. The peak sum observed across stage logs was 13565.65 MiB and minimum native coverage was 99.84%. The disk path used different partitions and mesh counts. These timings do not establish an efficiency gain.

## HLPW5 TC1 geometry and post-BL replay, 28 December 2026

On [the 2692-cell aft crop](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/README.md#remaining-chords-after-the-final-surface-pass), two selective calls on one process spent 0.440 s in the existing mono- and multi-apex operators and 0.471 s with the private six-to-ten-cell input. These nested rows exclude ordinary splits, STEP loading and independent measurements. This experiment distinguishes connectivity limits, with no speedup claim. On a prescribed two-rank cut, two FocusBorders calls moved 1676 cells (2288904 tracked bytes). Sending the selected complete stars moved 528 cells (1119872 tracked bytes). The selected IDs were known on both ranks. Measured exchange times of 0.186 and 0.177 s exclude discovery. No production schedule has changed.

On 951c897dfd the [bidirectional check](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/bidir.out) of the saved 394194 HLPW5 triangles took 1292.71 s inside the routine on six ranks. [Job 688969](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/bidir-receipt.log) ran 1313 s including startup and loading. Sum of process peaks at the check was 5674472 KiB. No adaptation, BL or solver time is included. Geometry failed in both directions. No full-event cost can be inferred.

The [active STEP probe](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/active-receipt.log) at six ranks (688967) took 680 s wall for the forward pass alone on 394194 triangles. This includes the probe's writing and startup and excludes the inverse proof and adaptation. In the small no-layer channel the exact event took 4.77 s with [one worker](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel-subset.log) and 4.32 s with [two](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/channel-both.log) on two CFD ranks. These jobs generated different meshes and are checks of worker communication and admission. No speedup is inferred.

[Job 688966](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/auth-timing.log) at two ranks took 944 s with 378 s for initial preparation and 565 s for the independent reader. [The same prepared controls](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/auth-after.log) now have equal original and live STEP supports. The earlier reader in 688965 took 167 s and changed the associations. The replacement repeats the original local-scale and adjacency checks on each reader, avoiding a new reader collective. Times include I/O, process startup and observation. These were separate preparations under variable node load.

The [two-rank readers](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/diagnose-receipt.log) 688960 and 688962 ran for 477 s and 459 s. Both exited during diagnostic pre-BL restoration, before local sampling. These times include setup and metric construction and cannot count as remeshing timings. The later certificate changes have only targeted measurements so far.

Job 688889 used 20 ranks and a saved pre-BL state. Rank 0 measured 1500.99 s for remeshing, including a 995.76 s BL phase and 492.34 s for the final STEP check. Extrusion (388.72 s), H8 (159.73 s) and parameter refresh (94.81 s) are nested in the BL phase. The scheduler recorded 1663 s wall time and 124.036 GB maximum virtual memory. The pre-BL construction was skipped. No full-event speedup or peak RSS follows from this replay. H9 passed and the mesh was rejected by the STEP certificate. See [stage provenance](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/HLPW5_CAD8/README.md).

The six-rank forward-only diagnostic 688898 took 739 s wall and 4397 CPU seconds. It reused 394194 wall triangles and reproduced all 404 violations. It omitted the inverse pass. Its time is separate from the 20-rank execution and includes loading geometry and recording witnesses.

## CAD-4A..4D: Exact STEP CAD Performance, Multi-Layer BL, Hausdorff & Restart, 2026-12-24..25

Commits: `48a4da642af` (CAD-4A..4C) and `111fc02c01f` (CAD-4D) on `codex/native-3d-bl`, OpenCASCADE 7.8.1 on CFDHub (`aero-ag.q`, 24 ranks for HLPW-5 TC1, 16 ranks for ONERA M6).

### Key computational improvements
- **CAD-4C (Damped Gauss-Newton + KKT + 20×20 UV seed grid)**: replaced OCCT `ShapeAnalysis_Surface::NextValueOfUV` / `ValueOfUV` in the hot path with direct `Geom_Surface::D1` monotone Levenberg-Marquardt + UV-boundary KKT check (OCCT fallback only on non-converged cases).
  - HLPW-5 TC1 (`24c`): `max_t_l0` `2937.7 s → 346.2 s` (**8.5×**), `max_t_l0b` `1607.2 s → 152.3 s` (**10.6×**), `max_t_p2f` `777.4 s → 79.6 s` (**9.8×**), `t_pre_bl` `5243.5 s → 1254.0 s` (**4.18×**), `CertifyHausdorff` `912.6 s → 108.6 s` (**8.4×**), total remesh `6629.6 s (rejected) → 2568.5 s (accepted, RC=0)` (**2.58×**, well inside 5400 s deadline).
- **CAD-4A (Multi-layer BL & OCCT curvature wiring)**: fixed Layer-2 `min_vol_ratio` abort (`du == 0` guard + post-Layer-1 re-clamp) and populated `wall.cad_normal / cad_k1 / cad_k2 / cad_has_diff` (`0 → 109,639 / 134,138`, 81.7%). BL extrusion jumped from `1 layer / 845,949 BL tets / max_T=0.0104 in` to **`39 layers / 14,302,862 BL tets / max_T=5.442 in`** with **`H9 = 100%` (0 failed / 262,703 wall faces)**.
- **CAD-4B / CAD-4D (Hausdorff & WriteReference / Restart)**: fixed crease fast-accept in `CertifyHausdorff` (`m2s_max` `24.99 → 3.56 in`, `m2s_p99` `12.80 → 0.152 in`), deepened UV subdivision to depth 6 (`ref_deflection` `0.1013 → 0.0250 in`), relaxed CAD outward sagitta cap (`+6,809` refined wall faces on Event 1), fixed deferred-CAD validation in `ContainsEntityFace` (`WriteReference` + `CAD3E_RESTART_ATTACHED` verified on `.native_ref` reload: `33` CAD faces, `77,264` facets, `268,260` vertices), and passed `geometry_tolerance` to `BindingAdmissible`.
- **Non-CAD regression (ONERA M6, `16c`, job `685921`)**: `RC=0`, Event 1 `complete=1` (`303,359 → 2,014,635` tets, `108.7 s`), Event 2 `complete=1` (`2,014,635 → 2,386,024` tets, `112.0 s`).
- **Remaining open item**: `CAD3E_HAUSDORFF_CERT` still reports `passed=0` (`m2s_max=3.56 in` on `face=7` aft fuselage tailcone) due to partition-border (`code=Border`) refusals on coarse aft-fuselage edges; Event-2 24-rank peak memory reached `145.8 GB` (`> h_vmem=6G` per rank), requiring `h_vmem >= 8-10G` for 2-cycle 24M+ tet HLPW-5 runs.

## Mode S BL (`BL-11c`, `CAD-1g`) MPI Strong Scaling & OpenCASCADE STEP CAD, 2026-12-21

Binary: commit `e33b112f54` (`codex/native-3d-bl`), linked natively against OpenCASCADE 7.8.1 (`-Denable-occt=true`, `TKDESTEP`, `TKBRep`, `TKShHealing`), executed on CFDHub (`aero-ag.q` 1–16c, `aero-ags.q` 32c, `aero-aggpu.q` 64c) with `ADAP_NATIVE_RANKS= NP`, `SU2_NATIVE_BL_SURFACE_AR= 20`, `alpha_wall >= 0.50 * alpha_outer`, and `ADAP_BL_ADAPT_FIRST_HEIGHT= YES`.

### OpenCASCADE STEP CAD promotion (`CAD-1g`, HLPW5 TC1 `CRMHL_ReferenceSolid_WingBody_09222022.stp`)
- MPI-sharded promotion on 32 cores (`683790`): `unit=IN` (deterministic `BRepBuilderAPI_Transform` from OCCT MM), `cad_faces=33`, `cad_edges=144`, **`facets_matched=85,104 / 85,104` (100.0%)**, `curved=77,483`, `flat=7,621`, `cad_curve_edges=3,110`, promotion wall time `~30 s` (down from >20 min serial). Unlocked curved surface adaptation and per-marker `ADAP_HAUSD` on Cycle 0.

### ONERA M6 Strong Scaling (Cycle 1, ~4.0M tets, 25.4k wing faces, 41 BL layers, `H9 = 100%`)

| Cores | Metric (s) | Remesh (s) | `t_proj` (s) | `t_preBL` (s) | `t_extrude` (s) | `t_h8` (s) | `t_param` (s) | Replace (s) | Transfer tot (s) | Transfer supermesh (s) | Transfer import (s) | 2-cycle Wall (s) | Peak Job RAM |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 249.58 | 976.6* | — | — | — | — | — | — | — | — | — | — | 10.4 GB |
| 2 | 94.55 | 2488.8 | 61.49 | 1520.4 | 328.33 | 321.05 | 120.11 | — | — | — | — | — | — |
| 4 | 21.69 | 379.0 | 11.31 | 213.4 | 55.63 | 53.89 | 21.59 | 276.20 | 255.70 | 232.20 | 9.62 | 4484.1 | 21.9 GB |
| 8 | 15.69 | 225.8 | 10.20 | 122.1 | 28.39 | 17.27 | 14.02 | 145.38 | 133.70 | 121.80 | 8.68 | 2447.2 | 25.0 GB |
| 16 | 10.16 | 153.0 | 9.51 | 81.7 | 21.90 | 2.49 | 10.37 | 92.09 | 85.24 | 77.40 | 8.58 | 1480.2 | 30.7 GB |
| 32 | 5.14 | 107.9 | 9.38 | 53.5 | 14.11 | 1.00 | 7.70 | 49.67 | 38.06 | 32.95 | 8.57 | 784.1 | 46.4 GB |
| 64 | 2.86 | 77.2 | 11.47 | 32.0 | 14.07 | 0.53 | 6.43 | 39.49 | 21.07 | 17.29 | 7.46 | 491.7 | 70.8 GB |

*\*`np=1` rejected in `Remesh` (single-rank working-storage admission on 4.0M-tet BL mesh).*
**Speedups (`4c → 64c`, 16× cores):** `Metric` 7.6×, `t_preBL` 6.7×, `t_h8` 101.7×, `Replace` 7.0×, `Transfer` 12.1× (76% efficiency), 2-cycle Wall 9.1×.
**Serial plateaus identified:** `t_proj` (flat 9.4–11.5 s), `t_extrude` (plateaus at 14.1 s at 32→64c), `Transfer import` (7.5–9.6 s, donor imbalance ratio 12.6× at 64c).

### HLPW5 TC1 Strong Scaling (Cycle 1, 1.22M → 5.1M BL tets, 77,264 wing faces, 6 wall markers, `H9 = 100%`)

| Cores | `t_extrude` (s) | `t_h8` (s) | Transfer tot (s) | Transfer supermesh (s) | Transfer import (s) | Peak Job RAM |
|---:|---:|---:|---:|---:|---:|---:|
| 2 | 301.85 | 964.93 | 951.70 | 867.50 | 10.29 | — |
| 4 | 89.68 | 155.97 | 187.00 | 173.60 | 4.02 | — |
| 8 | 56.06 | 74.17 | 82.49 | 76.98 | 3.26 | — |
| 16 | 48.30 | 51.71 | 48.27 | 44.67 | 3.33 | — |
| 32 | 31.35 | 16.88 | 18.39 | 14.61 | 3.27 | 52.4 GB |
| 64 | 28.81 | 5.27 | 9.86 | 7.97 | 1.93 | 93.4 GB |

**Speedups (`2c → 64c`, 32× cores):** `t_extrude` 10.5× (plateaus at ~29 s at 32→64c), `t_h8` 183×, `Transfer` 96.5× (`4c → 64c`: 19.0× super-linear).

## QC1 build696 (core closure of the leftovers), adopted 2026-12-04

| Clean A/B, frozen G5 event 1 (A B B A A B) | Native s (3 runs) | Mean s | Bad q / J at quality entry | H | Engine quality phase r0 s |
| --- | ---: | ---: | ---: | ---: | ---: |
| A build-695 driver | 384.5 / 384.4 / 383.8 | 384.2 | 362 / 313 | 56 | 54.0-54.6 |
| B build-696 driver (QC1) | 343.1 / 341.4 / 342.0 | 342.2 | 74 / 70 | 8 | 21.1-21.9 |

QC1 is 10.9 % faster on event 1; the engine quality phase falls from about 54 s to about 22 s because 80 % fewer bad cells
reach it. G5 S1 / S2 native maxima 452.4 / 139.8 s and 487.0 / 184.1 s (identical files). CL11 native 310.8 / 129.7 /
148.3 / 172.0 s at host load 11-26 (CL10 291.3 / 114.5 / 106.5 / 97.4 s at load 5-8; the CFD cycles were also 1.5-2.8x
slower: contention, not QC1). Peak sum 7.88 GB. [QC1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC1/QC1_REPORT.md)

## TOL2 build687 and the CL4 capability run

| Standing S run | Native event 1 / 2 s | Construction event 1 / 2 s | Quality event 1 / 2 s | Final proof event 1 / 2 s | Isolated restart s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Scalar | 415.599 / 206.696 | 180.869 / 87.021 | 126.325 / 27.080 | 41.349 / 73.685 | 65.406 |
| Equal list | 416.057 / 199.716 | 181.707 / 81.673 | 126.660 / 27.363 | 39.930 / 71.953 | 58.633 |

Both workflows reproduced all six FP3-E payloads. Minimum rank timer coverage was 97.737% / 99.355% for scalar and 97.680% / 99.361% for the equal list. The host runs were uncontrolled. [TOL2 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/TOL2/reports/TOL2_687.md)

| CL4 event | Native ledger s | Construction s | Quality with cleanup s | Final proof s | Peak sum bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 357.875 | 154.553 | 123.377 | 9.839 | 7,244,132,352 |
| 2 | 138.406 | 71.997 | 12.988 | 29.935 | 8,244,793,344 |
| 3 | 137.898 | 74.910 | 10.042 | 32.014 | 8,530,534,400 |
| 4 | 114.717 | 54.468 | 9.697 | 30.936 | 8,652,066,816 |

Each phase is its own rank maximum. All four adaptations passed, with 3 / 2 / 4 / 5 seam splits and complete size censuses showing zero edges above 1.8. The solver ran 3,624.241 s, including four later CFD solves capped at 2,000 iterations each. The terminal peak sum was 8,652,066,816 bytes. The unchanged shock measurement completed on cycles 0–4. [CL4 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CL4/reports/CL4_687.md)

## TOL1 build686 and the CL3 capability run

| Standing S run | Native event 1 / 2 s | Construction event 1 / 2 s | Quality event 1 / 2 s | Final proof event 1 / 2 s | Isolated restart s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Scalar | 441.079 / 216.631 | 195.117 / 90.602 | 131.120 / 28.256 | 43.091 / 75.471 | 60.749 |
| Equal list | 441.342 / 216.201 | 193.213 / 92.876 | 131.609 / 28.308 | 43.267 / 74.630 | 56.398 |

Both configurations matched all six FP3-E payloads. Minimum rank timer coverage was 97.723% / 99.308% for scalar and 97.614% / 99.318% for the equal list. The comparison uses maximum rank times from uncontrolled host runs. The equal-list restart used the corrected configuration assertion. [TOL1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/TOL1/reports/TOL1_686.md)

| CL3 event | Native ledger s | Construction s | Quality with cleanup s | Peak sum MiB |
| --- | ---: | ---: | ---: | ---: |
| 1 | 322.018 | 164.953 | 97.292 | 5938.6 |
| 2 | 330.043 | 161.224 | 111.323 | 8905.0 |
| 3 | 340.527 | 162.687 | 119.823 | 8905.0 |
| 4 | 321.735 | 159.309 | 103.800 | 9094.8 |

Each phase is its own rank maximum. All four attempts stopped before final proof and retained the 61,330-point, 303,359-cell mesh. The complete solver ran 1,703.532 s with a terminal rank peak sum of 9,536,585,728 bytes. The signed shock script measured all five cycles using the actual live mesh. [CL3 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CL3/reports/CL3_686.md)

## SC1 mode S geometry certificates, build682

| Run | Native event 1 / 2 s | Seed census event 1 / 2 s | Final proof event 1 / 2 s | Minimum rank coverage event 1 / 2 |
| --- | ---: | ---: | ---: | ---: |
| FP3-E S1 | 394.945 / 239.102 | 11.449 / 78.624 | 38.840 / 47.243 | 97.83% / 99.55% |
| SC1 count | 418.944 / 256.406 | 11.917 / 81.890 | 40.550 / 48.374 | 97.75% / 99.42% |
| SC1 S1 | 412.665 / 205.107 | 6.258 / 2.106 | 40.486 / 72.236 | 97.69% / 99.29% |
| SC1 S2 | 417.545 / 203.907 | 6.056 / 2.054 | 40.192 / 71.733 | 97.76% / 99.32% |

Times are maximum-rank values from uncontrolled host runs. Count mode measured 14,441 / 20,095 hits against 27,016 / 21,744 construction census calls over the two events, with zero disagreements. The replicated table held 26,522 / 21,708 records and 8,160,416 / 6,966,544 bytes per worker. The longest measured gather on either default run was 0.066 s. Event 2 spent less time in the seed census and more in final proof than the count run. Both default runs reproduced all six FP3-E payloads. [SC1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/SC1/reports/SC1_682.md)

## DEF1 pinned standing and capability runs, build681

G5 mode S with legacy-pinned settings took 417.996 and 258.351 native seconds, with phase maxima of 180.195 and 85.858 s in construction, 124.314 and 21.966 s in quality, and 40.409 and 48.974 s in final proof. Minimum rank timer coverage was 97.84% and 99.46%. The isolated restart took 63.165 s. All six output hashes matched FP3-E. [DEF1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/DEF1/reports/DEF1_681.md)

| Capability run | Whole solver s | Adaptation event 1 / 2 / 3 / 4 s | Terminal rank peak sum MiB |
| --- | ---: | --- | ---: |
| CL2 | 4437.311 | 360.633 native s for event 1. Events 2–4 rejected. | 8071.8 |
| MMG2 | 6338.030 | 151.304 / 213.412 / 261.513 / 288.669 whole remesh s | 4820.0 |

CL2 combines norm 2, gradation 1.6 and the 0.003 size floor. After the event 2 quality rejection, events 2–4 kept the event 1 mesh. MMG2 reached 148,915 points and 828,864 cells. Cycle 3 converged at 1,844 iterations. Cycles 1, 2 and 4 reached their 2,000-iteration caps. The native times cover the native engine. MMG times include extraction and distribution. The reports give component times, exact process peaks and the measured host load. [CL2 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CL2/reports/CL2_681.md) · [MMG2 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/MMG2/reports/MMG2_681.md)

## Fast path stage 3

### FP3-E mode S quality debt hand-off, build680

| Run | Native event 1 / 2 s | Construction event 1 / 2 s | Quality event 1 / 2 s | Final proof event 1 / 2 s |
| --- | ---: | ---: | ---: | ---: |
| FP3-D S1 | 476.857 / 156.960 | 178.656 / 66.484 | 185.231 / 19.933 | 40.288 / 18.281 |
| FP3-D S2 | 522.447 / 185.000 | 204.011 / 86.962 | 191.982 / 20.739 | 47.846 / 14.880 |
| FP3-E S1 | 394.945 / 239.102 | 170.123 / 77.276 | 117.948 / 21.421 | 38.840 / 47.243 |
| FP3-E S2 | 416.159 / 244.862 | 173.572 / 78.881 | 127.277 / 21.870 | 39.428 / 47.880 |
| FP3-D quality step, probe 4 | 467.569 / 155.103 | 174.913 / 66.025 | 179.545 / 19.655 | 39.438 / 14.516 |

The two FP3-E runs handed event 1 to construction at round 497. Both recorded no fire in event 2. Phase times are rank maxima. Host load was recorded and uncontrolled. The report includes the observation timestamps, quality-step round spans, and construction and proof costs. [FP3-E report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_E/reports/FP3_E_680.md)

### FP3-D mode S exchange on owned-cell ratio, build678

| Run | Native event 1 / 2 s | Construction event 1 / 2 s | Quality event 1 / 2 s | Final proof event 1 / 2 s | Moved cells event 1 / 2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| P3 S2 | 616.416 / 330.623 | 334.489 / 228.094 | 170.660 / 43.239 | 39.126 / 16.258 | 210371 / 0 |
| B S2 | 565.165 / 325.347 | 253.108 / 124.816 | 133.961 / 36.232 | 51.468 / 49.342 | 216475 / 165441 |
| S1 | 476.857 / 156.960 | 178.656 / 66.484 | 185.231 / 19.933 | 40.288 / 18.281 | 202212 / 0 |
| S2 | 522.447 / 185.000 | 204.011 / 86.962 | 191.982 / 20.739 | 47.846 / 14.880 | 202212 / 0 |
| FP3-B rule, probe 3 | 524.307 / 317.033 | 243.348 / 123.663 | 145.315 / 37.076 | 46.164 / 51.208 | 216475 / 165441 |

Phase times are exclusive rank maxima. Each ownership move is counted once. The report records construction census deltas, final-proof work and memo hits, and the load samples around each event. Host load was uncontrolled. [FP3-D report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_D/reports/FP3_D_678.md)

### FP3-C final core surface-collapse sweep, build677

| Run | Native event 1 / 2 s | Quality phase event 1 / 2 s | Final proof event 1 / 2 s | Surface faces event 1 / 2 |
| --- | ---: | ---: | ---: | ---: |
| B S1 | 550.549 / 353.197 | 138.280 / 37.995 | 49.618 / 57.950 | 26512 / 21824 |
| B S2 | 565.165 / 325.347 | 133.961 / 36.232 | 51.468 / 49.342 | 26512 / 21824 |
| S1 | 568.257 / 342.176 | 157.265 / 68.799 | 41.914 / 91.717 | 26238 / 21508 |

S1 recorded 213 accepted collapses against the 273 adoption threshold. The candidate was removed and FP3-B remains the ordinary S reference. Phase clocks are exclusive rank maxima. The report records per-rank sweep and repair times and the host load at the event boundaries. [FP3-C report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_C/reports/FP3_C_677.md)

### FP3-B mode S ownership at the closed collapse exit, build676

| Run | Native event 1 / 2 s | Construction event 1 / 2 s | Quality event 1 / 2 s | Final proof event 1 / 2 s | Preparation event 1 / 2 s |
| --- | ---: | ---: | ---: | ---: | ---: |
| P3 S2 | 616.416 / 330.623 | 334.489 / 228.094 | 170.660 / 43.239 | 39.126 / 16.258 | 54.728 / 33.800 |
| A S2 | 804.735 / 247.877 | 400.694 / 112.625 | 222.963 / 42.240 | 62.230 / 42.656 | 94.245 / 39.935 |
| S1 | 550.549 / 353.197 | 278.721 / 157.283 | 138.280 / 37.995 | 49.618 / 57.950 | 64.360 / 78.428 |
| S2 | 565.165 / 325.347 | 253.108 / 124.816 | 133.961 / 36.232 | 51.468 / 49.342 | 94.321 / 96.102 |
| P3 behaviour, probe 2 | 991.781 / 574.729 | 568.794 / 405.426 | 273.041 / 68.586 | 52.827 / 27.395 | 64.103 / 55.288 |

FP3-B made zero construction ownership commits. Each S trial moved 216,475 and 165,441 cells at the quality entry, and both proved 26,512 and 21,824 owned faces. Minimum named timer coverage across the pair was 96.304%. All six files matched within the pair.

The table uses the per-rank exclusive phase totals from the event receipts. The FP3-A table below uses elapsed quality spans from the worker stages. Final-proof reverse rank maxima were 40.109 / 48.923 s in S1 and 41.746 / 40.409 s in S2. The corresponding share maxima were 9.481 / 8.972 s and 9.692 / 8.877 s. The report records host load at the event boundaries. These are observations under uncontrolled host load. [FP3-B report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_B/reports/FP3_B_676.md)

### FP3-A mode S construction collapse, build675

| Run | Native event 1 / 2 s | Initial collapse pass event 1 / 2 s | Quality event 1 / 2 s |
| --- | ---: | ---: | ---: |
| P3 S1 | 755.140 / 334.665 | 161.461 / 144.435 | 210.656 / 59.684 |
| P3 S2 | 616.416 / 330.623 | 143.135 / 143.619 | 209.787 / 59.496 |
| S1 | 638.248 / 324.558 | 3.420 / 1.170 | 300.891 / 95.797 |
| S2 | 804.735 / 247.877 | 2.321 / 0.720 | 281.243 / 84.896 |

Each clock is the maximum over the six ranks for its own scope. The initial pass clock subtracts that worker stage’s initialization and seed time from the collapse LENGTH elapsed. Phase maxima and nested clocks are reported independently.

Both FP3-A runs had zero rounds and zero accepted edits at every initial engine collapse exit. The final proof covered 26,530 and 21,838 faces, and minimum named timer coverage across the pair was 98.186%. Each run passed both events and isolated restart, and all six payload hashes agreed.

The native 10% targets against the faster FP2-P3 S trials were 554.775 s and 297.561 s. Both event-1 comparisons and the S1 event-2 comparison remain OPEN. S2 met the event-2 target. Host load varied between the trials. [FP3-A report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP3_A/reports/FP3_A_675.md)

## Fast path stage 2

### FP2-P3 witness closure by default, build673

| Workflow | Closure-off control, event 1 / 2 s | Default-on trial 1 s | Default-on trial 2 s |
| --- | ---: | ---: | ---: |
| OFF | 1984.549 / 1187.970 | 1538.497 / 754.698 | 1461.688 / 694.065 |
| CORE | 1808.734 / 496.878 | 1306.963 / 449.141 | 1303.863 / 448.316 |
| S | 951.321 / 689.037 (build664) | 755.140 / 334.665 | 616.416 / 330.623 |

The prior opt-in S run on build672 took 655.988 / 350.407 s. The clocks are native rank maxima. Host conditions varied between runs, and the timing rule was unevaluated.

| S timing scope | Geometry bound, event 1 / 2 rank-s | Communication and join wait rank-s | Other rank-s |
| --- | ---: | ---: | ---: |
| Build664 pre-closure | 2030.8 / 1170.5 | 2805.7 / 2568.4 | 825.6 / 389.0 |
| Build672 opt-in | 1011.1 / 522.9 | 1964.8 / 1110.2 | 906.0 / 462.0 |
| Default-on trial 1 | 1270.3 / 502.6 | 2129.2 / 1045.2 | 1075.4 / 452.6 |
| Default-on trial 2 | 978.5 / 495.4 | 1789.6 / 1037.3 | 878.3 / 443.3 |

The timing groups sum exclusive clocks over the six ranks. The report gives the same breakdown by rank for each workflow. [FP2-P3 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P3/reports/FP2_P3_673.md)

### FP2-P2 vertex witness, build672

The same-build N1 control and closure-on D1 trial used identical inputs. Step C fell from 913.506 to 419.957 s and nested Bound time fell from 811.483 to 319.598 s. Classification work fell from 463,538,756 to 156,105,696 units, with traversal decreasing from 416,021,808 to 77,469,988 and scope building increasing from 6,651,129 to 37,769,889. The first-collapse work sums were 90,809,869 with closure off and 76,652,506 with closure on, against the 108,459,426 ceiling.

| Closure-on lab case | Trial 1 s | Trial 2 s |
| --- | ---: | ---: |
| N1 | 640.378 | 645.077 |
| N6P | 494.160 | 536.812 |
| N6 | 742.555 | 792.215 |

All three lab pairs matched exactly. Traced N1 qualified in 680.214 s. It recorded 8 invalid footprint groups across 68,858 plane rows, beside 11,860 across 68,809 for FP2-P1. The trace clock includes collection overhead.

| S event | Build664 native s | Build672 native s | Build672 minimum timer coverage | Build672 job peak bytes |
| --- | ---: | ---: | ---: | ---: |
| 1 | 951.321 | 655.988 | 98.015% | 9,586,192,384 |
| 2 | 689.037 | 350.407 | 99.000% | 9,686,908,928 |

The single opt-in S observation passed both native events, continued CFD and isolated restart (56.881 s). The report gives the per-rank exclusive clocks for geometry bound, communication plus join wait, and other operations. S clocks compare separate runs. All six payloads differ from build664. [FP2-P2 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P2/reports/FP2_P2_672.md)

### FP2-P1 conforming witness, build670

All six closure-on lab trials qualified with exact same-binary comparisons. The closure-off N1 trial matched build664 in 1,121.645 s. The pass and Bound clocks use the same projection as the stage-2 lab report.

| Case | Build664 trial 1 s | Build670 closure-on trial 1 s | Build670 closure-on trial 2 s |
| --- | ---: | ---: | ---: |
| N6P | 858.019 | 1,283.069 | 1,283.655 |
| N1 | 1,086.701 | 1,529.068 | 1,527.192 |
| N6 | 1,507.171 | 2,746.051 | 2,250.350 |

ANATOMY qualified in 1,996.941 s and matched the trace-off N1 projection. Over the 70,362 grouped miss and bypass forwards, the root-enough count rose from 51,772 to 52,249. Result work rose from 480,614,358 to 703,296,684 and prepared nodes rose from 7,552,490 to 50,438,362. These are measured trace comparisons with FP2-M2. The trace clock includes collection overhead.

The closure-on first-collapse check exceeded the 108,459,426 work ceiling. The existing counters attribute the increase from 90,809,869 to 111,921,030 units to scope building (+10,787,910) and traversal (+10,323,251). Both settings built 12,494 scopes and issued 22,889 upper calls. S timings and isolated restart are unevaluated. [FP2-P1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_P1/reports/FP2_P1_670.md)

### FP2-M3 footprint trace, build668

N1 trace-off and trace-on took 1,126.088 and 1,206.416 s. FP2-M2's baseline and anatomy took 1,180.061 and 1,253.027 s. These trial times include different observation costs. Both M3 projections matched build664 exactly, and the M2-format counts of forwards, prepared nodes, root-enough forwards and result work matched M2 in every bin. The provenance stream was 136,934,750 compressed bytes. Offline analysis took 113.726 s.

Of 70,482 uncached step-C forwards, 68,853 had a usable witness batch and 1,629 had no batch. In the 20 mm-and-above cohort with a usable batch, 4,887 of the 6,451 forwards needing more than the root had an inside T-junction. The analyzer found 14,844 intra-facet and 19,004 inter-facet pairs in that cohort. The 11,625 root-enough forwards in the same bin had no classified inside edges. The classes describe the measured witnesses and establish an association. [FP2-M3 report and tables](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_M3/reports/FP2_M3_668.md)

### FP2-M2 lab, build667

The serial baseline took 1,180.061 s and the instrumented ANATOMY run took 1,253.027 s. The sealed build664 run took 1,086.701 s. Both exact comparisons passed. On trace-off non-direct faces with longest edge at least 20 mm, physical traversal used 86.8% of upper-bound time and scope building used 11.0%. On those faces ANATOMY counted a median of 1 prepared node, a 90th percentile of 1,049, and a maximum of 20,297. The root was enough for 64.3% of these forwards. The traced elapsed time includes collection overhead.

| Lab tolerance | Trial s | Forward calls | Mean forward ms | Cells out | Hand-over faces | Inherited evaluation |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 1E-4 | 1,180.061 | 72,564 | 11.418 | 373,889 | 26,920 | Qualified |
| 2E-4 | 809.411 | 62,373 | 8.177 | 364,922 | 22,208 | Altitude finding |
| 5E-4 | 485.966 | 50,232 | 4.399 | 370,213 | 25,146 | Altitude finding |
| 1E-3 | 369.420 | 41,964 | 2.760 | 375,293 | 28,892 | Altitude finding |

The larger-tolerance runs measured altitude 7.7325745101917715E-5 on rank 0, pass 1, below their respective minima 1.4E-4, 3.5E-4 and 7E-4. Each rebuilt proof qualified and accepted at its trial tolerance, with zero faces classified above it. The inherited step clocks include the observer. The frozen sensor supplies the same input tensors, and the measured tolerances move several geometry thresholds together. [FP2-M2 tables and trace sample](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_M2/reports/FP2_M2_667.md)

### FP2-M1 lab, build666

Build664 S took 951.321 / 689.037 native seconds versus 550.220 / 330.735 for build660. Across event-1 ranks the geometry-bound exclusive time rose from 80–188 to 197–450 s while calls fell from 166–286k to 148–277k. The mean call cost rose from 0.4–1.0 ms to 0.9–3.0 ms. Event-2 geometry-bound time rose from 35–130 to 72–392 s. In event 1, communication plus join wait rose from 211–308 to 369–613 s. All other exclusive rows together fell from 140–204 to 120–192 s. The hand-over shrank to 26,480 / 21,308 physical faces from 57,640 / 51,808. Build664 N1 averaged 1.81 ms below 2 mm and 22.96 ms at 20 mm and above, with 772.852 of 775.167 s on the non-direct branch.

| Case and pass | Mean full / small support facets, stage 1 | Same-run full forwards, rank-s | Stage 1 replay, rank-s | Stage 1+2 replay, rank-s |
| --- | ---: | ---: | ---: | ---: |
| N6P pass 1 | 238.59 / 20.47 | 817.166 | 771.714 | 772.026 |
| N6P pass 2 | 440.69 / 28.76 | 206.529 | 201.818 | 201.818 |
| N1 pass 1 | 239.39 / 20.46 | 924.039 | 882.769 | 883.066 |

The replay uses each run’s cache history and full-support equality information. Stage 2 added zero proofs. The observed lab elapsed times were 1,160.010 / 2,238.47 s for N6P / N1 versus 858.019 / 1,086.701 s on build664. Both exact projections matched. N1's supervisor stopped sampling before the child exited, so the final job peak is available only as a lower bound of 4,446,085,120 bytes from GNU time's serial-process RSS. [FP2-M1 measurement and receipts](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_M1/reports/FP2_M1_666.md)

### FP2-C3 continuation 1 S, build664

Native maxima were 951.321 and 689.037 s, up from build660’s 550.220 and 330.735 s. Minimum timer coverage was 98.891% and 99.599%. At the slowest native rank of event 1, step C took 253.148 s, including 238.667 s in geometry-bound queries and 5.582 s in contact tests. The engine removed 687 and 522 surface points after hand-over, compared with 2,202 and 2,031 at build660. Isolated restart passed in 46.276 s after the sampler correction. The elapsed phase tables exclude the lab-only observer work. [S timing tables](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C3/reports/FP2_C3_664.md) · [Lab query breakdown](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C3/reports/FP2_C3_lab_664.md)

### FP2-C3 lab, build663

N1 removed 21,960 surface points versus 5,682 at FP2-D S0. Its exact repeat matched. The first pass took 950.332 s and step C took 877.460 s, including 784.810 s in geometry-bound queries and 41.132 s in contact tests. The serial end check took 4.105 s after a 0.065 s gather. The independent embedding check is separate and took 34.799 s. N6 matched in both trials. N6P took 858.792 s and failed the metric-edge floor after pass 2, so C3 has no S timing. [FP2-C3 lab comparison and diagnosis](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C3/reports/FP2_C3_663.md)

### FP2-D continuation 2 S, build660

Native maxima were 550.220 and 330.735 s, with minimum timer coverage 97.892% and 98.800%. The remeshed outputs had 424,564 and 407,937 cells, and isolated restart took 83.336 s. The S0 native maxima were 598.347 and 416.655 s. [S comparison](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_D/reports/FP2_D_660.md)

### FP2-D continuation 1 lab, build657

N1 completed its two matching trials in 365.029 and 361.054 s. The first pass took 175.827 s at a starting one-minute load of 1.21. Step D completed seven marked sweeps with 8,636 splits, down from 40 marked sweeps in build656. N6 took 509.264 s and failed the metric-edge gate after pass 2. Its slowest pass took 48.238 s. S remains unevaluated. [FP2-D continuation 1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_D/reports/FP2_D_657.md)

### FP2-D lab, build656

N1 trial 1 took 322.010 s end to end at a starting one-minute host load of 1.82. The production pass took 155.507 s. Step D used 40 marked sweeps and made 3,926 splits. The S0 pass used 23 sweeps and made 17,123 splits. Build656 failed the sweep gate and stopped before S. [N1 evidence and diagnosis](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_D/reports/FP2_D_656.md)

### FP2-C2 S, build655

Run S passed both remesh events in 598.347 and 416.655 native seconds, with 446,509 and 435,746 cells. The corresponding build647 S events were 606.213 and 387.779 s. The per-rank report includes the Bound and modeled scratch observations. Isolated restart took 112.807 s. [S timings and receipts](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C2/reports/FP2_C2_655.md)

### FP2-C2 continuation 1

The test-only build653 N1 diagnostic ran for 567.114 s at a one-minute starting host load of 7.00. The initial geometry proof and the extra facet localization are both included in the elapsed time. Build654 closed at the MPI removals-only fixture, so there is no new lab or S timing. [Continuation report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C2/reports/FP2_C2_continue1_654.md)

### FP2-C2 inside-only surface collapse, build652 N1

Step C accepted 5,937 surface collapses in 25.504 s, including 5.324 s of forward samples and 3.777 s of entity checks. The N1 pass took 176.668 s and the lab ended in 441.308 s at a starting host load of 3.87. Build647 on the same frozen input took 120.920 s for the pass and 332.144 s for the lab. The strict proof logged four unexplained faces above tolerance. S is unevaluated. [Fixture and lab evidence](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C2/reports/FP2_C2_652.md)

### RCFD2 metric settings, build647

R-SM completed events 1 and 2 in 648.383 and 363.454 native seconds. R-SG reached native exit for event 2 in 506.927 s with incomplete quality. Its second CFD cycle and isolated restart are unavailable. Metric logs record three computations for R-SM and two for R-SG. The first metric took 59 gradation sweeps in R-SM and 48 in R-SG. [RCFD2 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/RCFD1/reports/RCFD2.md)

### RCFD1 real CFD, build647

| Mode | Native seconds, events 1 / 2 | Solve seconds, cycles 0 / 1 / 2 | Adapt seconds, cycles 0 / 1 |
| --- | ---: | ---: | ---: |
| R-S | 732.093 / 488.784 | 35.062 / 267.748 / 235.075 | 789.996 / 540.600 |
| R-OFF | 1,961.595 / 1,372.908 | 35.699 / 320.953 / 503.145 | 2,013.050 / 1,433.120 |

Solve includes metric generation. Mean history time per nonzero iteration was 0.443 / 0.359 s on the two R-S meshes and 0.532 / 0.782 s on the two R-OFF meshes. The minimum named coverage across the four remeshes was 97.94%. These were sequential full workflows on build647 with cycle counts of 1 / 500 / 500. The two modes produced different mesh sizes and the results are measurements. [RCFD1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/RCFD1/reports/RCFD1.md)

### FP2-C1 wall-near length collapse, build647 S

| Event | FX2 → C1 native s | FX2 → C1 final cells | FX2 → C1 engine construction s | FX2 → C1 engine quality s |
|---|---:|---:|---:|---:|
| 1 | 614.463 → 606.213 | 550,027 → 467,139 | 210.259 → 201.092 | 267.667 → 257.030 |
| 2 | 410.522 → 387.779 | 575,733 → 464,565 | 212.803 → 187.658 | 136.275 → 134.143 |

The engine phase clocks are the maximum per-rank sums of its measured spans. The collapse boundary clock includes setup and lies within construction. Wall-near length collapse committed 16,970 and 10,221 core edits. The engine accepted 3,936 and 3,884 collapses. Minimum named coverage was 98.092% and 98.785%. The default proof and S2 passed. S2 matched all six S payloads and measured 1,029.687 and 498.925 native seconds, with one-minute host load 6.43 at launch and 6.32–19.67 in the run samples. The user accepted the timing flag on 2026-11-23. [Continuation timings](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C1/reports/FP2_C1_647_continue_1.md) [Per-rank stage and repair clocks](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_C1/G5/build647/S/S_report.md)

### FX2 mobility-policy replay, build645

| G5 mode | Event 1 native s, build640 → build645 | Event 2 native s, build640 → build645 | Build645 minimum coverage, events 1 / 2 |
|---|---:|---:|---:|
| OFF | 1,757.338 → 1,735.398 | 1,017.567 → 1,016.311 | 99.006% / 99.527% |
| S | 649.954 → 614.463 | 446.547 → 410.522 | 98.158% / 98.853% |

The M6 fixture constructor took 10.285 s versus 25.968 s with the same modeled peak, reservation work and serialized state. N1 surface-state construction took 14.439 s versus 29.858 s. N6P measured 16.166–16.361 s per rank versus 32.821–32.875 s.

Transfer mobility replay took at most 7.804 µs in OFF and 2.728 µs in S. Construction mobility replay in S took at most 8.633 µs. The first preparation build still took about 17 s, and rank 0 spent about 18 s per event building the fresh output policy. These operation clocks are exclusive. The total native clocks also reflect the other phases and run-to-run variation. Timer coverage, phase clocks and unattributed time remain in the per-rank receipts. [FX2 timing and validation evidence](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FX2/reports/FX2_645.md)

### FP2-B accepted surface path, build640

| G5 mode | Event 1 native (s) | Event 2 native (s) | Minimum timer coverage, events 1 / 2 |
| --- | ---: | ---: | ---: |
| OFF | 1,757.338 | 1,017.567 | 98.9954% / 99.5266% |
| CORE | 1,509.433 | 371.336 | 99.0551% / 98.6725% |
| S1 | 649.954 | 446.547 | 98.2433% / 98.8869% |
| S2 | 649.993 | 444.120 | 98.2632% / 98.9130% |

S1 and S2 published the same six files and passed the event-1 timing rule of 1,584.905 s. On each event-1 maximum-time rank, S2 spent 210.527 s in engine construction and 235.038 s in engine quality, compared with 501.144 and 852.831 s for CORE. The first S2 engine geometry repair took 24.401 s. Event 2 took 444.120 s in S2 and 371.336 s in CORE. These are elapsed comparisons on the same binary. [Continuation report and per-rank phase accounting](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_B/reports/FP2_B_640_continue_1.md)

FP2-B's `seconds_quality` includes the V rounds when they run. FP2-A's field covers its ordinary core quality work. The timing breakdown counts final proof separately by subtracting its exclusive ledger time from the terminal engine span. Surface sampling and placement are included in the surface-step clocks.

### FP2-A corrected surface steps and default proof, build627

| G5 mode | Event 1 native (s) | Event 2 native (s) | Minimum timer coverage, events 1 / 2 |
| --- | ---: | ---: | ---: |
| OFF | 1,779.827 | 1,023.870 | 99.004% / 99.530% |
| CORE | 1,512.056 | 369.654 | 99.045% / 98.654% |

Serial LAB-S spent 1.472 s in surface length and 10.797 s in surface distance, accepting 2,416 and 15,158 splits. Strict proof took 105.313 s mesh-to-model and 42.131 s model-to-mesh. K1 and K3 finished in 126.387 s and 114.542 s, with maximum post-surface stars of 168 and no alarm under Correction 4. S1 event 1 ended incomplete at 5,430.854 native seconds after the repair counts plateaued. S2 is unevaluated. [FP2-A report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_A/reports/FP2_A_627.md) · [Per-rank Part C timings](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_A/reports/FP2_A_627_C_rows.md)

### FP2-0b feature-edge split measurement, build620

| Measurement | Seconds | Result |
| --- | ---: | --- |
| Length and distance split steps | 1.658 / 12.944 | 2,415 / 15,347 splits, including 35 / 22 feature splits |
| IN1 and new PA strict Classify | 47.712 / 74.964 | 48,954 / 40,734 faces queried |
| PA bulk constructor | 28.722 | Accepted 84,478 faces and 731 traces |
| PA mesh-to-model and model-to-mesh proof | 13.662 / 42.486 | All four entities within 1e-4 |

The serial measurement peaked at 2,034,744 KiB RSS. P4 used 57,865,510 work units, with separate aggregate direction timings and per-entity bounds. Feature proposal and trace reconstruction times are nested in the split steps. [FP2-0b report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_0B/reports/FP2_0B_620.md)

### FP2-0 surface measurements, build619

| Measurement | Seconds | Result |
| --- | ---: | --- |
| OUT1 bulk constructor and solo mobility policy | 25.209 / 15.480 | Snapshot equal |
| OUT1 float wing scan | 3.334 | 210,332 samples |
| IN1 length and distance split steps | 0.659 / 3.445 | 2,719 / 12,873 splits |
| IN1 and new PD Classify | 47.075 / 79.643 | 48,954 / 36,189 faces queried |
| PD bulk constructor | 27.087 | Rejected on entity/orientation |

The split case peaked at 2,742,700 KiB. The strict census marked 46 PD faces, including 16 whose four-sample value was within tolerance. The two-sided proof is conditional on the bulk constructor accepting PD. [FP2-0 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP2_0/reports/FP2_0_619.md)

## Fast path stage 1

### FX1 Part M, build617

| Run | Event | Native maximum | Transfer maximum | Transfer mobility maximum | Rank 0 output root | Rank 0 output mobility |
| --- | --- | --- | --- | --- | --- | --- |
| N22 C OFF | 1 | 2,018.805 | 29.640 | 16.953 | 35.225 | 18.013 |
| N22 C OFF | 2 | 1,083.551 | 31.151 | 17.858 | 35.340 | 18.617 |
| Build615 OFF | 1 | 1,778.627 | 29.558 | 16.937 | 34.106 | 17.853 |
| Build615 OFF | 2 | 1,029.081 | 28.890 | 16.911 | 33.409 | 17.792 |
| Build617 OFF | 1 | 1,783.323 | 29.383 | 17.034 | 34.184 | 17.810 |
| Build617 OFF | 2 | 1,051.580 | 29.207 | 17.159 | 34.516 | 18.062 |
| Build616 ON1 | 1 | 1,499.541 | 31.576 | 17.020 | 36.216 | 18.145 |
| Build616 ON1 | 2 | 386.884 | 31.072 | 17.002 | 36.028 | 17.999 |
| Build616 ON2 | 1 | 1,500.864 | 30.799 | 16.875 | 35.496 | 17.841 |
| Build616 ON2 | 2 | 373.634 | 30.547 | 16.874 | 35.530 | 17.879 |
| Build617 ON | 1 | 1,552.606 | 30.641 | 16.838 | 35.519 | 17.922 |
| Build617 ON | 2 | 378.535 | 30.236 | 16.734 | 35.037 | 17.779 |

| Run | Metric computation | Target composition max (s) | Nested gradation max (s) | Trials | Sweeps | Visits | Updates |
| --- | --- | --- | --- | --- | --- | --- | --- |
| N22 C OFF | Event 1 | 39.408 | 39.167 | 7 | 800 | 14,153,877 | 9,853,577 |
| N22 C OFF | Event 2 | 161.847 | 161.166 | 8 | 1478 | 43,004,068 | 30,146,553 |
| N22 C OFF | After event 2 | 129.573 | 128.824 | 8 | 1199 | 41,122,066 | 28,821,833 |
| Build615 OFF | Event 1 | 38.394 | 38.153 | 7 | 800 | 14,153,877 | 9,853,577 |
| Build615 OFF | Event 2 | 146.205 | 145.609 | 8 | 1478 | 43,004,068 | 30,146,553 |
| Build615 OFF | After event 2 | 127.417 | 126.723 | 8 | 1199 | 41,122,066 | 28,821,833 |
| Build617 OFF | Event 1 | 33.608 | 33.368 | 7 | 800 | 14,153,877 | 9,853,577 |
| Build617 OFF | Event 2 | 130.076 | 129.457 | 8 | 1478 | 43,004,068 | 30,146,553 |
| Build617 OFF | After event 2 | 113.713 | 113.006 | 8 | 1199 | 41,122,066 | 28,821,833 |
| Build616 ON1 | Event 1 | 38.678 | 38.439 | 7 | 800 | 14,153,877 | 9,853,577 |
| Build616 ON1 | Event 2 | 68.233 | 67.762 | 8 | 1056 | 28,977,415 | 21,001,471 |
| Build616 ON1 | After event 2 | 91.056 | 90.575 | 8 | 1246 | 28,674,333 | 20,088,842 |
| Build616 ON2 | Event 1 | 39.845 | 39.597 | 7 | 800 | 14,153,877 | 9,853,577 |
| Build616 ON2 | Event 2 | 68.269 | 67.798 | 8 | 1056 | 28,977,415 | 21,001,471 |
| Build616 ON2 | After event 2 | 89.052 | 88.577 | 8 | 1246 | 28,674,333 | 20,088,842 |
| Build617 ON | Event 1 | 34.112 | 33.873 | 7 | 800 | 14,153,877 | 9,853,577 |
| Build617 ON | Event 2 | 60.603 | 60.125 | 8 | 1056 | 28,977,415 | 21,001,471 |
| Build617 ON | After event 2 | 77.166 | 76.695 | 8 | 1246 | 28,674,333 | 20,088,842 |

The two mobility-policy builds remain in their original transfer and output paths. Part M skips 3D gradation work for unchanged pairs. Both G5 modes passed with their exact reference files and gradation counts. The Part N and S timer names provide coverage margin, with minima of 99.008% / 99.529% OFF and 99.065% / 98.738% ON against 95%. The timing rows are measured rank maxima and nested clocks. [FX1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FX1/reports/FX1_617.md)

### Resume 6 Part S, build616

| Run | Event 1 / event 2 native max (s) | Minimum named coverage |
|---|---:|---:|
| Build615 OFF | 1,778.627 / 1,029.081 | 97.467% / 98.019% |
| Build616 ON1 | 1,499.541 / 386.884 | 99.041% / 98.658% |
| Build616 ON2 | 1,500.864 / 373.634 | 99.043% / 98.650% |

Each phase, core and shift clock is a rank maximum in seconds. Engine construction excludes the core and shift within each rank. These maxima are nonadditive.

| Event | Run | Preparation | Engine construction | Core | Shift | Quality | Final proof |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Build615 OFF | 63.022 | 460.190 | 0.000 | 0.000 | 1,150.640 | 63.140 |
| 1 | ON1 | 64.431 | 464.264 | 15.047 | 0.592 | 855.544 | 57.016 |
| 1 | ON2 | 64.371 | 465.799 | 15.185 | 0.601 | 856.888 | 56.233 |
| 2 | Build615 OFF | 83.436 | 202.218 | 0.000 | 0.000 | 602.798 | 105.126 |
| 2 | ON1 | 54.316 | 157.551 | 9.930 | 0.751 | 99.501 | 28.825 |
| 2 | ON2 | 53.270 | 156.628 | 9.670 | 0.733 | 90.169 | 27.780 |

Part S assigned generation, queue rebuild and census work to Scheduling. The ON pair passed all standing gates and matched all six payloads. Both ON runs passed the native time comparisons against build615 OFF. The Part S G5 OFF proof passed in FX1. [Resume 6 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_616_resume6.md)

### Resume 5 Part N, build615

| Mode | Event 1 native maximum (s) | Event 2 native maximum (s) | Named coverage minima |
|---|---:|---:|---:|
| Build608 OFF | 1,818.319 | 1,039.725 | 95.257% / 95.333% |
| Build615 OFF | 1,778.627 | 1,029.081 | 97.467% / 98.019% |
| Build615 ON1 | 1,521.154 | 383.071 | 96.952% / 95.110% |
| Build615 ON2 | 1,519.720 | 393.250 | 96.978% / 94.842% (failed) |

Part N assigned the specified ownership and partition work to Communication and private quality work to Candidate. Each OFF rank improved in both events. The build615 OFF maxima define the ON comparison limits. ON1 passed both events and the isolated restart. ON2 event 2 failed the 95% named coverage gate on rank 0 before publication. Rank 0 unattributed time rose from 18.734 to 20.287 s, mostly in construction. Resume 5 ended after read-only diagnosis. [Resume 5 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_615_resume5.md)

Each phase, local core and shift clock is the maximum over ranks in seconds. Engine construction excludes the core and shift clocks within each rank. The maxima are nonadditive.

| Event | Mode | Preparation | Engine construction | Core | Shift | Quality | Final proof |
|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | OFF | 63.022 | 460.190 | 0.000 | 0.000 | 1,150.640 | 63.140 |
| 1 | ON1 | 64.961 | 470.098 | 15.931 | 0.613 | 868.808 | 58.117 |
| 1 | ON2 | 65.108 | 470.470 | 16.304 | 0.614 | 868.417 | 57.325 |
| 2 | OFF | 83.436 | 202.218 | 0.000 | 0.000 | 602.798 | 105.126 |
| 2 | ON1 | 55.866 | 161.225 | 10.276 | 0.753 | 90.986 | 28.655 |
| 2 | ON2 | 55.121 | 163.652 | 10.085 | 0.751 | 96.553 | 30.405 |

### Resume 4 H6, build614

| Check | Pass or native wall (s) | Evidence |
|---|---:|---|
| LAB1 V2 | 43.571 | 422,857 exact-positive output cells |
| LAB2 V2 | 51.102 | 558,310 exact-positive output cells |
| LAB1 V5 | 47.670 | Surface blocking off. 479,791 exact-positive output cells |
| LAB2 V3 | 26.658 | Lower short-edge variant. 644,771 exact-positive output cells |
| Six-rank frozen event 1 replay | 1,568.109 | Accepted. Stage-0 core and shifts max 16.806 s |

LAB1 V2 split work fell from 515.057 s on H to 7.826 s on H6, and peak live cells in sweep rows fell from 1,127,484 to 564,602. The frozen replay used zero CFD steps and reached 95.055% minimum timer coverage. G5 ON1 native maxima were 1,572.119 and 383.244 s against build608 OFF at 1,818.319 and 1,039.725 s. The second event failed named coverage at 93.688% minimum against 95%. Rank 0 retained 24.192 s of unattributed time, including 19.011 s in construction. The run stopped before event 2 publication and the repeat. [Resume 4 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_614_resume4.md)

### Resume 3 lab, build613

| Pair | Pass wall (s) | Outcome |
|---|---:|---|
| LAB2 V2 | 88.835 | Exact and strict audits completed |
| LAB1 V2 | 1,072.121 | Exact and strict audits completed. The 600 s threshold triggered the stop |
| LAB2 V3 | 60.969 | Lower short-edge variant, exact and strict audits completed |
| LAB1 V1 | — | 1,200 s cutoff during quality. Owned process group stopped at 1,292.141 s after SIGTERM did not end the core |
| LAB2 V1 | 66.450 | Exact audit passed. Strict metric audit stopped at cell 732833 |
| LAB2 V0 | 162.988 | Exact audit passed. Strict metric audit stopped at cell 729907 |

Pass wall time covers array construction through write-back. LAB1 V2 consumed 265.073 s for collapse, 515.057 s for split and 290.467 s for quality. Its 696 sweep rows reached a peak of 1,127,484 live cells. Build613 OFF prefixes captured G2 in 246.756 s and GQ in 685.827 s with exact adopted comparisons. The six-rank H replay and H workflow timing are unevaluated. [Resume 3 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_613_resume3.md)

### Build608 workflow reference

Build608 passed the fresh Part C OFF G2 prefix in 246.927 s with 90,809,869 work units, matching the exact rows of the adopted reference. Rank 0 recorded 250 preparation and 333,799 construction communication calls. Work order 3 correction 1 designated those counters as report rows. [FP1 report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_608.md)

The Part F single-rank refusal-memory fixture skipped 1,134 evaluations and produced identical owned bytes. The modeled local-core charge increased from 9,492 to 10,620 bytes per cell. Both MPI fixture layouts exercised all five local edit types and both border shifts. Strict refinement returned valid. [FP1 fixture evidence](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/FP1/reports/FP1_608.md)

| Stage | OFF event 1 (s) | OFF event 2 (s) | ON1 event 1 |
|---|---:|---:|---|
| Preparation | 64.113 | 80.215 | Reached the first local pass |
| Local core | 0.000 | 0.000 | First pass rejected an old metric donor |
| Border shifts | 0.000 | 0.000 | 0 shift rows |
| Engine construction | 460.024 | 209.275 | Unevaluated |
| Quality | 1,183.856 | 607.086 | Unevaluated |
| Final proof | 65.801 | 103.523 | Unevaluated |
| Whole native event | 1,818.319 | 1,039.725 | Incomplete |

The phase seconds are maxima over ranks. OFF peak memory was 13,381.543 / 15,980.539 MiB and minimum coverage was 95.257% / 95.333%. In the incomplete ON1 event, rank 0 recorded 413.263 s inclusive in the first local topology call, of which 376.998 s was nested communication. The attempt printed one normalization stage and no completed pass or shifts. The purpose timing comparison and ON event 2 memory remain unevaluated.

## Step 8.5u, build591

[Step 8.5u report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N22/reports/STEP_8_5U_591.md)

The user accepted both N22 purpose timing flags on 2026-11-19. The table records the clocks for both parts.

| Run | Event | Maximum native time (s) |
| --- | --- | --- |
| M reference | 1 | 1,981.678851 |
| M reference | 2 | 1,348.621272 |
| C | 1 | 2,018.805346 |
| C | 2 | 1,083.551456 |

Each phase row is a mean over the six final remesh ledgers. The native clock has a wider scope.

| Run | Event | Phase | Exclusive phase (s) | Communication calls | Exclusive communication (s) | Inclusive census (s) |
| --- | --- | --- | --- | --- | --- | --- |
| M reference | 1 | preparation | 134.840312 | 34,008.000000 | 78.242747 | 193.016460 |
| M reference | 1 | construction | 467.296132 | 4,863,428.000000 | 273.045850 | 218.595881 |
| M reference | 1 | quality | 1,270.450288 | 719,469.000000 | 378.061554 | 163.570729 |
| M reference | 1 | final_proof | 64.326104 | 16.000000 | 29.442327 | 0.000000 |
| M reference | 2 | preparation | 281.941315 | 76,905.000000 | 223.542345 | 538.204121 |
| M reference | 2 | construction | 227.409014 | 1,803,980.000000 | 140.563290 | 51.518775 |
| M reference | 2 | quality | 683.837923 | 132,206.000000 | 137.576668 | 85.406936 |
| M reference | 2 | final_proof | 110.915879 | 16.000000 | 32.644446 | 0.000000 |
| C | 1 | preparation | 62.659080 | 272.000000 | 7.242190 | 50.971052 |
| C | 1 | construction | 464.642995 | 4,618,782.000000 | 268.160545 | 216.360631 |
| C | 1 | quality | 1,382.236449 | 606,909.000000 | 365.435680 | 120.349887 |
| C | 1 | final_proof | 65.697836 | 16.000000 | 29.585848 | 0.000000 |
| C | 2 | preparation | 89.843659 | 269.000000 | 32.224620 | 152.706708 |
| C | 2 | construction | 220.295926 | 1,642,210.000000 | 134.343384 | 43.587377 |
| C | 2 | quality | 616.671926 | 54,372.000000 | 93.103384 | 49.247299 |
| C | 2 | final_proof | 113.277466 | 16.000000 | 33.712187 | 0.000000 |

## Step 8.5t, Part P build587 and Part W build588

Part P reduced the maximum rank-exclusive final certification from 90.407 / 91.040 s to 19.217 / 21.517 s across events 1 and 2. The six P6c/P7 payloads matched.
[Step 8.5t report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N21/reports/STEP_8_5T_588.md)

## Workflow measurements

| Run | Event | Native max (s) | Process-peak sum (B) | Minimum timer coverage | Proof faces |
|---|---:|---:|---:|---:|---:|
| T0 | 1 | 2236.869538535 | 14,007,504,896 | 96.1996% | 67,170 |
| T0 | 2 | 1416.499470597 | 17,363,812,352 | 96.7275% | 62,912 |
| T1 | 1 | 2094.502498638 | 14,003,933,184 | 96.2532% | 67,170 |
| T1 | 2 | 1417.104791628 | 17,352,138,752 | 96.6015% | 62,912 |
| run1 | 1 | 2048.285885933 | 14,055,071,744 | 95.2382% | 61,906 |
| run1 | 2 | 1379.449004216 | 16,693,104,640 | 96.1063% | 58,260 |
| run2 | 1 | 2741.581855733 | 14,014,971,904 | 96.1846% | 61,906 |
| run2 | 2 | 1278.700341572 | 16,775,467,008 | 96.1185% | 58,260 |

## Mean rank-exclusive seconds by phase

Each mean uses the six final remesh ledgers. The whole-event wall clock has a wider scope.

| Run | Event | Preparation | Construction | Quality | Final proof |
|---|---:|---:|---:|---:|---:|
| T1 | 1 | 135.627946 | 475.363796 | 1386.850431 | 52.318934 |
| T1 | 2 | 207.377299 | 203.119927 | 882.211175 | 78.756776 |
| run1 | 1 | 140.104302 | 513.510297 | 1281.016546 | 66.178124 |
| run1 | 2 | 272.304431 | 240.280538 | 714.701431 | 111.295533 |

The 0.95 rule selected 2,048.286 s from run one for event one and 1,278.700 s from run two for event two. Their sum was 3,326.986 s against a 3,336.027 s ceiling. The second run had higher host contention during event-one preparation. The adoption uses the per-event minima.

## N6 — build578

G5 passed in 4041.079 s, with native maxima 2173.311 / 1434.914 s and minimum timer coverage 96.4000% / 96.7297%. The isolated restart took 234.819 s. The six payloads, old work and timer calls matched the full build574 reference. [N6 report](ADAPTATION_CUT_N6_20261118.md)

| Final ledger phase | Event 1 exclusive s, min–max | Event 2 exclusive s, min–max | Event 1 calls, sum | Event 2 calls, sum |
|---|---:|---:|---:|---:|
| preparation | 137.102–137.292 | 209.673–210.154 | 1,181,839 | 2,891,851 |
| metric | 4.512–4.520 | 5.349–5.357 | 267,804 | 335,124 |
| construction | 472.955–472.979 | 202.374–202.391 | 32,416,907 | 12,690,268 |
| surface | 0.000–0.000 | 0.000–0.000 | 0 | 0 |
| quality | 1395.891–1395.913 | 842.814–842.827 | 7,211,139 | 4,257,051 |
| final proof | 122.844–122.844 | 138.810–138.810 | 31,682 | 35,358 |
| transfer | 30.229–30.236 | 30.091–30.101 | 150 | 150 |
| output | 0.000–0.000 | 0.000–0.000 | 0 | 0 |

Maximum unattributed time was 78.241 / 46.927 s. Each rank contributes one set of exclusive times. Event and remesh-root clocks are nested, and the build comparisons include host variation. [Per-event timing and work](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N4/section6_3_after_N11/phase_N6/G5/acceptance_summary.json)

## Step 8.5r — build574 T0

T0 passed both events in 4089.709 s. Native event maxima were 2236.870 and 1416.499 s. Each event had 1,274 and 801 private quality rounds per rank. The six-rank exclusive join, communication and clearance sums were 5546.566 and 3420.686 s. The 64-wide build575 rejected event one with one q-bad cell after 716 quality rounds. Its 4576.262 s sum is a failed-run observation. [Gate and failure report](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N16/reports/STEP_8_5R_575.md)

## Phase D — build572

The same six files and old integer and timer rows matched in 4140.805 s of workflow time. The isolated restart passed in 233.893 s. Native event maxima were 2188.708 and 1505.656 s. Minimum timer coverage was 96.4580% and 96.3409%. [Phase D report](ADAPTATION_CUT_PHASE_D_20261118.md)

| Final ledger phase | Event 1 exclusive s, min–max | Event 2 exclusive s, min–max | Event 1 calls, sum | Event 2 calls, sum |
|---|---:|---:|---:|---:|
| preparation | 135.178–135.301 | 223.316–223.743 | 1,181,839 | 2,891,851 |
| metric | 5.076–5.087 | 5.005–5.012 | 267,804 | 335,124 |
| construction | 462.744–462.759 | 227.735–227.756 | 32,416,907 | 12,690,268 |
| surface | 0.000–0.000 | 0.000–0.000 | 0 | 0 |
| quality | 1409.521–1409.535 | 874.701–874.721 | 7,211,139 | 4,257,051 |
| final proof | 131.620–131.620 | 139.396–139.396 | 31,682 | 35,358 |
| transfer | 34.425–34.434 | 29.814–29.821 | 150 | 150 |
| output | 0.000–0.000 | 0.000–0.000 | 0 | 0 |

The maximum final unattributed time was 77.528 s in event one and 55.095 s in event two. The ranges use each rank’s exclusive ledger once. Event and root clocks are nested. The between-run elapsed difference includes different host conditions. [Per-event ledger and work](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N4/section6_3_after_N11/phase_D/G5/acceptance_summary.json)

## Phase C — build570

The full two-event workflow passed in 4058.303 s. The isolated event-two restart passed in 225.848 s. Native event maxima were 2181.430 and 1448.062 s, and the six payloads matched their reference hashes. Minimum timer coverage was 96.5141% and 96.7599%. G2 matched 90,809,869 units and six accepted-collapse counts. GQ and the full run matched the required integer and timer-call rows. [Phase C qualification](ADAPTATION_CUT_PHASE_C_20261118.md)

| Final ledger phase | Event 1 exclusive s, min–max | Event 2 exclusive s, min–max | Event 1 calls, sum | Event 2 calls, sum |
|---|---:|---:|---:|---:|
| preparation | 135.513–135.703 | 212.582–213.043 | 1,181,839 | 2,891,851 |
| metric | 4.102–4.106 | 5.508–5.520 | 267,804 | 335,124 |
| construction | 465.842–465.853 | 202.619–202.637 | 32,416,907 | 12,690,268 |
| surface | 0.000–0.000 | 0.000–0.000 | 0 | 0 |
| quality | 1412.024–1412.034 | 850.710–850.724 | 7,211,139 | 4,257,051 |
| final proof | 124.009–124.009 | 140.909–140.909 | 31,682 | 35,358 |
| transfer | 30.235–30.241 | 29.951–29.966 | 150 | 150 |
| output | 0.000–0.000 | 0.000–0.000 | 0 | 0 |

The maximum final unattributed time was 76.045 s in event one and 46.921 s in event two. The ranges use each rank’s exclusive ledger once. Native event and ledger root clocks are nested, and rank ranges describe different ranks across phases. The elapsed comparison with N14 includes different host and run conditions. The M27 query clocks measure the existing union calls inside this ledger. [Per-event ledger and work evidence](../integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/N4/section6_3_after_N11/phase_C/G5/acceptance_summary.json)

## Earlier timings

Phase B completed on558: G3 617.688712s/1170splits/1113commonedits exact/adjustedentry5113; G4 6.492431/6.504021/6.514544s; GQ1083.237551stop/1091.436227sealed/all6thirdwindows/18strictsnapshotrows. Corrected integratedG2 316.078817stop/323.937712sealed/work90,809,869/counts480/473/346/263/469/464. Prefix HWM sums6,440,038,400/13,999,366,144B are notfullP8peaks. EarlierB6/B7/B8G2 timings below are numerical observations from runs with an overlooked seventh owned draft-generator process; they do NOT qualify R1. The connected558 state was requalified after terminating the orphan and fixing ownership accounting. G2/GQ controllers were recovered on the SAME numerical runs, no solver restart; see phase-B report. No controlled efficiency gain is claimed. Build552 was the full-workflow reference at the phase B stop.


Historical N14/N15 qualification (build552) PASSED and pushed0c2cb5c460. The ONE full two-event workflow sealed4738.250709s (stop4728.829883s); Native event maxima2568.277632/1672.244847s. Both events passed physical/quality/size/transfer/continued-CFD/resource/timer gates, all six payloads exact against accepted references. Exact P8 process-peak sums14,054,744,064/17,397,911,552B<19,999,490,048B; minimum timer coverage96.0177948%/96.0351953%. Root-remesh event1 maximum2568.341873s has a slightly different clock from Native; clocks are nested/nonadditive. Isolated disk restart passed236.822017s,168797points/855828cells,zero coordinate error,positive finite fields changed after one further iteration (no convergence claim). M26 report uses the same full run,35900 quality local-wall commits/3002.832616 committed-slot busy seconds; class intervals and local Prepare clocks are not global wall time. No controlled speed claim. Evidence: night_20261115/N14/section6_12/{acceptance_summary.json,REPORT.md,reports/M26_full552.md}.

B6 Ownership extraction PASSED scoped build556/G1/G2. Build 70.159541s/1779 pins; G1 serial/MPI2/MPI4 796.648625/16.245114/32.141896s, zero changed cases; strict G2 stop/seal 422.579359/431.041191s, all old integer/model/timer rows exact against adopted552. All actual handles and pins sealed. Prefix HWM sum 5,229,854,720B is not a full-workflow P8 peak. No numerical repeat or efficiency gain claim.

CUT B8/build558 PASSED scoped gates: build 80.122834s/1781 pins; G1 serial/MPI2/MPI4 782.588145/13.597257/15.629537s, zero changed cases; strict G2 stop/seal 364.021415/372.503794s, all old integer/model/timer rows exact against adopted552. All actual handles and pins sealed. Prefix HWM sum 6,337,683,456B is not a full-workflow P8 peak. No numerical repeat or efficiency gain claim.

CUT B7/build557 PASSED scoped gates: build 90.137656s/1780 pins; G1 serial/MPI2/MPI4 799.466036/16.047393/17.009736s, zero changed cases; strict G2 stop/seal 358.986603/367.124557s, all old integer/model/timer rows exact against adopted552. All actual handles and pins sealed. Prefix HWM sum 6,083,198,976B is not a full-workflow P8 peak. No numerical repeat or efficiency gain claim.

CUTB5/build555 PASSEDscopedgates: build70.163345s/1778pins; G1serial766.075553/MPI2 14.503078/MPI4 14.556237s, zerochangedcases. MPI2launcher10vsref9 isreport-onlyperC2.1; exacttablepassed. StrictG2stop317.596742/seal325.356386s, alloldinteger/model/timerrows exact vsadopted552. ObservedprefixHWMsum6,052,069,376B, notfullP8peak. Allactualhandles/pinssealed. No computational efficiency gain claimed.

CUTB4/build554 PASSEDscopedgates: build70.160484s/1777pins; G1serial765.089244/MPI2 13.584711/MPI4 13.561882s, zerochangedcases. StrictG2stop317.442030/seal325.206035s, alloldinteger/model/timerrows exact vsadopted552. ObservedprefixHWMsum6,057,889,792B, notfullP8peak. Allactualhandles/pinssealed. No efficiency gain claimed; code movement only.

Current cut B3/build553 passed70.160315s/four actions/1776unchanged pins; actual build handles sealed. ScopedG1PASSED780.160772/13.539927/14.536724s at1/2/4ranks, zerochangedcases; strictG2PASSED317.640179sstop/325.481453ssealed, alloldinteger/model/timerrows exact. PrefixHWMsum7,946,518,528B is notfullP8peak. Actualhandles/pinssealed. No computational efficiency gain claimed.

Completed build552 stages: build120.173935s/1775pins; focused4.862019s/113assertions12cases; G1serial798.622486/MPI2 13.881759/MPI4 16.963543s, zero case changes; G2stop358.613009/seal367.124284s and GQstop1234.610042/seal1242.824580s with all old integers/model rows exact and exact census-call deltas. G2/GQ observed prefix rank-HWM sums7,961,542,656/14,030,856,192B are not full-workflow P8 peaks. G3first/second624.866412/625.957396s with1113/1099splits (both>=689), all1099common edits exact; stage elapsed includes about75.9s post-budget exit-law census, trial work about388.9s under unchanged388.8s configured stage budget. Nested clocks must not be added. Six-rank wall report577.391424s/459splits, process-VmHWM sum5,483,991,040B, report only. Safeguards merit481/saved481/current127.197434/157.009231/154.506960s; 2D1/2/4ranks7.213273/7.014112/7.095061s. All completed-case pins and actual terminal handles are sealed. M26 is print-only within existing scopes, fixedstorage4120 unchanged; no8.5ab or accepted BL claim. Evidence: night_20261115/N14/section6_12/REPORT.md, validation/event1_completed_observation.json and reports_G3_pair/g3_pair_audit.md.

CUTB2 passed/pushed76b2ad61db: build55190.159432s/G1serial793.680386/MPI2 13.930448/MPI4 15.946141s; G2strict368.626787stop/376.929529seal. All required old integer/model/timer/law rows identical. Prefix sampled HWMsum7,895,732,224B, not full job peak. Code movement alone supports no computational improvement claim. Detailed history follows.

CUTB1/build550:build90.150096s; G1serial791.819377/MPI2 14.076732/MPI4 17.073050s, all C2.1case/failure tables exact. Successful-assert totals shifted by18 acrossMPI4ranks; own extra wrapper condition corrected post-only to writtenC2.1 (numbers/rawfalse receipt retained), no numericalrepeat. StrictG2passed358.315913stop/366.571845seal; all old integer/model/timer/law rows exact; observedprefixHWMsum5,342,928,896B notfullP8peak. Allpins/actualhandlessealed. No efficiency gain claimed. Evidence night_20261115/N4/section6_3_after_N11/B1/REPORT.md.

N13/M25(test-only):final549build70.148795s; finalcase440.655953s sealed/435.120s Catchduration,2408edges/2354complete/all2408exactprefixselfchecks/all4816parent+9632childbounds/54supplements/0refusals. GNUtime1859240KiB/sampletestVmHWM1,904,635,904B (notwholejobpeak). Earlierfixture-only setup/coverage corrections preserved; CFDbyte-identical545 and noG1–G5run. Evidence night_20261115/N13/section6_10/REPORT.md. No production efficiency claim.

Phase-A qualification on545: G3 passed618.164501s total,386accepted splits versus375fresh536, all375common edits exact, adjustedentrywork5113; physical304784positive+sensors/zeroUpperRefinements/model11,190,581,249B. Stageconfigured388.8s; reported461.173047s includes exitcensus; lawentry71.2821s/exit71.416430s are nested. Clock-dependent counts are reports under6.6; no efficiency/acceptedBL claim. G4 passed7.839087/6.904820/6.919375s at1/2/4ranks. GQ passed1228.127955s to planned stop/1236.253216s sealed, all6thirdwindows/oldintegers/model/timer/lawfields exact; observedprefixHWMsum14,031,200,256B (notfullP8peak). G5 PASSED: fullsealed4796.320843s, nativeevents2583.997544/1727.465975s, process-peak sums14,000,402,432/17,305,853,952B; sixpayloads byte-identical and alloldinteger/per-rowtimer rows exact againstaccepted534. IsolatedrestartPASSED246.458883s,coorderror0. Qualifiedcheckpoint5ec465ca1aPUSHED. Compared to534native2529.592735/1684.219472s, the timing difference is an observation under varying contention; no efficiency gain is claimed. Nested timers retain their existing scopes. Two own post-only helper repairs preserved the completed numerical cases without repeats. Evidence candidate_full_preparation/{G5_summary.json,G5_report_helper_repair.json,restart545/R3_validator_log_binding.json,restart545/primary_final_terminal_proof.json}. Evidence: N4/section6_3_after_N11/candidate_g3_preparation/G3_summary.json and candidate_g4_preparation/g4_case_paths.json.

A4 (build545) passed scoped G1/G2: build90.152649s; serial/MPI2/MPI4 790.765579/15.002979/16.232606s; G2 stop/seal368.050631/376.307212s,strict alloldints/model/timer identity. Prefix observed HWMsum7,960,436,736B is not a full-workflow peak. All1915casepins/actualterminal identities verified. No numericalrepeat or efficiency claim. Evidence: night_20261115/N4/section6_3_after_N11/A4/acceptance_summary.json.

A3 Ownership (build544) passed scoped G1/G2: build80.143433s; serial/MPI2/MPI4 794.785246/15.160131/15.404183s; G2 stop/seal368.251504/376.777587s. All old integer/model/timer calls matched and pins/terminal handles verified. Prefix observed HWMsum5,223,751,680B is not a full-workflow peak. State grouping adds no measured efficiency claim. Evidence: night_20261115/N4/section6_3_after_N11/A3_Ownership/acceptance_summary.json.

Earlier phase-A state timings: A1/A2/Control/Census/Queues/Exchange/Commit allscopedG1/G2PASSED/PUSHED; Ownership/A4 and current qualification are recorded above. Builds539–54380.117992/80.149112/80.138963/80.133215/90.142698s,4actions each. ControlG1serial/MPI2/MPI4 789.847011/13.926688/16.181808s,G2strict363.020346stop/371.248518seal; CensusG1 789.755303/15.061827/15.091666s,G2 368.016698/376.343898; QueuesG1 791.689938/14.954960/16.126801s,G2 368.064862/376.312930; ExchangeG1 792.799754/16.067293/17.237838s,G2 362.974876/371.425439; CommitG1 793.810234/15.058899/17.186484s,G2 373.214264/381.353821. ZEROchangedG1cases/reportertotalsidentical; ALLoldG2integer/model/perrowTIMERcalls/lawcountsexact,90,809,869work/counts480/473/346/263/469/464. Observedprefix/sealSUMrankHWMControl6,418,857,984B/Census6,355,832,832B/Queues7,903,481,856B/Exchange6,056,386,560B/Commit7,959,818,240B<19,999,490,048B; notfullP8peaks. No speedclaim under unequalhostconditions. Allpins/actualterminalidentities verified. PhaseA/N4unfinished; newestfull-qualifiedf8c7b01085/build534.

Fresh cut reference536 captured BEFORE firstcutedit, allpassed/terminal: G1 identity375serial/57perrankMPI2/4,794.971271/14.883794/17.237846s. G2strictidentity363.186728stop/371.571871seal,90,809,869work/counts480/473/346/263/469/464. G3PASS623.153178s/375commonN1edits/first336P6c/adjustedentry5113/304757positive+sensors/model11,190,581,249B; lawentry73.8598s/exit75.030967s nested. GQPASS1212.527148stop/1220.753742seal/all6thirdwindows/embeddedG2exact. No controlled efficiencyclaim, no acceptedBLclaim. Evidence night_20261115/N4/section6_3_after_N11.

N11 FAILED first G3 purpose and reverted0d9d627645 (pushed): geometry guidance1046/1301=.8039969254 versus required<.70. Physical gates passed; no second G3 or full N11 run. Qualified G2 took353.063082s to stop/361.351210s sealed; GQ1238.571465/1246.812545s; G3 normal exit622.150845s,459splits/304983positive+sensors/model11,197,749,225B. Its exit law74.060795s and stage/API463.895586s are nested; no controlled speedup. One readonly diagnosis found proposal cause. Failed535 binaries archived. Restored accepted534 source rebuilt as536 in90.125806s/1598unchangedpins/12terminalIDs, binaries byte-identical accepted534. Fresh cut references completed before A1; see current scoped substep status above. Evidence R/night_20261115/N11 and N4/section6_3_after_N11.

Accepted pre-cut Section6.8 reference: G1identityPASS375serial/57perrankMPI2/4,0casechanges,839.004931/15.181993/20.688848controllerseconds. G2identityPASSalloldintegers/bytes/nonCensuscalls,12timerboundaries+6lawrows/exactCensusdelta;ONEsolverrun398.804320s untilplannedstop/408.513817s terminalseal,work90809869/counts480/473/346/263/469/464. Scope includesCFD/import/metric/setup; unlike olderN9/6.1prefixcontrollers it stopsatfirstcollapse anddoesnotincludeextra constructionguard, so no speedclaim. GQPASS1357.238631s untilplannedstop/1367.993514s sealed;18timerboundaries/oldints exact. G3PASS621.012663s (savedload+30s observer+388.8s stage+entry/exitlaw),384splits/304779positivecells; lawentry73.3382s/exit73.63954s are nested in the whole fixture, not extra independent work. G4PASS1/2/4ranks; geometrymerit124.021300s; corrected savedtarget152.297794s (controller160.078255s), currenttarget159.141062controllerseconds. Full534 PASSED4697.519889s with6exactN1hashes/allstandingworkflowgates/pinsunchanged: native2529.592735/1684.219472s, exactSUMprocesspeaks14,021,578,752/17,419,386,880B. Isolatedrestart PASSED248.353069s; group534ACCEPTEDf8c7b01085/allhandles terminal. Fresh549finaltimerrows besideF3b/N1 in section6_8/reports/full534_vs_F3b_N1_timer_rows.csv; inclusive rowsnested/nonadditive. M24qualitylocalinteriorbusyshare2.53025%/4.23719% acrosssixrankbusyintervals (not CPU/eventwalltime), commitshare9.90584%/20.95503%; compatiblecommits/workreconcileallranks. Only postprocessing/schema helpers repaired underR3; numericalG2notrepeated. Evidence section6_8/G1_summary.json,G2_summary.json.


Section6.8 combinedgroup: build534 passed110.165477s/7actions,1588source/helper/policy/configpinsunchanged,16actual-host build identities terminal. Focused requirements21assertions/1case4.750761s, lane21/3 4.718268s, law10/1 4.870562s, diagnostics26/3 5.404644s. No efficiency claim; geometry/ordered prerequisites passed, fullgroup acceptedf8c7b01085. Build533 focused/M6b history remains valid but repeats on534 per latestuserorder. Evidence R/night_20261115/N8/A2_A3_N12/section6_8.


N9 section6.6 PASSED: build529100.145415s; correctedC492546.644725s,457splits/all457commonN1/adjustedentry5113,GNUserialpeak3,339,386,880B/physicalPASS. Operatorreason904=360retainedoccurrences+544overflow. G2exact90,809,869/counts/ALLoldintegersPASS; samelegacyjob continuesextra constructionguard,751.169940s untilplannedstop/759.371902s sealed (notcollapse-only). Allownedhandlesactualhostterminal/pinsunchanged. Noequal-work speedclaim andnoextra fullN9run. Evidence R/night_20261115/N9/section6_6/REPORT.md.

Section6.6/6.7 continuation:shared accepted-base G1 reference complete on528:375serial792.252073s,57perrankMPI2 14.745597s/MPI4 15.756263s; failedexpressions24/19/37 are baseline table evidence, not candidatepasses. No test/tolerancechanges. RestoredN9+boundedreasoncounter build529100.145415s/6actions,all1562pinsunchanged/13actual-host buildIDs terminal; standalonecounterfixture0.504s. CorrectedG3 commonprefix/net-entrywork and G2 pending. N12/M24 joinslaterN8A2/A3samebuild/fullrun; noextra run/no8.5. Evidence N9/section6_6 andN10/G1_shared_reference_manifest.json.

N9 print-only observations (2026-11-16): build527 PASSED100.162575s/6actions,1562pins/17actual-host build IDs terminal; standalone fixture compiled/ran0.482s. C492547.162650s,459splits/304981positivecells/first336PASS, GNUtime serialpeak3,340,496,896B. ALL-old-integer identity FAILED entryatlas_work11,497,909 vs10,631,585; exactly before30sobserverworkdelta866,324 (subtracting gives5113both, diagnostic only; raw gate unchanged). All459common edits identical N1;388.8s stage ends atdifferentcount459vs486. R5readonly202.5s foundnoauthorizedwiringfix; no retry/G2/full. Counter sums agree; all6ownedIDsactualhostterminal/all1804casehelperpinsunchanged before productionrevert. N9reverted; noaccepted efficiencyclaim. User programs observationonly. Evidence R/night_20261115/N9.

B7 section6.2 (2026-11-16): item0 prediction17.70e9B<=19.0e9B; connected5path change failed and was reverted after the C492 gate below. Build523failed10.138870s due declaration transcription; preserved/correctedonce. Correctedbuild524PASSED910.995026s/47actions,CFDc6187c58e829/test82be0e6dc3f7,1561pinsunchanged,134actualhostbuildIDsterminal. A late sample~5.1GB is not whole-build peak RSS. Correctedbuild52520.137106s, units51/1903pass130.175983s;exactcollapse+extra guard842.021957ssealed (not collapse-only). C492FAILED166.764834s,0splits; modeledpeak13,061,193,021B>12GiB. B7reverted9831c787e7; no full B7 event timing exists. AcceptedN1rebuild526610.262174s,CFD949/test6de byte-identical522; N9sourcecheckbeforefirsteditcomplete. Evidence R/night_20261115/section6_2.

Current section6.1 (2026-11-16): P7/P8 restoration atop accepted N5 checkpoint3d28237f03, build522880.347348s/347actions, CFD949359f28cd4/test6de087f99ba0. Serial43cases1697assertions119.558236s; MPI2memory/subset4.527206s; exactcollapse90,809,869work/counts+extra constructionguard626.694995suntilplannedstop/634.619724ssealed. This legacy prefix runner continues past the early collapse boundary; its whole duration is not a collapse-only timing. C492542.492544s,486splits/first336identical, unchanged388.8sconfiguredstage; no accepted BL mesh. 481122.016101s/56cases5947assertions; current492target149.018121s/611527assertions;2D1/2/4 11.007315/12.007212/11.006833s,39cases/rank. All standing precheck resource/pin gates pass; old helper import failure occurred before any numerical case and was repaired without rebuilding. Fullrun1 PASSED normal0/4286.332645s, native2161.697077/1634.828953s, SUMpeaks14028087296/17349582848B; all standing gates/event1P6c/event2P7 match. Isolated restart245.402971s under two-CPU allocation for six MPI ranks; not a like-for-like timing comparison to the131.149530s earlier allocation. Fresh549timerrows beside F3b/firstN1,192qualitywindows; scopes nested/overlapping, wall-time not CPU. Evidence R/night_20261115/section6_1.

N5 observations (2026-11-16, qualified full two-event repeat PASSED): build521 CFD861737e1/test382dc714; exact G2 317.258592s boundary/326.130305s sealed versus317.194/326.125 reference,90,809,869work; GQ1049.623115/1058.351788s versus1064.175/1072.976, all6thirdwindows/oldintegers, SUMHWM13,933,174,784B. Clean full native2581.028493454/1907.499019169s, SUM6processpeaks13,952,311,296/17,729,433,600B<19,999,490,048B, all6P6c hashes and physical/timer gates pass. Fresh204qualitywindows/180qualitytimerrows/549allphase rows and F3b side-by-side: `R/night_20261115/N5/reports/current_profile*`; busy markers are wall-time, join/collective intervals overlap, inclusive tree rows are nested/nonadditive. M16 clean216rows/12rankevents in `reports/m16_d9_counters.*`. First full5544.074028s passed numerical gates (native2947.7362/2158.0587s; peaks13,926,658,048/17,698,131,968B) but FAILED R1: two abandoned owned regex scanners beside six ranks (8>6). Their verified cleanup and one clean repeat are preserved, never an accepted speedup. Corrected geometry293/492/input wrappers341.925/293.261/25.601s; locality2/4/6 wrappers54.691/47.719/47.824s, peak sums5,394,911,232/5,973,905,408/6,684,585,984B. Test-only builds515–521 left CFD byte-identical; build52180.134s. Counter175assertions4.499s; five stack/channel wrappers4.448/4.431/4.508/6.439/7.426s and bounded operators55.716s. Partial BL fixtures retain quality debt and establish no accepted BL capability. No controlled efficiency claim: host conditions and observations differ. Latest user section6 requires P7/P8 again, conditionalB7, then correctedG1 cut reference; N7 is not final yet.

Historical first unattended N4 cut (2026-11-16): [source check and ledger](ADAPTATION_ADAPT_CUT_20261115.md). N1 failed/reverted; N2 B7 not started; N3 source check completed. Accepted F3b rebuild:870.265s/347actions, current source/build pins unchanged; sampled build-tree RSS is sampled, not whole-job HWM. Before any cut edit, new references passed: G2 317.194s to boundary/326.125s sealed, exactly90,809,869work and480/473/346/263/469/464 collapses, peak sum5,201,391,616B; G3 C492543.547s outer/unchanged388.8s stage budget,473splits/305015positivecells/first336equalP6c, serial GNU-time peak3,323,441,152B; GQ1064.175s to boundary/1072.976s sealed, third quality window on all6ranks and embedded exactG2, sampled rank-HWM sum13,917,859,840B. Reference hashes/rows/resources: R/night_20261115/N4/reference_G2, G3_reference_receipt.json, reference_GQ. G3's fresh473-split count differs from historical F3b462 under the time-bound fixture; no equal-work timing gain is claimed. A1 build510 passed70.128s; G1 serial failed first metric assertion209.9357526597 versus656.1522579418 and timed out603.814s. MPI2/4/G2 did not start. One read-only diagnosis found no transcription fix; failed ec0e8f3ef5 is preserved and A1 source reverted. N4 has no accepted performance improvement or completed cut yet; outer/engine/nested timers remain nonadditive.

Historical first N1 FAILED event2 output identity; connected production/config/tests reverted to F3b bytes. [Report](ADAPTATION_P7_P8_R3_20261115.md), R/night_20261115/progress.md. All prechecks passed, with fixture repairs/provenance retained. Full tool28458 exited0, allhandles terminal,4117.532s; independent physical/memory/timer gates pass. Native events2220.3398/1450.9665s versus F3b2683.4115/1977.2148s; exact jobpeak sums14007463936/17343528960B versus13950185472/17696780288B. Minimum remesh namedcoverage96.3632%/96.6216%; complete per-rank tree comparisonCSV is in p7p8_r3_20261115/failed_N1_vs_F3b_timer_rows.csv. Root clocks are about0.05s wider than native totals; inclusive/nested clocks and rank-summed seconds are nonadditive with job wall. No accepted speedup claim: event2 has+68cells/+7points, all3payloads differ; event1all3match. R5 bounded read-only diagnosis found retained-cache pieces entering geometry partition weights, no proposal transcription. No numerical retry or restart; B7 NOT STARTED because N1failed. N3 is now complete; current N4 reference/cut work is above.

Prior P7/P8 fixture correction2.0e-r2 (2026-11-15): [report](ADAPTATION_P7_P8_R2_20261115.md). Both configurations received the four required time-domain options; production CFD hash unchanged. Fixture rebuild80.115s passes1,544pins. Resumed serial check(a)4.543s wrapper/0.28s process fails again in the same fixture: initial1MiB MemoryBudget refusal emitted with job/process peak33,402,880B, then the allowed-memory ImportGeometry branch aborts on face/physical-label manifold incidence. History-array abort resolved; no second fix/retry. Later units/MPI2/collapse/C492/481/target/2D/full workflow NOT RUN. No event2M18/B7 predicted peak available; B7 not implemented. All owned handles terminal, no new performance or accepted-mesh claim.

Initial connected P7/P8/M18/M20/M21 (2026-11-15, prior to reviewer correction): [report](ADAPTATION_P7_P8_CONNECTED_20261115.md). Whole-item source review complete after2.0d-r/e-r. Compilation invocations40.102s failed(bool MPI type),910.140s passed(full),80.113s passed(final static fixture/storage corrections), all pinned; no numerical tuning. Serial sandbox launch4.693s failed socket EPERM before MPI_Init completed/no tests. Executed host unit check5.471s wrapper/1.38s process aborts in the first new P8 fixture before Remesh: steady configuration lacks time-history arrays read by State. One assertion passed, fatal bounds assertion follows; no memory refusal/retention qualification. Stop/no repair or retry; all sampled owned handles terminal. MPI2/collapse/C492/481/target/2D/full workflow NOT RUN. No P7 speedup or resource/counter result claimed. Build505 is unvalidated; existing P6c/F3b results below are historical qualified evidence.

Current F3b (2026-11-15): [report](ADAPTATION_F3B_20261115.md). Implemented reviewer scopes only; no join optimization. Build504 490.164 s; timer units 9 cases / 25 assertions, 4.509 s. Exact collapse work/counts pass, 330.164 s outer, coverage 96.465–96.687%. Changed objects required conditional repeats once: C492 543.473 s outer / 462 positive splits / first336 exactly P6c; 481/target/2D1/2/4 wrappers 124.530/155.802/8.298/8.139/8.119 s, all pass. Full numerical process 5082.303 s, controller 5091.350 s; native events 2683.412/1977.215 s, nested engine 2596.907/1926.176 s; reported rank lifetime peak sums 13,950,185,472/17,696,780,288 B. Complete-event coverage 96.911–97.586% / 97.460–97.942%; join difference <=0.000159%. Quality unattributed 13.397–30.518 / 3.518–13.677 s versus approximate 15–25 s prediction; discrepancies retained. Clearance and old-cavity exclusive per-rank costs are in the report; overlapping inclusive clocks are nonadditive. Host load 2.33–9.96; no controlled speedup claim. Numerical/physical/event gates pass, but final aggregate assessor raises duplicate-root TypeError at line40 before the all-six P6c identity check. Original stop preserved; reviewer2.0b-r helper-only correction now passes once, including all-six P6c payload identity. No build/numerical repeat; F3/F3b complete. P8 section2.0e-r resolves the prior subset collective issue. P7/P8/counters remain stopped before build/run at P7's query-call versus wall-face equality:31,622recorded queries versus52,583wingfaces in retained event1. [Source report](ADAPTATION_P7_P8_SOURCE_CHECK_20261115.md). A5/B5 withdrawn. Historical F3 failure below remains preserved.

F3 step3 (2026-11-15) **failed complete-event coverage**, see [report](ADAPTATION_F3_EXCLUSIVE_TIMERS_20261115.md). Native event1 accepted2659.995s; rank-peakRSS sum13,923,971,072B; mesh/ref exactlyP6c. Ledger sums reconcile but named coverage68.357–74.357% misses95%. Quality unattributed619.987–773.172s/rank, construction52.156–58.582s, root9.852–10.015s. Old-cavity node0.168–0.333s/rank/178067–333516calls includes old edge/field work, not pureq/J. Bounded collapse95.699–96.108% and BL98.356% did not establish complete-event coverage. The one full milestone was deliberately stopped at this first failure before event2; all handles terminal, no retry/fix loop. Compiles500failed40.148s,501passed500.128s,502passed70.145s,503passed20.146s; all failure/scope-completion evidence retained. Exact ledger/caller scope and attribution gaps remain explicit; no isolated speed claim.

Current connected B1/B2/B3/A2c (2026-11-15): [report](ADAPTATION_M6_CHEAP_GROUP_20261115.md). Build499660.202s, units196.655s/79cases20580assertions. Six-rank collapse work EXACT90809869 and counts P6c; native933.125s, outer1272.214s under unrelated Lean contention/load~16. No seconds-based regression claim. BL462splits/304988positive in unchanged388.8sconfigured budget; API390.199s, engine389.200s, outer547.142s; first336edits EXACTP6c. Observed throughput only, unequal completed work/host; surface not ready.481merit123.752s/56cases5943assertions; saved-current151.553s/611527assertions;2D1/2/4ranks6.896/6.844/6.761s,39cases/rank. Counter:1facet resolution each rank at collapse,2at serial BL exit despite0refinements. Full-event A2c is reported in the profile tables; rank0 event2 has 246144 misses at one resolution, giving lower bound 197190 repeated builds. Same-v2 profileA complete557.165s: preparation119.850s/public native393.819s,467splits; profileB complete: total profile wall6920.110s, native events2697.000/3684.252s, nested engine maxima2605.604/2419.099s. Both independently accepted and all six payloads match P6c. Rank peak-RSS sums13,933,756,416/17,657,745,408B pass20GB. Engine time and outer time overlap; event2 post-engine LBR exposes EdgeNormal/BuildMobilityPolicy work, not an exclusive timing partition. External observer143 and bracketed engine epochs are explicit limitations. Historical profile status: F3 was then pending; current F3b results and remaining final-assessment failure are above.


Completed P6c baseline (2026-11-15): reviewer section1.7 supplied after the preserved P6 failure.
Same-fixture baseline scan:31gaps, zero refinements (does not reproduce M6);61.483s,
unchanged P6 production CFD SHA b7c78fdb145684243e43522095233a1b85bb396057545be56efdb3a15bc280ab.
Scan harness first compile failed10.145s on missing test-only standard headers;
headers corrected, build30.137s, scan run once and passed. Both receipts retained.
P6c build passed570.142s/1539inputs unchanged; check1 passed77cases/8710assertions210.677s.
Checks2/3 pass: exact90809869collapse work/predicted counts; collapse max267.270s, construction634.158s, phase366.887s.
All6zero refinements, required rank5/gen1 and rank2/gen4 completions observed. Rank0facet339060/13328=25.439work/miss.
Load1m3.96–10.37, outer750.796s, intentional boundary stop/all9owned terminal; sampled solver RSS sum max7066300KiB, not whole-job peak.
Behavior differs after collapse; no equal-work speed claim. Nested timers remain overlapping. Check4 passes336splits/304663positive in the same388.8sconfigured budget, zero refinements; outer566.603s, API390.280s.
First edit difference59; changed bounded output allowed by P6, no equal-work speed claim or accepted BL. Check5 passes:481merit149.628s/56cases5940assertions, saved-current175.501s/611527assertions;2D1/2/4ranks6.503/6.486/6.518s,39cases each rank. Full6 and isolated restart pass; details below.
Evidence: staged57/purpose_query_fix_20261114/p6c_20261115.

Completed P6c full workflow: event1 collapse265.358→construction637.180→quality674.853→engine exit2839.815s, wholeNative2941.587s; event2 collapse300.343→construction346.921→quality391.515→engine exit2070.980s, wholeNative2128.892s. Actual points/cells146676/726442 and168790/855760; all strict final bad counts0. Native sum5070.478s, numerical process wall5493.181s, controller+validation5502.371s; unchanged configured5400s Native budget per event. Overlapping clocks must not be added. No controlled equal-work speedup claim.
Full host load1m4.04–10.62; modeled per-rank peak7880819872B<12GiB; sampled concurrent solverRSS13069084KiB, individual2293808KiB, neither a measured physical whole-job peak. One-sided refinements0/0, deferred completions20/0. Raw format-only validator failure preserved; read-only publication-label correction passes all original numerical gates without solver rerun. Fresh event2 disk restart106.211s passes unchanged source/runtime/solution gates; all owned handles terminal. Historical P6c attribution was pending; current F3b scope and final-assessment failure are above.

Historical P6 (2026-11-15) stopped on check3 failure; see [P6 report](ADAPTATION_M6_P6_20261115.md).
Isolated build496500.164s/1539inputs unchanged; check1 passed77cases/8584assertions in163.569s.
Check2 passed90809869work<=108459426, predicted480/473/346/263/469/464, zero refinements;
maxrank collapse elapsed266.185s (P5 max426.100s; seconds have different contention).
Same run's surface splits later recorded4upper_refinements on each of ranks2/5, contradicting P6.
Latest gen5 split-boundary elapsed442.921s; deliberately stopped before construction, outer547.210s.
Host load1m2.56–10.14; sampled concurrent solver RSS max6372224KiB, not whole-job peak.
Per-purpose work/calls, facet work/misses, nested update times and first-refinement brackets saved in
staged57/purpose_query_fix_20261114/p6_20261115/nobl_to_construction. No complete phase comparison
or capability acceptance; checks4–6 not run. Superseded by the reviewer P6c correction above; no independent fix loop.

Updated2026-11-14: P5 attempt7 built in40.085s and passed focused validation after the terminal attempt6 workflow; [current validation status](ADAPTATION_M6_PURPOSE_QUERY_FIX_20261114.md). Build293 Euler success/timings below are historical. Build494's unprofiled full workflow rejected both adaptations at the unchanged time budget; see [clean-check work/timing tables](ADAPTATION_M6_NOBL_CLEAN_CHECK_20261114.md). The diagnostic old-lambda build reduced first-collapse upper work from1,034,769,513 to78,172,576 but undid the BL magnitude correction; it is not a production fix. Build495 attempt3 first-collapse upper work117,163,715 (88.68% below494) still failed the108,459,426 gate; attempt5 after A2 allocation116,641,480, all six counts equal494, inner max426.763s. A2 removed all memo evictions but reduced upper work only0.45%; no main-cost attribution to eviction pressure is supported. Whole query work and wall remain distinct; the host was busy. Attempt6 work116,540,211 still misses by7.45%. Its full event1 rejected at5401.986s whole-native/5345.664s nested refine; event2 was not evaluated. The quality phase completed only9 batch rounds after entry at2418.792s; rank3 upper-bound timer3561.998s includes nested guidance728.256s. Full first-event upper work620,573,401 versus293 accepted-event2,423,102,562 compares unequal progress (P5 still has24359 q/24622 J/356 geometry failures), not equal-work performance. Host load2.97–15.03; max modeled per-rank storage10.186GiB, reported max individual RSS5.972GiB, sampled concurrent six-solver RSS12.760GiB. These RSS observations are distinct from modeled per-rank12GiB admission and do not establish whole-job peak. Attempt7 retains certified outside receipts in the existing memo; first-collapse work remains116,540,211 (zero saving), with identical six-rank counts and426.100s native. BL300-split output stays byte-identical to v2 A; API389.774s, outer565.547s, upper work78,851,436 versus attempt6 79,308,240 (0.58% lower). Units76/8537, merit55/5763, saved611527 assertions and2D1/2/4 pass; none establishes the missing full workflow. Full workflow and BL acceptance remain unvalidated. The complete curved-BL/RANS goal remains open.

Production492: configured388.8s/233220work/12GiB unchanged; actual389.572522s native/566.441118s outer,305splits,1.277287s native per accepted split (1.857184s including setup/observations/capture). Census31308/39853=78.5587%, incomplete.305new nodes/770new tets give61855nodes/304593positive tets, provisional.1014geometry-guidance evaluations/705refusals=69.5266%;1288private failed checks and448top-level rejected/deferred selections are different scopes, not interchangeable trial denominators. Native2974globalwork/73841533geometrywork, CPU389.204810s. Native reserved-work maximum10098980728B<12GiB. Largest sampled individual RSS3194220544B is NOT whole-job peak; process-tree samples are retained. Actual prelaunch46,286,671,872B available/load1.50; nice19/libraries1, one owned heavy job throughout.

Before/after fixed-face observations30.001276/30.000979s used7877612/11238584geometrywork respectively, charged to the shared ledger outside the native timer. Each exhausted its first full-entity ErrorMagnitude query:0/1799before and0/1926after faces completed, no two-halving/deviation conclusion. Local-time budget copies do not poison the production deadline. Approximately116.866s of wrapper time remains unsplit across loading/setup/import/capture/verification. Upper/scope/facet geometry counters include observers plus native work and overlap; do not add their timers or attribute235.269s upper/16.793s scope exclusively to native construction. Exact split ancestry/output topology agree. Read-only cubic-direction analysis took.565s at ancestor centers and.718s at exact saved bindings; forward roundoff<=6.66e-16, all36spanwise margins>=.1023/principal gaps>=.6502. These are diagnostics, not geometric acceptance.

Stage2 producer523.101s outer (518.48GNUwall,3072.69user+5.60system summed inclMPIpolling). Nested metric439.928s, construction388.186s, geometrysetup51.354s, Hessian.392s maxrank; checkpointwrite/join42.048s nested. All1756pins/actualhandles verified;12payloads303788608B/all6same47601773Bauthority. Reload364.939s outer (359.22GNUwall,2124.46user+4.16system summed inclMPIpolling),1769pins/10actualidentities verified;61330/61330owned tensors and chords bit-identical. Seed sensor export1.721s, core complexity140142.106, independentMacherror6.66e-16. New seed-target492586.451 with empirical indicator49430.288/tangent.28717458875/core.00472635759;500k nominal, evolved complexity unmeasured.

Qualification costs: build492 failed241.845s (new test interfaces); build493 passed448.057s; focused493121.558s (8cases pass, only incomplete new checkpoint fixture fails); fixture-only build494 passed313.760s/2tasks; checkpoint494 passed3cases/60assertions/4.506s (.32GNUwall). All9unique focused cases covered with explicit relevant-source/object/runtime reuse. Failed states/snapshots remain preserved.

No controlled computational speedup is established: corrected target and saved input differ from historical484, and host contention differs from441. Historical484 had86splits/389.675s, so throughput improved observationally, not an isolated algorithmic gain. Curvature propagation reuses differential values already computed by mapped projection/association; no added closest-point search, and normalization still reports40506geometry queries. Final accepted curved-BL/MPI/transfer/CFD/restart cost remains unknown. No changing-count or pre-BL q/J progress claim.

Post-run mathematical self-check proves a joint-envelope gap in the independent principal-cap extension (R/joint_curvature492_debt.json). No second native run/build followed; individual-axis and reload evidence does not establish mixed-direction envelope correctness. Wider doubly-curved qualification and corrected target semantics remain required before another cycle.

Historical measurements below retain their original scope; currenthandoff owns state.
[Current handoff](../HANDOFF_Codex.md) owns source/build/handle state;
[stage contract](ADAPTATION_CONNECTED_PATCH_TRAJECTORY_20261113.md) owns acceptance/stalls.
R=`integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57`.


##486 data-only comparison and inspection export — complete

Same485build/target/profile/currentrootmove; three contexts26/23/20complete endpoint
unions, ALL24constructors.178.773souter/4954765geometrywork;1788pins/fiveactualidentities
verifiedterminal. IndividualsampledRSS1,324,937,216B is notwholejobpeak. Zero active
feasible/publication; outputOwned ANDparameters EXACT485input. Tippositivecollapse
6→4geometryscreens but upperexcess+4.50%; free-sidecollapse7→6 but excess+141%.
Both geometry-admission refusals, not proved physical violations. Cleancontrolprivate
feasible. Nominatedreverse rootedge never generated; no operator-inability conclusion.
No comparable walltime speedup claimed across different cavity nominations. Pertrial
CPU/wall/work retained in actual_bl_cavity_planning.jsonl; no totalwait attribution.
R/reverse_surface486_assessment.json owns coverage/inputidentity checks.

Requestedinspection export uses no native target queries/build: wing19727points/
39243triangles, allboundaries24700/49396; allVTUarrays roundtrip checked. Sensor tensor
only, not fullcomposedtarget; no fabricated globalquality. R/inspection_surface485/.
Next487decision is exactdirected3candidate coverage; test-only buildPASS465.248s/2tasks/1529pins/10actualterminalidentities, CFDunchanged. Actual3candidate comparison TERMINAL173.451s (casecurved487_directed_surface_corrections_serial_20261113T131300_3203305),1794pins/fiveactualidentities verified.2067261geometrywork; zeroactivefeasible/publication; Owned/paramsEXACT485input. Rootconstructor exactpositivity fails266950; tipgeometryadmissionfails; cleancontrolfeasible. Trialwork/wall149829/1.582763s,692/.042882s,154428/.606005s. GNUtime164.88user+1.02system/166.22wall; outerwrapper173.451. Restoration/halo/capture remainder notsplit, no waitclaim or speedup. IndividualRSS1,404,796,928B notwholepeak. Build488PASS329.814s/2tasks/1530pins/10actualidentities, CFDunchanged; actual488TERMINAL183.618s/1799pins/fiveactualidentities.2513378geometrywork; roothelper63009work/1step/.012637s, no growth20→20; positivefinalReconnectCollapse20→21 takes385264work/1.621721s includingmeasurements/admission. q20→18,J19→16,geometry7→6 butexcess+57.793%refuses, nopublication/Ownedparamsunchanged. Tip149829work/1.580353s,control154428/.570115s. Finalcalls3/internaltotalupper9of24. GNUtime173.50user+1.48system/176.31wall versus183.618outer; attributionremainderunsplit. IndividualRSS1,375,707,136B notwholepeak. No timinggain/MPIwaitclaim; no ownedheavyjob.

##485 phase-faithful residual candidate comparison — complete, no netfailureclosure

Same484output303823tets/61550nodes/fullparams/currenttransport and441target/stageh.
Only diagnosticbinding changed: nonfixturecount, activeGeometryRepaircollapse versus
stricteligibleCoarsencontrol, publication/admission distinguished; no productionchange.
24slots across33/10/20currentstars; guard/admission/memory/phase reviewedbeforecompile.
Launch47.616GBavailable/load4.70/2.42/1.99,nice19/j3/libs1. Laterhostload rose~9.8 with
availableRAM~42GB; no walltimecomparison/sourceedit whilebuildlive. BuildPASS484.384s/2tasks/1528pins/10actualterminalidentities, cleanNinja/bothbinaries
verified; CFDhashUNCHANGED484, onlytestbinarychanged. Actualmatrix TERMINAL211.218s/24constructors/all3contexts,1782pins/5actualidentities
verifiedterminal.4419766geometrywork;4activefeasiblemoves, root6→6pubexcess−8.9243%
BUTgeometrybad4→4,q6→6,J5→5;66cellhalo unchangedcounts16geometry/52q/49J. No netclosure
or timinggain. SampleindividualRSS1,319,981,056B notwholepeak. Casepertrialwork/CPU/wall
retained.485output303823tets/61550nodes,67retired64065077new, allothersensorsunchanged.
486data-only/SAMEbuild follows evidence ofwrong collapse direction: constrainedroot→
offcarrier refused, reverse-side capability untested. Newcontexts26/23/20starunions,
preserve rootmove;24slots/300geometry/600outer/12GiB unchanged. No source/build/norm/
sensor/constraint changes; no timing comparison acrossdifferentnominatedcavities.

##484 connected required-demand discovery — physical edits, incomplete closure

483monolithic census did notenableconstruction. Revisedinitialentry repeats existing
16-row batches onlyuntil globalrequired deficit or completecursor, then existing
handoff/refill/completefinalreadiness. No newstate/config/scheduler/gate/budget.
Same303606tets/61464nodes;483outputOwned+params EXACTinput, fulltarget/stage unchanged.
BuildPASS85.661s/5tasks/1527pins/18actualterminalidentities, cleanNinja/bothbinaries
verified. Launch47.984GBavailable/load2.84/3.56/4.57,nice19/j3/libs1. Focusedserial
PASS7.616s/14cases/2621assertions/1732pins/5actualterminalidentities.
Actualsame303606inputserial TERMINAL511.504souter/389.675sAPI/388.880nativeexit
vs388.8safe-pointclock,1785pins/5actualidentities verified. Requiredhandoff42.213s/
6384of39071wallrows then86splitpubs/834kernelwork, nooptionalcollapse. Output303823tets/
61550nodes,86newpoints, physicalfaces172removed/344new, allsurviving303389cellrows
byte-identical; no survivingnodalcoord/tensorchange.24370/39243wallmeasured, no readiness
or wholefieldbad-removalrate, q/J/heightsunknown. No surface_repair_entry.
Geometry33350938work; upper5984queries/31750741work/219.053s; guidance203.630s overlaps.
Nestedfacet preparation151.745s, scope9.916s, traversal57.054s: not additive toupper.
Facet3577misses/28131hits,3577retainedentries; scope1690misses/1167hits; prepared
1,988,502,144Bof3,204,054,800B,0evictions. Exactunionmemo3202hits/2782misses;
missesalone cannot distinguish nearbypositions/new queries/previouslyevicted identical
queries (16437memo evictions). Validupper>tau4933,0unionexceptions; notresourcefailure.
No new profiler campaign or cache mechanism selected from these counters alone.
CPU388.425s; accountedpeak9,937,462,744B/sampleindividualRSS3,195,957,248B, notwholepeak.
Serial/MPI mechanism qualification: MPI6ALL14cases perrankPASS4.666s,1732pins verified;
2sampledactualidentities terminal, fastworkers notcaptured forRSS/CPU, sixworker summaries
and normalMPIexit0. No worker-resource or speedupclaim. Reuses prior unaffectedgeometry
checks; not dedicatedfullBLMPIqualification. R/surface_discovery484_outcome.json.
Relative to483sameinput: moves work frommonolithic measurement to86real edits, but
DEFERSpartofcensus. Lowergeometrywork is notprovedtotalworksaving; no finalaccepted
adaptation timingestablished. Nexttarget: useful surface repair/certification power,
notanother blindsplit/censusretry.
Physical construction demonstrated; netclosure and complete-workflow speedup unestablished.
Decisionandcriteria in
ADAPTATION_SURFACE_DISCOVERY_484_20261113.md; R/surface_discovery484_fidelity.json.

##483 connected requested-wall census decision — measurement bound, no construction

Reuse current482valid303606tets/61464nodes, SAME441target/authority/stageh6.4e-5.
Only seed predicate enables existing full entry measurement for empty-composition
surface preparation; existing16cell imports/admission/deadlines retained. Composed
volume remains incremental; no operator/config/gate/budget change. Need complete wall
coverage ANDuseful required geometry/tangential progress, not merely measurement.
Build PASS105.973s/5tasks/1526pins/18terminalactualidentities; cleanNinja/bothbinaries
verified. Launch49.983GBavailable/load2.97/3.82/6.52,nice19/j3/libs1. Focusedserial
PASS9.361s/13cases/2611assertions,1731pins/5terminalactualidentities. Actual483serial
TERMINAL from progressed482state; all1782pins/5actual identities verified.
Outer522.326s/API397.916s/nativeexit397.165s vs388.8s clock; full entryseeding
36930/39071wall rows,0work/commits/trials. Input/outputOwned+params byte-identical.
68399194geometrywork;6786upperqueries203.070s/67492516work,0unionexceptions.
5624upper_refusals is VALIDupper>tau, notresourceexception/physicalviolationproof.
Nestedfacet56.830s/scope17.892s/traversal127.765s; do notsumoverlap. CPU396.501s,
maxaccounted8,835,972,848B/sampleindividualRSS2,563,235,840B, notwholepeak.
2794geometryscreens/30sizebad in known subset;2141wallunknown, q/J/heights unknown.
No readiness, no speedup/usefulconstruction claim; monolithic entry path not practical.
Nextdecision: yield discovery to existing requiredhandoff oncefirstdeficit known,
retain censuscursor and complete finalcoverage requirement. No newbaseline/profiler.
R/surface_census483_fidelity.json; revised decision executed as484above.
No timing/work improvement or readiness established; current input differs from482entry.

##482 connected production-stage continuation — serial complete, MPI timeout

New shared bound reuses already computed point-distance upper plus outward physical
childdiameter for magnitude physical-source only. Original failed256MiBcheck unchanged.
New binding exercises public PrepareSurface from current304585tets/61840nodes with
transported metrics/parameters and SAME441policy/authority/stageheight. No upstream
CFD/geometry/metric recomputation. Actual driver wallh/growth/thickness forwarded;
old fixture omitted region controls and reset input, so its timings are NOTa matching
current-state baseline. Existing388.8s/233220orlower/12GiB, parent5400s/outer600s.
Stage timers include safe-point return/capture; record overruns and attribution gaps.
CPU includes MPI polling; tracked collective time is not total wait.

Build482PASS371.770s/5tasks, nice19/j3/libs1; launch50.178GBavailable/load1.33/1.41/2.18.
All1525pins/18actual identities verified, cleanNinja. Focused53cases/5716assertions
PASS79.719s/1730pins/5terminal identities. Same256MiBbodycheck unchanged; magnitude
multi-querycase14.448svs48189.860sFAIL. No query-isolated orM6walltimegain claim:
setup/contention and case scope differ. Actual serial stage is terminal; work savings,
netbadcounts/readiness and MPIqualification remain unestablished. FullTarget files
all6verified SAME47,601,773Bauthority; sourceinput shared coords/tensors consistent.
R/surface_stage482_fidelity.json and saved_production_surface482_inputs.json.

Serial actual production stage:518.229s outer,389.952s APIreturn,388.895s nativeexit
(388.8s clock; safe-point/return/capture overruns explicit),369.814s processCPU.
377commits(376collapses/1split),49913work,17,962,582geometrywork;
303606positive tets/61464nodes. Only7448/39071requiredwall rows measured: no net
whole-surface geometry/q/J closure rate or directional conformity established.
Existing collapse-correction timer170.313s/4661constructed-support-corrections/18281added-support-cells/35353work is a major
measured cost (~44%of APIwall). The4661counter is successful support correction
construction, not all timer invocations; totalcallcount is not isolated. Nested upper-query15.645s/3067calls/7130550work,
scope1.354s, guidance13.620s, update8.539s overlap; DO NOTadd them.
Tracked collective .896s plus election .194s are call timers, not totalMPIwait.
Maximum accounted workbytes10,077,652,824; sampled individual RSS2,177,744,896B,
not summed-job peak. No speedup claim or comparison to resetting old fixture.
All1781pins/5actual handles verified. R/saved_production_surface482_serial_assessment.json.
MPI6 same-input attempt TERMINAL124/600souter (608.145s wrapper), all1781pins and
10actual owned handles verified. Last common window1856/native306.324s:314commits,
303786observedcells,3437/39194wall measured, initiallyemptyrank5 aligned. No exit
capture or qualified MPIcheckpoint; timeoutSIGTERM is not a failed geometry invariant.
Max sampled process-tree RSS4,044,648,448B (sampled, not exact peak); rank CPU ticks
and partial per-rank windows retained in R/saved_production_surface482_mpi6_timeout.json.
Pre-census time lacks target-restore versus engine-setup attribution. No additive timer,
CPU-usefulness or speedup claim. No upstream CFD/target solve repeated.

##Older qualification context (historical, not current source/status)

Build476642.982s under contention; current-input trajectory228.411s/609828assertions,
legacy regression264.200s/610217assertions, both terminal/pins/actualhandles verified.
That trajectory had5pubs/24calls, no readiness. Hostlibc changed5pinnedlibraries;
historical manifests preserved, runtime_20261113_474explicitly bound. No walltime
comparison across runtime/contention changes. Build473305.914s; focused62.658s/
52cases/5688assertions; MPI185.914s/41cases everyrank; source35e173b043 pushed.
Its surface integration was NOTREADY; these are retained historical qualifications,
not a claim that current484source/CFD equals473or476.

##481 active connected correction — unqualified

Build481PASS917.563s,47Ninja tasks, nice19/j3/libs1; launch52.335GBavailable,
load12.47/10.39/7.13. All165actual identities terminal, source/binary pins and clean
Ninja verified. Focusedserial FAIL151.562s:52/53cases,5715/5716assertionspass; new magnitude
separate-body case89.860s fails256MiBstorage. No incorrect acceptance observed.
Actual fixedM6 comparison PASS183.704s/1773pins/5terminal identities.24calls across
all3contexts;9active candidates admitted, one MoveVertex published15→15cells. Geometry
excess−29.0024%BUTbad6→7,q/J15→15each; strictheightFALSE.5399586geometrywork
versus4782261666, no efficiency or netclosure gain. First connected entry FAIL157.239s/1775pins before anyconstructor/work: stale retired
vertex descriptor, NOTproduction failure; mesh/params unchanged. Corrected continuation PASS276.745s/1777pins/5terminal identities.24splitcalls/24pubs,
R4nested114.166740wall/111.374853CPU/3187979geometrywork; R5.702123wall/.701898CPU/
143855work,0calls. Total3331834work; retain nested timers separately. Geometrybad
localdelta+4,q/J+64each despite~89%excess decline. Scope27→121includes30old additions;
rawgeometry10→31 is not churn. Shortplanning edges<.5grow2/23→72/128. No geometry
closure/firstrow/heightcoverage or useful-progress/s improvement established;
no timing, work-saving or useful-construction improvement claimed. Exact sourcepins
and CPU/RSS samples captured by existing build helper. Preserve frozen sources.
Shared fixed magnitude-query purpose replaces473's2tauheuristic, keeping physicaltau,
ordinary classification, final bidirectional certificates and every budget/gate.
Need common old/fresh complete-patch results and connected useful progress;480's
asymmetric counterfactual alone is insufficient. Source review and test scope in
R/geometry_magnitude481_fidelity.json. Reuse current476coherentstate/441target/height.

##478–480 completed construction comparison and certification decision

Reuses476coherent304521tet state and SAME441target/profile/stageheight. Prepared
reference embedded in441checkpoint is extracted, then native decoding must check
exact authority agreement. No CFD geometry/mobility/metric construction repeated.
Three contexts each8distinct slots; total24/300s/600s/12GiB unchanged. Input endpoint
starunions27/10/20cells. 478buildPASS355.909s; actualcomparison182.460s completes24slots before diagnostic
postpublication staleOLDview failure. All3contextscovered; noactivegeometry-admitted
replacement; onlycontrolcollapse10→8published.304511untouched cells bit-identical.
479reuses that output for proof only,0constructors/0repeatedcomparisontrials. No speedup claim.
479build357.852s; zero-constructor proof192.915s/1774pins, all5actual handles terminal.
The already published control is semantically rechecked; no repeated trials, no active
geometry closure. 480exact-query wrapper47.552s/1731pins, all5actual handles terminal;
nested query.029949181s/1557work, traversal.000840165s/395work. Do not add these timers.
Same48support/child coordinates: upper.004238912→.000353533 at decision ceiling
.001207578, physical gate1e-4 unchanged. Complete fresh counterfactual excess
9.45926e-8 vs preserved old1.25704e-6; BOTHsides under a common tighter policy remain
untested. No speedup, accepted mesh, net geometry retirement or MPI capability claim.
478trial sums: R4 5.123800s/450778geometrywork;R5 2.348240s/992908;control
2.182837s/275065. Overall2,261,666geometrywork includes observation/publication setup;
these are not additive exclusive phase totals. SurfacePlanning lengths are endpoint/
strip guidance, not full composed-edge integration. Current measured trajectory still
does not reach tangential/firstrow readiness. See R/geometry_progress480_assessment.json.
The already-frozen477trace completed253.679swrapper with SAME24decisions/geometrywork
and bit-identical workingOwned/parameters as476.1134queries=104misses/1030hits.
19refusals repeat FOUR unchanged split candidates. Trace overhead is not a baseline.
Upper/lower query gaps leave relative geometry regression unresolved.

##473 active cycle — comparable fitting bounds

Parent-face replay54.988s wrapper, four original faces through production guidance,
exact prescribed input bindings validated; original complete two-parent scores agree
up to native longdouble versus Python float summation's last bit. Cold/warm/uncached
primitive results agree. Five actual host identities terminal before continuing.

Eight MATCHED old/fresh same-support certificate queries at2e-4 took95.376s wrapper,
including repeated process/authority startup. Each used existing200000work/8GiB cap,
shared300s;1725unique pins and33actual identities verified terminal. Geometry
acceptance remained1e-4. Old direct correspondence bounds remain tighter than the
supplemental query bounds; two candidate cross-scope bounds tighten substantially.
These are certificate results, not native recomputed complete production merit,
trajectory improvement or a speed benchmark. Native complete-candidate and
regression checks subsequently passed in the scopes below. No net bad-cell removal/s
claim is possible from the incomplete baseline census.

Build473 freezes one production and three affected test/fixture files. Its purpose
is safer/more comparable progress assessment, not an established timing improvement.
Extra certificate work must count against the SAME limits; tighter upper bounds alone
are not end-to-end success. No CFD/target recalculation, new baseline/perf/GDB or
changed construction/height policy. Build PASS305.914s, focused52cases/5688assertions PASS62.658s. Current M6preflight
PASS148.615s:4new residualprivate-feasible candidates, geometrybad2→2 and q/J2→4or8.
Geometrywork484520→1015819 (includes changed mappedcontrol and search/cache effects).
Per-candidate R4split19862→35154work, R5split70009→74752; usefulclosure UNPROVEN.
The complete saved451transaction regression PASS247.696swrapper:24calls/22pubs,
SAME36→110observation,geometry16→24/localdelta+2,qJ+63/+63 andfirstrowunreached.
Trajectory72.709656wall/72.696812CPU/1650973work, vs47074.886533/74.866628/1590930.
No timinggain from these fewseconds; work is up3.77% and mesh progress unchanged.
MPI41cases/everyrank PASS185.914s;3642–124194assertions/rank. Actual fullsurface
integration TERMINAL497.751swrapper/389.166snative,1743pins/10actualidentities.
Requested-wall census100%(39760/39760), vs47077.95%(30500/39128).481commits/4804work,
geometrywork51.310Mvs30.089M. No speedup or rawbad-count retirement/churn comparison:
mesh and coverage differ. Geometry-screen failures3102,sizebad34; no geometry closure,
tangential readiness or firstrow. q/J/heights are unmeasured globally.
Rank5 guidance rejection481/622 vs1124/1157; this is improved admission yield, not
bad-cell retirement. Upper-query seconds77.344 include scope19.276/facet17.879/
traversal39.652; these timers overlap guidance62.014 and other wrappers. Do notsum.
Rank4 upper80.284 includes scope22.279/facet21.008/traversal36.382;470rank4 exitcounters
are unavailable due interleaving. Newrank1 exitcounters also interleaved/discarded.
R4/R5 hold84.3%of measured remaininggeometry-screen failures; R2holds15.7%.
CPU includes polling; election/join is not totalMPIwait. SampledtreeRSS4.642GB/
individual1.006GB are not peaks. Next investigate actual coupled geometry-closure
yield on the COMPLETEcurrent wall field, not a speculative timing tweak.

##476 complete current-input trajectory — contact unblocked, readiness stalled

Build642.982s under hostload~18–20; no compiler-speed comparison. ProductionCFD SHA
unchanged. Current trajectory228.411swrapper/1783pins/all5actualterminal handles.
R4:27.276542wall/27.100779CPU/933080geometrywork,24constructors/5pubs; R5measurement
.608298wall/.608067CPU/49678work,0constructors because shared24exhausted. Contact
passes24/24 after persistent map accounting correction. Collision admission peak
9,614,873,560B<12GiB; each actual map estimate136,419,584B, retained3,829,441,888B,
held3,965,861,472B; capture reserve134,283,264B. This is reduced conservative
reservation, NOT a demonstrated allocated-memory reduction or speedup.
Coherent working mesh304521tets; original304508rows unchanged. R4scope17→38(+8old),
geometry10→11/localdelta−4,q/Jlocaldelta+13each. Below-.5edges0/19→10/44; directional
need unresolved. No whole-field retirement/s, strictsurface/firstrow/BL acceptance.
19guidance-descent refusals; no demonstrated physical violation from upper bounds.
Trajectory MUST be reconsidered before another variant/fullretry; downstreamunreached.
R/connected_trajectory476_outcome.json preserves the complete bounded outcome.
Legacy regression PASS264.200swrapper/1782pins/all5actualterminal; exact16step replay,
24calls/22pubs, same36→110scope/localgeometry+2/qJ+63each,firstrowUNREACHED.
78.018044wall/77.896780CPU/1663296geometrywork. Canonical exact checks pass; no new
MPI/BLcapability or speedup from this historical regression.

##474 current-input trajectory — stalled, no mesh progress

Same saved473mesh/parameters,441target and physical stageheight. No legacy451precursor.
191.814s wrapper includes authority/target reconstruction; current R4trajectory7.982927s
wall/7.980734CPU/643727geometrywork and R5trajectory5.990949s/5.989344CPU/449132work.
ONEshared24limit:13+10constructors,23constructed,0published,1callunused. Geometrybad
10of17and6of10observed cells unchanged; q/J17/17and10/9unchanged; planningmax1.23655
and.91876. Whole-field churn and finalgeometry/height/shape are NOT measured here.
All304508original records byte-identical; last coherent private mesh/parameter state
saved. Control6070has zero native guidanceexcess, not a firstrow certificate.
Four candidates lower complete-patch excess, but all23collision protocol calls fail;
reason text was overwritten by later height checks. No physical collision/height
obstruction conclusion.475separates these reasons and adds missing current-input
production GeometryRefine progress admission. Legacy replay remains a regression,
not proof of identical production admission. No production source/operator change.
FirstrowUNREACHED; this is a stalled geometry prefix, not successful stage output.

## Latest bounded diagnosis (not a performance baseline)

472test-only build297.837s, current-residual replay147.641s wrapper/608081assertions/
1771verified pins, original303757Owned records unchanged.24high-level constructors
share existing work/time/memory bounds; one clean-control collapse private-feasible,
no residual publication. Same replay with EXISTING query trace147.639s; all24
nontiming decisions/measurements exactly match. Trace is diagnostic overhead, not
another baseline or a speed comparison. Per-query preparation and traversal timers
are nested; do not add them to wrapper time.

Eight exact child-face query replays total95.479s wrapper, including repeated authority
load/test process startup. Native queries .012–.341s each. Strict replay bounds match
captured production queries exactly; one derived certificate ceiling supplies tighter
valid bounds for each failed child. Complete-patch geometry upper-bound merit changes;
no construction trajectory or accepted mesh was accelerated. Traversal work per query
is preserved in residual472_query_replay_completed.json. Fewer work units on some
queries do not establish a speedup: their stopping purposes differ. Extra refinement
can also cost more work. No new perf/GDB campaign or raised resource bound.

Geometry/tangential closure FAILED and firstrow UNREACHED in the already-tested470
connected trajectory. Do not report time-to-ready or bad-cell removal/s for a stage
that never reached readiness. Next correction must compare complete old/fresh merit
and repeat the whole connected trajectory, not optimize an isolated query count.

## Current per-stage status

| Stage | Latest measured time/work | Useful output / status |
|---|---|---|
| Saved CFD and geometry |492 reused the ramp5 saved CFD seed, all6targets contain the same immutable authority; no flow advance. | Historical473 load45.271s/import.684s are earlier setup measurements. Euler293 preservation evidence remains unchanged. |
| Composed target/normalization |492 correction focused coverage complete; new6rank producer523.101s and reload364.939s complete/fidelity qualified; saved CFD reused, no flow advance.492 seed complexity492586.451±empirical49430.288,tangent.28717458875; nominal500k. | Complete target rebuilt/reload-qualified before stage3; evolved-mesh complexity unmeasured. |
| Coupled surface preparation |492 serial389.573s native/566.441s outer;305splits/1.277s per split,1014guidance evaluations/705refusals,73841533geometrywork. | NOT READY;31308/39853wall rows measured. Saved61855nodes/304593positive tets plus current parameters/transport/full target.36/65nose splits spanwise rejects size-only sufficiency; fixed geometry bound comparison unresolved. |
| Directions / firstrow | Actual connected trajectory does not reach readiness; no credible fullstage output yet. | Local strict/provisional checks pass; do not substitute them for physical height/alignment/coverage on generated M6. |
| Successive growth | Not reached by current credible stage sequence. | Actual progression, coverage, collisions and preservation remain unproven. |
| Outer transition / strict closure | Not reached. | All finalgeometry/q/J/size/height gates remain mandatory. |
| RANS transfer / continuedCFD / second adaptation / diskrestart | Not reached. | Euler293 historical full workflow completed; RANS obligations still open. |

470qualification costs, separate from stage runtime: build580.205s (header-restoration
rebuild), focused21cases/4077assertions7.713swrapper; MPI32cases/everyrank155.969s.
Saved actual cavity replay251.852swrapper, nested trajectory74.886533wall/74.866628CPU/
1590930geometrywork.24calls/22commits; no surface/firstrow closure. Do not add nested
trajectory/setup/geometry/MPI timers to obtain a new total.

470surface native seed wrappers~90.5s/rank, reconstruction wrappers~164s/rank include
synchronization; rank4/5metric wrappers30.822/28.026s. Rank5guidance45.740s, upper-query
48.476s, scopeprep15.038s, facetprep13.877s, traversal19.073s overlap. Directoryelection
rank0~339.328s/rank5~192.886s includes wait; trackedcollective counters~.8–.9s do not
cover totalMPIwait. Interleaved exit lines prevent safe attribution on several ranks.
No exclusive useful-work/wait decomposition or totalMPIwait claim. Sampled treeRSS
4.432GB/individual.925GB are not whole-job peaks. Full wrapper minus native stage
~109.779s includes setup/hash/load/cleanup; it is not one separately timed operation.

## Evidence-backed efficiency changes and limits

| Change | Demonstrated computational effect | Limits |
|---|---|---|
|393 immutable region invariants +394 existing interior KKT stop|Original difficult edge now converges in147.517s/6375evaluations, where393exhausted its300s atlas deadline after16831successfulsamples. Refinement samples12960→2190.|Same seed/target policy/constraints/limits; numerical witness/cut trajectory changes. No accepted-mesh or workflow timing claim. More expensive region cache records remain bounded.|
|329 bounded optional cubic-cache maintenance|At most64optional cache work units per closest query, preserving original certification cap. Previously captured328query now completes in5791units;325control1314units. Both retain original2e-12query error and16384cap.|Primitive work/correctness gain; not a full-target timing comparison. See [complexity evidence](ADAPTATION_CURVED_BL_COMPLEXITY_20261110.md).|
|360–362 unique-node surface guidance and incremental seeding|Cached measurement coverage17540→49346cells(2.81x) within matching391.6s window; enabled14commits instead of none.|Connected changes, so gains are not apportioned between them. Readiness still failed; no final q/J improvement claimed.|
|364 existing-batch planning reuse|Versus362:5.13%more seeded cells,5.16%more cached cells,4.77%less seed wall time; requests203168→181894(−10.47%), edge evaluations296298→284869(−3.86%).|Full metric work/target IDENTICAL; surface trajectory differs. Modest wall differences remain contention-sensitive. Surface readiness still failed.|
|364 bounded matching patch controls|Root20-cell seed0.55455→0.37551s; smooth14-cell0.30381→0.11588s; exact cached/single-cell edges and flags agree.|Controls, not global speedup. Related failed363fixture and source are preserved; compare engine seeding, not differently grouped direct calls. See `R/seed364_assessment.json`.|


451scoped position-only thin-strip reuse remains qualified:39,140actual pairs,
bit-identical ordered tensors/normals/rules,10,880,920derived avoided predicates;
paired local guidance3.70–5.79x (warm-order limits). Full451vs449 at389s measured
wall coverage13779vs5890, but neither stage completed. No accepted-mesh speedup.

470is a phase-consistency capability correction, not a demonstrated speed optimization.
It admits one actual previously blocked3→10replacement with complete guards, local
geometrybad3→3/excess~5%lower but q/J3→10 and heightdebt. Same-limit surface coverage
30500vs45113779(2.21x), commits164vs107; partialknowngeometry1458vs486 and measured
sets/trajectories differ. No like-for-like closure/churn attribution from these raw
counts. Fullstage CPU2296.593vs2284.099s and wall389.138vs389.125s are budget-limited,
not a measured timing gain. Intervening production changes/source pins are recorded;
no sole-function attribution for the fullstage coverage increase.

473makes four actual previously refused private replacements admissible through
valid tighter geometry bounds; it is not a computational-speed optimization. The
same-budget fullstage completes requested-wall measurement100%vs47077.95%, with
more admissions, but geometrywork is70.5%higher. No accepted-mesh timing, netgeometry
retirement or q/J closure improvement is established. Keep those claims separate.

Authoritative latest evidence: R/surface_stage473_assessment.json,
R/surface_phase473_outcome.json and R/surface_phase473_qualification.json.
The next demonstrated issue is incomplete geometry-preserving surface construction,
especially remaining rank4/5 refusals; NOT proven shape-repair weakness (q/J unmeasured).

Detailed earlier phase timings, improvements, failed hypotheses, source receipts and
comparison/maintenance rules are preserved in the
[historical timing ledger](ADAPTATION_TIMINGS_HISTORY_THROUGH_473_20261113.md).
Old RUNNING labels there do not describe current workload state.

##489 face-admission attribution and requested density view — pendingnativequalification

Offline1134saved477queries matchedONEoldrootface/NOcurrentfreshfaces. Allchangedfaces
areWing/noaffine; root2unchangedfacescyclicallyrotated. No actualorderartifact yetproved.
Test-onlydeferred3context faceprobe/math/scope/memory reviewed. Build489failed61.791s
privateCurvedBoundsaccess,1532pins/9actualterminalidentities. No nativecase ran. Exact
failedsources preserved; retry490usespublicErrorBound foranchorrealizationuncertainty,
samehypothesis/limits. Currentbuild490LIVE/FROZEN,exec39603, no secondheavyjob.
FocusedMagnitudeInterval test plus actualsame-target comparison pending.

Userfluidrhoexport completed via savedseed parametricboundary sampling, no native/CFD
run.24700points(dim0/1/2=24101/121/478),23roundoffweightnormalizations;24479original
referencevertexcoords exactlymatchrestart. Allrho finitepositive, allVTUexistingarrays/
geometry readbackunchanged. Visualizationonly, no conservativetransfer claim; rawunits.
Exportwalltime notseparatelyrecorded, no efficiencyclaim.

Build490PASS367.858s, sourcepins1533/10actualterminalidentities; focusedflatfixture
refused zerodeclaration beforequery4.382souter, notintervalfailure. Fixedfixture491
compiled/linked butwrapper143beforefinalreceipt. Entireownedsessionterminal/pins1534
verified; normalno-workNinja completion0. .025033sONLYcompletioncheck, originalcompile
wallUNKNOWN. Focused491PASS1case/22assertions4.956souter/.001sCatch. Actualexperiment489
underbuild491 nowLIVE/FROZEN,exec99533; node/target/geometry/height/budgets unchanged.

2026-11-16 night update: N9section6.6 build529100.145415s/6actions; corrected G3 fixture546.644725s incl saved-state load +30s observer +388.8s wall-stage budget,457accepted splits; G2samejob751.169940s until planned extra construction boundary /759.371902s sealed, NOT collapse-only. Sampled serial GNUtimepeak3,339,386,880B is not a sum of controller peaks. A1launcher53010.138423s failed before compilation (Ninja PATH setup); compile53140.163326s failed missing defining header, generated buildgraph refreshed. Neither establishes law/census speed or an efficiency gain. Corrected build532 in progress with4workers,nice19; stage census seconds remain pending. All rawattempts/corrections in R/night_20261115/N8/A1.

2026-11-16 A1completefailure: build532470.250586s/50actions,pins1565unchanged; lawunit4.526925s/10assertions; firstEuler293measurement344.990330s,82,559edges/7,521needunchangedbutCSVbitidentityFAILED. One<1minreadonlydiagnosispoints to strictlibraryvsoldfastmath arithmeticcontext; reverted03fffc52e8, no furtherA1checks orfullrun. A2/A3+N12connectedbuild533PASSED490.230314s/52actions,pins1575unchanged/141actualhostIDsterminal; Req/Censusouter4.541926/4.519411s,21assertionseach. M6bruntimeunqualifieduntilfixtureends. Noefficiencyimprovementclaim; newN12callclockscopeexcludesroundsetup/postprocessing andincludesnestedcallwait, nottotalengine/CPUtime.

2026-11-17 CUTB2: build55190.159432s, G1serial793.680386/MPI2 13.930448/MPI4 15.946141s; strictG2stop368.626787/seal376.929529s. Prefixsampled rankHWMsum7,895,732,224B (not full job peak). G1/G2rows identical; code movement establishes no computational improvement. Evidence N4/section6_3_after_N11/B2/acceptance_summary.json.
