#!/bin/bash
# NEAR prototype chain (option 1 of GQA/NEAR_STUDY.txt: visible-cavity insertion when the split validity refuses;
# modeled on GQA/gqa_chain.sh):
#   preflight -> near/run_replay.py from PORT1/run_replay.py (unit su2-near-<label>; NIGHT/REPO one folder deeper) ->
#   apply_near.py (HEAD files + the scratch switch SU2_NATIVE_NEAR) -> build test_driver (nice 19, -j 3) -> save the
#   prototype driver in compile-tmp -> restore the exact files (also by the EXIT trap) -> clean check -> rebuild
#   SU2_CFD + test_driver and verify the build-697 shas ->
#   probe: P_today_1, P_cyl_1 (print-only; each mesh must equal its PORT1A reference, else stop, exit 8) ->
#   probe gate (analyse_near.py --probe-gate): a cavity is found for >= 50 % of the validity refusals on cyl, else
#   stop with the reason in results.txt (exit 10) ->
#   per target the order 0, 1, 1, 0 (time pairs back to back; variant-0 meshes must equal the references, exit 8) ->
#   analyse_near.py (results.txt, go rule).
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/GQA/near && nohup ./near_chain.sh >> near_chain.log 2>&1 &
# --probe-only: stop after the probe replays and the probe gate (about 13 minutes after the builds).
# --resume: keep a saved prototype driver (sha in near_driver.sha256) and every finished replay (launch.json with a
#   returncode); a replay folder without a returncode stops the chain (inspect it by hand).
# Exit: 0 done (see results.txt); 2 preflight; 3 apply; 4 prototype build; 5 restore; 6 restored shas; 7 a print-only
#       replay (P or 0) failed; 8 a print-only mesh differs; 9 another su2-* unit started (resume later with --resume);
#       10 probe gate not met (no variant-1 runs; reason in results.txt).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
NEAR=$NIGHT/GQA/near
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_near
PRODUCTION=ef1bfee226
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
MODE_0=""
MODE_P=P
MODE_1=1
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

RESUME=0
PROBE_ONLY=0
for arg in "$@"; do
  case $arg in
    --resume) RESUME=1 ;;
    --probe-only) PROBE_ONLY=1 ;;
    *) echo "unknown argument $arg"; exit 2 ;;
  esac
done

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
units() { systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}'; }
analyse() { nice -n 19 python3 -B $NEAR/analyse_near.py "$@" > /dev/null; }
cd $REPO || exit 2
FILES=$(python3 -B $NEAR/apply_near.py --list)
[ -n "$FILES" ] || { log "REFUSED: apply_near.py --list failed"; exit 2; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && applied=0; true; }
trap restore EXIT

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT resume=$RESUME probe_only=$PROBE_ONLY $(host)"
active=$(units)
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
others=$(pgrep -af '_chain\.sh|ab_port1a\.sh|_matrix\.sh|night_queue' | grep -v 'near_chain\.sh')
[ -z "$others" ] || { log "REFUSED: another chain runs: $others"; exit 2; }
pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; exit 2; }
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing (build 697 not done)"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: build 697 receipt not passed"; exit 2; }
log "build 697 shas: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] &&
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] ||
  { log "REFUSED: the build folder does not hold the build-697 binaries"; exit 2; }
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests)"; exit 2; }
git diff --quiet $PRODUCTION -- Common SU2_CFD UnitTests || { log "REFUSED: production differs from $PRODUCTION"; exit 2; }
if [ $RESUME = 0 ]; then
  existing=$(ls -d $NEAR/run_* 2>/dev/null)
  [ -z "$existing" ] || { log "REFUSED: run folders exist (use --resume): $existing"; exit 2; }
fi
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }

# The PORT1 replay harness, one folder deeper (GQA/near): unit su2-near-<label>, NIGHT = parents[1], REPO =
# parents[6]; run folders GQA/near/run_<label>. Nothing else changes.
python3 -B - "$PORT1/run_replay.py" "$NEAR/run_replay.py" <<'EOF' || { log "REFUSED: run_replay.py copy"; exit 2; }
import sys
from pathlib import Path
source, target = Path(sys.argv[1]), Path(sys.argv[2])
text = source.read_text()
for old, new in (("f'--unit=su2-port1-{label}'", "f'--unit=su2-near-{label}'"),
                 ('NIGHT = HERE.parent\n', 'NIGHT = HERE.parents[1]\n'),
                 ('REPO = HERE.parents[5]\n', 'REPO = HERE.parents[6]\n')):
    assert text.count(old) == 1, f'anchor {old!r}'
    text = text.replace(old, new)
