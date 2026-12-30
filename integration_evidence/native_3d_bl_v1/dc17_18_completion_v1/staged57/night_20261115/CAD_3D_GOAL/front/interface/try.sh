#!/bin/bash
set -euo pipefail
ulimit -c 0
root=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
export STUDY="$(realpath ../goal_build6)"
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
  nice -n19 python3 -Bu interface.py
  mkdir "$TMPDIR"
  nice -n19 /usr/bin/time -v python3 -Bu build.py
  sha256sum closure closure.cpp >program.sha256
  exit 0
fi
test ! -e receipt.list
nice -n19 sha256sum --quiet -c program.sha256
for prefix in goal_iges2-1 goal_crm2-1 goal_iges2-2;do
  base=../goal_fans1/$prefix
  (cd "$base";sha256sum --quiet -c verified.sha256; grep -E '  (after|fringe-[0-9]+)\.bin$' raw.sha256|nice -n19 sha256sum --quiet -c -)
  if [[ -s "$prefix.sha256" ]];then
    nice -n19 sha256sum --quiet -c "$prefix.sha256"
    continue
  fi
  date;uptime;free -h;df -h .
  nice -n19 python3 -Bu report.py "$base" "$prefix" prepare
  test ! -f "$prefix.log"
  nice -n19 timeout -k 15 1500 mpirun -np "$NSLOTS" --bind-to none --mca btl self,vader,tcp -x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS bash -c 'exec /usr/bin/time -q -f "%M" -o "peak-$2-$OMPI_COMM_WORLD_RANK.kib" ./closure "$@"' run "$base" "$prefix" >"$prefix.log" 2>&1 || { tail -18 "$prefix.log";exit 2; }
  awk '{s+=$1}END{print "RSS KiB",s;exit !(NR==6 && s>0)}' peak-"$prefix"-*.kib
  nice -n19 sha256sum "$prefix"-*.bin "$prefix.log" peak-"$prefix"-*.kib >"$prefix.mesh.sha256"
  nice -n19 /usr/bin/time -v python3 -Bu interface.py "$base" "$prefix-reconnect.bin" >"$prefix.audit" 2>"$prefix.time" || { head -19 "$prefix.time";exit 1; }
  cat "$prefix.audit"
  nice -n19 python3 -Bu report.py "$base" "$prefix" | tee "$prefix.report"
  nice -n19 sha256sum "$prefix.mesh.sha256" "$prefix".{audit,report,time} >"$prefix.sha256"
done
sha256sum --quiet -c pin.sha256 -c program.sha256
sha256sum goal_*-?.sha256 >receipt.list
date;free -h
