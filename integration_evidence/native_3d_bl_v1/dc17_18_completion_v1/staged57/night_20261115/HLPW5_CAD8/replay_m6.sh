#!/bin/bash
# Run in the parent M6 directory after the continuous check. Use a fresh directory for the isolated solve.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
sha256sum --check inputs.sha256
sha256sum --check m6-outputs.sha256
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="${STUDY:?}/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
test ! -e replay/job.id && test ! -e replay/run.log || exit 4
mkdir -p replay
sha256sum flow_adap_00001.vtu >replay/metric.sha256
nice -n 19 python3 -B replay_m6.py |tee replay/build.log
cd replay
sed -e 's/^ADAP_SUBITER= ( 2 )$/ADAP_SUBITER= ( 1 )/' -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' ../run.cfg >run.cfg
for setting in 'ADAP_LOOP= YES' 'RESTART_SOL= YES' 'ADAP_SUBITER= ( 1 )' 'ADAP_FLOW_ITER= ( 500 )'; do
  test "$(grep -Fxc "$setting" run.cfg)" = 1
done
for suffix in '' .native_ref .native_bl_base; do
  cp "../adapted_mesh_adap_00001.su2$suffix" "mesh.su2$suffix"
done
cp ../restart_flow_adap_00001.dat restart.dat
sed -n -e 's/  adapted_mesh_adap_00001\.su2/  mesh.su2/p' \
       -e 's/  restart_flow_adap_00001.dat/  restart.dat/p' ../m6-outputs.sha256 >inputs.sha256
sha256sum run.cfg target.bin replay_cfd >>inputs.sha256
test "$(wc -l <inputs.sha256)" = 7
sha256sum --check inputs.sha256
sed 's|"$study/build/SU2_CFD/src/SU2_CFD"|./replay_cfd|' ../m6.sge >m6.sge
grep -q './replay_cfd run.cfg' m6.sge
qsub -terse m6.sge | tee job.id
