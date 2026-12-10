#!/bin/bash
# Production A/B and repeatability verification: A = build 702 (test_driver_mem_702), B = WW1 production test_driver.
# No SU2_NATIVE_WW1 env var passed (tests production default Mode S path).
# Max 6 cores, nice 19, capped units, launch_guard.
set -u
cd "$(dirname "$0")" || exit 2
NIGHT=$(cd .. && pwd)
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock

SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
A_DRV=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_mem_702
B_DRV=$REPO/integration_evidence/build-integrated-v3-p5-20261114/UnitTests/test_driver
[ -x "$A_DRV" ] && [ -x "$B_DRV" ] || { echo "missing driver"; exit 2; }

run_one() {
  local label=$1 drv=$2 sensor=$3
  if [ -d "run_$label" ]; then
    echo "$(date '+%T') SKIP existing run_$label"
    return 0
  fi
  guard_wait_units
  echo "$(date '+%T') START $label load=$(cut -d' ' -f1-3 /proc/loadavg)"
  nice -n 19 python3 -B run_replay.py "$label" --driver "$drv" --sensor "$sensor" > "launch_${label}.log" 2>&1
  rc=$?
  echo "$(date '+%T') END $label rc=$rc load=$(cut -d' ' -f1-3 /proc/loadavg)"
}

# Interleaved B A B on today, then B A B on cyl
run_one "PROD_T_B1" "$B_DRV" "$SENSOR_TODAY"
run_one "PROD_T_A1" "$A_DRV" "$SENSOR_TODAY"
run_one "PROD_T_B2" "$B_DRV" "$SENSOR_TODAY"

run_one "PROD_C_B1" "$B_DRV" "$SENSOR_CYL"
run_one "PROD_C_A1" "$A_DRV" "$SENSOR_CYL"
run_one "PROD_C_B2" "$B_DRV" "$SENSOR_CYL"

python3 -B analyse_ww1.py | tee results_prod_ab.txt
