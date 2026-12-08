#!/bin/bash
# F1 scratch check (design F1: the final reverse proof reuses step-C bounds held on any rank). Copied from
# NP1/np1_chain.sh (the lab chain on build 699) with the staged-copy flow of PREP1/scratch_chain.sh; changed:
# - the staged set is the one table staged_files.txt (six files, all tracked at HEAD; F1 adds no production file); the
#   manifest (scratch format: six bare names) is pinned once, every copied source is verified against it before the
#   build; the restore is a git checkout of the six targets (also by the EXIT trap);
# - on top of the staged copies, the scratch-only hook apply_verify.py (CNativeBoundaryParameters3D.cpp; never
#   staged, never committed): with SU2_NATIVE_F1_VERIFY=1 each held value that the proof uses is also computed the
#   build-699 way at the same place and the bits are compared (NATIVE3D_F1_VERIFY rows on stderr);
# - scratch test_driver build (capped unit su2-f1-s-build, -j 3) -> restore the clean tree -> rebuild SU2_CFD +
#   test_driver (capped unit su2-f1-s-restore, -j 3) and verify the build-699 shas (PREP1/build699/build_status.json);
# - four frozen G5 event-1 replays of the scratch driver (run_replay.py, units su2-f1-<label>, 6 ranks, capped):
#   FT1 today's sensor (FP0 case B) and FC1 the cyl sensor (QC3/geo/sensor_cyl.bin), switch off (timed);
#   FT2 and FC2 the same with SU2_NATIVE_F1_VERIFY=1 (bit check of every reused value);
#   meshes must be EXPECTED_TODAY (3ef2a8ae6d40) and EXPECTED_CYL (a667a6c1e267) exactly;
# - analyse_f1.py: reverse-proof seconds per rank against the build-699 replays of the same inputs (PREP1 run_ST1 /
#   run_SC1; NP1 run_GT1 / run_GC1 as a second, probe-carrying control), proof_reused / proof_computed, the rank-0
#   NATIVE3D_FINAL_CERT rows and the certificate records / bytes equal to the control, every verify row differ=0, and
#   the strict row comparison against PREP1 run_ST1 / run_SC1 as a REPORT of the rows that change (F1_PLAN.md 6).
# Every heavy step runs in its own capped user unit (nice 19, MemoryMax=19G, no swap); one heavy job at a time.
# Start (outside any su2-* unit), with the manifest reviews/staged_code_scratchN.sha256:
#   systemd-run --user --unit=f1-scratchN --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<F1> <F1>/.go_sN
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_scratchN.sha256}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/F1
STATUS=$NIGHT/PREP1/build699/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_f1s
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
REF_TODAY=$NIGHT/PREP1/run_ST1
REF_CYL=$NIGHT/PREP1/run_SC1
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP  # run_replay.py reads them; the reference replays ran with both 0
fail() { echo "$(date '+%T') F1 SCRATCH FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
cd $O || exit 2
. ./staged_files.sh || exit 2
staged_load || exit 2
TRACKED="${STAGED_PATHS[*]}"
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests; }
applied=0
PIN=
restore() { if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED) && applied=0; fi; true; }
cleanup() { restore; [ -z "$PIN" ] || rm -f -- "$PIN"; }
trap cleanup EXIT
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # one scratch chain, gate chain, A/B or lab chain at a time (the shared SURF1A / PREP1 / NP1 lock)

# ---- The manifest, pinned once ----------------------------------------------------------------------------------------
PIN=$(mktemp "$TMPDIR/f1_scratch_manifest.XXXXXX") || fail "cannot create the manifest pin"
cp -- "$O/$MANIFEST" "$PIN" || fail "cannot read $MANIFEST"
MANIFEST_SHA=$(sha256sum < "$PIN" | cut -d' ' -f1)
python3 -B $O/staged.py --manifest scratch "$PIN" > /dev/null || fail "$MANIFEST is not a scratch manifest of the staged table"
declare -A PINNED
while read -r digest name; do [ -n "$name" ] && PINNED[$name]=$digest; done < "$PIN"
echo "manifest $MANIFEST pinned: sha256 $MANIFEST_SHA"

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
python3 -B $O/apply_verify.py --check || fail "the verify hook does not fit the staged copy"
(cd $O/staged_code && sha256sum -c --quiet "$PIN") || fail "staged files differ from the pinned $MANIFEST"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-699 source commit $SOURCE"
for f in $TRACKED; do git ls-files --error-unmatch "$f" >/dev/null 2>&1 || fail "$f is not tracked (F1 adds no file)"; done
for label in FT1 FC1 FT2 FC2; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists (inspect and move it first)"; done

# ---- Scratch driver: staged F1 + verify hook, restore, rebuild build 699 -----------------------------------------------
echo "$(date '+%T') apply $(host)"
applied=1
for f in $TRACKED; do cp $O/staged_code/$(basename $f) $f; done
for f in $TRACKED; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "${PINNED[$(basename $f)]}" ] || fail "$f in the tree is not the pinned file"
done
git diff -- $TRACKED > $O/production_scratch.diff
python3 -B $O/apply_verify.py --root $REPO || fail "apply_verify.py"
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED | sort)" ] || fail "the copy changed other files (or a staged file equals HEAD): $changed"
git diff -- $TRACKED > $O/scratch_f1.diff
echo "$(date '+%T') applied: production diff sha $(sha256sum < $O/production_scratch.diff | cut -c1-16), scratch diff sha $(sha256sum < $O/scratch_f1.diff | cut -c1-16)"
echo "$(date '+%T') scratch build start $(host)"
capped su2-f1-s-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?
echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
echo "$(date '+%T') restore build start $(host)"
capped su2-f1-s-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/scratch_restore.log 2>&1 \
  || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-699 shas verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Frozen G5 event-1 replays ----------------------------------------------------------------------------------------
cd $O
bad=
replay() {  # replay <label> <sensor> <reference run> <expected mesh> <expected env json> [--env ...]
  local label=$1 sensor=$2 ref=$3 expected=$4 env_json=$5; shift 5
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
  local mesh
  mesh=$(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || { echo "replay $label: mesh ${mesh:0:12} is not ${expected:0:12}"; bad="$bad $label:mesh_differs"; }
}
replay FT1 $SENSOR_TODAY $REF_TODAY $EXPECTED_TODAY '{}'
replay FC1 $SENSOR_CYL $REF_CYL $EXPECTED_CYL '{}'
replay FT2 $SENSOR_TODAY $REF_TODAY $EXPECTED_TODAY '{"SU2_NATIVE_F1_VERIFY": "1"}' --env SU2_NATIVE_F1_VERIFY=1
replay FC2 $SENSOR_CYL $REF_CYL $EXPECTED_CYL '{"SU2_NATIVE_F1_VERIFY": "1"}' --env SU2_NATIVE_F1_VERIFY=1

# ---- Analysis ---------------------------------------------------------------------------------------------------------
nice -n 19 python3 -B analyse_f1.py > analyse.log 2>&1; arc=$?
tail -12 analyse.log
echo "$(date '+%T') analysis rc=$arc replay failures:${bad:- none} manifest sha256 $MANIFEST_SHA driver $DRV"
[ -z "$bad" ] && [ $arc = 0 ] && echo "$(date '+%T') F1 SCRATCH PASSED" || { echo "$(date '+%T') F1 SCRATCH FAILED"; exit 1; }
