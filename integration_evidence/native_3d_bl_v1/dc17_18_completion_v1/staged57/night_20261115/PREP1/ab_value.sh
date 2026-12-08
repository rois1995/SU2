#!/bin/bash
# PREP1 value question (2026-12-07): ST1 (today's sensor, frozen G5 event 1) back to back, A = installed build-698
# test driver (sha = SURF1A build-698 receipt), B = scratch-5 driver zr_drv/test_driver_prep1s (sha from
# scratch_chain5.log). Order A B A B, labels V<n><A|B>, run folders run_<label>, units su2-prep1-<label> (run_replay.py,
# MemoryMax=19G, nice 19). Host sampled before each replay. Copied from ab_prep1.sh; read-only on the source tree.
set -u
cd "$(dirname "$0")" || exit 2
NIGHT=$(cd .. && pwd)
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
A_DRV=$REPO/integration_evidence/build-integrated-v3-p5-20261114/UnitTests/test_driver
B_DRV=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_prep1s
A_SHA=$(python3 -B -c "import json;print(json.load(open('../SURF1A/build698/build_status.json'))['test_binary_sha256'])") || exit 2
B_SHA=127144a45620b8f52a3319f3b522f086092aad4121ebcad6fede9fa293388129
[ "$(sha256sum "$A_DRV" | cut -d' ' -f1)" = "$A_SHA" ] || { echo "A is not build 698"; exit 2; }
[ "$(sha256sum "$B_DRV" | cut -d' ' -f1)" = "$B_SHA" ] || { echo "B is not scratch 5"; exit 2; }
SENSOR=$NIGHT/FP0/cases/B/sensor.bin
guard_lock
n=0
for kind in A B A B; do
  n=$((n+1)); label=V${n}${kind}
  guard_wait_units
  if [ $kind = A ]; then drv=$A_DRV; else drv=$B_DRV; fi
  echo "$(date '+%T') start $label load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ') heavy=$(ps -eo pcpu= | awk '$1>50' | wc -l)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $drv --sensor "$SENSOR" > launch_$label.log 2>&1 \
    || { echo "$(date '+%T') $label replay failed rc=$?"; exit 3; }
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load_end=$(cut -d' ' -f1-3 /proc/loadavg)"
done
echo "$(date '+%T') done"
