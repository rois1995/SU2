#!/bin/bash
# MEM2-P measurement (print-only lab probe; scratch build only). The tree already holds MEM1 staged code + the MEM1
# probe overlay + the MEM2-P probe sites (probe_overlay/, probe_overlay.sha256): reader slices, the reassessment donor
# sources and the donor build. This script checks those pins, builds the probe driver (capped unit, -j3), and runs the
# frozen G5 event-1 replays at probe level 2 (interval peaks) with SU2_NATIVE_MEM1_NOTRIM=1 (= the final MEM1 code):
#   PT2 today, PC2 cyl. Each mesh must be the reference mesh. The tree is NOT restored here (the MEM2 chain does it).
# Start (outside any su2-* unit):
#   P=<this folder>; systemd-run --user --unit=mem2p-measure --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$P /bin/bash -c "$P/mem2p_measure.sh > $P/measure.log 2>&1"
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
P=$NIGHT/MEM2/P
S=$NIGHT/MEM2/S
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
ZR=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
PROBE_DRIVER=$ZR/test_driver_mem2p
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
fail() { echo "$(date '+%T') MEM2-P FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock
echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
cd $REPO
while read -r f; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "$(grep " $(basename $f)\$" $P/probe_overlay.sha256 | cut -d' ' -f1)" ] \
    || fail "$f is not the pinned probe file"
done < $P/probe_overlay_files.txt
for label in PT2 PC2; do [ ! -e "$S/run_$label" ] || fail "$S/run_$label exists"; done
echo "$(date '+%T') build start $(host)"
(cd $P && capped su2-mem2p-build $NINJA -C $B -j 3 UnitTests/test_driver > $P/probe_build.log 2>&1) \
  || { grep -m8 -A5 'error:' $P/probe_build.log; fail "probe build"; }
cp $B/UnitTests/test_driver $PROBE_DRIVER && echo "$(date '+%T') driver $PROBE_DRIVER $(sha256sum $PROBE_DRIVER | cut -d' ' -f1)"
bad=
replay() {  # replay <label> <sensor> <expected mesh>
  local label=$1 sensor=$2 expected=$3
  guard_wait_units
  echo "$(date '+%T') start $label $(host)"
  (cd $S && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $PROBE_DRIVER --sensor $sensor \
    --env SU2_NATIVE_MEM1_PROBE=2 --env SU2_NATIVE_MEM1_NOTRIM=1 > $S/launch_$label.log 2>&1) || bad="$bad $label:rc"
  [ -s $S/run_$label/frozen_geometry_accepted.su2 ] || { bad="$bad $label:mesh"; return; }
  local mesh
  mesh=$(sha256sum $S/run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat $S/run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || bad="$bad $label:mesh_differs"
}
replay PT2 $SENSOR_TODAY $EXPECTED_TODAY
replay PC2 $SENSOR_CYL $EXPECTED_CYL
echo "$(date '+%T') replay failures:${bad:- none}"
[ -z "$bad" ] && echo "$(date '+%T') MEM2-P MEASURE PASSED" || { echo "$(date '+%T') MEM2-P MEASURE FAILED"; exit 1; }
