#!/bin/bash
# ORD1 lab check (coordinator order 2026-12-06, after N/SURF1A/DIAG_rev8b_time.txt). SCRATCH, never committed.
# Modeled on N/SURF1A/scratch_chain.sh (guard, preflight, pinned copy, restore with checksums) and
# N/SURF1/d1/s1d1_chain.sh (scratch edit + env switch):
#   apply_ord1.py (the eleven rev-8b staged files, pinned by reviews/staged_code_scratch8b.sha256, plus the ORD1 edit of
#   EngineControl.cpp) -> build the scratch test driver -> restore the clean tree (git checkout + removal of the new
#   include) -> rebuild SU2_CFD + test_driver and verify the build-697 shas -> OC1: frozen G5 event-1 replay on the cyl
#   sensor with SU2_NATIVE_ORD1=1 -> OT1 (unless --cyl-only): the same on today's sensor -> analyse_ord1.py
#   (results.txt / results.json) -> ord1_result.json.
# No focused unit tests (the order asks for the build and the replays only); the eleven staged files are the rev-8b
# files that passed scratch_chain.sh (scratch_result.json of SURF1A).
# Exit 0 only when the build, the restore, the replays and the analysis checks pass (OC1 valid and run with the switch;
# OT1 valid, with the switch and the rev-8b today mesh
# 3ef2a8ae6d40...). Time and H / U / S against rev-8b SC1 (640 s) and the HEAD control (425 s) are a report.
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/SURF1A/ord1 && nohup ./ord1_chain.sh [--cyl-only] >> ord1_chain.log 2>&1 &
set -u
case "$*" in
  '') LABELS="OC1 OT1" ;;
  --cyl-only) LABELS="OC1" ;;
  *) echo "usage: ord1_chain.sh [--cyl-only]"; exit 2 ;;
esac
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
P=$NIGHT/SURF1A
O=$P/ord1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_ord1
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
fail() { echo "ORD1 FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$O/ord1_result.json', 'w'))" "$*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
cd $O || exit 2
TRACKED=$(python3 -B apply_ord1.py --list) && NEW=$(python3 -B apply_ord1.py --new) || { echo "apply_ord1.py --list failed"; exit 2; }
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$REPO/$NEW" ]; }
applied=0
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED && rm -f -- "$NEW") && applied=0; fi; true; }
trap restore EXIT
. $P/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # before the preflight: one scratch chain, gate chain, A/B or lab chain at a time

# ---- Preflight (SURF1A/scratch_chain.sh) -------------------------------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host) replays: $LABELS"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
listed=$(pgrep -af '_chain\.sh|ab_[a-z0-9]*\.sh|_matrix\.sh|night_queue')
others=$(printf '%s\n' "$listed" | awk -v me=$$ 'NF && $1 != me')
[ -z "$others" ] || fail "another chain runs: $others"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] || fail "the build-697 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-697 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || fail "sensor missing"
# The replay inputs are the SURF1 D1 fixture inputs (the same check as the rev-8b scratch chain).
python3 -B $P/replay_auth.py sources "$SENSOR_TODAY" "$SENSOR_CYL" || fail "the replay inputs are not the D1 fixture inputs"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests, or $NEW exists)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-697 source commit $SOURCE"
for label in OC1 OT1; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver: rev-8b staged code + ORD1, restore, rebuild build 697 --------------------------------------------
echo "$(date '+%T') start $(host)"
applied=1
python3 -B $O/apply_ord1.py > $O/apply.log 2>&1 || { cat $O/apply.log; fail "apply_ord1.py"; }
cat $O/apply.log
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- "$NEW") | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED $NEW | sort)" ] || fail "the apply changed other files: $changed"
git diff -- Common/src/adaptation/native_engine3d/EngineControl.cpp > $O/scratch_control.diff
sha256sum $TRACKED $NEW > $O/scratch_tree.sha256
echo "$(date '+%T') applied: $(echo $TRACKED $NEW | wc -w) files; control diff sha $(sha256sum < $O/scratch_control.diff | cut -c1-16)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?; echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "sources restored clean" || fail "restore"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/scratch_restore.log 2>&1 || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-697 shas verified" || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Frozen G5 event-1 replays with SU2_NATIVE_ORD1=1 -----------------------------------------------------------------
cd $O
bad=  # a failed replay is recorded and analysed (results.txt), never discarded; it fails the chain at the end
for label in $LABELS; do
  sensor=$SENSOR_CYL; ref=$P/run_SC1
  [ $label = OT1 ] && sensor=$SENSOR_TODAY && ref=$P/run_ST1
  guard_wait_units  # strict query; waits until every su2-* unit is terminal
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor --env SU2_NATIVE_ORD1=1 \
    > launch_$label.log 2>&1 || { echo "replay $label: launch rc != 0 (run_$label/launch.json)"; bad="$bad $label:rc"; }
  [ -s run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; continue; }
  # Inputs: the same five digests as the rev-8b replay on that sensor; the switch is the only extra setting.
  python3 -B - "$ref/launch.json" "run_$label/launch.json" "$DRV" <<'PYEOF' || fail "replay $label: inputs or settings differ from rev 8b"
