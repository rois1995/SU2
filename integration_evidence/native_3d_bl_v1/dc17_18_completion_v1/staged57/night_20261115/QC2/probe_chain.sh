#!/bin/bash
# QC2 probe: apply -> build test_driver -> save -> restore -> clean rebuild (build-695 shas) -> replay P1 (default config).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
N=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC2
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
python3 $N/apply_probe.py || exit 1
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $N/build_probe.log 2>&1; rc=$?; echo "probe build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc2probe
git checkout -- Common/src/adaptation/native_engine3d/EngineTrial.cpp
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $N/build_restore.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
echo "restored test_driver $t SU2_CFD $s"
[ "$t" = 56c10c40370fd420 ] && [ "$s" = 8dc7ea6be5c086bc ] && echo "build-695 shas verified" || { echo "SHA MISMATCH"; exit 1; }
[ $rc = 0 ] || exit 1
cd $N && python3 -B run_replay.py P1 --no-perf --driver $D/test_driver_qc2probe > launch_P1.log 2>&1
echo "P1 $(cat run_P1/construction_result.json) $(sha256sum run_P1/frozen_geometry_accepted.su2 | cut -c1-12)"
