#!/bin/bash
# MEM3 unit rerun after the R3 correction of the handover test fixture (MEM3_READINGS R-25): applies the final staged
# set (staged_code/, staged_code.sha256; the production files are those of chain.log, only the unit-test file changed),
# builds the driver test_driver_mem3b, runs [NativeEngineHandover3D] at 1 / 2 / 4 ranks and [NativeCoordinateStar3D]
# at 1 / 2 / 4 ranks with this driver and the build-701 driver, restores the tree, rebuilds
# and puts the build-701 binaries back. Pattern and helpers of mem3_chain.sh (no probe overlay, no replays).
# Start (outside any su2-* unit):
#   M=<this folder>; systemd-run --user --unit=mem3-unit-rerun --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$M /bin/bash -c "$M/mem3_unit_rerun.sh > $M/unit_rerun.log 2>&1"
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/MEM3
S=$O/S
STATUS=$NIGHT/GB3/build701/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
ZR=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$ZR/test_driver_mem3b
PROBE_DRIVER=$ZR/test_driver_mem3probe
SOLVER_701=$ZR/SU2_CFD_701
DRIVER_701=$ZR/test_driver_gb3_701
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
NEW=Common/include/adaptation/CNativeMem1Probe.hpp
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP
fail() { echo "$(date '+%T') MEM3 FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
cd $O || exit 2
NFILES=25; NOVERLAY=21; NTRACKED=28  # MEM3 staged / overlay / tracked file counts
mapfile -t FILES < staged_files.txt
mapfile -t OVERLAY < probe_overlay_files.txt
TRACKED=("${FILES[@]}")
for f in "${OVERLAY[@]}"; do
  [ "$f" = "$NEW" ] && continue
  case " ${TRACKED[*]} " in *" $f "*) ;; *) TRACKED+=("$f") ;; esac
done
[ "${#FILES[@]}" = "$NFILES" ] && [ "${#OVERLAY[@]}" = "$NOVERLAY" ] && [ "${#TRACKED[@]}" = "$NTRACKED" ] || fail "unexpected staged file lists"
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

# copy <folder> <manifest> <file...>: copy pinned files into the tree and verify each sha.
copy_pinned() {
  local folder=$1 manifest=$2; shift 2
  for f in "$@"; do
    cp "$O/$folder/$(basename $f)" "$REPO/$f"
    [ "$(sha256sum "$REPO/$f" | cut -d' ' -f1)" = "$(grep " $(basename $f)\$" $O/$manifest | cut -d' ' -f1)" ] \
      || fail "$f is not the pinned file of $manifest"
  done
}
build_driver() {  # build_driver <unit> <log> <copy to>
  echo "$(date '+%T') build $1 start $(host)"
  (cd $O && capped $1 $NINJA -C $B -j 3 UnitTests/test_driver > $2 2>&1); local rc=$?
  echo "$(date '+%T') build $1 rc=$rc"
  [ $rc = 0 ] || { grep -m8 -A5 'error:' $2; fail "build $1"; }
  cp $B/UnitTests/test_driver $3 && echo "$(date '+%T') driver $3 $(sha256sum $3 | cut -d' ' -f1)"
}

echo "$(date '+%T') PREFLIGHT $(host)"
guard_query || fail "the su2 unit query failed"
[ -z "$GUARD_UNITS" ] || fail "live su2 units: $GUARD_UNITS"
pgrep -x ninja >/dev/null && fail "a ninja build runs"
read -r PASSED SHA_SOLVER SHA_DRIVER SOURCE BUILDNO < <(python3 -B -c "import json,sys;d=json.load(open(sys.argv[1]));print(d['passed'],d['binary_sha256'],d['test_binary_sha256'],d['source_commit'],d['build'])" "$STATUS") \
  || fail "cannot read $STATUS"
[ "$PASSED" = True ] && [ "$BUILDNO" = 701 ] || fail "the build-701 receipt is not passed"
[ "$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)" = "$SHA_SOLVER" ] && \
  [ "$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1)" = "$SHA_DRIVER" ] || fail "the build folder does not hold the build-701 binaries"
[ "$(sha256sum $SOLVER_701 | cut -d' ' -f1)" = "$SHA_SOLVER" ] && [ "$(sha256sum $DRIVER_701 | cut -d' ' -f1)" = "$SHA_DRIVER" ] \
  || fail "the archived build-701 binaries in $ZR do not match the receipt"
(cd $O/staged_code && sha256sum -c --quiet ../staged_code.sha256) || fail "staged files differ from staged_code.sha256"
(cd $O/probe_overlay && sha256sum -c --quiet ../probe_overlay.sha256) || fail "overlay differs from probe_overlay.sha256"
cd $REPO
clean || fail "tree not clean"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-701 source commit $SOURCE"

