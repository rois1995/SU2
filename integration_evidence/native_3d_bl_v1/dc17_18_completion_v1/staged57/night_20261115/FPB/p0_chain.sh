#!/bin/bash
# FPB P0 measurement chain (FPB_PLAN.md rev 3, section 6; modeled on PORT1/port1_chain.sh and CS1/M1/m1_chain.sh):
#   preflight -> save the build-697 control driver -> apply_fpb_p0.py (rev-3 staged code + scratch SU2_NATIVE_FPB_CHUNK
#   override + FPB_P0 path row) -> build test_driver (nice 19, -j 3) -> save the probe driver -> restore the exact files
#   (trap on exit) -> clean check -> rebuild SU2_CFD + test_driver and verify the build-697 shas ->
#   block 1 per target (today, then cyl): control, K=32, K=1, control -> analyse_p0.py target (a target whose controls
#   are not comparable is repeated once) -> analyse_p0.py decide 1 -> block 2 (K=256, K=8) only if no K passes both.
# Every replay: FPB/run_replay.py (copy of PORT1/run_replay.py, unit su2-fpb-<label>, folder FPB/run_<label>), 6 ranks,
# nice 19, one at a time. Controls run the saved build-697 driver; candidates the probe driver with
# --env SU2_NATIVE_FPB_CHUNK=K (the harness passes only SU2_NATIVE_* keys, so the plan's SU2_FPB_CHUNK carries the prefix).
# Start it only when no other heavy job runs: it shares the build folder $B.
# Usage: cd <night>/FPB && nohup ./p0_chain.sh >> p0_chain.log 2>&1 &
#        ./p0_chain.sh --runs-only   (resume: skips the build stage; needs the saved drivers and p0_drivers.txt;
#                                     complete run folders are kept, an incomplete one refuses)
# Exit: 0 a K passes both (see p0_result.json); 2 preflight; 3 apply; 4 probe build; 5 restore; 6 restored shas;
#       7 a control replay failed or its driver differs; 8 identity or harness failure (R5: P0 stops, evidence kept);
#       9 low memory before a replay; 10 no K passes both after block 2 (FPB stops); 11 a target's controls are not
#       comparable twice (P0 OPEN for the user).
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
FPB=$NIGHT/FPB
STATUS=$NIGHT/PORT1A/build697/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
PROBE=$D/test_driver_fpbp0
CONTROL=$D/test_driver_fpbp0_control697
DRIVERS=$FPB/p0_drivers.txt
BASE=9f080d5b94
FILES="Common/include/adaptation/CNativeAffineReference.hpp Common/src/adaptation/CNativeAffineReference.cpp
Common/include/adaptation/CNativeBoundaryParameters3D.hpp Common/src/adaptation/CNativeBoundaryParameters3D.cpp
Common/src/adaptation/CNativeEngine3D.cpp"
REF_today=3ef2a8ae6d40
REF_cyl=a885a3a89b2b
SENSOR_today=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_cyl=$NIGHT/QC3/geo/sensor_cyl.bin
MIN_AVAILABLE_KB=$((12 * 1024 * 1024))   # 12 GiB free before a replay (the job peak sum is about 9.3 GB)
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

