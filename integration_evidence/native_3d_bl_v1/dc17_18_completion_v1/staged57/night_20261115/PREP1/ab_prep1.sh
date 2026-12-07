#!/bin/bash
# PREP1 time A/B (report; a time miss alone is OPEN for the user). Copied from SURF1A/ab_surf1a.sh (PORT1A's and
# ab_qc1.sh relabelled); changed: A = build-698 driver (zr_drv/test_driver_surf1a_698, its sha checked against the
# SURF1A build-698 receipt's test_binary_sha256; gate_chain.sh archives it before the build-699 build), B = build-699
# driver (zr_drv/test_driver_prep1_699, a byte copy of the build-699 test binary, made here from the verified build-699
# receipt when absent); two targets: today's sensor (FP0 case B), order A B B A A B (labels SAB<n><A|B>), then the cyl
# sensor (QC3/geo/sensor_cyl.bin), order A B B A (labels SCB<n><A|B>); defaults otherwise. Run folders run_<label>,
# units su2-prep1-<label> (PREP1/run_replay.py --sensor). One replay at a time, nice 19; a failed or not accepted
# replay stops the sequence with OPEN. Per run: accepted, seconds, final cells, mesh sha12, load before/after. PREP1 is
# an identity item, so A and B of one sensor must give the same mesh sha12 (printed; a difference is written as
# "MESH DIFFERS", a finding for the report, not an abort).
# Launch guard: SURF1A/launch_guard.sh (reused by path, the SAME lock as the gate chain and the scratch chain): exit 4
# when started inside an su2-* unit; the launch lock for the whole sequence; before EACH replay, wait until no su2-*
# user unit is active.
# Expected run length: about 60 min (10 replays of about 6 min).
set -u
cd "$(dirname "$0")" || exit 2
NIGHT=$(cd .. && pwd)
. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
D=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
A_DRV=$D/test_driver_surf1a_698
B_DRV=$D/test_driver_prep1_699
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
A_SHA=$(python3 -B -c "import json;print(json.load(open('../SURF1A/build698/build_status.json'))['test_binary_sha256'])") || exit 2
[ "$(sha256sum "$A_DRV" | cut -d' ' -f1)" = "$A_SHA" ] || { echo "$A_DRV is not the build-698 test driver"; exit 2; }
B_SHA=$(nice -n 19 python3 -B -c "import build_fp3;print(build_fp3.verify_build(699)['test_binary_sha256'])") || exit 2
if [ ! -f "$B_DRV" ]; then
  B_SRC=$(python3 -B -c "import json;print(json.load(open('build699/build_status.json'))['test_binary'])") || exit 2
  nice -n 19 cp "$B_SRC" "$B_DRV"
fi
[ "$(sha256sum "$B_DRV" | cut -d' ' -f1)" = "$B_SHA" ] || { echo "$B_DRV is not the build-699 test driver"; exit 2; }
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || { echo "sensor missing"; exit 2; }
guard_lock
run_sequence() {  # run_sequence <label prefix> <sensor> <kinds...>
  local prefix=$1 sensor=$2 n=0 kind label before drv mesh first=; shift 2
  for kind in "$@"; do
    n=$((n+1)); label=${prefix}${n}${kind}
    guard_wait_units
    before=$(cut -d' ' -f1-3 /proc/loadavg)
    if [ $kind = A ]; then drv=$A_DRV; else drv=$B_DRV; fi
    nice -n 19 python3 -B run_replay.py $label --no-perf --driver $drv --sensor "$sensor" > launch_$label.log 2>&1 \
      || { echo "$(date '+%T') $label replay failed rc=$?: A/B sequence incomplete, OPEN"; exit 3; }
    python3 -c "import json,sys;d=json.load(open(sys.argv[1]));sys.exit(0 if d['accepted'] else 1)" run_$label/construction_result.json \
      || { echo "$(date '+%T') $label not accepted: A/B sequence incomplete, OPEN"; exit 3; }
    mesh=$(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12)
    [ -z "$first" ] && first=$mesh
    echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $mesh load_before=$before load_end=$(cut -d' ' -f1-3 /proc/loadavg)$([ "$mesh" = "$first" ] || echo ' MESH DIFFERS')"
  done
}
run_sequence SAB "$SENSOR_TODAY" A B B A A B
run_sequence SCB "$SENSOR_CYL" A B B A
