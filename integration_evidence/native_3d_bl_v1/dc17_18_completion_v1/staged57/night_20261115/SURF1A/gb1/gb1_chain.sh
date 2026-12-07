#!/bin/bash
# GB1 lab probe (coordinator order 2026-12-07; plan GB1_PLAN.txt). SCRATCH, never committed.
# Modeled on N/SURF1A/hp1/hp1_chain.sh (guard, preflight, scratch edit, restore with checksums, replays, analysis):
#   apply_gb1.py (HEAD production = build 698 + the print-only GB1 probe) -> build the scratch test driver -> restore the
#   clean tree (git checkout + removal of the new header) -> rebuild SU2_CFD + test_driver and verify the build-698 shas
#   -> GT1: frozen G5 event-1 replay on the S1 event-1 sensor (FP0/cases/B/sensor.bin; inputs = SURF1A/run_ST1) with
#   SU2_NATIVE_GB1=1 -> GC1 (only with --with-cyl): the same on the cyl sensor (inputs = SURF1A/run_SC1) -> for a probe
#   run whose mesh is not its reference mesh, GT0 / GC0: the same replay with the same scratch driver and the switch off
#   (tells a probe effect from a build difference) -> analyse_gb1.py (results.txt / results.json) -> gzip of the probe
#   files -> gb1_result.json.
# Exit 0 only when the build, the restore, the replays and the analysis checks pass: GT1 mesh = 3ef2a8ae6d40 (ST1) (and
# GC1 mesh = a667a6c1e267 (SC1)), run with the switch, a GB1 summary on every rank with no dropped record and the Q / A
# row counts equal to it, and the hand-over H equal to ST1 / SC1. The site, region and repeat tables are a report.
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/SURF1A/gb1 && nohup ./gb1_chain.sh [--with-cyl] >> gb1_chain.log 2>&1 &
set -u
case "$*" in
  '') LABELS="GT1" ;;
  --with-cyl) LABELS="GT1 GC1" ;;
  *) echo "usage: gb1_chain.sh [--with-cyl]"; exit 2 ;;
esac
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
P=$NIGHT/SURF1A
O=$P/gb1
STATUS=$P/build698/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_gb1
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP  # run_replay.py reads them; the SC1 / ST1 replays ran with both 0
fail() { echo "GB1 FAILED: $*"; python3 -c "import json,sys; json.dump({'passed': False, 'reason': sys.argv[1]}, open('$O/gb1_result.json', 'w'))" "$*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
cd $O || exit 2
TRACKED=$(python3 -B apply_gb1.py --list) && NEW=$(python3 -B apply_gb1.py --new) || { echo "apply_gb1.py --list failed"; exit 2; }
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$REPO/$NEW" ]; }
applied=0
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED && rm -f -- "$NEW") && applied=0; fi; true; }
trap restore EXIT
. $P/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # before the preflight: one scratch chain, gate chain, A/B or lab chain at a time

# ---- Preflight (hp1_chain.sh) -------------------------------------------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host) replays: $LABELS"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
listed=$(pgrep -af '_chain\.sh|ab_[a-z0-9]*\.sh|_matrix\.sh|night_queue')
others=$(printf '%s\n' "$listed" | awk -v me=$$ 'NF && $1 != me')
[ -z "$others" ] || fail "another chain runs: $others"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] || fail "the build-698 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-698 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || fail "sensor missing"
# The replay inputs are the SURF1 D1 fixture inputs (the same check as the SURF1A scratch and ORD1 chains).
python3 -B $P/replay_auth.py sources "$SENSOR_TODAY" "$SENSOR_CYL" || fail "the replay inputs are not the D1 fixture inputs"
for ref in run_SC1 run_ST1; do
  [ -s $P/$ref/launch.json ] && [ -s $P/$ref/frozen_geometry_accepted.su2 ] || fail "reference replay $P/$ref missing"
