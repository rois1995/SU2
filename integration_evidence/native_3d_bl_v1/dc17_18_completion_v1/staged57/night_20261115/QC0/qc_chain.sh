#!/bin/bash
# QC0 prototype: scratch build -> save driver -> restore 4 sources -> clean rebuild (sha vs build 695) -> replays QC=0, QC=1.
set -u
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NINJA=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/tools/ninja
B=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114
export OMP_NUM_THREADS=1 TMPDIR=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_qc1.log 2>&1; rc=$?; echo "scratch rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc1
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/scratch_src/CNativeLocalCore3D.hpp Common/include/adaptation/CNativeLocalCore3D.hpp
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/scratch_src/CNativeLocalCore3DPass.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/scratch_src/NativeRemeshRun.inc Common/src/adaptation/native_engine3d/NativeRemeshRun.inc
cp /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/scratch_src/CNativeLocalCore3DPatch.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_restore_qc1.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD | cut -c1-16
[ $rc = 0 ] || { tail -30 /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0/build_qc1.log; exit 1; }
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC0
QC=0 python3 -B run_replay.py Q2 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc1 > launch_Q2.log 2>&1; echo "Q2 $(cat run_Q2/construction_result.json)"
QC=1 python3 -B run_replay.py Q3 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc1 > launch_Q3.log 2>&1; echo "Q3 $(cat run_Q3/construction_result.json)"
