#!/bin/bash
# CO1 A/B 2: shortcut + forced inlining of the interval operations (cut2) vs shortcut alone (cut).
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_cut2.log 2>&1; rc=$?; echo "cut2 build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_cut2
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativePredicates3D.cpp Common/src/adaptation/CNativePredicates3D.cpp
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativeAffineReference.cpp Common/src/adaptation/CNativeAffineReference.cpp
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/scratch_src/CNativeAdjacent_internal.hpp Common/src/adaptation/CNativeAdjacent_internal.hpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1/build_restore5.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_cut2
[ $rc = 0 ] || exit 1
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CO1
for run in C2b:cut2 B2:cut C3b:cut2; do label=${run%%:*}; drv=${run##*:}; cat /proc/loadavg; python3 -B run_replay.py $label --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_$drv > launch_$label.log 2>&1; echo "$label $(cat run_$label/construction_result.json)"; done
sha256sum run_C2b/frozen_geometry_accepted.su2 run_B2/frozen_geometry_accepted.su2 run_C3b/frozen_geometry_accepted.su2
