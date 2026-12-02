#!/bin/bash
# QC0 clean A/B: A = build-695 driver (CO2, no closure), B = prototype V3 driver (QC=1 QCV=3); order A B B A A B.
set -u
cd "$(dirname "$0")"
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
n=0
for kind in A B B A A B; do
  n=$((n+1)); label=AB${n}${kind}
  if [ $kind = A ]; then
    env -u QC -u QCV python3 -B run_replay.py $label --no-perf --driver $D/test_driver_co2 > launch_$label.log 2>&1
  else
    QC=1 QCV=3 python3 -B run_replay.py $label --no-perf --driver $D/test_driver_qc3 > launch_$label.log 2>&1
  fi
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/m6.su2 | cut -c1-12) load_end=$(cut -d' ' -f1 /proc/loadavg)"
done
