#!/bin/bash
# CS1 split prototype: apply (QC3 probe + metric-midpoint split) -> build test_driver -> save -> restore -> rebuild (build-696 shas).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
N=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC3
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
FILES="Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp Common/src/adaptation/native_engine3d/EngineReports.cpp Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp"
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
python3 $N/../CS1/apply_split.py || { git checkout -- $FILES; exit 1; }
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $N/../CS1/build_split.log 2>&1; rc=$?; echo "probe build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_cs1split
git checkout -- $FILES
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $N/../CS1/build_restore.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
echo "restored test_driver $t SU2_CFD $s"
[ "$t" = 4dcdaa16efcab547 ] && [ "$s" = e542615cdf2cc230 ] && echo "build-696 shas verified" || { echo "SHA MISMATCH"; exit 1; }
[ $rc = 0 ] || exit 1
cd $N
for v in "SF1 ../FP0/cases/B/sensor.bin" "SC1 geo/sensor_cyl.bin"; do
  set -- $v
  nice -n 19 python3 -B run_replay.py $1 --no-perf --driver $D/test_driver_cs1split --sensor $2 > launch_$1.log 2>&1
  echo "$1 rc=$? $(cat run_$1/construction_result.json) $(sha256sum run_$1/frozen_geometry_accepted.su2 | cut -c1-12)"
  python3 -B ../QC2/compare_m.py run_$1
  nice -n 19 python3 -B where_bad.py run_$1 $2 | head -4
done
