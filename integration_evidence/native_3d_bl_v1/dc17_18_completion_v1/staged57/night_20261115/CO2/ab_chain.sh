#!/bin/bash
# CO2 clean A/B: A = CO1 build-694 driver (6db5fbab), B = CO1 + forced inlining (56c10c40), order A B B A A B.
set -u
cd $(dirname $0)
for run in A1:co1_694 B1:co2 B2:co2 A2:co1_694 A3:co1_694 B3:co2; do
  label=${run%%:*}; drv=${run##*:}
  echo "$label start $(date +%T) load $(cut -d' ' -f1-3 /proc/loadavg)"
  python3 -B run_replay.py $label --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_$drv > launch_$label.log 2>&1
  echo "$label $(cat run_$label/construction_result.json)"
done
sha256sum run_*/frozen_geometry_accepted.su2
