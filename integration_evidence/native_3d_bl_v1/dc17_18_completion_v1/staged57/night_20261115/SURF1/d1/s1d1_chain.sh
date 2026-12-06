#!/bin/bash
# SURF1 Design 1 lab prototype chain (N/SURF1/SURF1_PLAN.md section 3; coordinator order 2026-12-06; modeled on
# BORDER1/d1/d1_chain.sh, plus the new include of the prototype as in SURF1/probe/s1p_chain.sh):
#   preflight -> d1/run_replay.py from PORT1/run_replay.py (unit su2-surf1d1-<label>; NIGHT/REPO one folder deeper) ->
#   apply_s1d1.py (4 HEAD files + the new include CNativeLocalCore3DSURF1D1.inc; scratch switch SU2_NATIVE_SURF1) ->
#   build test_driver (nice 19, -j 3) -> save the prototype driver in compile-tmp -> restore the exact files and remove
#   the new include (also by the EXIT trap) -> clean check -> rebuild SU2_CFD + test_driver and verify the build-697
#   shas -> per target (today, then cyl) the order 0, 1, 1, 0 (time pairs back to back; variant-0 meshes must equal the
#   PORT1A references, exit 8; each variant-1 run must print NATIVE3D_LOCAL_SURF1 rows, exit 11; stop rule after each
#   variant-1 cyl run: U above 1.2 x the variant-0 cyl U stops the chain, exit 12) -> analyse_s1d1.py (results.txt).
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/SURF1/d1 && nohup ./s1d1_chain.sh >> s1d1_chain.log 2>&1 &
# --resume: keep a saved prototype driver (sha in s1d1_driver.sha256) and every finished replay (launch.json with a
#   returncode); a replay folder without a returncode stops the chain (inspect it by hand).
# Exit: 0 done (see results.txt); 2 preflight; 3 apply; 4 prototype build; 5 restore; 6 restored shas; 7 a variant-0
#       replay failed; 8 a variant-0 mesh differs; 9 another su2-* unit started (resume later with --resume);
#       11 a variant-1 run printed no NATIVE3D_LOCAL_SURF1 row (the switch did not reach the core);
#       12 stop rule (the NEAR lesson): variant 1 on cyl has U above 1.2 x variant 0 (see results.txt).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
HERE=$NIGHT/SURF1/d1
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_surf1d1
PRODUCTION=ef1bfee226
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
MODE_0=""
MODE_1=1
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

RESUME=0
for arg in "$@"; do
  case $arg in
    --resume) RESUME=1 ;;
    *) echo "unknown argument $arg"; exit 2 ;;
  esac
done

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
units() { systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}'; }
analyse() { nice -n 19 python3 -B $HERE/analyse_s1d1.py > /dev/null; }
cd $REPO || exit 2
FILES=$(python3 -B $HERE/apply_s1d1.py --list)
NEW=$(python3 -B $HERE/apply_s1d1.py --new)
[ -n "$FILES" ] && [ -n "$NEW" ] || { log "REFUSED: apply_s1d1.py --list / --new failed"; exit 2; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$NEW" ]; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && rm -f "$NEW" && applied=0; true; }
trap restore EXIT

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT resume=$RESUME $(host)"
active=$(units)
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
others=$(pgrep -af '_chain\.sh|ab_port1a\.sh|_matrix\.sh|night_queue' | grep -v 's1d1_chain\.sh')
[ -z "$others" ] || { log "REFUSED: another chain runs: $others"; exit 2; }
pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; exit 2; }
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing (build 697 not done)"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: build 697 receipt not passed"; exit 2; }
log "build 697 shas: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] &&
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] ||
  { log "REFUSED: the build folder does not hold the build-697 binaries"; exit 2; }
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests, or $NEW exists)"; exit 2; }
git diff --quiet $PRODUCTION -- Common SU2_CFD UnitTests || { log "REFUSED: production differs from $PRODUCTION"; exit 2; }
if [ $RESUME = 0 ]; then
  existing=$(ls -d $HERE/run_* 2>/dev/null)
  [ -z "$existing" ] || { log "REFUSED: run folders exist (use --resume): $existing"; exit 2; }
fi
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }

# The PORT1 replay harness, one folder deeper (SURF1/d1): unit su2-surf1d1-<label>, NIGHT = parents[1], REPO =
# parents[6]; run folders SURF1/d1/run_<label>. Nothing else changes.
python3 -B - "$PORT1/run_replay.py" "$HERE/run_replay.py" <<'EOF' || { log "REFUSED: run_replay.py copy"; exit 2; }
import sys
from pathlib import Path
source, target = Path(sys.argv[1]), Path(sys.argv[2])
text = source.read_text()
for old, new in (("f'--unit=su2-port1-{label}'", "f'--unit=su2-surf1d1-{label}'"),
                 ('NIGHT = HERE.parent\n', 'NIGHT = HERE.parents[1]\n'),
                 ('REPO = HERE.parents[5]\n', 'REPO = HERE.parents[6]\n')):
    assert text.count(old) == 1, f'anchor {old!r}'
    text = text.replace(old, new)