import json, sys
ref, run = (json.load(open(path)) for path in sys.argv[1:3])
assert run['inputs'] == ref['inputs'], (run['inputs'], ref['inputs'])
assert run['extra_env'] == {'SU2_NATIVE_ORD1': '1'} and run['manager_native_env'] == [], run['extra_env']
assert run['driver_sha256'] == sys.argv[3] and run['profiled_rank'] is None
PYEOF
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
done

# ---- Analysis and receipt -----------------------------------------------------------------------------------------------
require=$(for label in $LABELS; do printf -- '--require %s ' $label; done)
python3 -B analyse_ord1.py $require > analyse.log 2>&1; arc=$?
tail -12 analyse.log
python3 - "$DRV" "$arc" "$bad" $LABELS <<'PYEOF' || fail "receipt (writing ord1_result.json)"
import hashlib, json, sys
from pathlib import Path
driver, arc, bad, labels = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4:]
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
analysis = json.loads(Path('results.json').read_text())
record = {'passed': arc == 0 and analysis['passed'] and not bad.split(), 'replay_failures': bad.split(), 'analysis_rc': arc, 'checks': analysis['checks'],
          'scratch_test_driver_sha256': driver, 'scratch_tree': Path('scratch_tree.sha256').read_text().splitlines(),
          'scratch_control_diff_sha256': sha('scratch_control.diff'),
          'apply_ord1_sha256': sha('apply_ord1.py'), 'run_replay_sha256': sha('run_replay.py'),
          'analyse_ord1_sha256': sha('analyse_ord1.py'),
          'replays': {label: {'result': json.loads(Path(f'run_{label}/construction_result.json').read_text())
                              if Path(f'run_{label}/construction_result.json').exists() else None,
                              'mesh_sha256': sha(f'run_{label}/frozen_geometry_accepted.su2')
                              if Path(f'run_{label}/frozen_geometry_accepted.su2').exists() else None,
                              'launch_sha256': sha(f'run_{label}/launch.json')} for label in labels}}
Path('ord1_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('ORD1', 'PASSED' if record['passed'] else 'FAILED', {k: ((v['result'] or {}).get('seconds'), (v['mesh_sha256'] or '-')[:12])
                                                          for k, v in record['replays'].items()})
PYEOF
# The receipt keeps the full record either way; the exit code carries the result.
[ -z "$bad" ] || { echo "ORD1 FAILED: replays$bad (analysis in results.txt)"; exit 1; }
python3 -c "import json,sys; sys.exit(0 if json.load(open('ord1_result.json'))['passed'] else 1)" || { echo "ORD1 FAILED: analysis checks (analyse.log)"; exit 1; }
echo "$(date '+%T') ORD1 PASSED"
