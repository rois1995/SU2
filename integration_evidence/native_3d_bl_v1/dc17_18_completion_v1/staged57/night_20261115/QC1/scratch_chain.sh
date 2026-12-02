#!/bin/bash
# QC1 section 7(b): build the staged code as a scratch driver, restore the clean tree (build-695 shas verified), run the
# focused tests on the scratch driver, then two frozen G5 event-1 replays (QS1, QS2) with it.
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
QC1=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC1
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || { echo "tree not clean"; exit 1; }
FILES="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DShift.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
Common/src/adaptation/native_engine3d/NativeRemeshRun.inc UnitTests/Common/adaptation/CNativeLocalCore3DShift_tests.cpp
UnitTests/Common/adaptation/CNativeLocalCore3DPatch_tests.cpp"
for f in $FILES; do cp $QC1/staged_code/$(basename $f) $f; done
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $QC1/scratch_build.log 2>&1; rc=$?; echo "scratch build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc1s && sha256sum $D/test_driver_qc1s | cut -c1-16
git checkout -- $FILES
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $QC1/scratch_restore.log 2>&1; echo "restore rc=$?"
sha256sum $B/UnitTests/test_driver $B/SU2_CFD/src/SU2_CFD | cut -c1-16
[ $rc = 0 ] || { grep -m8 -B2 -A6 'error' $QC1/scratch_build.log; exit 1; }
cd $TMPDIR
for spec in "1 [NativeLocalPatch3D]" "2 [NativeLocalPatch3DMPI]" "2 [NativeLocalCore3DShift]" "4 [NativeLocalCore3DShift]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]"; do
  n=${spec%% *}; tag=${spec#* }
  if [ $n = 1 ]; then out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 $D/test_driver_qc1s "$tag" 2>&1); rc=$?
  else out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 mpirun --bind-to none -n $n -x OMPI_MCA_osc -x TMPDIR $D/test_driver_qc1s "$tag" 2>&1); rc=$?; fi
  echo "TEST n=$n $tag rc=$rc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'QC1_FIXTURE|FAILED|REQUIRE|CHECK\(' | head -12
done
cd $QC1
for label in QS1 QS2; do
  python3 -B run_replay.py $label --no-perf --driver $D/test_driver_qc1s > launch_$label.log 2>&1
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12)"
done
