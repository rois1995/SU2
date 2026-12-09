#!/bin/bash
# MEM3 scratch chain (resident engine memory: handed-over inputs, compact vertex stars, migrated rows released;
# identity item on top of the staged MEM1 + MEM2 code). Pattern of MEM2/mem2_chain.sh, with:
#  - staged_code/ = the full MEM1 + MEM2 + MEM3 set (staged_files.txt, staged_code.sha256);
#  - probe_overlay/ = the MEM2 probe overlay with the MEM3 changes merged (probe_overlay_files.txt,
#    probe_overlay.sha256; the vertex-star estimate of the probe follows the new star type);
#  - unit tests: the MEM2 set, plus [NativeEngineHandover3D] (new) and the engine tags whose census stars,
#    ownership exchange or remesh call MEM3 changes, at 1 / 2 / 4 ranks; each added tag (not the new one) also runs
#    with the build-701 driver and its per-rank assertion counts must be equal;
#  - replays (S/run_<label>, units su2-mem3-<label>): T1 / C1 probe 1, T2 / C2 probe 2 (SU2_NATIVE_MEM1_NOTRIM=1),
#    TP = today with the production driver (no probe). References for the exact rows: MEM2/S run_<label>.
# Start (outside any su2-* unit):
#   M=<this folder>; systemd-run --user --unit=mem3-chain --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$M /bin/bash -c "$M/mem3_chain.sh > $M/chain.log 2>&1"
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/MEM3
S=$O/S
STATUS=$NIGHT/GB3/build701/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
ZR=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$ZR/test_driver_mem3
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
for label in T1 C1 T2 C2 TP; do [ ! -e "$S/run_$label" ] || fail "$S/run_$label exists"; done

echo "$(date '+%T') apply MEM1 + MEM2 + MEM3 production files $(host)"
applied=1
copy_pinned staged_code staged_code.sha256 "${FILES[@]}"
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' "${FILES[@]}" | sort)" ] || fail "the copy changed other files: $changed"
git -c diff.ignoreSubmodules=all diff -- "${FILES[@]}" > $O/production_applied.diff
cmp -s $O/production_applied.diff $O/production.diff || fail "applied diff differs from production.diff"
build_driver su2-mem3-build $O/scratch_build.log $DRIVER

# Focused unit tests. Spec "<ranks> <tag>": 1 = one process without mpirun, 2 / 4 = mpirun -n.
mkdir -p $O/unit && cd $O/unit  # the tests run in this folder (files they may write stay here)
unit_bad=
test_no=0
run_unit() {  # run_unit <driver> <ranks> <tag> <log>
  local driver=$1 ranks=$2 tag=$3 log=$4
  test_no=$((test_no + 1))
  if [ "$ranks" = 1 ]; then
    capped su2-mem3-test$test_no env OMPI_MCA_osc=pt2pt timeout 3600 $driver "$tag" > $log 2>&1
  else
    capped su2-mem3-test$test_no env OMPI_MCA_osc=pt2pt timeout 3600 mpirun --bind-to none -n $ranks \
      -x OMPI_MCA_osc -x TMPDIR $driver "$tag" > $log 2>&1
  fi
}
# MEM3: engine tags added to the MEM2 set (census stars, ownership exchange, remesh call); each also runs with the
# build-701 driver and must give the same per-rank assertion counts.
ADDED="[NativeBidirectionalLength3D] [NativeConstructionSweep3D] [NativeCollapseFilter3D] [NativeCoordinateStar3D]
 [NativeCoarsenQualityReturn3D] [NativeOversizedStar3D] [NativeRepair3D] [NativeDefault3D] [NativeBudget3D]"
