#!/bin/bash
set -euo pipefail
test ! -e replay
date;hostname;uptime;free -h;df -h .
if qstat -j "$(cat submit.log)" >/dev/null 2>&1;then exit 2;fi
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
nice -n19 sha256sum --quiet -c inputs.sha256 -c pin.sha256 -c results.sha256 -c checks.sha256
grep -q 'Exit Success (SU2_CFD)' run.log
test "$(grep -c '^NATIVE3D_LOCAL_BL stage=' run.log)" = 2
if [[ $(cat origin.txt) == goal_iges1 ]]; then
  mesh=mesh.su2
  restart=restart.dat
  fixed=AileM6_with_thick_TE.igs
else
  mesh=HLPW5_TC1_Adapt.su2
  restart=restart_flow.dat
  fixed=symmetry_ref.txt
fi
mkdir replay
cp observe_cfd events.sge "$fixed" height-2-?.bin replay/
cp disk.cfg replay/run.cfg
for suffix in '' .native_ref .native_bl_base;do
  cp "adapted_mesh_adap_00001.su2$suffix" "replay/$mesh$suffix"
done
cp restart_flow_adap_00001.dat "replay/$restart"
if [[ $mesh == mesh.su2 ]];then
  nice -n19 /usr/bin/time -v python3 -Bu -c 'from replay_m6 import target; target()' >replay/target.log 2>&1
fi
sed -n -e "s/  adapted_mesh_adap_00001[.]su2/  $mesh/p" -e "s/  restart_flow_adap_00001.dat/  $restart/p" \
    -e '/  height-2-[0-5][.]bin$/p' results.sha256 >replay/start.sha256
test "$(wc -l <replay/start.sha256)" = 10
grep -E '  (AileM6_with_thick_TE.igs|symmetry_ref.txt|/.*[.]stp)$' donor.sha256 >>replay/start.sha256
sed -n -e 's/  disk.cfg$/  run.cfg/p' -e '/  events.sge$/p' pin.sha256 >>replay/start.sha256
grep '  observe_cfd$' inputs.sha256 >>replay/start.sha256
if [[ $mesh == mesh.su2 ]];then
  test "$(wc -l <replay/start.sha256)" = 14
  (cd replay;sha256sum target.bin target.log >>start.sha256)
else
  test "$(wc -l <replay/start.sha256)" = 15
fi
(cd replay;nice -n19 sha256sum --quiet -c start.sha256)
date
