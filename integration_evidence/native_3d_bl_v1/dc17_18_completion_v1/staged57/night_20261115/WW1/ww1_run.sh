#!/bin/bash
# Run WW1 prototype matrix sequentially (max 6 cores, nice 19, capped units, launch_guard).
set -u
cd "$(dirname "$0")" || exit 2
NIGHT=$(cd .. && pwd)
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock

SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
DRV=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_ww1
[ -x "$DRV" ] || { echo "missing $DRV"; exit 2; }

run_one() {
  local label=$1 var=$2 sensor=$3
  if [ -d "run_$label" ]; then
    echo "$(date '+%T') SKIP existing run_$label"
    return 0
  fi
  guard_wait_units
  echo "$(date '+%T') START $label var=$var"
  nice -n 19 python3 -B run_replay.py "$label" --driver "$DRV" --sensor "$sensor" --env "SU2_NATIVE_WW1=$var" > "launch_${label}.log" 2>&1
  rc=$?
  echo "$(date '+%T') END $label rc=$rc"
}

# Screening matrix: 0 (control), V1, V2, V3 on today, then on cyl
for var in 0 V1 V2 V3; do
  run_one "T_${var}_1" "$var" "$SENSOR_TODAY"
done
for var in 0 V1 V2 V3; do
  run_one "C_${var}_1" "$var" "$SENSOR_CYL"
done

python3 -B analyse_ww1.py | tee results_screen.txt
