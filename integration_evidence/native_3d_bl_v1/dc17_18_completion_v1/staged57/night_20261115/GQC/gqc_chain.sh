#!/bin/bash
# GQC print-only probe chain, P1 + P2 (PORT1A/ENGINE_BYPASS_SURVEY.txt item 2 "Measure first"; modeled on
# CS1/M1/m1_chain.sh):
#   preflight -> GQC/run_replay.py from PORT1/run_replay.py (only the unit name changes: su2-gqc-<label>) ->
#   apply_gqc.py -> build test_driver (nice 19, -j 3) -> save the probe driver in compile-tmp -> restore the exact files
#   and delete the probe header (also by the EXIT trap) -> clean check -> rebuild SU2_CFD + test_driver and verify the
#   build-697 shas -> replays today and cyl once each (units su2-gqc-today, su2-gqc-cyl; folders GQC/run_today,
#   GQC/run_cyl) -> mesh identity -> analyse_gqc.py (analysis.txt) -> gzip the core face dumps.
# The probe is print-only: both meshes must equal the PORT1A references (today 3ef2a8ae6d40, cyl a885a3a89b2b).
# Start it only when no other chain, build or su2-* unit runs (it shares the build folder $B), for example after
# CS1 M2:  cd <night>/GQC && nohup ./gqc_chain.sh >> gqc_chain.log 2>&1 &
# Exit: 0 done (see analysis.txt); 2 preflight; 3 apply; 4 probe build; 5 restore; 6 restored shas; 7 replay;
#       8 a mesh differs (the probe changed behaviour: its rows are not valid).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
GQC=$NIGHT/GQC
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_gqc
PRODUCTION=ef1bfee226
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
cd $REPO || exit 2
FILES=$(python3 -B $GQC/apply_gqc.py --list | head -n -1)
HEADER=$(python3 -B $GQC/apply_gqc.py --list | tail -n 1)
[ -n "$FILES" ] && [ -n "$HEADER" ] || { log "REFUSED: apply_gqc.py --list failed"; exit 2; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$HEADER" ]; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && rm -f "$HEADER" && applied=0; true; }
trap restore EXIT

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT $(host)"
active=$(systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}')
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
others=$(pgrep -af '_chain\.sh|ab_port1a\.sh|_matrix\.sh|night_queue' | grep -v 'gqc_chain\.sh')
[ -z "$others" ] || { log "REFUSED: another chain runs: $others"; exit 2; }
pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; exit 2; }
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing (build 697 not done)"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: build 697 receipt not passed"; exit 2; }
log "build 697 shas: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] &&
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] ||
  { log "REFUSED: the build folder does not hold the build-697 binaries"; exit 2; }
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests, or $HEADER exists)"; exit 2; }
git diff --quiet $PRODUCTION -- Common SU2_CFD UnitTests || { log "REFUSED: production differs from $PRODUCTION"; exit 2; }
for s in today cyl; do
  [ ! -e $GQC/run_$s ] || { log "REFUSED: $GQC/run_$s exists"; exit 2; }
done
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }

# The PORT1 replay harness with the unit name su2-gqc-<label> (run folders GQC/run_<label>); nothing else changes.
python3 -B - "$PORT1/run_replay.py" "$GQC/run_replay.py" <<'EOF' || { log "REFUSED: run_replay.py copy"; exit 2; }
import sys
from pathlib import Path
source, target = Path(sys.argv[1]), Path(sys.argv[2])
text = source.read_text()
old, new = "f'--unit=su2-port1-{label}'", "f'--unit=su2-gqc-{label}'"
assert text.count(old) == 1, 'unit anchor'
text = text.replace(old, new)
assert not target.exists() or target.read_text() == text, f'{target} exists with other text'
target.write_text(text)
EOF
log "GQC/run_replay.py = PORT1/run_replay.py ($(sha256sum $PORT1/run_replay.py | cut -c1-16)) with unit su2-gqc-<label>"

# ---- Apply, build the probe driver, restore, rebuild build 697 ------------------------------------------------------
applied=1
python3 -B $GQC/apply_gqc.py || { log "apply failed"; exit 3; }
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(echo "$FILES" | sort)" ] || { log "apply changed other files: $changed"; exit 3; }
log "probe build start $(host)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $GQC/build_probe.log 2>&1; rc=$?
log "probe build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $GQC/gqc_driver.sha256 &&
  log "probe driver $(cut -c1-16 $GQC/gqc_driver.sha256)"
restore
clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
log "restore build start $(host)"
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $GQC/build_restore.log 2>&1
log "restore build rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
[ $rc = 0 ] || exit 4

# ---- Replays (one each, PORT1 harness, unit su2-gqc-<target>) -------------------------------------------------------
for target in today cyl; do
  sensor_var=SENSOR_$target; ref_var=REF_$target
  log "start $target $(host)"
  (cd $GQC && nice -n 19 python3 -B run_replay.py $target --no-perf --driver $DRIVER --sensor ${!sensor_var} \
     > $GQC/launch_$target.log 2>&1); rc=$?
  mesh=$(sha256sum $GQC/run_$target/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$target rc=$rc $(cat $GQC/run_$target/construction_result.json 2>/dev/null) mesh=$mesh"
  [ $rc = 0 ] || exit 7
  [ "$mesh" = "${!ref_var}" ] || { log "MESH DIFFERS for $target: $mesh != ${!ref_var}"; exit 8; }
  log "$target mesh equals the PORT1A reference"
done

# ---- Analysis, then compress the core face dumps (analyse_gqc.py reads .txt and .txt.gz) ---------------------------
nice -n 19 python3 -B $GQC/analyse_gqc.py | tee $GQC/analysis.txt
gzip -9 $GQC/run_today/gqc_core_faces_r*.txt $GQC/run_cyl/gqc_core_faces_r*.txt 2>/dev/null
log "chain done"
