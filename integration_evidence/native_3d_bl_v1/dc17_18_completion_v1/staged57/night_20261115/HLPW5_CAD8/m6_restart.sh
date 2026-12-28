#!/bin/bash
# Run inside a completed M6 control, with the original m6.sge, inputs.sha256 and m6_check.py.
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
test ! -e isolated
grep -qx 'M6_RC=0' "m6_cad8.o$(cat job.id)"
sha256sum --check inputs.sha256
nice -n 19 python3 m6_check.py continuous | tee continuous-check.log
sha256sum adapted_mesh_adap_0000{1,2}.su2{,.native_ref,.native_bl_base} restart_flow_adap_0000{1,2}.dat >m6-outputs.sha256
mkdir isolated
cd isolated
sed -e 's/^ADAP_LOOP= YES$/ADAP_LOOP= NO/' -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' \
    -e 's/^ITER= 20$/ITER= 1/' -e 's/^OUTPUT_FILES= ( RESTART, PARAVIEW, SURFACE_PARAVIEW )$/OUTPUT_FILES= ( RESTART )/' \
    ../run.cfg >run.cfg
for setting in 'ADAP_LOOP= NO' 'RESTART_SOL= YES' 'ITER= 1' 'OUTPUT_FILES= ( RESTART )' \
  'READ_BINARY_RESTART= YES' 'MESH_FILENAME= mesh.su2' 'SOLUTION_FILENAME= restart.dat'; do
  test "$(grep -Fxc "$setting" run.cfg)" = 1
done
for suffix in '' .native_ref .native_bl_base; do
  cp "../adapted_mesh_adap_00002.su2$suffix" "mesh.su2$suffix"
done
cp ../restart_flow_adap_00002.dat restart.dat
sed -n -e 's/  adapted_mesh_adap_00002\.su2/  mesh.su2/p' \
       -e 's/  restart_flow_adap_00002.dat/  restart.dat/p' ../m6-outputs.sha256 >inputs.sha256
grep '  /.*/SU2_CFD$' ../inputs.sha256 >>inputs.sha256
sha256sum run.cfg >>inputs.sha256
test "$(wc -l <inputs.sha256)" = 6
sha256sum --check inputs.sha256
cp ../m6.sge .
qsub -terse m6.sge | tee job.id
