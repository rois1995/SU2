#!/bin/bash
# Repeat 2 (2026-12-10 17:00, user order "redo it now"): same script, labels MAR / MCR, low host load.
# MEM time and memory A/B (report; a time miss alone is OPEN for the user; MEM_READINGS.txt RM-6). Copied from
# GB3/ab_gb3.sh; changed: A = build-701 driver (zr_drv/test_driver_gb3_701, its sha checked against the GB3 build-701
# receipt's test_binary_sha256), B = build-702 driver (zr_drv/test_driver_mem_702, a byte copy of the build-702 test
# binary, made here from the verified build-702 receipt when absent); labels MAB<n><A|B> (today) and MCB<n><A|B> (cyl);
# units su2-mem-<label> (MEM/run_replay.py). Each line also reports the job peak: the largest job_peak_rss of the bare
# NATIVE3D rows of rank 0 (the production row: the sum over the six ranks of their VmHWM at that sample, MiB). MEM is an
# identity item for meshes: A and B of one sensor must give the same mesh sha12 ("MESH DIFFERS" is a finding, not an
# abort). Expected: time about equal; job peak lower by about 0.6 GiB today / 1.0 GiB cyl (the MEM1..MEM4 scratch).
# Build 701 was compiled with the libc 8.12 headers, build 702 with 8.13 (RM-4): part of the A/B difference.
# The GB3 text follows (read GB3 -> MEM, 700 -> 701, 701 -> 702, GAB / GCB -> MAB / MCB).
# GB3 time A/B (report; a time miss alone is OPEN for the user). Copied from F1/ab_f1.sh; changed: A = build-700 driver
# (zr_drv/test_driver_f1_700, its sha checked against the F1 build-700 receipt's test_binary_sha256; F1's ab_f1.sh
# archived it, GB3's gate_chain.sh re-checks it before the build-701 build), B = build-701 driver
# (zr_drv/test_driver_gb3_701, a byte copy of the build-701 test binary, made here from the verified build-701 receipt
# when absent); the same two targets and orders: today's sensor (FP0 case B), A B B A A B (labels GAB<n><A|B>), then
# the cyl sensor (QC3/geo/sensor_cyl.bin), A B B A (labels GCB<n><A|B>); run folders run_<label>, units su2-gb3-<label>
# (GB3/run_replay.py --sensor, capped units). GB3 is an identity item: A and B of one sensor must give the same mesh
# sha12 ("MESH DIFFERS" is a finding for the report, not an abort). Expected: B faster by about 20 s on today's sensor
# and about 19 s on the cyl sensor (the scratch BT1 / BC1 against F1's FT1 / FC1: 262.5 vs 283.4 s, 380.1 vs 398.8 s).
# Launch guard: SURF1A/launch_guard.sh (the SAME lock as the gate chain): exit 4 inside an su2-* unit; the launch lock
# for the whole sequence; before EACH replay, wait until no su2-* user unit is active.
# Expected run length: about 60 min (10 replays of about 6 min). The F1 text follows (read F1 -> GB3, 699 -> 700,
# 700 -> 701, FAB / FCB -> GAB / GCB).
# F1 time A/B (report; a time miss alone is OPEN for the user). Copied from PREP1/ab_prep1.sh; changed: A = build-699
# driver (zr_drv/test_driver_prep1_699, its sha checked against the PREP1 build-699 receipt's test_binary_sha256;
# PREP1's chain archived it, F1's gate_chain.sh re-checks it before the build-700 build), B = build-700 driver
# (zr_drv/test_driver_f1_700, a byte copy of the build-700 test binary, made here from the verified build-700 receipt
# when absent); the same two targets and orders: today's sensor (FP0 case B), A B B A A B (labels FAB<n><A|B>), then
# the cyl sensor (QC3/geo/sensor_cyl.bin), A B B A (labels FCB<n><A|B>); defaults otherwise. Run folders run_<label>,
# units su2-f1-<label> (F1/run_replay.py --sensor, capped units). One replay at a time, nice 19; a failed or not
# accepted replay stops the sequence with OPEN. Per run: accepted, seconds, final cells, mesh sha12, load before/after.
# F1 is an identity item, so A and B of one sensor must give the same mesh sha12 (printed; a difference is written as
# "MESH DIFFERS", a finding for the report, not an abort). Expected: B faster by about 35 s on today's sensor and
# about 16 s on the cyl sensor (the scratch FT1 / FC1 against ST1 / SC1).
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
A_DRV=$D/test_driver_gb3_701
B_DRV=$D/test_driver_mem_702
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
A_SHA=$(python3 -B -c "import json;print(json.load(open('../GB3/build701/build_status.json'))['test_binary_sha256'])") || exit 2
[ "$(sha256sum "$A_DRV" | cut -d' ' -f1)" = "$A_SHA" ] || { echo "$A_DRV is not the build-701 test driver"; exit 2; }
B_SHA=$(nice -n 19 python3 -B -c "import build_fp3;print(build_fp3.verify_build(702)['test_binary_sha256'])") || exit 2
if [ ! -f "$B_DRV" ]; then
  B_SRC=$(python3 -B -c "import json;print(json.load(open('build702/build_status.json'))['test_binary'])") || exit 2
  nice -n 19 cp "$B_SRC" "$B_DRV"
fi
[ "$(sha256sum "$B_DRV" | cut -d' ' -f1)" = "$B_SHA" ] || { echo "$B_DRV is not the build-702 test driver"; exit 2; }
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || { echo "sensor missing"; exit 2; }
guard_lock
job_peak() {  # the largest job_peak_rss of rank 0's bare NATIVE3D rows, MiB (the production job-peak row)
  python3 - "$1/rank_output/1/rank.0/stdout" <<'PYEOF'
import re, sys
values = [int(m.group(1)) for line in open(sys.argv[1], errors='replace')
          for m in re.finditer(r'NATIVE3D rank=\S+ .*?\bjob_peak_rss=(\d+)', line)]
print(round(max(values) / 2**20, 1) if values else 'missing')
PYEOF
}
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
    echo "$(date '+%T') $label $(python3 -c "import json;d=json.load(open('run_$label/construction_result.json'));print(d['accepted'],round(d['seconds'],1),d['final_cells'])") $mesh job_peak_MiB=$(job_peak run_$label) load_before=$before load_end=$(cut -d' ' -f1-3 /proc/loadavg)$([ "$mesh" = "$first" ] || echo ' MESH DIFFERS')"
  done
}
run_sequence MAR "$SENSOR_TODAY" A B B A A B
run_sequence MCR "$SENSOR_CYL" A B B A
