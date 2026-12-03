#!/bin/bash
# QC1 section 7(b): build the staged code as a scratch driver, restore the clean tree (build-695 shas must match), run the
# focused tests on the scratch driver, then two frozen G5 event-1 replays (QS1, QS2). Every step is enforced: the script
# exits non-zero (and writes scratch_result.json with passed=false) on a failed build, restore, checksum, test, replay,
# or on two different meshes. On success it binds the result to the sealed staged-file manifest given as $1.
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_passN.sha256 EXPECTED_MESH_SHA256}
EXPECTED=${2:?the expected replay mesh sha256 (QC1_PLAN.md section 7)}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
QC1=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC1
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
TRACKED="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DShift.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp
Common/src/adaptation/native_engine3d/NativeRemeshRun.inc UnitTests/Common/adaptation/CNativeLocalCore3DShift_tests.cpp
UnitTests/Common/adaptation/CNativeLocalCore3DPatch_tests.cpp"
NEW=Common/src/adaptation/native_local/CNativeLocalCore3DPatchRungs.inc
fail() { echo "SCRATCH FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$QC1/scratch_result.json', 'w'))" "$*"; exit 1; }
cd $QC1/staged_code && sha256sum -c --quiet "$QC1/$MANIFEST" || fail "staged files differ from $MANIFEST"
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || fail "tree not clean"
[ -e $NEW ] && fail "$NEW exists before the scratch build"
for f in $TRACKED $NEW; do cp $QC1/staged_code/$(basename $f) $f; done
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $QC1/scratch_build.log 2>&1; rc=$?; echo "scratch build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_qc1s && DRV=$(sha256sum $D/test_driver_qc1s | cut -d' ' -f1)
git checkout -- $TRACKED && rm -f -- "./${NEW:?}"
git diff --quiet -- Common SU2_CFD UnitTests && [ ! -e $NEW ] && echo "sources restored clean" || fail "restore"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $QC1/scratch_restore.log 2>&1 || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
[ "$t" = 56c10c40370fd420 ] && [ "$s" = 8dc7ea6be5c086bc ] && echo "build-695 shas verified" || fail "restored shas $t $s"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $QC1/scratch_build.log; fail "scratch build"; }
cd $TMPDIR
for spec in "1 [NativeLocalPatch3D]" "2 [NativeLocalPatch3DMPI]" "2 [NativeLocalCore3DShift]" "4 [NativeLocalCore3DShift]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]"; do
  n=${spec%% *}; tag=${spec#* }
  if [ $n = 1 ]; then out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 $D/test_driver_qc1s "$tag" 2>&1); trc=$?
  else out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 mpirun --bind-to none -n $n -x OMPI_MCA_osc -x TMPDIR $D/test_driver_qc1s "$tag" 2>&1); trc=$?; fi
  echo "TEST n=$n $tag rc=$trc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'QC1_FIXTURE|FAILED|with expansion' | head -12
  [ $trc = 0 ] && echo "$out" | grep -q 'All tests passed' || fail "test n=$n $tag"
done
cd $QC1
for label in QS1 QS2; do
  rm -rf -- "./run_${label:?}"
  python3 -B run_replay.py $label --no-perf --driver $D/test_driver_qc1s > launch_$label.log 2>&1 || fail "replay $label launch"
  python3 -c "import json,sys; d=json.load(open('run_$label/construction_result.json')); sys.exit(0 if d['accepted'] else 1)" || fail "replay $label not accepted"
  [ -s run_$label/frozen_geometry_accepted.su2 ] || fail "replay $label wrote no mesh"
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
done
m1=$(sha256sum run_QS1/frozen_geometry_accepted.su2 | cut -d' ' -f1); m2=$(sha256sum run_QS2/frozen_geometry_accepted.su2 | cut -d' ' -f1)
[ -n "$m1" ] && [ "$m1" = "$m2" ] || fail "QS1 and QS2 meshes differ or are missing"
[ "$m1" = "$EXPECTED" ] || fail "replay mesh $m1 is not the expected $EXPECTED"
python3 - "$MANIFEST" "$DRV" "$m1" "$EXPECTED" <<'PYEOF'
import hashlib, json, sys
from pathlib import Path
manifest, driver, mesh, expected = sys.argv[1:]
assert mesh == expected
record = {'passed': True, 'manifest': manifest, 'manifest_sha256': hashlib.sha256(Path(manifest).read_bytes()).hexdigest(),
          'scratch_test_driver_sha256': driver, 'replay_mesh_sha256': mesh, 'expected_mesh_sha256': expected,
          'replays': {label: json.loads(Path(f'run_{label}/construction_result.json').read_text()) for label in ('QS1', 'QS2')}}
Path('scratch_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('SCRATCH PASSED', mesh[:12])
PYEOF
