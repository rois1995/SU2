#!/bin/bash
# QC1 section 5 item 6 (report): clean A/B replays of G5 event 1, A = build-695 driver (test_driver_co2),
# B = build-696 driver (test_driver_qc1_696, a byte copy of the build-696 test binary), order A B B A A B, defaults.
set -u
cd "$(dirname "$0")"
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
n=0
for kind in A B B A A B; do
  n=$((n+1)); label=QAB${n}${kind}; before=$(cut -d' ' -f1-3 /proc/loadavg)
  if [ $kind = A ]; then drv=$D/test_driver_co2; else drv=$D/test_driver_qc1_696; fi
  python3 -B run_replay.py $label --no-perf --driver $drv > launch_$label.log 2>&1
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load_before=$before load_end=$(cut -d' ' -f1-3 /proc/loadavg)"
done
