#!/bin/bash
# GQA rev 1 prototype chain (GQA_PLAN.md section 7; modeled on GQC/gqc_chain.sh):
#   preflight -> GQA/run_replay.py from PORT1/run_replay.py (only the unit name changes: su2-gqa-<label>) ->
#   apply_gqa_proto.py (staged code + the scratch switch SU2_NATIVE_GQA) -> build test_driver (nice 19, -j 3) -> save
#   the prototype driver in compile-tmp -> restore the exact files (also by the EXIT trap) -> clean check -> rebuild
#   SU2_CFD + test_driver and verify the build-697 shas -> replays per target in the order 0, SF, SF, 0 (time pairs
#   back to back), then S and F once each (attribution; skip with --no-attribution) -> analyse_gqa.py (results.txt).
# Variant 0 is print-only (rules off, stall census on): its meshes must equal the PORT1A references (today
# 3ef2a8ae6d40, cyl a885a3a89b2b), else the chain stops (exit 8): the census would not describe the reference.
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/GQA && nohup ./gqa_chain.sh >> gqa_chain.log 2>&1 &
# --census-only: only the replays 0_today_1 and 0_cyl_1 (the stall census, about 13 minutes after the builds).
# --resume: keep a saved prototype driver (sha in gqa_driver.sha256) and every finished replay (launch.json with a
#   returncode); a replay folder without a returncode stops the chain (inspect it by hand).
# Exit: 0 done (see results.txt); 2 preflight; 3 apply; 4 prototype build; 5 restore; 6 restored shas; 7 variant-0
#       replay failed; 8 a variant-0 mesh differs; 9 another su2-* unit started (resume later with --resume).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
GQA=$NIGHT/GQA
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_gqa
PRODUCTION=ef1bfee226
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
BITS_0=""
BITS_SF=3
BITS_S=1
BITS_F=2
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

RESUME=0
ATTRIBUTION=1
CENSUS_ONLY=0
for arg in "$@"; do
  case $arg in
    --resume) RESUME=1 ;;
    --no-attribution) ATTRIBUTION=0 ;;
    --census-only) CENSUS_ONLY=1 ;;
    *) echo "unknown argument $arg"; exit 2 ;;
  esac
done

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
units() { systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}'; }
cd $REPO || exit 2
FILES=$(python3 -B $GQA/apply_gqa_proto.py --list)
[ -n "$FILES" ] || { log "REFUSED: apply_gqa_proto.py --list failed"; exit 2; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && applied=0; true; }
trap restore EXIT

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT resume=$RESUME attribution=$ATTRIBUTION census_only=$CENSUS_ONLY $(host)"
active=$(units)
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
others=$(pgrep -af '_chain\.sh|ab_port1a\.sh|_matrix\.sh|night_queue' | grep -v 'gqa_chain\.sh')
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
(cd $GQA/staged_code && sha256sum -c --quiet ../staged_code.sha256) || { log "REFUSED: staged code != manifest"; exit 2; }
if [ $RESUME = 0 ]; then
  existing=$(ls -d $GQA/run_* 2>/dev/null)
  [ -z "$existing" ] || { log "REFUSED: run folders exist (use --resume): $existing"; exit 2; }
fi
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }

# The PORT1 replay harness with the unit name su2-gqa-<label> (run folders GQA/run_<label>); nothing else changes.
python3 -B - "$PORT1/run_replay.py" "$GQA/run_replay.py" <<'EOF' || { log "REFUSED: run_replay.py copy"; exit 2; }
import sys
from pathlib import Path
source, target = Path(sys.argv[1]), Path(sys.argv[2])
text = source.read_text()
old, new = "f'--unit=su2-port1-{label}'", "f'--unit=su2-gqa-{label}'"
assert text.count(old) == 1, 'unit anchor'
text = text.replace(old, new)
assert not target.exists() or target.read_text() == text, f'{target} exists with other text'
target.write_text(text)
EOF
log "GQA/run_replay.py = PORT1/run_replay.py ($(sha256sum $PORT1/run_replay.py | cut -c1-16)) with unit su2-gqa-<label>"

# ---- Apply, build the prototype driver, restore, rebuild build 697 --------------------------------------------------
have_driver() { [ -f $GQA/gqa_driver.sha256 ] && [ -f $DRIVER ] && [ "$(sha256sum $DRIVER | cut -d' ' -f1)" = "$(cat $GQA/gqa_driver.sha256)" ]; }
if [ $RESUME = 1 ] && have_driver; then
  log "resume: prototype driver $(cut -c1-16 $GQA/gqa_driver.sha256) kept"
else
  applied=1
  python3 -B $GQA/apply_gqa_proto.py || { log "apply failed"; exit 3; }
  changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
  [ "$changed" = "$(echo "$FILES" | sort)" ] || { log "apply changed other files: $changed"; exit 3; }
  log "prototype build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $GQA/build_proto.log 2>&1; rc=$?
  log "prototype build rc=$rc"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $GQA/gqa_driver.sha256 &&
    log "prototype driver $(cut -c1-16 $GQA/gqa_driver.sha256)"
  restore
  clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
  log "restore build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $GQA/build_restore.log 2>&1
  log "restore build rc=$?"
  t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
  log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
  [ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
  [ $rc = 0 ] || exit 4
fi

# ---- Replays (PORT1 harness, unit su2-gqa-<label>) ------------------------------------------------------------------
finished() { python3 -B -c "import json,sys;sys.exit(0 if 'returncode' in json.load(open(sys.argv[1])) else 1)" "$1" 2>/dev/null; }
replay() {  # replay <variant> <target> <k>
  local variant=$1 target=$2 k=$3 label=$1_$2_$3
  local bits_var=BITS_$variant sensor_var=SENSOR_$target ref_var=REF_$target
  local case=$GQA/run_$label
  if [ -e $case ]; then
    finished $case/launch.json && { log "resume: $label kept"; return 0; }
    log "STOP: $case exists without a returncode"; exit 9
  fi
  active=$(units)
  [ -z "$active" ] || { log "STOP: another su2 unit runs before $label: $active (resume later)"; exit 9; }
  local env=()
  [ -n "${!bits_var}" ] && env=(--env SU2_NATIVE_GQA=${!bits_var})
  log "start $label $(host)"
  (cd $GQA && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor ${!sensor_var} "${env[@]}" \
     > $GQA/launch_$label.log 2>&1); local rc=$?
  local mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh"
  if [ $variant = 0 ]; then
    [ $rc = 0 ] || exit 7
    [ "$mesh" = "${!ref_var}" ] || { log "MESH DIFFERS for $label: $mesh != ${!ref_var} (variant 0 must be print-only)"; exit 8; }
    log "$label mesh equals the PORT1A reference"
  fi
  return 0
}
if [ $CENSUS_ONLY = 1 ]; then
  for target in today cyl; do replay 0 $target 1; done
  nice -n 19 python3 -B $GQA/analyse_gqa.py > /dev/null
  log "census only: see results.txt (no go decision)"
  exit 0
fi
for target in today cyl; do
  replay 0 $target 1
  replay SF $target 1
  replay SF $target 2
  replay 0 $target 2
done
if [ $ATTRIBUTION = 1 ]; then
  for target in today cyl; do
    replay S $target 1
    replay F $target 1
  done
fi

# ---- Analysis -------------------------------------------------------------------------------------------------------
nice -n 19 python3 -B $GQA/analyse_gqa.py > /dev/null
log "results: $(grep -E '^GO RULE' $GQA/results.txt)"
log "chain done"