done
[ "$(sha256sum $P/run_SC1/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_CYL" ] || fail "run_SC1 mesh is not a667a6c1e267"
[ "$(sha256sum $P/run_ST1/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_TODAY" ] || fail "run_ST1 mesh is not 3ef2a8ae6d40"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests, or $NEW exists)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-698 source commit $SOURCE"
for label in GT1 GC1 GT0 GC0; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver: HEAD + GB1, restore, rebuild build 698 -------------------------------------------------------------
echo "$(date '+%T') start $(host)"
applied=1
python3 -B $O/apply_gb1.py > $O/apply.log 2>&1 || { cat $O/apply.log; fail "apply_gb1.py"; }
cat $O/apply.log
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- "$NEW") | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED $NEW | sort)" ] || fail "the apply changed other files: $changed"
(git diff -- $TRACKED; git diff --no-index -- /dev/null "$NEW") > $O/scratch_gb1.diff
sha256sum $TRACKED $NEW > $O/scratch_tree.sha256
echo "$(date '+%T') applied: $(echo $TRACKED $NEW | wc -w) files; diff sha $(sha256sum < $O/scratch_gb1.diff | cut -c1-16)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?; echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "sources restored clean" || fail "restore"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/scratch_restore.log 2>&1 || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-698 shas verified" || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Frozen G5 event-1 replays with SU2_NATIVE_GB1=1 ----------------------------------------------------------------------
cd $O
bad=  # a failed replay is recorded and analysed (results.txt), never discarded; it fails the chain at the end
replay() {  # replay <label> <sensor> <reference run> <expected env json> [--env ...]
  local label=$1 sensor=$2 ref=$3 env_json=$4; shift 4
  guard_wait_units  # strict query; waits until every su2-* unit is terminal
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor "$@" \
    > launch_$label.log 2>&1 || { echo "replay $label: launch rc != 0 (run_$label/launch.json)"; bad="$bad $label:rc"; }
  [ -s run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  # Inputs: the same five digests as the reference replay on that sensor; the switch is the only extra setting.
  python3 -B - "$ref/launch.json" "run_$label/launch.json" "$DRV" "$env_json" <<'PYEOF' || fail "replay $label: inputs or settings differ from the reference"
import json, sys
ref, run = (json.load(open(path)) for path in sys.argv[1:3])
assert run['inputs'] == ref['inputs'], (run['inputs'], ref['inputs'])
assert run['extra_env'] == json.loads(sys.argv[4]) and run['manager_native_env'] == [], run['extra_env']
assert run['driver_sha256'] == sys.argv[3] and run['profiled_rank'] is None
PYEOF
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
}
ON='{"SU2_NATIVE_GB1": "1"}'
for label in $LABELS; do
  if [ $label = GT1 ]; then replay GT1 $SENSOR_TODAY $P/run_ST1 "$ON" --env SU2_NATIVE_GB1=1
  else replay GC1 $SENSOR_CYL $P/run_SC1 "$ON" --env SU2_NATIVE_GB1=1; fi
done
# A probe mesh that differs from its reference: the same scratch driver without the switch tells a probe effect
# (control = reference) from a build difference (control = probe run). Either way the chain fails; the control only
# names the cause.
for label in $LABELS; do
  if [ $label = GT1 ]; then expected=$EXPECTED_TODAY control=GT0 sensor=$SENSOR_TODAY ref=$P/run_ST1
  else expected=$EXPECTED_CYL control=GC0 sensor=$SENSOR_CYL ref=$P/run_SC1; fi
  if [ -s run_$label/frozen_geometry_accepted.su2 ] && [ "$(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)" != "$expected" ]; then
    echo "$label mesh differs from its reference: control replay $control (switch off)"
    replay $control $sensor $ref '{}'
  fi
done

# ---- Analysis and receipt -----------------------------------------------------------------------------------------------
require=$(for label in $LABELS; do printf -- '--require %s ' $label; done)
python3 -B analyse_gb1.py $require > analyse.log 2>&1; arc=$?
tail -25 analyse.log
# The probe files (about 30 MB per rank uncompressed): gzip after the analysis; analyse_gb1.py reads .txt or .txt.gz.
for label in $LABELS; do gzip -f run_$label/gb1_calls_r*.txt run_$label/gb1_faces_r*.txt 2>/dev/null; done
python3 - "$DRV" "$arc" "$bad" $LABELS <<'PYEOF' || fail "receipt (writing gb1_result.json)"
import hashlib, json, sys
from pathlib import Path
driver, arc, bad, labels = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4:]
sha = lambda path: hashlib.sha256(Path(path).read_bytes()).hexdigest()
analysis = json.loads(Path('results.json').read_text())
runs = [*labels, *[c for c in ('GT0', 'GC0') if Path(f'run_{c}').exists()]]
record = {'passed': arc == 0 and analysis['passed'] and not bad.split(), 'replay_failures': bad.split(),
          'analysis_rc': arc, 'checks': analysis['checks'], 'scratch_test_driver_sha256': driver,
          'scratch_tree': Path('scratch_tree.sha256').read_text().splitlines(),
          'scratch_diff_sha256': sha('scratch_gb1.diff'), 'apply_gb1_sha256': sha('apply_gb1.py'),
          'run_replay_sha256': sha('run_replay.py'), 'analyse_gb1_sha256': sha('analyse_gb1.py'),
          'replays': {label: {'result': json.loads(Path(f'run_{label}/construction_result.json').read_text())
                              if Path(f'run_{label}/construction_result.json').exists() else None,
                              'mesh_sha256': sha(f'run_{label}/frozen_geometry_accepted.su2')
                              if Path(f'run_{label}/frozen_geometry_accepted.su2').exists() else None,
                              'launch_sha256': sha(f'run_{label}/launch.json')} for label in runs}}
Path('gb1_result.json').write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
print('GB1', 'PASSED' if record['passed'] else 'FAILED', {k: ((v['result'] or {}).get('seconds'), (v['mesh_sha256'] or '-')[:12])
                                                         for k, v in record['replays'].items()})
PYEOF
[ -z "$bad" ] || { echo "GB1 FAILED: replays$bad (analysis in results.txt)"; exit 1; }
python3 -c "import json,sys; sys.exit(0 if json.load(open('gb1_result.json'))['passed'] else 1)" || { echo "GB1 FAILED: analysis checks (analyse.log)"; exit 1; }
echo "$(date '+%T') GB1 PASSED"
