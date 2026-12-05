#!/bin/bash
# PORT1A scratch check (QC1/scratch_chain.sh adapted): build the staged code as a scratch test driver, restore the clean
# tree and rebuild the build-696 binaries (shas must match), run the focused tests on the scratch driver (the QC1 tags
# and the new [NativeLocalPort1Split] at 2 and 4 ranks), then two frozen G5 event-1 replays (PS1, PS2) on today's
# sensor. Every step is enforced: the script exits non-zero (and writes scratch_result.json with passed=false) on a
# failed build, restore, checksum, test, replay, on two different meshes or on a mesh other than the expected one
# (PORT1 prototype variant A, N/PORT1/results.txt). On success it binds the result to the staged-file manifest $1.
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_scratchN.sha256 EXPECTED_MESH_SHA256}
EXPECTED=${2:?the expected replay mesh sha256}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
P=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/PORT1A
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
TRACKED="Common/include/adaptation/CNativeLocalCore3D.hpp Common/src/adaptation/native_local/CNativeLocalCore3DMeasures.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DShift.cpp Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp
Common/src/adaptation/native_engine3d/NativeRemeshRun.inc UnitTests/Common/adaptation/CNativeLocalCore3DShift_tests.cpp"
fail() { echo "SCRATCH FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$P/scratch_result.json', 'w'))" "$*"; exit 1; }
cd $P/staged_code && sha256sum -c --quiet "$P/$MANIFEST" || fail "staged files differ from $MANIFEST"
[ "$(wc -l < "$P/$MANIFEST")" = 6 ] || fail "the manifest must hold the six staged files"
cd $REPO
git diff --quiet -- Common SU2_CFD UnitTests || fail "tree not clean"
echo "$(date '+%T') start load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"
for f in $TRACKED; do cp $P/staged_code/$(basename $f) $f; done
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $P/scratch_build.log 2>&1; rc=$?; echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $D/test_driver_p1as && DRV=$(sha256sum $D/test_driver_p1as | cut -d' ' -f1)
git checkout -- $TRACKED
git diff --quiet -- Common SU2_CFD UnitTests && echo "sources restored clean" || fail "restore"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $P/scratch_restore.log 2>&1 || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -c1-16); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16)
[ "$t" = 4dcdaa16efcab547 ] && [ "$s" = e542615cdf2cc230 ] && echo "$(date '+%T') build-696 shas verified" || fail "restored shas $t $s"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $P/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"
cd $TMPDIR
for spec in "2 [NativeLocalPort1Split]" "4 [NativeLocalPort1Split]" "1 [NativeLocalPatch3D]" "2 [NativeLocalPatch3DMPI]" \
            "2 [NativeLocalCore3DShift]" "4 [NativeLocalCore3DShift]" "2 [NativeLocalFocusShift]" "4 [NativeLocalFocusShift]"; do
  n=${spec%% *}; tag=${spec#* }
  if [ $n = 1 ]; then out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 $D/test_driver_p1as "$tag" 2>&1); trc=$?
  else out=$(OMPI_MCA_osc=pt2pt nice -n 19 timeout 3600 mpirun --bind-to none -n $n -x OMPI_MCA_osc -x TMPDIR $D/test_driver_p1as "$tag" 2>&1); trc=$?; fi
  echo "$(date '+%T') TEST n=$n $tag rc=$trc $(echo "$out" | grep -E 'All tests passed|test cases' | tail -1)"
  echo "$out" | grep -E 'PORT1A_FIXTURE|QC1_FIXTURE|FAILED|with expansion|REQUIRE|CHECK' | head -40
  [ $trc = 0 ] && echo "$out" | grep -q 'All tests passed' || fail "test n=$n $tag"
done
cd $P
for label in PS1 PS2; do
  rm -rf -- "./run_${label:?}"
  python3 -B scratch_replay.py $label --no-perf --driver $D/test_driver_p1as > launch_$label.log 2>&1 || fail "replay $label launch"
  python3 -c "import json,sys; d=json.load(open('run_$label/construction_result.json')); sys.exit(0 if d['accepted'] else 1)" || fail "replay $label not accepted"
  [ -s run_$label/frozen_geometry_accepted.su2 ] || fail "replay $label wrote no mesh"
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
done
m1=$(sha256sum run_PS1/frozen_geometry_accepted.su2 | cut -d' ' -f1); m2=$(sha256sum run_PS2/frozen_geometry_accepted.su2 | cut -d' ' -f1)
[ -n "$m1" ] && [ "$m1" = "$m2" ] || fail "PS1 and PS2 meshes differ or are missing"
[ "$m1" = "$EXPECTED" ] || fail "replay mesh $m1 is not the expected $EXPECTED"
python3 - "$MANIFEST" "$DRV" "$m1" "$EXPECTED" <<'PYEOF'
import hashlib, json, sys
from pathlib import Path
manifest, driver, mesh, expected = sys.argv[1:]
assert mesh == expected
record = {'passed': True, 'manifest': manifest, 'manifest_sha256': hashlib.sha256(Path(manifest).read_bytes()).hexdigest(),
          'scratch_test_driver_sha256': driver, 'replay_mesh_sha256': mesh, 'expected_mesh_sha256': expected,
          'replays': {label: json.loads(Path(f'run_{label}/construction_result.json').read_text()) for label in ('PS1', 'PS2')}}
Path('scratch_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('SCRATCH PASSED', mesh[:12])
PYEOF
