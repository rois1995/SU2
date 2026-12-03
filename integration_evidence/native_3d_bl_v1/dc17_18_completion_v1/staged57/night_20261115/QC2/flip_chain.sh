#!/bin/bash
# QC2 flip prototype: QC1 staged files + apply_combo.py (moves, probes, flips) -> build -> save -> restore -> verify ->
# replays F1 (flips + moves far-only) and F0 (flips only).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
N=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
Q=$N/QC2
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
FILES="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DShift.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
Common/src/adaptation/native_engine3d/NativeRemeshRun.inc UnitTests/Common/adaptation/CNativeLocalCore3DShift_tests.cpp
UnitTests/Common/adaptation/CNativeLocalCore3DPatch_tests.cpp"
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
for f in $FILES; do cp $N/QC1/staged_code/$(basename $f) $f; done
python3 $Q/apply_combo.py || { git checkout -- $FILES; exit 1; }
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $Q/build_flip.log 2>&1; rc=$?; echo "flip build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc2flip
git checkout -- $FILES
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $Q/build_restore_flip.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
[ "$t" = 56c10c40370fd420 ] && [ "$s" = 8dc7ea6be5c086bc ] && echo "build-695 shas verified" || { echo "SHA MISMATCH $t $s"; exit 1; }
[ $rc = 0 ] || { grep -m8 -A5 'error:' $Q/build_flip.log; exit 1; }
cd $Q
python3 -B run_replay.py F1 --no-perf --driver $D/test_driver_qc2flip --env SU2_NATIVE_QC2_MOVE=2 --env SU2_NATIVE_QC2_FLIP=1 > launch_F1.log 2>&1
echo "F1 $(cat run_F1/construction_result.json) $(sha256sum run_F1/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1-3 /proc/loadavg)"
