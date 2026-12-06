#!/bin/bash
# SURF1A time A/B (report; a time miss alone is OPEN for the user). Copied from PORT1A/ab_port1a.sh (ab_qc1.sh
# relabelled); changed: A = build-697 driver (zr_drv/test_driver_port1a_697, its sha checked against the PORT1A build-697
# receipt's test_binary_sha256), B = build-698 driver (zr_drv/test_driver_surf1a_698, a byte copy of the build-698 test
# binary, made here from the verified build-698 receipt when absent); two targets: today's sensor (FP0 case B), order
# A B B A A B (labels SAB<n><A|B>), then the cyl sensor (QC3/geo/sensor_cyl.bin), order A B B A (labels SCB<n><A|B>);
# defaults otherwise. Run folders run_<label>, units su2-surf1a-<label> (run_replay.py --sensor). One replay at a time,
# nice 19; a failed or not accepted replay stops the sequence with OPEN (Codex PORT1A note 5).
# Per run: accepted, seconds, final cells, mesh sha12, load before/after.
# Launch guard (rev 2, Codex SURF1A pass 1 blocker 5): the exclusive guard of gate_chain.sh (launch_guard.sh, sourced
# by both): exit 4 when started inside an su2-* unit; the launch lock for the whole sequence (never interleaved with
# the gate chain); before EACH replay, wait until no su2-* user unit is active.
set -u
cd "$(dirname "$0")" || exit 2
. ./launch_guard.sh || exit 2
guard_refuse_inside_unit
NIGHT=$(cd .. && pwd)
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
A_DRV=$D/test_driver_port1a_697
B_DRV=$D/test_driver_surf1a_698
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
A_SHA=$(python3 -B -c "import json;print(json.load(open('../PORT1A/build697/build_status.json'))['test_binary_sha256'])") || exit 2
[ "$(sha256sum "$A_DRV" | cut -d' ' -f1)" = "$A_SHA" ] || { echo "$A_DRV is not the build-697 test driver"; exit 2; }
B_SHA=$(nice -n 19 python3 -B -c "import build_fp3;print(build_fp3.verify_build(698)['test_binary_sha256'])") || exit 2
if [ ! -f "$B_DRV" ]; then
  B_SRC=$(python3 -B -c "import json;print(json.load(open('build698/build_status.json'))['test_binary'])") || exit 2
  nice -n 19 cp "$B_SRC" "$B_DRV"
fi
[ "$(sha256sum "$B_DRV" | cut -d' ' -f1)" = "$B_SHA" ] || { echo "$B_DRV is not the build-698 test driver"; exit 2; }
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || { echo "sensor missing"; exit 2; }
guard_lock
run_sequence() {  # run_sequence <label prefix> <sensor> <kinds...>
  local prefix=$1 sensor=$2 n=0 kind label before drv; shift 2
  for kind in "$@"; do
    n=$((n+1)); label=${prefix}${n}${kind}
    guard_wait_units
    before=$(cut -d' ' -f1-3 /proc/loadavg)
    if [ $kind = A ]; then drv=$A_DRV; else drv=$B_DRV; fi
    nice -n 19 python3 -B run_replay.py $label --no-perf --driver $drv --sensor "$sensor" > launch_$label.log 2>&1 \
      || { echo "$(date '+%T') $label replay failed rc=$?: A/B sequence incomplete, OPEN"; exit 3; }
    python3 -c "import json,sys;d=json.load(open(sys.argv[1]));sys.exit(0 if d['accepted'] else 1)" run_$label/construction_result.json \
      || { echo "$(date '+%T') $label not accepted: A/B sequence incomplete, OPEN"; exit 3; }
    echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load_before=$before load_end=$(cut -d' ' -f1-3 /proc/loadavg)"
  done
}
run_sequence SAB "$SENSOR_TODAY" A B B A A B
run_sequence SCB "$SENSOR_CYL" A B B A
