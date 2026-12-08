#!/bin/bash
# NP1 lab probe chain (coordinator order 2026-12-08). Modeled on N/SURF1A/gb2/gb2_chain.sh and PREP1/scratch_chain.sh:
#   apply_np1.py (HEAD production = build 699 + the print-only NP1 probe) -> scratch test_driver build (capped unit
#   su2-np1-build, -j 3) -> restore the clean tree (git checkout + removal of the two new headers) -> rebuild SU2_CFD +
#   test_driver (capped unit su2-np1-restore, -j 3) and verify the build-699 shas (PREP1/build699/build_status.json)
#   -> GT1: frozen G5 event-1 replay on the S1 event-1 sensor (FP0/cases/B/sensor.bin) with SU2_NATIVE_NP1=1
#   (unit su2-np1-GT1) -> if its mesh is not 3ef2a8ae6d40: GT0, the same driver with the switch off (probe effect vs
#   build difference) -> optional GC1 on the cyl sensor (QC3/geo/sensor_cyl.bin, expected a667a6c1e267) -> analyse_np1.py.
# Every heavy step runs in its own capped user unit (nice 19, MemoryMax=19G, no swap); one heavy job at a time.
# Start (outside any su2-* unit):
#   systemd-run --user --unit=np1-chain --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<NP1> <NP1>/.go_np1
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/NP1
STATUS=$NIGHT/PREP1/build699/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_np1
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
REF_TODAY=$NIGHT/SURF1A/run_ST1
REF_CYL=$NIGHT/SURF1A/run_SC1
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP  # run_replay.py reads them; the reference replays ran with both 0
fail() { echo "$(date '+%T') NP1 FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
cd $O || exit 2
TRACKED=$(python3 -B apply_np1.py --list) && NEW=$(python3 -B apply_np1.py --new) || { echo "apply_np1.py --list failed"; exit 2; }
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && for f in $NEW; do [ ! -e "$REPO/$f" ] || return 1; done; }
applied=0
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED && rm -f -- $NEW) && applied=0; fi; true; }
trap restore EXIT
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # one scratch chain, gate chain, A/B or lab chain at a time (the shared SURF1A / PREP1 lock)

# ---- Preflight ------------------------------------------------------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE BUILDNO < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'],d['build'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] && [ "$BUILDNO" = 699 ] || fail "the build-699 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-699 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] || fail "sensor missing"
for ref in $REF_TODAY $REF_CYL; do [ -s $ref/launch.json ] || fail "reference replay $ref missing"; done
[ "$(sha256sum $REF_TODAY/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_TODAY" ] || fail "ST1 reference mesh"
[ "$(sha256sum $REF_CYL/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_CYL" ] || fail "SC1 reference mesh"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests, or a probe header exists)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-699 source commit $SOURCE"
for label in GT1 GT0 GC1; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver: HEAD + NP1, restore, rebuild build 699 ---------------------------------------------------------
echo "$(date '+%T') apply $(host)"
applied=1
python3 -B $O/apply_np1.py > $O/apply.log 2>&1 || { cat $O/apply.log; fail "apply_np1.py"; }
cat $O/apply.log
changed=$( (git diff --name-only -- Common SU2_CFD UnitTests; git ls-files --others -- $NEW) | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED $NEW | sort)" ] || fail "the apply changed other files: $changed"
(git diff -- $TRACKED; for f in $NEW; do git diff --no-index -- /dev/null "$f"; done) > $O/scratch_np1.diff
sha256sum $TRACKED $NEW > $O/scratch_tree.sha256
echo "$(date '+%T') applied: $(echo $TRACKED $NEW | wc -w) files; diff sha $(sha256sum < $O/scratch_np1.diff | cut -c1-16)"
echo "$(date '+%T') scratch build start $(host)"
capped su2-np1-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?
echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
echo "$(date '+%T') restore build start $(host)"
capped su2-np1-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/scratch_restore.log 2>&1 \
  || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-699 shas verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Frozen G5 event-1 replays with SU2_NATIVE_NP1=1 ---------------------------------------------------------------------
cd $O
bad=
replay() {  # replay <label> <sensor> <reference run> <expected env json> [--env ...]
  local label=$1 sensor=$2 ref=$3 env_json=$4; shift 4
  guard_wait_units
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor "$@" \
    > launch_$label.log 2>&1 || { echo "replay $label: launch rc != 0"; bad="$bad $label:rc"; }
  [ -s run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  python3 -B - "$ref/launch.json" "run_$label/launch.json" "$DRV" "$env_json" <<'PYEOF' || fail "replay $label: inputs or settings differ from the reference"
import json, sys
ref, run = (json.load(open(path)) for path in sys.argv[1:3])
assert run['inputs'] == ref['inputs'], (run['inputs'], ref['inputs'])
assert run['extra_env'] == json.loads(sys.argv[4]) and run['manager_native_env'] == [], run['extra_env']
assert run['driver_sha256'] == sys.argv[3] and run['profiled_rank'] is None
PYEOF
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) $(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -c1-12) load=$(cut -d' ' -f1 /proc/loadavg)"
}
replay GT1 $SENSOR_TODAY $REF_TODAY '{"SU2_NATIVE_NP1": "1"}' --env SU2_NATIVE_NP1=1
if [ -s run_GT1/frozen_geometry_accepted.su2 ] && [ "$(sha256sum run_GT1/frozen_geometry_accepted.su2 | cut -d' ' -f1)" != "$EXPECTED_TODAY" ]; then
  echo "GT1 mesh differs from ST1: control replay GT0 (switch off)"
  replay GT0 $SENSOR_TODAY $REF_TODAY '{}'
  bad="$bad GT1:mesh_differs"
elif [ -z "$bad" ]; then
  replay GC1 $SENSOR_CYL $REF_CYL '{"SU2_NATIVE_NP1": "1"}' --env SU2_NATIVE_NP1=1
  [ -s run_GC1/frozen_geometry_accepted.su2 ] && [ "$(sha256sum run_GC1/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_CYL" ] \
    || bad="$bad GC1:mesh_differs"
fi

# ---- Analysis ---------------------------------------------------------------------------------------------------------
python3 -B analyse_np1.py > analyse.log 2>&1; arc=$?
tail -5 analyse.log
for label in GT1 GC1 GT0; do [ -d run_$label ] && gzip -f run_$label/np1_proof_r*.txt 2>/dev/null; done
echo "$(date '+%T') analysis rc=$arc replay failures:${bad:- none}"
[ -z "$bad" ] && [ $arc = 0 ] && echo "$(date '+%T') NP1 PASSED" || { echo "$(date '+%T') NP1 FAILED"; exit 1; }
