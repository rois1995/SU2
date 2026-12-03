#!/bin/bash
# QC2 clean A/B: A = build-695 driver (baseline), B = F1 prototype (QC1 closure + far-face moves + surface edge flips).
set -u
cd "$(dirname "$0")"
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
n=0
for kind in A B B A A B; do
  n=$((n+1)); label=FAB${n}${kind}; before=$(cut -d' ' -f1 /proc/loadavg)
  if [ $kind = A ]; then
    python3 -B run_replay.py $label --no-perf --driver $D/test_driver_co2 > launch_$label.log 2>&1
  else
    python3 -B run_replay.py $label --no-perf --driver $D/test_driver_qc2flip --env SU2_NATIVE_QC2_MOVE=2 --env SU2_NATIVE_QC2_FLIP=1 > launch_$label.log 2>&1
  fi
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load_before=$before load_end=$(cut -d' ' -f1 /proc/loadavg)"
done
