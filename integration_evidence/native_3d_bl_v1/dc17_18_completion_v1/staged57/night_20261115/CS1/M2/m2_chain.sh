#!/bin/bash
# CS1 M2 scratch prototype chain (modeled on CS1/M1/m1_chain.sh):
#   preflight -> apply_m2.py -> build test_driver (nice 19, -j 3) -> save the prototype driver in compile-tmp ->
#   restore the exact files -> clean check -> rebuild SU2_CFD + test_driver and verify the receipt shas (build 697) ->
#   replays with PORT1/run_replay.py (units su2-port1-m2_*), per target in this order:
#     0 (HEAD control, 1 run), RMAX 1, R125 1, RMAX 2, R125 2      (10 runs: today 5, cyl 5)
#   -> the HEAD controls must give the PORT1A reference meshes -> analyse_m2.py.
# Variant: --env SU2_NATIVE_CS1_SPOKE=<0|RMAX|R125> (run_replay passes SU2_NATIVE_* keys to every rank).
# Resumable: with --resume the existing prototype driver is reused when its sha equals m2_driver.sha256, and a run whose
# launch.json has returncode 0 with that driver sha is kept. Without --resume every run folder must be new.
# Start it only when no other heavy job runs (it shares the build folder $B), for example:
#   cd <night>/CS1/M2 && nohup ./m2_chain.sh >> m2_chain.log 2>&1 &
# Exit: 0 done (see analysis.txt); 2 preflight; 3 apply; 4 build; 5 restore; 6 restored shas; 7 replay;
#       8 a HEAD control mesh differs from the reference (the prototype at 0 is not HEAD: its runs are not valid).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
M2=$NIGHT/CS1/M2
PORT1=$NIGHT/PORT1
STATUS=${M2_STATUS:-$NIGHT/PORT1A/build697/build_status.json}   # the receipt of the production build in $B
BASE=${M2_BASE:-ef1bfee226}                                     # the production commit the patch was written for
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_cs1m2
FILES="Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp
Common/src/adaptation/native_engine3d/EngineReports.cpp"
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
ORDER="0_1 RMAX_1 R125_1 RMAX_2 R125_2"
RESUME=0; [ "${1:-}" = "--resume" ] && RESUME=1
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && applied=0; true; }
trap restore EXIT
done_run() {  # 0 when the run folder holds a finished run of this driver
  python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));sys.exit(0 if d.get('returncode')==0 and d.get('driver_sha256')==sys.argv[2] else 1)" \
    "$1/launch.json" "$2" 2>/dev/null
}
cd $REPO || exit 2

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT $(host) resume=$RESUME"
active=$(systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}')
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
pgrep -f 'gate_chain\.sh|ab_port1a\.sh|m1_chain\.sh' >/dev/null && { log "REFUSED: another chain runs"; exit 2; }
pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; exit 2; }
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: the build receipt is not passed"; exit 2; }
log "receipt $STATUS: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] &&
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] ||
  { log "REFUSED: the build folder does not hold the receipt binaries"; exit 2; }
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests)"; exit 2; }
git diff --quiet $BASE -- Common SU2_CFD UnitTests || { log "REFUSED: production differs from $BASE (re-check anchors, references)"; exit 2; }
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }
if [ $RESUME = 0 ]; then
  for target in today cyl; do for run in $ORDER; do
    [ ! -e $PORT1/run_m2_${run%_*}_${target}_${run#*_} ] || { log "REFUSED: run_m2_${run%_*}_${target}_${run#*_} exists (use --resume)"; exit 2; }
  done; done
fi

# ---- Prototype driver -----------------------------------------------------------------------------------------------
if [ $RESUME = 1 ] && [ -f $DRIVER ] && [ -f $M2/m2_driver.sha256 ] && [ "$(sha256sum $DRIVER | cut -d' ' -f1)" = "$(cat $M2/m2_driver.sha256)" ]; then
  log "resume: prototype driver $(cut -c1-16 $M2/m2_driver.sha256) reused"
else
  applied=1
  python3 -B $M2/apply_m2.py || { log "apply failed"; exit 3; }
  log "prototype build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $M2/build_probe.log 2>&1; rc=$?
  log "prototype build rc=$rc"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && sha256sum $DRIVER | cut -d' ' -f1 > $M2/m2_driver.sha256 &&
    log "prototype driver $(cut -c1-16 $M2/m2_driver.sha256)"
  restore
  clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
  nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $M2/build_restore.log 2>&1
  log "restore build rc=$?"
  t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
  log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
  [ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "receipt shas verified" || { log "SHA MISMATCH"; exit 6; }
  [ $rc = 0 ] || exit 4
fi
DRIVER_SHA=$(cat $M2/m2_driver.sha256)

# ---- Replays ----------------------------------------------------------------------------------------------------------
for target in today cyl; do
  sensor_var=SENSOR_$target; ref_var=REF_$target
  for run in $ORDER; do
    variant=${run%_*}; k=${run#*_}; label=m2_${variant}_${target}_${k}; case=$PORT1/run_$label
    if [ -e $case ]; then
      if done_run $case $DRIVER_SHA; then log "keep $label (finished with this driver)"; continue; fi
      log "REFUSED: $case exists but is not a finished run of this driver"; exit 7
    fi
    log "start $label $(host)"
    (cd $PORT1 && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor ${!sensor_var} \
       --env SU2_NATIVE_CS1_SPOKE=$variant > $M2/launch_$label.log 2>&1); rc=$?
    mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
    log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh"
    [ $rc = 0 ] || exit 7
    if [ "$variant" = 0 ]; then
      [ "$mesh" = "${!ref_var}" ] || { log "HEAD CONTROL MESH DIFFERS for $target: $mesh != ${!ref_var}"; exit 8; }
      log "$label mesh equals the PORT1A reference"
    fi
  done
done

# ---- Analysis --------------------------------------------------------------------------------------------------------
nice -n 19 python3 -B $M2/analyse_m2.py | tee $M2/analysis.txt
log "chain done"
