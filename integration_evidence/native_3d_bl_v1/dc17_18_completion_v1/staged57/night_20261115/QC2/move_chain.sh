#!/bin/bash
# QC2 move prototype: apply -> build test_driver -> save -> restore -> clean rebuild (build-695 shas) -> replays M1, M2.
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
N=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC2
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
F=Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
python3 $N/apply_move.py || exit 1
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $N/build_move.log 2>&1; rc=$?; echo "move build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc2move
git checkout -- $F
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $N/build_restore2.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
[ "$t" = 56c10c40370fd420 ] && [ "$s" = 8dc7ea6be5c086bc ] && echo "build-695 shas verified" || { echo "SHA MISMATCH $t $s"; exit 1; }
[ $rc = 0 ] || { grep -m6 -A4 'error:' $N/build_move.log; exit 1; }
cd $N
for v in ${QC2_VARIANTS:-1 2}; do
  python3 -B run_replay.py M$v --no-perf --driver $D/test_driver_qc2move --env SU2_NATIVE_QC2_MOVE=$v > launch_M$v.log 2>&1
  echo "M$v $(cat run_M$v/construction_result.json) $(sha256sum run_M$v/frozen_geometry_accepted.su2 | cut -c1-12)"
done
