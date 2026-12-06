#!/bin/bash
# BORDER1 probe P0 chain (N/BORDER1_STUDY.txt section 7; modeled on GQA/near/near_chain.sh). PRINT-ONLY:
#   preflight -> BORDER1/run_replay.py from PORT1/run_replay.py (unit su2-b1p0-<label>; same folder depth) ->
#   apply_b1p0.py (3 HEAD files + the new include CNativeLocalCore3DB1P0.inc) -> build test_driver (nice 19, -j 3) ->
#   save the probe driver in compile-tmp -> restore the exact files and remove the new include (also by the EXIT trap)
#   -> clean check -> rebuild SU2_CFD + test_driver and verify the build-697 shas ->
#   replays P0_today_1 and P0_cyl_1 (each mesh must equal its PORT1A reference, else stop, exit 8; the probe files of
#   all six ranks must exist, else exit 11; the cell dumps are gzipped) -> analyse_b1p0.py (results.txt, go rules).
# Start it only when no other chain, runner, build or su2-* unit runs (it shares the build folder $B):
#   cd <night>/BORDER1 && nohup ./b1p0_chain.sh >> b1p0_chain.log 2>&1 &
# --resume: keep a saved probe driver (sha in b1p0_driver.sha256) and every finished replay (launch.json with a
#   returncode); a replay folder without a returncode stops the chain (inspect it by hand).
# Exit: 0 done (see results.txt); 2 preflight; 3 apply; 4 probe build; 5 restore; 6 restored shas; 7 a replay failed;
#       8 a mesh differs (the probe is not print-only); 9 another su2-* unit started (resume later with --resume);
#       11 the probe files are missing (the probe did not run).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
HERE=$NIGHT/BORDER1
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_b1p0
PRODUCTION=ef1bfee226
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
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
analyse() { nice -n 19 python3 -B $HERE/analyse_b1p0.py > /dev/null; }
cd $REPO || exit 2
FILES=$(python3 -B $HERE/apply_b1p0.py --list)
NEW=$(python3 -B $HERE/apply_b1p0.py --new)
[ -n "$FILES" ] && [ -n "$NEW" ] || { log "REFUSED: apply_b1p0.py --list / --new failed"; exit 2; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$NEW" ]; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && rm -f "$NEW" && applied=0; true; }
trap restore EXIT

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT resume=$RESUME $(host)"
active=$(units)
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
others=$(pgrep -af '_chain\.sh|_runner\.sh|ab_port1a\.sh|_matrix\.sh|night_queue' | grep -v 'b1p0_chain\.sh')
[ -z "$others" ] || { log "REFUSED: another chain or runner runs: $others"; exit 2; }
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

# The PORT1 replay harness (same folder depth: NIGHT = parent, REPO = parents[5]) with the unit su2-b1p0-<label>.
python3 -B - "$PORT1/run_replay.py" "$HERE/run_replay.py" <<'EOF' || { log "REFUSED: run_replay.py copy"; exit 2; }
import sys
from pathlib import Path
source, target = Path(sys.argv[1]), Path(sys.argv[2])
text = source.read_text()
old, new = "f'--unit=su2-port1-{label}'", "f'--unit=su2-b1p0-{label}'"
assert text.count(old) == 1, f'anchor {old!r}'
text = text.replace(old, new)
assert not target.exists() or target.read_text() == text, f'{target} exists with other text'
target.write_text(text)
EOF
python3 -B -c "import runpy,sys;g=runpy.run_path(sys.argv[1]);assert g['NIGHT'].name=='night_20261115' and (g['REPO']/'.git').exists() and (g['SOURCE']/'sensor.bin').exists() and g['CONFIG'].exists()" \
  "$HERE/run_replay.py" || { log "REFUSED: BORDER1/run_replay.py paths"; exit 2; }
log "BORDER1/run_replay.py = PORT1/run_replay.py ($(sha256sum $PORT1/run_replay.py | cut -c1-16)) with unit su2-b1p0-<label>"

# ---- Apply, build the probe driver, restore, rebuild build 697 ------------------------------------------------------
have_driver() { [ -f $HERE/b1p0_driver.sha256 ] && [ -f $DRIVER ] && [ "$(sha256sum $DRIVER | cut -d' ' -f1)" = "$(cat $HERE/b1p0_driver.sha256)" ]; }
if [ $RESUME = 1 ] && have_driver; then
  log "resume: probe driver $(cut -c1-16 $HERE/b1p0_driver.sha256) kept"
else
  applied=1
  python3 -B $HERE/apply_b1p0.py || { log "apply failed"; exit 3; }
  changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
  [ "$changed" = "$(echo "$FILES" | sort)" ] || { log "apply changed other files: $changed"; exit 3; }
  { git diff -- $FILES; git diff --no-index -- /dev/null "$NEW"; } > $HERE/probe.diff
  log "probe diff $(sha256sum $HERE/probe.diff | cut -c1-16) ($(wc -l < $HERE/probe.diff) lines)"
  log "probe build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $HERE/build_probe.log 2>&1; rc=$?
  log "probe build rc=$rc"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $HERE/b1p0_driver.sha256 &&
    log "probe driver $(cut -c1-16 $HERE/b1p0_driver.sha256)"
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

# ---- Replays (PORT1 harness, unit su2-b1p0-<label>) -----------------------------------------------------------------
finished() { python3 -B -c "import json,sys;sys.exit(0 if 'returncode' in json.load(open(sys.argv[1])) else 1)" "$1" 2>/dev/null; }
replay() {  # replay <target> <k>; print-only: the mesh must be the PORT1A reference
  local target=$1 k=$2 label=P0_$1_$2
  local sensor_var=SENSOR_$target ref_var=REF_$target
  local case=$HERE/run_$label
  if [ -e $case ]; then
    finished $case/launch.json && { log "resume: $label kept"; return 0; }
    log "STOP: $case exists without a returncode"; exit 9
  fi
  active=$(units)
  [ -z "$active" ] || { log "STOP: another su2 unit runs before $label: $active (resume later)"; exit 9; }
  log "start $label $(host)"
  (cd $HERE && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor ${!sensor_var} \
     > $HERE/launch_$label.log 2>&1); local rc=$?
  local mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh"
  [ $rc = 0 ] || { analyse; log "STOP: replay $label failed (rc=$rc); see results.txt"; exit 7; }
  [ "$mesh" = "${!ref_var}" ] || { analyse; log "STOP: MESH DIFFERS for $label: $mesh != ${!ref_var} (the probe must be print-only)"; exit 8; }
  log "$label mesh equals the PORT1A reference"
  for r in 0 1 2 3 4 5; do
    for stem in summary features badcells edges cells; do
      [ -f $case/b1p0_${stem}_r$r.txt ] || [ -f $case/b1p0_${stem}_r$r.txt.gz ] ||
        { log "STOP: $case/b1p0_${stem}_r$r.txt missing (the probe did not run)"; exit 11; }
    done
  done
  nice -n 19 gzip -f $case/b1p0_cells_r*.txt $case/b1p0_edges_r*.txt 2>/dev/null
  log "$label probe rows: $(cat $case/b1p0_summary_r*.txt | awk '{for(i=1;i<=NF;i++) if($i ~ /^(candidates|cap_hit|seconds)=/) printf "%s ", $i; printf "| "}')"
  return 0
}

replay today 1
replay cyl 1

# ---- Analysis -------------------------------------------------------------------------------------------------------
analyse
log "results: $(grep -E '^GO ' $HERE/results.txt | tr '\n' ' ')"
log "chain done"