SPECS=()
for t in $ADDED; do SPECS+=("1 $t" "2 $t" "4 $t"); done
counts() { grep -aoE '\([0-9]+ assertions? in [0-9]+ test cases?\)' "$1" | sort | tr '\n' ' '; }
for spec in "1 [NativeBoundedExchange]" "2 [NativeBoundedExchange]" "4 [NativeBoundedExchange]" \
            "1 [NativeDistributed2D]" "2 [NativeDistributed2D]" "4 [NativeDistributed2D]" \
            "1 [NativeDistributed3D]" "2 [NativeDistributed3D]" "4 [NativeDistributed3D]" \
            "1 [NativePartition3D]" "2 [NativePartition3D]" "4 [NativePartition3D]" \
            "1 [NativePhaseOwnership3D]" "2 [NativePhaseOwnership3D]" "4 [NativePhaseOwnership3D]" \
            "1 [NativeMesh3D]" \
            "1 [NativeReassessment3D]" "2 [NativeReassessment3D]" "4 [NativeReassessment3D]" \
            "1 [NativeBridge3D]" "2 [NativeBridge3D]" "4 [NativeBridge3D]" \
            "1 [NativeMappedReader3D]" "2 [NativeMappedReader3D]" "4 [NativeMappedReader3D]" \
            "1 [NativeCurrentNormalization3D]" "2 [NativeCurrentNormalization3D]" "4 [NativeCurrentNormalization3D]" \
            "1 [NativeReader]" "2 [NativeReader]" "4 [NativeReader]" \
            "1 [AdaptationMPI]" "2 [AdaptationMPI]" "4 [AdaptationMPI]" \
            "1 [NativeEngineHandover3D]" "2 [NativeEngineHandover3D]" "4 [NativeEngineHandover3D]" \
            "${SPECS[@]}"; do
  read -r ranks tag <<< "$spec"
  name=$(echo "$tag" | tr -d '[].')_n$ranks
  echo "$(date '+%T') unit $tag ranks=$ranks $(host)"
  run_unit $DRIVER $ranks "$tag" $O/unit/$name.log; urc=$?
  echo "$(date '+%T') unit $tag ranks=$ranks rc=$urc: $(grep -E 'test cases|All tests passed' $O/unit/$name.log | tail -1)"
  case " $ADDED " in
    *" $tag "*)
      run_unit $DRIVER_701 $ranks "$tag" $O/unit/${name}_build701.log; brc=$?
      echo "$(date '+%T')   build-701 driver: rc=$brc: $(counts $O/unit/${name}_build701.log)"
      [ $brc = $urc ] && [ "$(counts $O/unit/$name.log)" = "$(counts $O/unit/${name}_build701.log)" ] \
        || { echo "  $name: assertion counts or rc differ from build 701"; unit_bad="$unit_bad ${name}:vs701"; } ;;
  esac
  if [ $urc != 0 ]; then
    unit_bad="$unit_bad $name"
    if [ "$tag" != "[NativeBoundedExchange]" ]; then
      run_unit $DRIVER_701 $ranks "$tag" $O/unit/${name}_build701.log; brc=$?
      echo "$(date '+%T')   build-701 driver: rc=$brc: $(grep -E 'test cases|All tests passed' $O/unit/${name}_build701.log | tail -1)"
    fi
  fi
done
echo "$(date '+%T') unit failures:${unit_bad:- none}"

echo "$(date '+%T') apply the probe overlay $(host)"
cd $REPO
copy_pinned probe_overlay probe_overlay.sha256 "${OVERLAY[@]}"
build_driver su2-mem3-probe-build $O/scratch_probe_build.log $PROBE_DRIVER
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "restored tree differs from $SOURCE"
echo "$(date '+%T') restore build start $(host)"
(cd $O && capped su2-mem3-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/restore_build.log 2>&1) \
  || fail "restore build"
echo "$(date '+%T') restore rebuild shas: SU2_CFD $(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -c1-16) test_driver $(sha256sum $B/UnitTests/test_driver | cut -c1-16)"
cp $SOLVER_701 $B/SU2_CFD/src/SU2_CFD && cp $DRIVER_701 $B/UnitTests/test_driver || fail "copy back build-701 binaries"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-701 binaries copied back and verified (SU2_CFD ${s:0:16}, test_driver ${t:0:16})" \
  || fail "copied-back shas ${t:0:16} ${s:0:16}"

bad=
replay() {  # replay <label> <sensor> <expected mesh> <driver> [--env KEY=VALUE ...]
  local label=$1 sensor=$2 expected=$3 driver=$4; shift 4
  guard_wait_units
  echo "$(date '+%T') start $label $* $(host)"
  (cd $S && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $driver --sensor $sensor "$@" \
    > $S/launch_$label.log 2>&1) || { echo "replay $label: launch rc != 0"; bad="$bad $label:rc"; }
  [ -s $S/run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  local mesh
  mesh=$(sha256sum $S/run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat $S/run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || { echo "replay $label: mesh ${mesh:0:12} is not ${expected:0:12}"; bad="$bad $label:mesh_differs"; }
}
replay T1 $SENSOR_TODAY $EXPECTED_TODAY $PROBE_DRIVER --env SU2_NATIVE_MEM1_PROBE=1 --env SU2_NATIVE_MEM1_NOTRIM=1
replay C1 $SENSOR_CYL $EXPECTED_CYL $PROBE_DRIVER --env SU2_NATIVE_MEM1_PROBE=1 --env SU2_NATIVE_MEM1_NOTRIM=1
replay T2 $SENSOR_TODAY $EXPECTED_TODAY $PROBE_DRIVER --env SU2_NATIVE_MEM1_PROBE=2 --env SU2_NATIVE_MEM1_NOTRIM=1
replay C2 $SENSOR_CYL $EXPECTED_CYL $PROBE_DRIVER --env SU2_NATIVE_MEM1_PROBE=2 --env SU2_NATIVE_MEM1_NOTRIM=1
replay TP $SENSOR_TODAY $EXPECTED_TODAY $DRIVER
echo "$(date '+%T') replay failures:${bad:- none}; unit failures:${unit_bad:- none}"
[ -z "$bad" ] && [ -z "$unit_bad" ] && echo "$(date '+%T') MEM3 CHAIN PASSED" || { echo "$(date '+%T') MEM3 CHAIN FAILED"; exit 1; }
