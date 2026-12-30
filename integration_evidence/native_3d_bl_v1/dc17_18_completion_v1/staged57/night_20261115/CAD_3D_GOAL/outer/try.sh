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
  test ! -e closure
  mkdir "$TMPDIR"
  nice -n19 /usr/bin/time -v python3 -Bu build.py
  sha256sum closure closure.cpp >program.sha256
  exit 0
fi
test ! -e m6.log
nice -n19 sha256sum --quiet -c program.sha256
for prefix in m6 hlp;do
  base=../goal_integral1
  if [[ "$prefix" == hlp ]]; then base=../goal_integral2;fi
  nice -n19 python3 -Bu audit.py "$base" "$prefix" prepare
  date;free -h;df -h .
  nice -n19 timeout -k 15 1100 mpirun -np "$NSLOTS" --bind-to none --mca btl self,vader,tcp -x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS bash -c 'exec /usr/bin/time -q -f "%M" -o "peak-$2-$OMPI_COMM_WORLD_RANK.kib" ./closure "$@"' run "$base" "$prefix" >"$prefix.log" 2>&1 || { tail -18 "$prefix.log";exit 2; }
  nice -n19 sha256sum "$prefix"-*.bin >"$prefix.sha256"
  nice -n19 /usr/bin/time -v timeout -k 15 640 python3 -Bu audit.py "$base" "$prefix" >"audit-$prefix.log" 2>&1 || { grep -B3 -A9 Traceback "audit-$prefix.log";exit 3; }
  nice -n19 sha256sum --quiet -c "$prefix.sha256"
  date
done
nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256 -c bases.sha256 -c program.sha256
nice -n19 sha256sum *.log *.kib *.sha256 >receipt.list
date;free -h
