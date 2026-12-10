#!/bin/bash
# WW1 scratch prototype build chain:
# waits for any active su2-* unit (R12/R1) -> clean check -> apply WW1 patch ->
# build test_driver (-j 3, nice 19, capped unit) -> save test_driver_ww1 ->
# restore sources -> clean check -> rebuild and verify build-702 SHAs.
set -u
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
N=$NIGHT/WW1
NINJA=$REPO/integration_evidence/build-integrated-v2/tools/ninja
B=$REPO/integration_evidence/build-integrated-v3-p5-20261114
D=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
FILES="Common/src/adaptation/native_engine3d/NativeRemeshRun.inc Common/src/adaptation/CNativeImport3D.cpp Common/src/adaptation/CNativePartition3D.cpp"
export OMP_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp

. "$NIGHT/SURF1A/launch_guard.sh" || exit 2
guard_refuse_inside_unit
guard_lock
guard_wait_units

cd "$REPO" || exit 2
restore() { git checkout -- $FILES; true; }
clean() { git diff --quiet -- Common SU2_CFD UnitTests; }
clean || { echo "tree not clean"; exit 1; }

python3 "$N/apply_ww1.py" || { restore; exit 1; }
systemd-run --user --wait --collect --unit=su2-ww1-build-probe -p MemoryMax=19G -p MemorySwapMax=0 \
  --setenv=OMP_NUM_THREADS=1 --setenv=TMPDIR="$TMPDIR" \
  nice -n 19 "$NINJA" -C "$B" -j 3 UnitTests/test_driver > "$N/build_probe.log" 2>&1
rc=$?
echo "probe build rc=$rc"
if [ $rc = 0 ]; then
  cp "$B/UnitTests/test_driver" "$D/test_driver_ww1"
  sha256sum "$D/test_driver_ww1" | cut -c1-16
fi

restore
clean && echo "sources restored clean" || { echo "RESTORE FAILED"; exit 1; }

systemd-run --user --wait --collect --unit=su2-ww1-build-restore -p MemoryMax=19G -p MemorySwapMax=0 \
  --setenv=OMP_NUM_THREADS=1 --setenv=TMPDIR="$TMPDIR" \
  nice -n 19 "$NINJA" -C "$B" -j 3 SU2_CFD/src/SU2_CFD UnitTests/test_driver > "$N/build_restore.log" 2>&1
rrc=$?
echo "restore build rc=$rrc"
t=$(sha256sum "$B/UnitTests/test_driver" | cut -c1-16)
s=$(sha256sum "$B/SU2_CFD/src/SU2_CFD" | cut -c1-16)
echo "restored test_driver=$t SU2_CFD=$s"
if [ "$t" = "d28b38b181c7b4b0" ] && [ "$s" = "24b98aabd3244149" ]; then
  echo "build-702 shas verified"
else
  echo "SHA MISMATCH (expected d28b38b181c7b4b0 / 24b98aabd3244149)"
  exit 1
fi
[ $rc = 0 ] || exit 1
