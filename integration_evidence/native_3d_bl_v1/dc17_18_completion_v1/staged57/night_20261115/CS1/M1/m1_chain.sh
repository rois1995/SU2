#!/bin/bash
# CS1 M1 print-only probe chain (modeled on PORT1/port1_chain.sh and CS1/probe2_chain.sh):
#   preflight -> apply_m1.py -> build test_driver (nice 19, -j 3) -> save the probe driver in compile-tmp ->
#   restore the exact files -> clean check -> rebuild SU2_CFD + test_driver and verify the build-697 shas ->
#   replays today and cyl once each with PORT1/run_replay.py (units su2-port1-m1_*) -> mesh identity -> analyse_m1.py.
# The probe is print-only: both replay meshes must equal the PORT1A references (variant A = PORT1A production):
#   today 3ef2a8ae6d40, cyl a885a3a89b2b.
# Start it only when the PORT1A gate chain (and ab_port1a.sh) has ended: it shares the build folder $B.
# Usage: cd <night>/CS1/M1 && nohup ./m1_chain.sh >> m1_chain.log 2>&1 &
# Exit: 0 done (see the analysis); 2 preflight; 3 apply; 4 probe build; 5 restore; 6 restored shas; 7 replay;
#       8 a mesh differs (the probe changed behaviour: its counts are not valid).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
M1=$NIGHT/CS1/M1
PORT1=$NIGHT/PORT1
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_cs1m1
PRODUCTION=ef1bfee226
FILES="Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp
Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp"
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && applied=0; true; }
trap restore EXIT
cd $REPO || exit 2

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT $(host)"
active=$(systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}')
[ -z "$active" ] || { log "REFUSED: active units: $active"; exit 2; }
pgrep -f 'PORT1A/(gate_chain|ab_port1a)\.sh|gate_chain\.sh|ab_port1a\.sh' >/dev/null && { log "REFUSED: a PORT1A chain runs"; exit 2; }
pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; exit 2; }
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing (build 697 not done)"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: build 697 receipt not passed"; exit 2; }
log "build 697 shas: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] &&
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] ||
  { log "REFUSED: the build folder does not hold the build-697 binaries"; exit 2; }
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests)"; exit 2; }
git diff --quiet $PRODUCTION -- $FILES || { log "REFUSED: the probed files differ from $PRODUCTION"; exit 2; }
for s in today cyl; do
  [ ! -e $PORT1/run_m1_$s ] || { log "REFUSED: $PORT1/run_m1_$s exists"; exit 2; }
done
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }

# ---- Apply, build the probe driver, restore, rebuild build 697 ------------------------------------------------------
applied=1
python3 -B $M1/apply_m1.py || { log "apply failed"; exit 3; }
log "probe build start $(host)"
nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $M1/build_probe.log 2>&1; rc=$?
log "probe build rc=$rc"
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && log "probe driver $(sha256sum $DRIVER | cut -c1-16)"
restore
clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $M1/build_restore.log 2>&1
log "restore build rc=$?"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
[ $rc = 0 ] || exit 4

# ---- Replays (one each, PORT1 harness, unit su2-port1-m1_<target>) --------------------------------------------------
for target in today cyl; do
  sensor_var=SENSOR_$target; ref_var=REF_$target
  log "start m1_$target $(host)"
  (cd $PORT1 && nice -n 19 python3 -B run_replay.py m1_$target --no-perf --driver $DRIVER --sensor ${!sensor_var} \
     > $M1/launch_m1_$target.log 2>&1); rc=$?
  mesh=$(sha256sum $PORT1/run_m1_$target/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "m1_$target rc=$rc $(cat $PORT1/run_m1_$target/construction_result.json 2>/dev/null) mesh=$mesh"
  [ $rc = 0 ] || exit 7
  [ "$mesh" = "${!ref_var}" ] || { log "MESH DIFFERS for $target: $mesh != ${!ref_var}"; exit 8; }
  log "m1_$target mesh equals the PORT1A reference"
done

# ---- Analysis --------------------------------------------------------------------------------------------------------
nice -n 19 python3 -B $M1/analyse_m1.py | tee $M1/analysis.txt
log "chain done"
