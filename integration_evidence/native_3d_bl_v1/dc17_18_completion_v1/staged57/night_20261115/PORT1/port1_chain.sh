#!/bin/bash
# PORT1 scratch prototype chain: clean check -> apply -> build test_driver (-j 3, nice 19) -> save the probe binary ->
# restore the sources -> clean check -> rebuild and verify the build-696 shas. Runs are launched by port1_run.sh.
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
N=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/PORT1
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
LADDER=Common/src/adaptation/native_local/CNativeLocalCore3DLadder.inc
FILES="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DMeasures.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DShift.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp Common/src/adaptation/native_engine3d/NativeRemeshRun.inc
Common/src/adaptation/native_engine3d/EngineReports.cpp"
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
cd $REPO
restore() { git checkout -- $FILES; [ -e $LADDER ] && rm $LADDER; true; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests && [ ! -e $LADDER ]; }
clean || { echo "tree not clean"; exit 1; }
python3 $N/apply_port1.py || { restore; exit 1; }
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $N/build_probe.log 2>&1; rc=$?; echo "probe build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_port1 && sha256sum $D/test_driver_port1 | cut -c1-16
restore
clean && echo "sources restored clean" || { echo "RESTORE FAILED"; exit 1; }
[ "${1:-}" = "--no-restore-build" ] && [ $rc != 0 ] && exit 1
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $N/build_restore.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
echo "restored test_driver $t SU2_CFD $s"
[ "$t" = 4dcdaa16efcab547 ] && [ "$s" = e542615cdf2cc230 ] && echo "build-696 shas verified" || { echo "SHA MISMATCH"; exit 1; }
[ $rc = 0 ] || exit 1