assert not target.exists() or target.read_text() == text, f'{target} exists with other text'
target.write_text(text)
EOF
python3 -B -c "import runpy,sys;g=runpy.run_path(sys.argv[1]);assert g['NIGHT'].name=='night_20261115' and (g['REPO']/'.git').exists() and (g['SOURCE']/'sensor.bin').exists() and g['CONFIG'].exists()" \
  "$NEAR/run_replay.py" || { log "REFUSED: near/run_replay.py paths"; exit 2; }
log "near/run_replay.py = PORT1/run_replay.py ($(sha256sum $PORT1/run_replay.py | cut -c1-16)) with unit su2-near-<label>, paths one folder deeper"

# ---- Apply, build the prototype driver, restore, rebuild build 697 --------------------------------------------------
have_driver() { [ -f $NEAR/near_driver.sha256 ] && [ -f $DRIVER ] && [ "$(sha256sum $DRIVER | cut -d' ' -f1)" = "$(cat $NEAR/near_driver.sha256)" ]; }
if [ $RESUME = 1 ] && have_driver; then
  log "resume: prototype driver $(cut -c1-16 $NEAR/near_driver.sha256) kept"
else
  applied=1
  python3 -B $NEAR/apply_near.py || { log "apply failed"; exit 3; }
  changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
  [ "$changed" = "$(echo "$FILES" | sort)" ] || { log "apply changed other files: $changed"; exit 3; }
  git diff -- $FILES > $NEAR/prototype.diff
  log "prototype diff $(sha256sum $NEAR/prototype.diff | cut -c1-16) ($(wc -l < $NEAR/prototype.diff) lines)"
  log "prototype build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $NEAR/build_proto.log 2>&1; rc=$?
  log "prototype build rc=$rc"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $NEAR/near_driver.sha256 &&
    log "prototype driver $(cut -c1-16 $NEAR/near_driver.sha256)"
  restore
  clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
  log "restore build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $NEAR/build_restore.log 2>&1
  log "restore build rc=$?"
  t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
  log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
  [ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
  [ $rc = 0 ] || exit 4
fi

# ---- Replays (PORT1 harness, unit su2-near-<label>) -----------------------------------------------------------------
finished() { python3 -B -c "import json,sys;sys.exit(0 if 'returncode' in json.load(open(sys.argv[1])) else 1)" "$1" 2>/dev/null; }
replay() {  # replay <variant> <target> <k>
  local variant=$1 target=$2 k=$3 label=$1_$2_$3
  local mode_var=MODE_$variant sensor_var=SENSOR_$target ref_var=REF_$target
  local case=$NEAR/run_$label
  if [ -e $case ]; then
    finished $case/launch.json && { log "resume: $label kept"; return 0; }
    log "STOP: $case exists without a returncode"; exit 9
  fi
  active=$(units)
  [ -z "$active" ] || { log "STOP: another su2 unit runs before $label: $active (resume later)"; exit 9; }
  local env=()
  [ -n "${!mode_var}" ] && env=(--env SU2_NATIVE_NEAR=${!mode_var})
  log "start $label $(host)"
  (cd $NEAR && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor ${!sensor_var} "${env[@]}" \
     > $NEAR/launch_$label.log 2>&1); local rc=$?
  local mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh"
  if [ $variant = 0 ] || [ $variant = P ]; then   # print-only variants: the mesh must be the PORT1A reference
    [ $rc = 0 ] || { analyse; log "STOP: print-only replay $label failed (rc=$rc); see results.txt"; exit 7; }
    [ "$mesh" = "${!ref_var}" ] ||
      { analyse; log "STOP: MESH DIFFERS for $label: $mesh != ${!ref_var} (variant $variant must be print-only)"; exit 8; }
    log "$label mesh equals the PORT1A reference"
  fi
  return 0
}

replay P today 1
replay P cyl 1
analyse --probe-gate; gate=$?
log "probe: $(grep -E '^PROBE GATE' $NEAR/results.txt)"
if [ $gate != 0 ]; then
  log "STOP: probe gate not met (reason in results.txt); no variant-1 replays"
  exit 10
fi
if [ $PROBE_ONLY = 1 ]; then
  log "probe only: see results.txt"
  exit 0
fi
for target in today cyl; do
  replay 0 $target 1
  replay 1 $target 1
  replay 1 $target 2
  replay 0 $target 2
done

# ---- Analysis -------------------------------------------------------------------------------------------------------
analyse
log "results: $(grep -E '^GO RULE' $NEAR/results.txt)"
log "chain done"
