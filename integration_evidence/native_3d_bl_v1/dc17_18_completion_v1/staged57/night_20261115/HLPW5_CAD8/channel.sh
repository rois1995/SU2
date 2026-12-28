#!/bin/bash
# Run in a fresh test directory nested under the CAD review folder.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
: "${STUDY:?}"
stage=${1:?}
ranks=${3:-1}
workers=${4:-1}
[[ $ranks =~ ^[12]$ && $workers =~ ^[12]$ && $workers -le $ranks ]] || exit 2
[[ ${5:-NO} = NO || ${5:-NO} = YES ]] || exit 2
test ! -e "$stage" && mkdir "$stage" || exit 4
occt=$STUDY/deps/occt-7.8.1
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export LD_LIBRARY_PATH="$occt/lib:$mpi/lib:${LD_LIBRARY_PATH:-}" PATH="$mpi/bin:$PATH"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
solver=$STUDY/build/SU2_CFD/src/SU2_CFD
uptime
free -h
if [ ! -s exact.stp ] || [ ! -s extended.stp ]; then
  nice -n 19 g++ -std=c++17 -isystem "$occt/include/opencascade" channel_step.cpp -o stepgen -L"$occt/lib" \
      -lTKPrim -lTKDESTEP -lTKXSBase -lTKTopAlgo -lTKBRep -lTKMath -lTKernel
  nice -n 19 ./stepgen >stepgen.log
fi
nice -n 19 python3 -B channel.py "$stage" "${2:?}"
for cfg in "$stage"/{exact,extended}/channel.cfg; do
  sed -i "s/^ADAP_NATIVE_RANKS= 1$/ADAP_NATIVE_RANKS= $workers/; /^WRT_PERFORMANCE=/d" "$cfg"
  echo "WRT_PERFORMANCE= ${5:-NO}" >> "$cfg"
done
sha256sum channel.sh channel_step.cpp channel.py meshgen.py common.cfg bump3d_euler.cfg exact.stp extended.stp \
  "$solver" "$stage"/{exact,extended}/{mesh.su2,channel.cfg} > "$stage/inputs.sha256"
for m in exact extended; do
  (
    cd "$stage/$m"
    echo "CHANNEL $m"
    uptime
    free -h
    rc=0
    nice -n 19 timeout -k 30 600 mpirun --bind-to none --mca btl self,vader,tcp -np "$ranks" \
      "$solver" channel.cfg >run.log 2>&1 || rc=$?
    echo "$rc" >status
    echo "solver_rc=$rc"
    grep -Ea '^(CAD reference promoted|CAD3E_HAUSDORFF_CERT|.*Exit Success|.*Error in "|.*adaptation event|.*Native3D .*reject)' run.log | tail -10 | cut -c1-398 || :
    if (( rc )); then grep -A5 -E 'Error in "' run.log |tail -6|cut -c1-194 || :; fi
    if (( rc >= 124 )); then exit "$rc"; fi
  )
done
