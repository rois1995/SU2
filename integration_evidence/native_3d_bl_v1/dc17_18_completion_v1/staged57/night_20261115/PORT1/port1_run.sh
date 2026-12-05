#!/bin/bash
# PORT1: one replay run of the probe binary. Usage: port1_run.sh <variant 0|A|AB|B|ABp|Bp> <today|cyl> <repeat k>.
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/PORT1
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
v=$1; s=$2; k=$3
case $s in
  today) SENSOR=$N/../FP0/cases/B/sensor.bin ;;
  cyl) SENSOR=$N/../QC3/geo/sensor_cyl.bin ;;
  *) echo "unknown sensor $s"; exit 2 ;;
esac
label=${v}_${s}_${k}
echo "$(date '+%F %T') start $label load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"
cd $N && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $D/test_driver_port1 --sensor $SENSOR \
  --env SU2_NATIVE_PORT1=$v > launch_$label.log 2>&1
rc=$?
echo "$(date '+%F %T') $label rc=$rc $(cat run_$label/construction_result.json 2>/dev/null) $(sha256sum run_$label/frozen_geometry_accepted.su2 2>/dev/null | cut -c1-12)"
exit $rc
