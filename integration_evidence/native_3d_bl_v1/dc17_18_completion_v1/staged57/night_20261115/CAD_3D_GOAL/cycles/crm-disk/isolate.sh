#!/bin/bash
# Prepare an independent directory only after the parent has stopped.
set -euo pipefail
test "$(hostname -s)" = nodevg-a-1 && test ! -e replay || exit 2
test -s results.sha256 && test -s checks.sha256 || exit 3
if qstat -j "$(cat submit.log)" >/dev/null 2>&1; then exit 4; fi
date; hostname; uptime; free -h;df -h .
nice -n19 sha256sum --quiet -c disk.sha256 -c pin.sha256 -c inputs.sha256 -c results.sha256 -c checks.sha256
echo 'deda3fe5eed755831baae65e1d5d3d59f7aa32ba64cc0a544ca5a95b52e10631  run.cfg' |sha256sum --quiet -c -
grep -q 'Exit Success (SU2_CFD)' run.log
test "$(grep -c '^NATIVE3D_LOCAL_BL stage=' run.log)" = 2
export STUDY="$(realpath ../goal_build5)"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
(cd "$STUDY";nice -n19 sha256sum --quiet -c runtime.sha256 -c checks.sha256;cd src;sha256sum --quiet -c ../candidate.sha256)
mkdir replay
nice -n19 /usr/bin/time -v python3 -Bu restore.py build >replay/build.log 2>&1 || { tail -30 replay/build.log;exit 1; }
for suffix in '' .native_ref .native_bl_base;do
  cp "adapted_mesh_adap_00001.su2$suffix" "replay/HLPW5_TC1_Adapt.su2$suffix"
done
cp restart_flow_adap_00001.dat replay/restart_flow.dat
cp height-2-?.bin symmetry_ref.txt replay/
cp disk.cfg replay/run.cfg
cp disk.sge replay/
cd replay
sed -n -e 's/  adapted_mesh_adap_00001\.su2/  HLPW5_TC1_Adapt.su2/p' \
   -e 's/  restart_flow_adap_00001.dat/  restart_flow.dat/p' -e '/  height-2-[0-5]\.bin$/p' ../results.sha256 >start.sha256
test "$(wc -l <start.sha256)" = 10
grep -E '  (symmetry_ref.txt|/.*\.stp)$' ../historical.sha256 >>start.sha256
test "$(wc -l <start.sha256)" = 12
sed -n -e 's/  disk.cfg$/  run.cfg/p' -e '/  disk.sge$/p' ../disk.sha256 >>start.sha256
test "$(wc -l <start.sha256)" = 14
sha256sum replay_cfd build.log >>start.sha256
nice -n19 sha256sum --quiet -c start.sha256
date