assert not target.exists() or target.read_text() == text, f'{target} exists with other text'
target.write_text(text)
EOF
python3 -B -c "import runpy,sys;g=runpy.run_path(sys.argv[1]);assert g['NIGHT'].name=='night_20261115' and (g['REPO']/'.git').exists() and (g['SOURCE']/'sensor.bin').exists() and g['CONFIG'].exists()" \
  "$HERE/run_replay.py" || { log "REFUSED: d1/run_replay.py paths"; exit 2; }
log "d1/run_replay.py = PORT1/run_replay.py ($(sha256sum $PORT1/run_replay.py | cut -c1-16)) with unit su2-surf1d1-<label>, paths one folder deeper"

# ---- Apply, build the prototype driver, restore, rebuild build 697 --------------------------------------------------
have_driver() { [ -f $HERE/s1d1_driver.sha256 ] && [ -f $DRIVER ] && [ "$(sha256sum $DRIVER | cut -d' ' -f1)" = "$(cat $HERE/s1d1_driver.sha256)" ]; }
if [ $RESUME = 1 ] && have_driver; then
  log "resume: prototype driver $(cut -c1-16 $HERE/s1d1_driver.sha256) kept"
else
  applied=1
  python3 -B $HERE/apply_s1d1.py || { log "apply failed"; exit 3; }
  changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
  [ "$changed" = "$(echo "$FILES" | sort)" ] || { log "apply changed other files: $changed"; exit 3; }
  { git diff -- $FILES; git diff --no-index -- /dev/null "$NEW"; } > $HERE/prototype.diff
  log "prototype diff $(sha256sum $HERE/prototype.diff | cut -c1-16) ($(wc -l < $HERE/prototype.diff) lines)"
  log "prototype build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $HERE/build_proto.log 2>&1; rc=$?
  log "prototype build rc=$rc"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $HERE/s1d1_driver.sha256 &&
    log "prototype driver $(cut -c1-16 $HERE/s1d1_driver.sha256)"
  restore
  clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
  log "restore build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $HERE/build_restore.log 2>&1
  log "restore build rc=$?"
  t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
  log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
  [ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
  [ $rc = 0 ] || exit 4
fi

# ---- Replays (PORT1 harness, unit su2-surf1d1-<label>) --------------------------------------------------------------
finished() { python3 -B -c "import json,sys;sys.exit(0 if 'returncode' in json.load(open(sys.argv[1])) else 1)" "$1" 2>/dev/null; }
replay() {  # replay <variant> <target> <k>
  local variant=$1 target=$2 k=$3 label=$1_$2_$3
  local mode_var=MODE_$variant sensor_var=SENSOR_$target ref_var=REF_$target
  local case=$HERE/run_$label
  if [ -e $case ]; then
    finished $case/launch.json && { log "resume: $label kept"; return 0; }
    log "STOP: $case exists without a returncode"; exit 9
  fi
  active=$(units)
  [ -z "$active" ] || { log "STOP: another su2 unit runs before $label: $active (resume later)"; exit 9; }
  local env=()
  [ -n "${!mode_var}" ] && env=(--env SU2_NATIVE_SURF1=${!mode_var})
  log "start $label $(host)"
  (cd $HERE && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor ${!sensor_var} "${env[@]}" \
     > $HERE/launch_$label.log 2>&1); local rc=$?
  local mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh"
  if [ $variant = 0 ]; then   # variant 0 is HEAD: the mesh must be the PORT1A reference
    [ $rc = 0 ] || { analyse; log "STOP: variant-0 replay $label failed (rc=$rc); see results.txt"; exit 7; }
    [ "$mesh" = "${!ref_var}" ] ||
      { analyse; log "STOP: MESH DIFFERS for $label: $mesh != ${!ref_var} (variant 0 must be HEAD)"; exit 8; }
    log "$label mesh equals the PORT1A reference"
  else                        # variant 1: the switch must reach the core (one SURF1 row per rank and closure pass)
    local rows=$(cat $case/rank_output/1/rank.*/stdout 2>/dev/null | grep -c 'NATIVE3D_LOCAL_SURF1 ')
    log "$label NATIVE3D_LOCAL_SURF1 rows: $rows"
    [ "$rows" -gt 0 ] || { analyse; log "STOP: $label printed no NATIVE3D_LOCAL_SURF1 row"; exit 11; }
    log "$label SURF1 rows: $(grep -h 'NATIVE3D_LOCAL_SURF1 ' $case/rank_output/1/rank.*/stdout | sed 's/.*NATIVE3D_LOCAL_SURF1 //' | cut -d' ' -f1-12 | tr '\n' '|')"
    if [ $target = cyl ]; then   # stop rule (the NEAR lesson): U of variant 1 above 1.2 x the variant-0 cyl U
      nice -n 19 python3 -B $HERE/analyse_s1d1.py --stop $case $HERE/run_0_cyl_1; local stop=$?
      [ $stop = 0 ] || { analyse; log "STOP RULE: $label U above 1.2 x variant 0 (rc=$stop); see results.txt"; exit 12; }
    fi
  fi
  return 0
}

for target in today cyl; do
  replay 0 $target 1
  replay 1 $target 1
  replay 1 $target 2
  replay 0 $target 2
done

# ---- Analysis -------------------------------------------------------------------------------------------------------
analyse
log "results: $(grep -E '^GO RULE' $HERE/results.txt)"
log "chain done"
