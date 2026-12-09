#!/bin/bash
# GB3 scratch check (identity item: the flat planar-reference construction C1 / C2 / C3a / C4 and the plane-lift
# shortcuts P1 / P2; GB3_PLAN.md). Copied from F1/scratch_chain.sh and relabelled; changed:
# - the staged set is the table staged_files.txt (seven files: five tracked at HEAD, two NEW internal headers); the
#   manifest (scratch format: seven bare names) is pinned once and every copied file is verified against it; the
#   restore is a git checkout of the tracked targets plus the removal of the new files (also by the EXIT trap);
#   no verify hook (GB3 has no scratch-only hook);
# - the base is build 700 (F1): its receipt F1/build700/build_status.json is read AT RUN TIME (passed, build 700, the
#   tree equals its source commit, the build folder holds its binaries); the restore rebuild must give its shas again;
# - after the scratch build: the [GB3] unit tests, the hidden [GB3M6] test on the recorded M6 reference
#   (FP0/cases/B/m6.su2.native_ref) and the existing [NativeAffineGeometry] tests, serial, with the scratch driver
#   (capped unit su2-gb3-unit);
# - two frozen G5 event-1 replays of the scratch driver (run_replay.py, units su2-gb3-<label>, 6 ranks, capped):
#   BT1 today's sensor (FP0 case B) and BC1 the cyl sensor (QC3/geo/sensor_cyl.bin); the meshes must be EXPECTED_TODAY
#   (3ef2a8ae6d40) and EXPECTED_CYL (a667a6c1e267) exactly;
# - analyse_gb3.py: identity against the F1 scratch replays F1/run_FT1 / run_FC1 (the build-700 code, same inputs):
#   strict rows (clock fields excluded), FINAL_CERT, certificate records / bytes; report: construction geometry_bound
#   seconds per rank against F1 FT1 / FC1, PREP1 ST1 / SC1 (build 699) and NP1 GT1 / GC1.
# Every heavy step runs in its own capped user unit (nice 19, MemoryMax=19G, no swap); one heavy job at a time.
# Start (outside any su2-* unit), with the manifest reviews/staged_code_scratchN.sha256:
#   G=<GB3 folder>; systemd-run --user --unit=gb3-scratchN --collect --nice=19 -p MemoryMax=19G \
#     -p WorkingDirectory=$G /bin/bash -c "$G/scratch_chain.sh reviews/staged_code_scratchN.sha256 > $G/scratch_chainN.log 2>&1"
set -u
MANIFEST=${1:?usage: scratch_chain.sh reviews/staged_code_scratchN.sha256}
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/GB3
STATUS=$NIGHT/F1/build700/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$D/test_driver_gb3s
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
M6_REFERENCE=$NIGHT/FP0/cases/B/m6.su2.native_ref
REF_TODAY=$NIGHT/F1/run_FT1
REF_CYL=$NIGHT/F1/run_FC1
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP  # run_replay.py reads them; the reference replays ran with both 0
fail() { echo "$(date '+%T') GB3 SCRATCH FAILED: $*"; exit 1; }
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
TRACKED="${STAGED_TRACKED[*]}"
NEW="${STAGED_NEW[*]}"
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ -z "$(git -C $REPO status --porcelain -- $NEW)" ]; }
applied=0
PIN=
restore() {
  if [ $applied = 1 ]; then (cd $REPO && git checkout -- $TRACKED && rm -f -- $NEW) && applied=0; fi
  true
}
cleanup() { restore; [ -z "$PIN" ] || rm -f -- "$PIN"; }
trap cleanup EXIT
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock  # one scratch chain, gate chain, A/B or lab chain at a time (the shared SURF1A / PREP1 / NP1 / F1 lock)

# ---- The manifest, pinned once ----------------------------------------------------------------------------------------
PIN=$(mktemp "$TMPDIR/gb3_scratch_manifest.XXXXXX") || fail "cannot create the manifest pin"
cp -- "$O/$MANIFEST" "$PIN" || fail "cannot read $MANIFEST"
MANIFEST_SHA=$(sha256sum < "$PIN" | cut -d' ' -f1)
declare -A PINNED
while read -r digest name; do [ -n "$name" ] && PINNED[$name]=$digest; done < "$PIN"
[ "${#PINNED[@]}" = "$STAGED_COUNT" ] || fail "$MANIFEST does not name $STAGED_COUNT files"
for path in "${STAGED_PATHS[@]}"; do [ -n "${PINNED[$(basename $path)]:-}" ] || fail "$MANIFEST misses $(basename $path)"; done
echo "manifest $MANIFEST pinned: sha256 $MANIFEST_SHA"

# ---- Preflight (the build-700 receipt is read now, at run time) -------------------------------------------------------
echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
[ -s "$STATUS" ] || fail "no build-700 receipt at $STATUS (the F1 gate chain has not built 700)"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE BUILDNO < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'],d['build'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] && [ "$BUILDNO" = 700 ] || fail "the build-700 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-700 binaries"
[ -f "$SENSOR_TODAY" ] && [ -f "$SENSOR_CYL" ] && [ -f "$M6_REFERENCE" ] || fail "sensor or M6 reference missing"
for ref in $REF_TODAY $REF_CYL; do [ -s $ref/launch.json ] || fail "reference replay $ref missing"; done
[ "$(sha256sum $REF_TODAY/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_TODAY" ] || fail "FT1 reference mesh"
[ "$(sha256sum $REF_CYL/frozen_geometry_accepted.su2 | cut -d' ' -f1)" = "$EXPECTED_CYL" ] || fail "FC1 reference mesh"
(cd $O/staged_code && sha256sum -c --quiet "$PIN") || fail "staged files differ from the pinned $MANIFEST"
cd $REPO
clean || fail "tree not clean (Common SU2_CFD UnitTests, or a new GB3 file exists)"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-700 source commit $SOURCE"
for f in $TRACKED; do git ls-files --error-unmatch "$f" >/dev/null 2>&1 || fail "$f is not tracked"; done
for f in $NEW; do [ ! -e "$f" ] || fail "$f exists before the apply"; done
for label in BT1 BC1; do [ ! -e "$O/run_$label" ] || fail "$O/run_$label exists (inspect and move it first)"; done
[ ! -e "$O/unit_tests" ] || fail "$O/unit_tests exists (inspect and move it first)"