echo "$(date '+%T') apply MEM1 + MEM2 + MEM3 production files $(host)"
applied=1
copy_pinned staged_code staged_code.sha256 "${FILES[@]}"
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' "${FILES[@]}" | sort)" ] || fail "the copy changed other files: $changed"
git -c diff.ignoreSubmodules=all diff -- "${FILES[@]}" > $O/production_applied_rerun.diff
cmp -s $O/production_applied_rerun.diff $O/production.diff || fail "applied diff differs from production.diff"
build_driver su2-mem3-build $O/scratch_build_rerun.log $DRIVER

# Focused unit tests. Spec "<ranks> <tag>": 1 = one process without mpirun, 2 / 4 = mpirun -n.
mkdir -p $O/unit_rerun && cd $O/unit_rerun  # the tests run in this folder (files they may write stay here)
unit_bad=
test_no=0
run_unit() {  # run_unit <driver> <ranks> <tag> <log>
  local driver=$1 ranks=$2 tag=$3 log=$4
  test_no=$((test_no + 1))
  if [ "$ranks" = 1 ]; then
    capped su2-mem3-retest$test_no env OMPI_MCA_osc=pt2pt timeout 3600 $driver "$tag" > $log 2>&1
  else
    capped su2-mem3-retest$test_no env OMPI_MCA_osc=pt2pt timeout 3600 mpirun --bind-to none -n $ranks \
      -x OMPI_MCA_osc -x TMPDIR $driver "$tag" > $log 2>&1
  fi
}
# The chain compared [NativeCoordinateStar3D] with no build-701 run: its ADDED list had a line break right after that
# tag, so the case pattern " <tag> " did not match it (R3 cause, MEM3_READINGS R-25). The comparison runs here.
ADDED="[NativeCoordinateStar3D]"
counts() { grep -aoE '\([0-9]+ assertions? in [0-9]+ test cases?\)' "$1" | sort | tr '\n' ' '; }
for spec in "1 [NativeEngineHandover3D]" "2 [NativeEngineHandover3D]" "4 [NativeEngineHandover3D]" \
            "1 [NativeCoordinateStar3D]" "2 [NativeCoordinateStar3D]" "4 [NativeCoordinateStar3D]"; do
  read -r ranks tag <<< "$spec"
  name=$(echo "$tag" | tr -d '[].')_n$ranks
  echo "$(date '+%T') unit $tag ranks=$ranks $(host)"
  run_unit $DRIVER $ranks "$tag" $O/unit_rerun/$name.log; urc=$?
  echo "$(date '+%T') unit $tag ranks=$ranks rc=$urc: $(grep -E 'test cases|All tests passed' $O/unit_rerun/$name.log | tail -1)"
  case " $ADDED " in
    *" $tag "*)
      run_unit $DRIVER_701 $ranks "$tag" $O/unit_rerun/${name}_build701.log; brc=$?
      echo "$(date '+%T')   build-701 driver: rc=$brc: $(counts $O/unit_rerun/${name}_build701.log)"
      [ $brc = $urc ] && [ "$(counts $O/unit_rerun/$name.log)" = "$(counts $O/unit_rerun/${name}_build701.log)" ] \
        || { echo "  $name: assertion counts or rc differ from build 701"; unit_bad="$unit_bad ${name}:vs701"; } ;;
  esac
  if [ $urc != 0 ]; then
    unit_bad="$unit_bad $name"
    if [ "$tag" != "[NativeBoundedExchange]" ]; then
      run_unit $DRIVER_701 $ranks "$tag" $O/unit_rerun/${name}_build701.log; brc=$?
      echo "$(date '+%T')   build-701 driver: rc=$brc: $(grep -E 'test cases|All tests passed' $O/unit_rerun/${name}_build701.log | tail -1)"
    fi
  fi
done
echo "$(date '+%T') unit failures:${unit_bad:- none}"

cd $REPO
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "restored tree differs from $SOURCE"
echo "$(date '+%T') restore build start $(host)"
(cd $O && capped su2-mem3-rerestore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/restore_build_rerun.log 2>&1) \
  || fail "restore build"
echo "$(date '+%T') restore rebuild shas: SU2_CFD $(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16) test_driver $(sha256sum $B/UnitTests/test_driver | cut -c1-16)"
cp $SOLVER_701 $B/SU2_CFD/src/SU2_CFD && cp $DRIVER_701 $B/UnitTests/test_driver || fail "copy back build-701 binaries"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-701 binaries copied back and verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "copied-back shas ${t:0:16} ${s:0:16}"

bad=
echo "$(date '+%T') unit failures:${unit_bad:- none}"
[ -z "$bad" ] && [ -z "$unit_bad" ] && echo "$(date '+%T') MEM3 UNIT RERUN PASSED" || { echo "$(date '+%T') MEM3 UNIT RERUN FAILED"; exit 1; }
