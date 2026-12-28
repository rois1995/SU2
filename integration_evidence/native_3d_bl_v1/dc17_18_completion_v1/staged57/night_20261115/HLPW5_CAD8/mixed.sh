#!/bin/bash
# In channel/, use a fresh directory per independent attempt.
set -euo pipefail
ulimit -c 0
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
: "${STUDY:?}"
base=${1:?}
mode=${2:?}
mkdir -p "$base"
test ! -e "$base/$mode"
occt=$STUDY/deps/occt-7.8.1
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$occt/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
export SU2_NATIVE_CAD2_DIAG=1
solver=$STUDY/build/SU2_CFD/src/SU2_CFD
if [[ $mode != open && ! -s block_strip.stp ]]; then
  nice -n 19 g++ -std=c++17 -isystem "$occt/include/opencascade" upper_strip.cpp -o stripgen -L"$occt/lib" \
      -lTKPrim -lTKDESTEP -lTKXSBase -lTKTopAlgo -lTKBRep -lTKMath -lTKernel
  nice -n 19 ./stripgen >stripgen.log
fi
if [[ $mode == fault ]]; then
  if [[ ! -x fault_cfd ]]; then nice -n 19 python3 -B refresh_fault.py; fi
  solver=$PWD/fault_cfd
fi
nice -n 19 python3 -B mixed.py prepare "$base" "$mode"
(
  cd "$base/$mode"
  sha256sum ../../{mixed.py,mixed.sh,channel.py,capcheck.py,refresh_fault.py,upper_strip.cpp,meshgen.py,common.cfg,bump3d_euler.cfg} \
      "$solver" "$(sed -n 's/^ADAP_CAD_FILE= //p' channel.cfg)" channel.cfg mesh.su2 >inputs.sha256
  rc=0
  nice -n 19 timeout -k 15 240 mpirun --bind-to none --mca btl self,vader,tcp -np 2 \
    "$solver" channel.cfg >run.log 2>&1 || rc=$?
  echo "$rc" >status
  echo "solver_rc=$rc"
  grep -E 'CAD3E_HAUSDORFF_CERT|param_refresh|h9_failed|REFRESH_FAULT|Error in |adaptation event|rejected|Exit Success' run.log |tail -9|cut -c1-366 || :
)
nice -n 19 python3 -B mixed.py check "$base" "$mode"
