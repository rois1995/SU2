#!/bin/bash
# Back-to-back repeat & A/B of V1 vs V2 on today and cyl (4 runs, max 6 cores, nice 19, capped units).
set -u
cd "$(dirname "$0")" || exit 2
NIGHT=$(cd .. && pwd)
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock

SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
DRV=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_ww1

run_one() {
  local label=$1 var=$2 sensor=$3
  if [ -d "run_$label" ]; then
    echo "$(date '+%T') SKIP existing run_$label"
    return 0
  fi
  guard_wait_units
  echo "$(date '+%T') START $label var=$var load=$(cut -d' ' -f1-3 /proc/loadavg)"
  nice -n 19 python3 -B run_replay.py "$label" --driver "$DRV" --sensor "$sensor" --env "SU2_NATIVE_WW1=$var" > "launch_${label}.log" 2>&1
  rc=$?
  echo "$(date '+%T') END $label rc=$rc load=$(cut -d' ' -f1-3 /proc/loadavg)"
}

# Interleaved V2 / V1 on today, then V2 / V1 on cyl (also checks mesh repeatability vs *_1)
run_one "T_V2_2" "V2" "$SENSOR_TODAY"
run_one "T_V1_2" "V1" "$SENSOR_TODAY"
run_one "C_V2_2" "V2" "$SENSOR_CYL"
run_one "C_V1_2" "V1" "$SENSOR_CYL"

python3 -B analyse_ww1.py | tee results_v1_v2.txt
