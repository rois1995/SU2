#!/bin/bash
# Run in the finished NativeMapped case. Build on its original compiler host. Submit separately.
set -euo pipefail
test "$(hostname -s)" = nodevg-a-1
test ! -e replay
export STUDY="$(realpath "$1")"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h
(cd "$STUDY"; sha256sum --quiet -c runtime.sha256 -c checks.sha256; cd src; sha256sum --quiet -c ../candidate.sha256)
sha256sum --quiet -c inputs.sha256 -c payloads.sha256 -c checker.sha256 -c replay.sha256
grep -Fqx "$(sha256sum "$STUDY/build/SU2_CFD/src/SU2_CFD")" inputs.sha256
echo 'ee0873c869012b447366ad355005b08caa09916e3d2ccb5786e918d062a15816  run.cfg' |sha256sum --quiet -c -
grep -q 'Exit Success (SU2_CFD)' run.log
awk -F, 'NR>1 {n[$4+0]++} END{if(length(n)!=3||n[0]!=20||n[1]!=500||n[2]!=500)exit 1}' history.csv
mkdir replay
/usr/bin/time -v nice -n19 python3 -Bu replay_m6.py >replay/build.log 2>&1 || { tail -30 replay/build.log;exit 1; }
sed -e 's/^ADAP_SUBITER= ( 2 )$/ADAP_SUBITER= ( 1 )/' -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' run.cfg >replay/run.cfg
(cd replay; sha256sum --quiet -c ../replay-config.sha256)
sed -e 's/m6_mapped/m6_replay/' -e 's|"$(realpath ../[^ ]*/build/SU2_CFD/src/SU2_CFD)"|./replay_cfd|' -e '/^sha256sum --quiet -c checker.sha256/,$d' m6.sge >replay/m6.sge
grep -Fq './replay_cfd run.cfg' replay/m6.sge
cat >>replay/m6.sge <<'CHECK'
(cd ..;nice -n19 sha256sum --quiet -c checker.sha256 -c payloads.sha256 -c replay.sha256)
nice -n19 sha256sum adapted_mesh_adap_00001.su2* restart_flow_adap_00001.dat flow_adap_00001.vtu history.csv run.log >payloads.sha256
/usr/bin/time -v nice -n19 python3 -Bu ../replay_current.py >check.log 2>check.time
cat check.log
date
CHECK
for suffix in '' .native_ref .native_bl_base; do
  cp "adapted_mesh_adap_00001.su2$suffix" "replay/mesh.su2$suffix"
done
cp restart_flow_adap_00001.dat replay/restart.dat
cd replay
bash -n m6.sge
sed -n -e 's/  adapted_mesh_adap_00001\.su2/  mesh.su2/p' -e 's/  restart_flow_adap_00001.dat/  restart.dat/p' ../payloads.sha256 >inputs.sha256
test "$(wc -l <inputs.sha256)" = 4
sha256sum target.bin replay_cfd run.cfg m6.sge >>inputs.sha256
sha256sum --quiet -c inputs.sha256
date
