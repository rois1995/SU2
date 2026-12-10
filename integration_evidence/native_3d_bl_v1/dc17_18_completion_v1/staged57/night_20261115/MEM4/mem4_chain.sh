#!/bin/bash
# MEM4 scratch chain (heap release at phase exits; identity item on top of the staged MEM1 + MEM2 + MEM3 code).
# Pattern of MEM3/mem3_chain.sh, with:
#  - staged_code/ = the full MEM1 + MEM2 + MEM3 + MEM4 set (staged_files.txt, staged_code.sha256), the MEM4 sites kept
#    after mem4_measure.sh (KEEP_SITES below, the lab mask of the probe overlay that reproduces them);
#  - the probe driver is the one built and measured by mem4_measure.sh (test_driver_mem4probe, sha from measure.log;
#    probe_overlay/ unchanged since, probe_overlay.sha256);
#  - unit tests: the MEM3 set at 1 / 2 / 4 ranks, each compared with its MEM3 log (per-rank assertion counts and rc);
#    the MEM3 engine tags and two remesher tags (two normalization stages, construction hand-off)
#    also run with the build-701 driver and must give its rc and per-rank assertion counts;
#  - replays (S/run_<label>, units su2-mem4-<label>): T1 / C1 probe level 1 with SU2_NATIVE_MEM1_NOTRIM=1 and
#    SU2_NATIVE_MEM4_SITES=KEEP_SITES, TP = today with the production driver test_driver_mem4 (no probe).
#    References for the exact rows: MEM3/S run_T1, run_C1, run_TP.
# Start (outside any su2-* unit):
#   M=<this folder>; systemd-run --user --unit=mem4-chain --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$M /bin/bash -c "$M/mem4_chain.sh > $M/chain.log 2>&1"
set -u
KEEP_SITES=1  # set after the measurement (mem4_measure.sh, MEM4_READINGS.txt R-28) (1 = before Reassess, 2 = before the engine)
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/MEM4
S=$O/S
M3=$NIGHT/MEM3
STATUS=$NIGHT/GB3/build701/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
ZR=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
DRIVER=$ZR/test_driver_mem4
PROBE_DRIVER=$ZR/test_driver_mem4probe
SOLVER_701=$ZR/SU2_CFD_701
DRIVER_701=$ZR/test_driver_gb3_701
SENSOR_TODAY=$NIGHT/FP0/cases/B/sensor.bin
SENSOR_CYL=$NIGHT/QC3/geo/sensor_cyl.bin
EXPECTED_TODAY=3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9
EXPECTED_CYL=a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8
NEW=Common/include/adaptation/CNativeMem1Probe.hpp
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp
unset ZR_SKIP1 ZR_CAP
fail() { echo "$(date '+%T') MEM4 FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
case "$KEEP_SITES" in 1|2|3) ;; *) echo "KEEP_SITES not set"; exit 2 ;; esac
cd $O || exit 2
NFILES=25
mapfile -t FILES < staged_files.txt
[ "${#FILES[@]}" = "$NFILES" ] || fail "unexpected staged file list"
clean() { git -C $REPO diff --quiet -- Common SU2_CFD UnitTests && [ ! -e "$REPO/$NEW" ]; }
applied=0
restore() {
  if [ $applied = 1 ]; then (cd $REPO && git checkout -- "${FILES[@]}") && applied=0; fi
  true
}
trap restore EXIT
. $NIGHT/SURF1A/launch_guard.sh || exit 2
guard_refuse_inside_unit
guard_lock

copy_pinned() {  # copy_pinned <folder> <manifest> <file...>: copy pinned files into the tree and verify each sha
  local folder=$1 manifest=$2; shift 2
  for f in "$@"; do
    cp "$O/$folder/$(basename $f)" "$REPO/$f"
    [ "$(sha256sum "$REPO/$f" | cut -d' ' -f1)" = "$(grep " $(basename $f)\$" $O/$manifest | cut -d' ' -f1)" ] \
      || fail "$f is not the pinned file of $manifest"
  done
}

echo "$(date '+%T') PREFLIGHT KEEP_SITES=$KEEP_SITES $(host)"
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
PROBE_SHA=$(sed -n "s|.* driver $PROBE_DRIVER \([0-9a-f]*\)$|\1|p" $O/measure.log)
[ -n "$PROBE_SHA" ] && [ "$(sha256sum $PROBE_DRIVER | cut -d' ' -f1)" = "$PROBE_SHA" ] || fail "the probe driver is not the measured one"
echo "$(date '+%T') probe driver = measured driver ${PROBE_SHA:0:16}"
cd $REPO
clean || fail "tree not clean"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "production differs from the build-701 source commit $SOURCE"
for label in T1 C1 TP; do [ ! -e "$S/run_$label" ] || fail "$S/run_$label exists"; done

echo "$(date '+%T') apply MEM1 + MEM2 + MEM3 + MEM4 production files $(host)"
applied=1
copy_pinned staged_code staged_code.sha256 "${FILES[@]}"
changed=$(git diff --name-only -- Common SU2_CFD UnitTests | sort)
[ "$changed" = "$(printf '%s\n' "${FILES[@]}" | sort)" ] || fail "the copy changed other files: $changed"
git -c diff.ignoreSubmodules=all diff -- "${FILES[@]}" > $O/production.diff
echo "$(date '+%T') build su2-mem4-build start $(host)"
(cd $O && capped su2-mem4-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/scratch_build.log 2>&1); rc=$?
echo "$(date '+%T') build su2-mem4-build rc=$rc"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/scratch_build.log; fail "build su2-mem4-build"; }
cp $B/UnitTests/test_driver $DRIVER && echo "$(date '+%T') driver $DRIVER $(sha256sum $DRIVER | cut -d' ' -f1)"

