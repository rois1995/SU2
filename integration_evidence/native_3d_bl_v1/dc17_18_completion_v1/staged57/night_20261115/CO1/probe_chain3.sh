#!/bin/bash
# CO1 probe 3 (exact-zero shortcut): scratch counters build -> save driver -> restore sources -> clean rebuild (sha check) -> replay.
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
echo "scratch build $(date)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_scratch3.log 2>&1; rc=$?
echo "scratch rc=$rc"
if [ $rc = 0 ]; then cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co3; fi
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativePredicates3D.cpp Common/src/adaptation/CNativePredicates3D.cpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
echo "clean rebuild $(date)"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_restore3.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD
[ $rc = 0 ] || exit 1
rm -f /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co2
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1 && python3 -B run_replay.py C3 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co3 > launch_C3.log 2>&1
echo "replay done $(date)"
grep -h CO3_PROBE run_C3/rank_output/1/rank.*/stderr
sha256sum run_C3/frozen_geometry_accepted.su2 run_C1/frozen_geometry_accepted.su2; cat run_C3/construction_result.json
