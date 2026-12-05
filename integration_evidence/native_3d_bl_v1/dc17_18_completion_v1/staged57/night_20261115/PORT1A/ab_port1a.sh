#!/bin/bash
# PORT1A time A/B (report; a time miss alone is OPEN for the user), ab_qc1.sh relabelled: clean replays of G5 event 1,
# A = build-696 driver (test_driver_qc1_696, the QC1 build-696 test binary), B = build-697 driver (test_driver_port1a_697,
# a byte copy of the build-697 test binary, made here from the verified build-697 receipt when absent), order A B B A A B,
# defaults. Run folders run_PAB<n><A|B>, units su2-p1a-PAB<n><A|B> (run_replay.py). One replay at a time, nice 19.
set -u
cd "$(dirname "$0")"
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
A_DRV=$D/test_driver_qc1_696
B_DRV=$D/test_driver_port1a_697
A_SHA=$(python3 -B -c "import json;print(json.load(open('../QC1/build696/build_status.json'))['test_binary_sha256'])") || exit 2
[ "$(sha256sum "$A_DRV" | cut -d' ' -f1)" = "$A_SHA" ] || { echo "$A_DRV is not the build-696 test driver"; exit 2; }
B_SHA=$(nice -n 19 python3 -B -c "import build_fp3;print(build_fp3.verify_build(697)['test_binary_sha256'])") || exit 2
if [ ! -f "$B_DRV" ]; then
  B_SRC=$(python3 -B -c "import json;print(json.load(open('build697/build_status.json'))['test_binary'])") || exit 2
  nice -n 19 cp "$B_SRC" "$B_DRV"
fi
[ "$(sha256sum "$B_DRV" | cut -d' ' -f1)" = "$B_SHA" ] || { echo "$B_DRV is not the build-697 test driver"; exit 2; }
n=0
for kind in A B B A A B; do
  n=$((n+1)); label=PAB${n}${kind}; before=$(cut -d' ' -f1-3 /proc/loadavg)
  if [ $kind = A ]; then drv=$A_DRV; else drv=$B_DRV; fi
  python3 -B run_replay.py $label --no-perf --driver $drv > launch_$label.log 2>&1 \
    || { echo "$(date '+%T') $label replay failed rc=$?: A/B sequence incomplete, OPEN"; exit 3; }
  python3 -c "import json,sys;d=json.load(open(sys.argv[1]));sys.exit(0 if d['accepted'] else 1)" run_$label/construction_result.json \
    || { echo "$(date '+%T') $label not accepted: A/B sequence incomplete, OPEN"; exit 3; }
  echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load_before=$before load_end=$(cut -d' ' -f1-3 /proc/loadavg)"
done
