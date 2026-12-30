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
  test ! -e driver.cpp
  mkdir "$TMPDIR"
  nice -n19 /usr/bin/time -v python3 -Bu build.py
  sha256sum original trial compile-tmp/*.o >program.sha256
  exit 0
fi
nice -n19 sha256sum --quiet -c program.sha256 -c source.sha256
test "$NSLOTS" = 6
mpi_run=(-np 6 -x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS)
profile() {
  local name=$1 bin=$2 ref=$3
  shift 3
  test ! -e "$name.bin"
  nice -n19 mpirun "${mpi_run[@]}" "$@" "./$bin" "$(awk '{print $2}' inputs.sha256)" ../goal_crm1/prebl-2.bin "../goal_crm1/$ref" "$name.bin" >"$name.log" 2>&1 || { tail -15 "$name.log";exit 5; }
  nice -n19 sha256sum "$name.bin" "$name.log" >"$name.sha256"
  grep WALL_FRAME "$name.log"
  date
}
unset TEST_FROM_PROMOTION
TEST_FROM_PROMOTION=1 profile memory original initial.native_ref -x TEST_FROM_PROMOTION
profile disk original adapted_mesh_adap_00001.su2.native_ref
profile repeat trial adapted_mesh_adap_00001.su2.native_ref
nice -n19 sha256sum --quiet -c bases.sha256 -c inputs.sha256 -c memory.sha256 -c disk.sha256 -c repeat.sha256
rc=0
nice -n19 /usr/bin/time -v python3 -Bu check.py >check.log 2>check.time || rc=$?
sha256sum program.sha256 memory.sha256 disk.sha256 repeat.sha256 check.log check.time >results.sha256
cat check.log; head -7 check.time;date
exit "$rc"
