#!/bin/bash
# MEM1-P chain (print-only memory probe of MEM1/STUDY.txt section 5). Pattern of GB3/scratch_chain.sh:
#  1. preflight: build-701 receipt (GB3/build701/build_status.json) passed, the build folder holds its binaries, the
#     tree equals its source commit, no live su2 unit, no ninja;
#  2. apply the staged probe files (staged_files.txt, pinned by staged_code.sha256), scratch build of the test driver
#     (capped unit, -j3), copy it to compile-tmp/zr_drv/test_driver_mem1p;
#  3. restore the tree (git checkout + remove the new header; also by the EXIT trap), rebuild SU2_CFD and the test
#     driver, verify the build-701 shas;
#  4. four frozen G5 event-1 replays of the probe driver, 6 ranks, capped units su2-mem1p-<label>:
#     T1 today sensor, SU2_NATIVE_MEM1_PROBE=1; C1 cyl sensor, probe 1; T2 today, probe 2 (VmHWM reset per site);
#     C2 cyl, probe 2. Each mesh must be the reference mesh (3ef2a8ae6d40 today, a667a6c1e267 cyl).
# Start (outside any su2-* unit):
#   P=<this folder>; systemd-run --user --unit=mem1p-chain --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$P /bin/bash -c "$P/mem1p_chain.sh > $P/chain.log 2>&1"
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/MEM1/P
STATUS=$NIGHT/GB3/build701/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
DRIVER=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_mem1p
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
NEW=Common/include/adaptation/CNativeMem1Probe.hpp
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP
fail() { echo "$(date '+%T') MEM1P FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
cd $O || exit 2
mapfile -t FILES < staged_files.txt
TRACKED=()
for f in "${FILES[@]}"; do [ "$f" = "$NEW" ] || TRACKED+=("$f"); done
[ "${#FILES[@]}" = 10 ] && [ "${#TRACKED[@]}" = 9 ] || fail "staged_files.txt must list 9 tracked files and the new header"
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$REPO/$NEW" ]; }
applied=0
restore() {
  if [ $applied = 1 ]; then (cd $REPO && git checkout -- "${TRACKED[@]}" && rm -f -- "$NEW") && applied=0; fi
  true
}
trap restore EXIT
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock

echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE BUILDNO < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'],d['build'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] && [ "$BUILDNO" = 701 ] || fail "the build-701 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-701 binaries"
(cd $O/staged_code && sha256sum -c --quiet ../staged_code.sha256) || fail "staged files differ from staged_code.sha256"
cd $REPO
clean || fail "tree not clean"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-701 source commit $SOURCE"
for label in T1 C1 T2 C2; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists"; done

echo "$(date '+%T') apply $(host)"
applied=1
for f in "${FILES[@]}"; do cp "$O/staged_code/$(basename $f)" "$f"; done
for f in "${FILES[@]}"; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "$(grep " $(basename $f)\$" $O/staged_code.sha256 | cut -d' ' -f1)" ] || fail "$f is not the pinned file"
done
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' "${TRACKED[@]}" | sort)" ] || fail "the copy changed other files: $changed"
git -c diff.ignoreSubmodules=all diff -- Common SU2_CFD UnitTests > $O/probe_applied.diff
cmp -s $O/probe_applied.diff $O/probe_tracked.diff || fail "applied diff differs from probe_tracked.diff"
echo "$(date '+%T') scratch build start $(host)"
cd $O
capped su2-mem1p-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?
echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
echo "$(date '+%T') restore build start $(host)"
capped su2-mem1p-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/restore_build.log 2>&1 \
  || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-701 shas verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "probe test_driver $DRV"

bad=
replay() {  # replay <label> <sensor> <expected mesh> <probe level>
  local label=$1 sensor=$2 expected=$3 level=$4
  guard_wait_units
  echo "$(date '+%T') start $label probe=$level $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor --env SU2_NATIVE_MEM1_PROBE=$level \
    > launch_$label.log 2>&1 || { echo "replay $label: launch rc != 0"; bad="$bad $label:rc"; }
  [ -s run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  local mesh
  mesh=$(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || { echo "replay $label: mesh ${mesh:0:12} is not ${expected:0:12}"; bad="$bad $label:mesh_differs"; }
}
replay T1 $SENSOR_TODAY $EXPECTED_TODAY 1
replay C1 $SENSOR_CYL $EXPECTED_CYL 1
replay T2 $SENSOR_TODAY $EXPECTED_TODAY 2
replay C2 $SENSOR_CYL $EXPECTED_CYL 2
echo "$(date '+%T') replay failures:${bad:- none} driver $DRV"
[ -z "$bad" ] && echo "$(date '+%T') MEM1P CHAIN PASSED" || { echo "$(date '+%T') MEM1P CHAIN FAILED"; exit 1; }
