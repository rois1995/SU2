#!/bin/bash
# QC2 combined prototype: QC1 staged files + apply_combo.py -> build test_driver -> save -> restore the tree -> clean
# rebuild (build-695 shas) -> QC1 focused tests on the scratch driver -> replays C0 (QC1 alone) and C1 (+ moves).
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
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $Q/build_combo.log 2>&1; rc=$?; echo "combo build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc2combo
git checkout -- $FILES
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $Q/build_restore3.log 2>&1; echo "restore rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
[ "$t" = 56c10c40370fd420 ] && [ "$s" = 8dc7ea6be5c086bc ] && echo "build-695 shas verified" || { echo "SHA MISMATCH $t $s"; exit 1; }
[ $rc = 0 ] || { grep -m8 -A5 'error:' $Q/build_combo.log; exit 1; }
cd $TMPDIR
for spec in "1 [NativeLocalPatch3D]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]" "2 [NativeLocalCore3DShift]"; do
  n=${spec%% *}; tag=${spec#* }
  if [ $n = 1 ]; then out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 $D/test_driver_qc2combo "$tag" 2>&1); rc=$?
  else out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 mpirun --bind-to none -n $n -x OMPI_MCA_osc -x TMPDIR $D/test_driver_qc2combo "$tag" 2>&1); rc=$?; fi
  echo "TEST n=$n $tag rc=$rc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'QC1_FIXTURE|FAILED|with expansion' | head -12
done
cd $Q
for v in 0 1; do
  python3 -B run_replay.py C$v --no-perf --driver $D/test_driver_qc2combo --env SU2_NATIVE_QC2_MOVE=$v > launch_C$v.log 2>&1
  echo "C$v $(cat run_C$v/construction_result.json) $(sha256sum run_C$v/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1-3 /proc/loadavg)"
done
