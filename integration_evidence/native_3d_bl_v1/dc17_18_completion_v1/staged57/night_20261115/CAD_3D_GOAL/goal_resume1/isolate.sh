#!/bin/bash
# Prepare an independent directory only after the parent has stopped.
set -euo pipefail
test "$(hostname -s)" = nodevg-a-1 && test ! -e replay || exit 2
nice -n19 sha256sum --quiet -c disk.sha256
date; hostname; uptime; free -h;df -h .
(
  cd ../goal_crm1
  if qstat -j 690061 >/dev/null 2>&1; then exit 4; fi
  nice -n19 sha256sum --quiet -c "$OLDPWD/parent.sha256"
  nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256 -c results.sha256 -c checks.sha256
  grep -qx 'CFD_RC=1' cad_crm_step.o690061
  test "$(grep -c '^NATIVE3D_LOCAL_BL stage=' run.log)" = 2
  test "$(grep -c '^Native3D rejected event:' run.log)" = 1
  grep -Fxq 'Native3D rejected event: Native3D elapsed deadline exhausted after return-to-CFD packing.; accepted CFD mesh/solution retained.' run.log
)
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
  cp "../goal_crm1/adapted_mesh_adap_00001.su2$suffix" "replay/HLPW5_TC1_Adapt.su2$suffix"
done
cp ../goal_crm1/restart_flow_adap_00001.dat replay/restart_flow.dat
cp ../goal_crm1/{height-2-?.bin,symmetry_ref.txt} replay/
cp disk.cfg replay/run.cfg
cp disk.sge replay/
cd replay
sed -n -e 's/  adapted_mesh_adap_00001\.su2/  HLPW5_TC1_Adapt.su2/p' \
   -e 's/  restart_flow_adap_00001.dat/  restart_flow.dat/p' -e '/  height-2-[0-5]\.bin$/p' ../../goal_crm1/results.sha256 >start.sha256
test "$(wc -l <start.sha256)" = 10
grep -E '  (symmetry_ref.txt|/.*\.stp)$' ../../goal_crm1/historical.sha256 >>start.sha256
test "$(wc -l <start.sha256)" = 12
sed -n -e 's/  disk.cfg$/  run.cfg/p' -e '/  disk.sge$/p' ../disk.sha256 >>start.sha256
test "$(wc -l <start.sha256)" = 14
sha256sum replay_cfd build.log >>start.sha256
nice -n19 sha256sum --quiet -c start.sha256
date
