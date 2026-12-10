#!/bin/bash
# MEM4 placement measurement (heap release at phase exits; identity item on top of the staged MEM1 + MEM2 + MEM3 code).
# Pattern of MEM3/mem3_chain.sh, measurement part only:
#  - staged_code/ = MEM3 set + the MEM4 candidate (malloc_trim(0) before Reassess and before the engine,
#    NativeRemeshRun.inc), probe_overlay/ = MEM3 overlay + the same two sites behind the lab mask SU2_NATIVE_MEM4_SITES
#    (1 = before Reassess, 2 = before the engine; unset = both) with a timed row per release (CNativeMem1Probe.hpp);
#  - one probe driver build (test_driver_mem4probe); the sources are restored right after it and the build-701 binaries
#    copied back into the build folder (the restore rebuild of its objects follows in the MEM4 chain);
#  - replays (S/run_<label>, units su2-mem4-<label>, probe level 1, frozen G5 event 1, 6 ranks):
#      M0  SITES=0 NOTRIM=1  control = MEM3 behaviour with the same binary
#      MA  SITES=1 NOTRIM=1  release before Reassess only
#      MAB SITES=3 NOTRIM=1  before Reassess and before the engine
#      MABC SITES=3          as MAB plus the MEM1 scratch release after each ownership exchange (NOTRIM unset)
#    today (T) and cyl (C) each. The meshes must equal the references.
# Start (outside any su2-* unit):
#   M=<this folder>; systemd-run --user --unit=mem4-measure --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
#     -p WorkingDirectory=$M /bin/bash -c "$M/mem4_measure.sh > $M/measure.log 2>&1"
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
O=$NIGHT/MEM4
S=$O/S
STATUS=$NIGHT/GB3/build701/build_status.json
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
ZR=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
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
fail() { echo "$(date '+%T') MEM4 MEASURE FAILED: $*"; exit 1; }
host() { echo "load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"; }
capped() {
  local unit=$1; shift
  systemd-run --user --wait --collect --pipe --quiet --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 \
    --unit="$unit" --working-directory="$PWD" --setenv=OMP_NUM_THREADS --setenv=OPENBLAS_NUM_THREADS \
    --setenv=MKL_NUM_THREADS --setenv=TMPDIR "$@" < /dev/null
}
cd $O || exit 2
NFILES=25; NOVERLAY=21; NTRACKED=28  # staged / overlay / tracked file counts (as MEM3)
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

copy_pinned() {  # copy_pinned <folder> <manifest> <file...>: copy pinned files into the tree and verify each sha
  local folder=$1 manifest=$2; shift 2
  for f in "$@"; do
    cp "$O/$folder/$(basename $f)" "$REPO/$f"
    [ "$(sha256sum "$REPO/$f" | cut -d' ' -f1)" = "$(grep " $(basename $f)\$" $O/$manifest | cut -d' ' -f1)" ] \
      || fail "$f is not the pinned file of $manifest"
  done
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
LABELS="M0_T MA_T MAB_T MABC_T M0_C MA_C MAB_C MABC_C"
for label in $LABELS; do [ ! -e "$S/run_$label" ] || fail "$S/run_$label exists"; done

echo "$(date '+%T') apply MEM1..MEM4 candidate files and the probe overlay $(host)"
applied=1
copy_pinned staged_code staged_code.sha256 "${FILES[@]}"
copy_pinned probe_overlay probe_overlay.sha256 "${OVERLAY[@]}"
echo "$(date '+%T') build su2-mem4-probe-build start $(host)"
(cd $O && capped su2-mem4-probe-build $NINJA -C $B -j 3 UnitTests/test_driver > $O/measure_probe_build.log 2>&1); rc=$?
echo "$(date '+%T') build su2-mem4-probe-build rc=$rc"
[ $rc = 0 ] || { grep -m8 -A5 'error:' $O/measure_probe_build.log; fail "probe build"; }
cp $B/UnitTests/test_driver $PROBE_DRIVER && echo "$(date '+%T') driver $PROBE_DRIVER $(sha256sum $PROBE_DRIVER | cut -d' ' -f1)"
restore
clean && echo "$(date '+%T') sources restored clean" || fail "restore"
git diff --quiet $SOURCE -- Common SU2_CFD UnitTests || fail "restored tree differs from $SOURCE"
cp $SOLVER_701 $B/SU2_CFD/src/SU2_CFD && cp $DRIVER_701 $B/UnitTests/test_driver || fail "copy back build-701 binaries"
t=$(sha256sum $B/UnitTests/test_driver | cut -d' ' -f1); s=$(sha256sum $B/SU2_CFD/src/SU2_CFD | cut -d' ' -f1)
[ "$t" = "$SHA_DRIVER" ] && [ "$s" = "$SHA_SOLVER" ] && echo "$(date '+%T') build-701 binaries copied back and verified (objects are rebuilt by the MEM4 chain's restore build)" \
  || fail "copied-back shas ${t:0:16} ${s:0:16}"

bad=
replay() {  # replay <label> <sensor> <expected mesh> [--env KEY=VALUE ...]
  local label=$1 sensor=$2 expected=$3; shift 3
  guard_wait_units
  echo "$(date '+%T') start $label $* $(host)"
  (cd $S && nice -n 19 python3 -B run_replay.py $label --no-perf --driver $PROBE_DRIVER --sensor $sensor "$@" \
    > $S/launch_$label.log 2>&1) || { echo "replay $label: launch rc != 0"; bad="$bad $label:rc"; }
  [ -s $S/run_$label/frozen_geometry_accepted.su2 ] || { echo "replay $label wrote no mesh"; bad="$bad $label:mesh"; return; }
  local mesh
  mesh=$(sha256sum $S/run_$label/frozen_geometry_accepted.su2 | cut -d' ' -f1)
  echo "$(date '+%T') $label $(cat $S/run_$label/construction_result.json) ${mesh:0:12} load=$(cut -d' ' -f1 /proc/loadavg)"
  [ "$mesh" = "$expected" ] || { echo "replay $label: mesh ${mesh:0:12} is not ${expected:0:12}"; bad="$bad $label:mesh_differs"; }
}
P1=(--env SU2_NATIVE_MEM1_PROBE=1)
for case in T C; do
  if [ $case = T ]; then sensor=$SENSOR_TODAY; expected=$EXPECTED_TODAY; else sensor=$SENSOR_CYL; expected=$EXPECTED_CYL; fi
  replay M0_$case $sensor $expected "${P1[@]}" --env SU2_NATIVE_MEM1_NOTRIM=1 --env SU2_NATIVE_MEM4_SITES=0
  replay MA_$case $sensor $expected "${P1[@]}" --env SU2_NATIVE_MEM1_NOTRIM=1 --env SU2_NATIVE_MEM4_SITES=1
  replay MAB_$case $sensor $expected "${P1[@]}" --env SU2_NATIVE_MEM1_NOTRIM=1 --env SU2_NATIVE_MEM4_SITES=3
  replay MABC_$case $sensor $expected "${P1[@]}" --env SU2_NATIVE_MEM4_SITES=3
done
echo "$(date '+%T') replay failures:${bad:- none}"
[ -z "$bad" ] && echo "$(date '+%T') MEM4 MEASURE PASSED" || { echo "$(date '+%T') MEM4 MEASURE FAILED"; exit 1; }
