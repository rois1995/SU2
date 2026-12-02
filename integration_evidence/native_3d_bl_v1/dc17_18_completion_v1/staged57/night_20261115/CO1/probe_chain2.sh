#!/bin/bash
# CO1 probe 2 (plane use): scratch counters build -> save driver -> restore sources -> clean rebuild (sha check) -> replay.
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
echo "scratch build $(date)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_scratch2.log 2>&1; rc=$?
echo "scratch rc=$rc"
if [ $rc = 0 ]; then cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co2; fi
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativeAffineReference.cpp Common/src/adaptation/CNativeAffineReference.cpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
echo "clean rebuild $(date)"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_restore2.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD
[ $rc = 0 ] || exit 1
rm -f /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co1
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1 && python3 -B run_replay.py C2 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co2 > launch_C2.log 2>&1
echo "replay done $(date)"
grep -h CO2_PROBE run_C2/rank_output/1/rank.*/stderr
