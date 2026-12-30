#!/bin/bash
set -euo pipefail
ulimit -c 0
root=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
export STUDY="$(realpath ../goal_build5)"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="$root/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt TMPDIR="$PWD/compile-tmp"
date; hostname; uptime; free -h; df -h .
nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256 -c bases.sha256
(cd "$STUDY";nice -n19 sha256sum --quiet -c runtime.sha256 -c checks.sha256;cd src;sha256sum --quiet -c ../candidate.sha256)
if [[ "$1" == build ]]; then
  test ! -e grow
  mkdir "$TMPDIR"
  nice -n19 /usr/bin/time -v python3 -Bu build.py
  sha256sum grow unit candidate/Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp compile-tmp/*.o >program.sha256
  exit 0
fi
nice -n19 sha256sum --quiet -c program.sha256 -c driver.sha256
test "$NSLOTS" = 6
mpi_run=(--bind-to none --mca btl self,vader,tcp -x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS)
rc=0
nice -n19 timeout -k 15 270 mpirun -np 1 "${mpi_run[@]}" ./unit '[CAD-9],[CAD-5],[CAD-6],[CAD-7D]' >tests.log 2>&1 || rc=$?
tail -12 tests.log
echo "TESTS_RC=$rc"
for c in m6 hlp; do
  mkdir "$c"
  cd "$c"
  if [[ "$c" == m6 ]]; then
    cad=../../orig10a/AileM6_with_thick_TE.igs
    base=../../goal_disk1/base
    unit=M
  else
    cad=$(awk '/.stp$/{print $2}' ../bases.sha256)
    base=../../goal_traceends2
    unit=IN
  fi
  date;uptime;free -h;df -h .
  result=0
  nice -n19 timeout -k 15 5400 mpirun -np "$NSLOTS" "${mpi_run[@]}" bash -c 'exec /usr/bin/time -q -f "%M" -o "peak-$OMPI_COMM_WORLD_RANK.kib" ../grow "$@"' run "$cad" "$base" "$unit" >run.log 2>&1 || result=$?
  grep -E '^LAYER_ERROR|BASE phase=|_H9 |BL_FINAL|^after |PREBL_HAUSDORFF' run.log|head -13 || true
  if ((result==0)); then
    nice -n19 python3 -Bu ../check.py "$c" >check.log 2>&1 || result=$?
    tail -9 check.log
  fi
  shopt -s nullglob
  nice -n19 sha256sum *.log *.kib *.csv *.bin >results.sha256
  echo "$c RC=$result"
  if ((result!=0)); then rc=1; fi
  cd ..
done
nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256 -c bases.sha256 -c program.sha256 -c driver.sha256
sha256sum tests.log *.sha256 m6/results.sha256 hlp/results.sha256 >receipt.list
date;free -h
exit "$rc"