log() { echo "$(date '+%F %T') $*"; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
sha() { sha256sum "$1" | cut -d' ' -f1; }
applied=0
restore() { [ $applied = 1 ] && git checkout -- $FILES && applied=0; true; }
trap restore EXIT
cd $REPO || exit 2
exec 9> $FPB/.p0_chain.lock
flock -n 9 || { log "REFUSED: another p0_chain.sh holds the lock"; exit 2; }

no_heavy_job() {
  local active
  active=$(systemctl --user list-units --state=active,activating --no-legend --plain --no-pager 'su2-*' | awk '{print $1}')
  [ -z "$active" ] || { log "REFUSED: active units: $active"; return 1; }
  pgrep -f 'gate_chain\.sh|ab_port1a\.sh|m1_chain\.sh|port1_chain\.sh|scratch_chain\.sh' >/dev/null &&
    { log "REFUSED: another chain runs"; return 1; }
  pgrep -x ninja >/dev/null && { log "REFUSED: a ninja build runs"; return 1; }
  return 0
}

# ---- Preflight ------------------------------------------------------------------------------------------------------
log "PREFLIGHT $(host)"
no_heavy_job || exit 2
[ -f "$STATUS" ] || { log "REFUSED: $STATUS missing"; exit 2; }
read -r PASSED SHA_SOLVER SHA_DRIVER < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'])" "$STATUS") || exit 2
[ "$PASSED" = True ] || { log "REFUSED: build 697 receipt not passed"; exit 2; }
log "build 697 shas: SU2_CFD ${SHA_SOLVER:0:16} test_driver ${SHA_DRIVER:0:16}"
clean || { log "REFUSED: tree not clean (Common SU2_CFD UnitTests)"; exit 2; }
git diff --quiet $BASE -- $FILES || { log "REFUSED: the FPB files differ from $BASE"; exit 2; }
(cd $FPB/staged_code && sha256sum --quiet -c ../reviews/staged_code_rev3.sha256) || { log "REFUSED: rev-3 manifest check failed"; exit 2; }
[ -f "$SENSOR_today" ] && [ -f "$SENSOR_cyl" ] || { log "REFUSED: sensor missing"; exit 2; }
(cd $FPB && python3 -B -m py_compile analyse_p0.py run_replay.py apply_fpb_p0.py) || exit 2

if [ "${1:-}" != "--runs-only" ]; then
  [ "$(sha $B/SU2_CFD/src/SU2_CFD)" = "$SHA_SOLVER" ] && [ "$(sha $B/UnitTests/test_driver)" = "$SHA_DRIVER" ] ||
    { log "REFUSED: the build folder does not hold the build-697 binaries"; exit 2; }
  [ ! -e "$DRIVERS" ] || { log "REFUSED: $DRIVERS exists (use --runs-only to resume)"; exit 2; }
  cp $B/UnitTests/test_driver $CONTROL && [ "$(sha $CONTROL)" = "$SHA_DRIVER" ] || { log "control copy failed"; exit 2; }
  log "control driver saved: $CONTROL ${SHA_DRIVER:0:16}"

  # ---- Apply, build the probe driver, restore, rebuild build 697 ----------------------------------------------------
  applied=1
  python3 -B $FPB/apply_fpb_p0.py $REPO || { log "apply failed"; exit 3; }
  log "probe build start $(host)"
  nice -n 19 $NINJA -C $B -j 3 UnitTests/test_driver > $FPB/p0_build_probe.log 2>&1; rc=$?
  log "probe build rc=$rc $(host)"
  [ $rc = 0 ] && cp $B/UnitTests/test_driver $PROBE && log "probe driver $(sha $PROBE | cut -c1-16)"
  restore
  clean && log "sources restored clean" || { log "RESTORE FAILED"; exit 5; }
  nice -n 19 $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $FPB/p0_build_restore.log 2>&1
  log "restore build rc=$? $(host)"
  t=$(sha $B/UnitTests/test_driver); s=$(sha $B/SU2_CFD/src/SU2_CFD)
  log "restored test_driver ${t:0:16} SU2_CFD ${s:0:16}"
  [ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && log "build-697 shas verified" || { log "SHA MISMATCH"; exit 6; }
  [ $rc = 0 ] || exit 4
  printf 'control %s\nprobe %s\n' "$SHA_DRIVER" "$(sha $PROBE)" > $DRIVERS
fi
[ -f "$DRIVERS" ] || { log "REFUSED: $DRIVERS missing (the build stage has not run)"; exit 2; }
SHA_PROBE=$(awk '$1=="probe"{print $2}' $DRIVERS)
[ "$(awk '$1=="control"{print $2}' $DRIVERS)" = "$SHA_DRIVER" ] || { log "REFUSED: $DRIVERS names another control"; exit 2; }

# ---- One replay -----------------------------------------------------------------------------------------------------
# replay <label> <target> <control|K>: returns 0 when the run folder is complete (kept from an earlier start or new).
replay() {
  local label=$1 target=$2 kind=$3 case=$FPB/run_$1 driver want sensor_var=SENSOR_$2 ref_var=REF_$2 rc mesh
  local args=()
  if [ "$kind" = control ]; then driver=$CONTROL; want=$SHA_DRIVER
  else driver=$PROBE; want=$SHA_PROBE; args=(--env SU2_NATIVE_FPB_CHUNK=$kind); fi
  if [ -e $case ]; then
    rc=$(python3 -B -c "import json,sys;print(json.load(open(sys.argv[1])).get('returncode'))" $case/launch.json 2>/dev/null)
    [ "$rc" = 0 ] && { log "keep $label (complete)"; return 0; }
    log "REFUSED: $case exists and is not complete"; exit 2
  fi
  [ "$(sha $driver)" = "$want" ] || { log "DRIVER DIFFERS for $label: $driver"; exit 7; }
  no_heavy_job || exit 2
  [ "$(awk '/MemAvailable/{print $2}' /proc/meminfo)" -ge $MIN_AVAILABLE_KB ] || { log "LOW MEMORY before $label: $(host)"; exit 9; }
  log "start $label driver=${want:0:16} ${args[*]} $(host)"
  (cd $FPB && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $driver --sensor ${!sensor_var} "${args[@]}" \
     > $FPB/launch_$label.log 2>&1); rc=$?
  mesh=$(sha256sum $case/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)
  log "$label rc=$rc $(cat $case/construction_result.json 2>/dev/null) mesh=$mesh $(host)"
  if [ "$kind" = control ]; then
    [ $rc = 0 ] || { log "CONTROL FAILED: $label"; exit 7; }
    [ "$mesh" = "${!ref_var}" ] || { log "CONTROL MESH DIFFERS for $label: $mesh != ${!ref_var}"; exit 8; }
  fi
  # A candidate failure or mesh difference is kept: analyse_p0.py reports it as an identity failure (exit 8 below).
  return 0
}

# block <B> <K1> <K2>: per target, control, K1, K2, control; a target whose controls are not comparable repeats once.
block() {
  local b=$1 k1=$2 k2=$3 target attempt rc
  for target in today cyl; do
    for attempt in 1 2; do
      for role in c1 k$k1 k$k2 c2; do
        case $role in c*) replay p0_b${b}a${attempt}_${target}_$role $target control ;;
                      *) replay p0_b${b}a${attempt}_${target}_$role $target ${role#k} ;; esac
      done
      (cd $FPB && nice -n 19 python3 -B analyse_p0.py target $b $attempt $target > $FPB/p0_b${b}a${attempt}_$target.json)
      rc=$?
      log "block $b attempt $attempt $target: analyse rc=$rc (0 usable, 3 controls not comparable, 4 failure)"
      case $rc in
        0) break ;;
        3) [ $attempt = 2 ] && { log "P0 OPEN: $target controls not comparable twice in block $b"; exit 11; } ;;
        *) log "IDENTITY OR HARNESS FAILURE in block $b $target (R5: P0 stops; evidence kept)"; exit 8 ;;
      esac
    done
  done
}

# ---- Blocks ---------------------------------------------------------------------------------------------------------
block 1 32 1
(cd $FPB && nice -n 19 python3 -B analyse_p0.py decide 1); rc=$?
log "block 1 decision rc=$rc"
if [ $rc = 10 ]; then
  block 2 256 8
  (cd $FPB && nice -n 19 python3 -B analyse_p0.py decide 2); rc=$?
  log "block 2 decision rc=$rc"
fi
(cd $FPB && nice -n 19 python3 -B analyse_p0.py report | tee $FPB/p0_analysis.txt)
case $rc in
  0) log "P0 done: a K passes both targets (p0_result.json)"; exit 0 ;;
  10) log "P0 done: no K passes both targets after block 2 (FPB stops before release)"; exit 10 ;;
  *) log "P0 decision failed rc=$rc"; exit 8 ;;
esac
