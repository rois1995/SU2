#!/bin/bash
# CO1 probe chain: scratch counters build -> save driver -> restore sources -> clean rebuild (sha check) -> probe replay.
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
echo "scratch build $(date)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_scratch.log 2>&1; rc=$?
echo "scratch rc=$rc"
if [ $rc = 0 ]; then cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co1; fi
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativeBoundaryParameters3D.cpp Common/src/adaptation/CNativeBoundaryParameters3D.cpp
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativeLocalSurfaceGeometry3D.cpp Common/src/adaptation/native_local/CNativeLocalSurfaceGeometry3D.cpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
echo "clean rebuild $(date)"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_restore.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD
[ $rc = 0 ] || exit 1
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1 && python3 -B run_replay.py C1 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co1 > launch_C1.log 2>&1
echo "replay done $(date)"
grep -h CO1_PROBE_EFE run_C1/rank_output/1/rank.*/stderr
