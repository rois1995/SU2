#!/bin/bash
# QC0 prototype variant 4: apply edits -> build -> save driver -> restore -> clean rebuild (sha vs 695) -> replay QC=1 QCV=2.
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
python3 /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/apply_qc.py || exit 1
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_qc4.log 2>&1; rc=$?; echo "scratch rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc4
for f in include/adaptation/CNativeLocalCore3D.hpp src/adaptation/native_local/CNativeLocalCore3DPass.cpp src/adaptation/native_engine3d/NativeRemeshRun.inc src/adaptation/native_local/CNativeLocalCore3DPatch.cpp; do cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/scratch_src/$(basename $f) Common/$f; done
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_restore_qc4.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD | cut -c1-16
[ $rc = 0 ] || { grep -m5 error /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_qc4.log; exit 1; }
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0
QC=1 QCV=4 python3 -B run_replay.py Q6 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc4 > launch_Q6.log 2>&1; echo "Q6 $(cat run_Q6/construction_result.json)"
