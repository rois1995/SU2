#!/bin/bash
set -euo pipefail
test ! -e replay
date;hostname;uptime;free -h;df -h .
if qstat -j "$(cat submit.log)" >/dev/null 2>&1;then exit 2;fi
nice -n19 sha256sum --quiet -c inputs.sha256 -c pin.sha256 -c results.sha256 -c checks.sha256
grep -q 'Exit Success (SU2_CFD)' run.log
test "$(grep -c '^NATIVE3D_LOCAL_BL stage=' run.log)" = 2
test "$(grep -c '^Saved native adaptation target ' run.log)" = 1
if [[ $(cat origin.txt) == goal_iges1 ]]; then
  mesh=mesh.su2
  restart=restart.dat
  fixed=AileM6_with_thick_TE.igs
  count=9
else
  mesh=HLPW5_TC1_Adapt.su2
  restart=restart_flow.dat
  fixed=symmetry_ref.txt
  count=10
fi
target=(*adap_00001.native_target)
test "${#target[@]}" = 1 && test -s "$target"
mkdir replay
cp observe_cfd events.sge "$fixed" replay/
cp disk.cfg replay/run.cfg
for suffix in '' .native_ref .native_bl_base;do
  cp "adapted_mesh_adap_00001.su2$suffix" "replay/$mesh$suffix"
done
cp restart_flow_adap_00001.dat "replay/$restart"
cp "$target" replay/donor.native_target
sed -n -e "s/  adapted_mesh_adap_00001[.]su2/  $mesh/p" -e "s/  restart_flow_adap_00001.dat/  $restart/p" \
    -e 's/  .*adap_00001[.]native_target$/  donor.native_target/p' results.sha256 >replay/start.sha256
test "$(wc -l <replay/start.sha256)" = 5
grep -E '  (AileM6_with_thick_TE.igs|symmetry_ref.txt|/.*[.]stp)$' donor.sha256 >>replay/start.sha256
sed -n -e 's/  disk.cfg$/  run.cfg/p' -e '/  events.sge$/p' pin.sha256 >>replay/start.sha256
grep '  observe_cfd$' inputs.sha256 >>replay/start.sha256
test "$(wc -l <replay/start.sha256)" = "$count"
(cd replay;nice -n19 sha256sum --quiet -c start.sha256)
date