# Focused unit tests. Spec "<ranks> <tag>": 1 = one process without mpirun, 2 / 4 = mpirun -n.
mkdir -p $O/unit && cd $O/unit  # the tests run in this folder (files they may write stay here)
unit_bad=
test_no=0
run_unit() {  # run_unit <driver> <ranks> <tag> <log>
  local driver=$1 ranks=$2 tag=$3 log=$4
  test_no=$((test_no + 1))
  if [ "$ranks" = 1 ]; then
    capped su2-mem4-test$test_no env OMPI_MCA_osc=pt2pt timeout 3600 $driver "$tag" > $log 2>&1
  else
    capped su2-mem4-test$test_no env OMPI_MCA_osc=pt2pt timeout 3600 mpirun --bind-to none -n $ranks \
      -x OMPI_MCA_osc -x TMPDIR $driver "$tag" > $log 2>&1
  fi
}
counts() { grep -aoE '\([0-9]+ assertions? in [0-9]+ test cases?\)|[0-9]+ failed' "$1" | sort | tr '\n' ' '; }
mem3_log() {  # the MEM3 log of a unit run (the rerun folder holds the corrected-test runs)
  if [ -e $M3/unit_rerun/$1.log ]; then echo $M3/unit_rerun/$1.log; else echo $M3/unit/$1.log; fi
}
BASE="[NativeBoundedExchange] [NativeDistributed2D] [NativeDistributed3D] [NativePartition3D] [NativePhaseOwnership3D]
 [NativeReassessment3D] [NativeBridge3D] [NativeMappedReader3D] [NativeCurrentNormalization3D] [NativeReader]
 [AdaptationMPI] [NativeEngineHandover3D]"
ADDED_MEM3="[NativeBidirectionalLength3D] [NativeConstructionSweep3D] [NativeCollapseFilter3D] [NativeCoordinateStar3D]
 [NativeCoarsenQualityReturn3D] [NativeOversizedStar3D] [NativeRepair3D] [NativeDefault3D] [NativeBudget3D]"
ADDED_MEM4="[NativeNormalizationPublication3D] [NativeConstructionHandoff3D]"
SPECS=()
for t in $BASE; do SPECS+=("1 $t" "2 $t" "4 $t"); done
SPECS+=("1 [NativeMesh3D]")
for t in $ADDED_MEM3 $ADDED_MEM4; do SPECS+=("1 $t" "2 $t" "4 $t"); done
for spec in "${SPECS[@]}"; do
  read -r ranks tag <<< "$spec"
  name=$(echo "$tag" | tr -d '[].')_n$ranks
  echo "$(date '+%T') unit $tag ranks=$ranks $(host)"
  run_unit $DRIVER $ranks "$tag" $O/unit/$name.log; urc=$?
  echo "$(date '+%T') unit $tag ranks=$ranks rc=$urc: $(grep -aE 'test cases|All tests passed' $O/unit/$name.log | tail -1)"
  ok=1
  if [ -e "$(mem3_log $name)" ]; then  # same rc class and per-rank counts as MEM3
    m3=$(mem3_log $name)
    [ "$(counts $O/unit/$name.log)" = "$(counts $m3)" ] || { echo "  $name: counts differ from MEM3 ($m3)"; ok=0; }
  fi
  case " $(echo $ADDED_MEM3 $ADDED_MEM4) " in
    *" $tag "*)
      run_unit $DRIVER_701 $ranks "$tag" $O/unit/${name}_build701.log; brc=$?
      echo "$(date '+%T')   build-701 driver: rc=$brc: $(counts $O/unit/${name}_build701.log)"
      [ $brc = $urc ] && [ "$(counts $O/unit/$name.log)" = "$(counts $O/unit/${name}_build701.log)" ] \
        || { echo "  $name: assertion counts or rc differ from build 701"; ok=0; }
      [ $urc = 0 ] || echo "  $name: rc=$urc as the build-701 driver (pre-existing, MEM3 R-26)" ;;
    *) [ $urc = 0 ] || ok=0 ;;
  esac
  [ $ok = 1 ] || unit_bad="$unit_bad $name"
done
echo "$(date '+%T') unit failures:${unit_bad:- none}"

cd $REPO
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "restored tree differs from $SOURCE"
echo "$(date '+%T') restore build start $(host)"
(cd $O && capped su2-mem4-restore $NINJA -C $B -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > $O/restore_build.log 2>&1) \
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
PROBE=(--env SU2_NATIVE_MEM1_PROBE=1 --env SU2_NATIVE_MEM1_NOTRIM=1 --env SU2_NATIVE_MEM4_SITES=$KEEP_SITES)
replay T1 $SENSOR_TODAY $EXPECTED_TODAY $PROBE_DRIVER "${PROBE[@]}"
replay C1 $SENSOR_CYL $EXPECTED_CYL $PROBE_DRIVER "${PROBE[@]}"
replay TP $SENSOR_TODAY $EXPECTED_TODAY $DRIVER
(cd $S && python3 -B analyse_mem4.py chain T1:C1:T1:C1 single=TP:TP > $S/analyse_chain.log 2>&1) || bad="$bad analysis"
cat $S/analyse_chain.log
echo "$(date '+%T') replay failures:${bad:- none}; unit failures:${unit_bad:- none}"
[ -z "$bad" ] && [ -z "$unit_bad" ] && echo "$(date '+%T') MEM4 CHAIN PASSED" || { echo "$(date '+%T') MEM4 CHAIN FAILED"; exit 1; }