# ---- Scratch driver: staged GB3, restore, rebuild build 700 -----------------------------------------------------------
echo "$(date '+%T') apply $(host)"
applied=1
for f in "${STAGED_PATHS[@]}"; do cp $O/staged_code/$(basename $f) $f; done
for f in "${STAGED_PATHS[@]}"; do
  [ "$(sha256sum "$f" | cut -d' ' -f1)" = "${PINNED[$(basename $f)]}" ] || fail "$f in the tree is not the pinned file"
done
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' $TRACKED | sort)" ] || fail "the copy changed other files (or a staged file equals HEAD): $changed"
untracked=$(git status --porcelain --untracked-files=all -- $NEW | sort)
[ "$(echo "$untracked" | wc -l)" = "$(printf '%s\n' $NEW | wc -l)" ] || fail "new files not in place: $untracked"
bash $O/make_diff.sh $O/production_scratch.diff > /dev/null || fail "make_diff.sh"
cmp -s $O/production_scratch.diff $O/production.diff || echo "$(date '+%T') NOTE: production_scratch.diff differs from production.diff (staged copies changed after make_diff.sh)"
echo "$(date '+%T') applied: production diff sha $(sha256sum < $O/production_scratch.diff | cut -c1-16)"
echo "$(date '+%T') scratch build start $(host)"
capped su2-gb3-s-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1; rc=$?
echo "$(date '+%T') scratch build rc=$rc"
DRV=
[ $rc = 0 ] && cp $B/UnitTests/test_driver $DRIVER && DRV=$(sha256sum $DRIVER | cut -d' ' -f1)
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
echo "$(date '+%T') restore build start $(host)"
capped su2-gb3-s-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/scratch_restore.log 2>&1 \
  || fail "restore build"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-700 shas verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "restored shas ${t:0:16} ${s:0:16}"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "scratch build"; }
echo "scratch test_driver $DRV"

# ---- Unit tests of the scratch driver (serial) ------------------------------------------------------------------------
mkdir -p $O/unit_tests && cd $O/unit_tests
unit_bad=
for tag in '[GB3]' '[.][GB3M6]' '[NativeAffineGeometry]'; do
  guard_wait_units
  name=$(echo "$tag" | tr -d '[].')
  echo "$(date '+%T') unit $tag $(host)"
  # OMPI_MCA_osc=pt2pt as in the PREP1 / F1 test launches (scratch 2 unit tests: MPI_ERR_WIN without it).
  capped su2-gb3-unit --setenv=OMPI_MCA_osc=pt2pt --setenv=SU2_NATIVE_GB3_REFERENCE=$M6_REFERENCE /usr/bin/time -v -o time_$name.txt \
    $DRIVER "$tag" > unit_$name.log 2>&1; urc=$?
  echo "$(date '+%T') unit $tag rc=$urc: $(grep -E 'test cases|All tests passed' unit_$name.log | tail -1)"
  grep -h '^GB3_M6' unit_$name.log || true
  [ $urc = 0 ] || unit_bad="$unit_bad $name"
done
cd $O

# ---- Frozen G5 event-1 replays ----------------------------------------------------------------------------------------
bad=
replay() {  # replay <label> <sensor> <reference run> <expected mesh>
  local label=$1 sensor=$2 ref=$3 expected=$4
  guard_wait_units
  echo "$(date '+%T') start $label $(host)"
  nice -n 19 python3 -B run_replay.py $label --no-perf --driver $DRIVER --sensor $sensor \
    > launch_$label.log 2>&1 || { echo "replay $label: launch rc != 0"; bad="$bad $label:rc"; }
  [ -s run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  python3 -B - "$ref/launch.json" "run_$label/launch.json" "$DRV" <<'PYEOF' || fail "replay $label: inputs or settings differ from the reference"
import json, sys
ref, run = (json.load(open(path)) for path in sys.argv[1:3])
assert run['inputs'] == ref['inputs'], (run['inputs'], ref['inputs'])
assert run['extra_env'] == {} and run['manager_native_env'] == [], run['extra_env']
assert ref['extra_env'] == {}, ref['extra_env']
assert run['driver_sha256'] == sys.argv[3] and run['profiled_rank'] is None
PYEOF
  local mesh
  mesh=$(sha256sum run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || { echo "replay $label: mesh ${mesh:0:12} is not ${expected:0:12}"; bad="$bad $label:mesh_differs"; }
}
replay BT1 $SENSOR_TODAY $REF_TODAY $EXPECTED_TODAY
replay BC1 $SENSOR_CYL $REF_CYL $EXPECTED_CYL

# ---- Analysis ---------------------------------------------------------------------------------------------------------
nice -n 19 python3 -B analyse_gb3.py > analyse.log 2>&1; arc=$?
tail -40 analyse.log
echo "$(date '+%T') analysis rc=$arc replay failures:${bad:- none} unit failures:${unit_bad:- none} manifest sha256 $MANIFEST_SHA driver $DRV"
[ -z "$bad" ] && [ -z "$unit_bad" ] && [ $arc = 0 ] && echo "$(date '+%T') GB3 SCRATCH PASSED" || { echo "$(date '+%T') GB3 SCRATCH FAILED"; exit 1; }
