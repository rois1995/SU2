#!/bin/bash
# Called in the parent M6 job after checking the cycle and recording its hashes.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'cad8|cad9|cadcheck|hlpw5|m6_' <<<"$live"; then exit 3; fi
uptime
free -h
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
tools=$(cd "$(dirname "$0")" && pwd)
sha256sum --quiet -c inputs.sha256
sha256sum --quiet -c outputs.sha256
case "$1" in
  isolated)
    event=00002
    mkdir isolated
    sed -e 's/^ADAP_LOOP= YES$/ADAP_LOOP= NO/' -e 's/^ITER= 20$/ITER= 1/' \
        -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' \
        -e 's/^OUTPUT_FILES= ( RESTART, PARAVIEW, SURFACE_PARAVIEW )$/OUTPUT_FILES= ( RESTART )/' \
        run.cfg >isolated/run.cfg
    for setting in 'ADAP_LOOP= NO' 'ITER= 1' 'OUTPUT_FILES= ( RESTART )'; do
      grep -Fxq "$setting" isolated/run.cfg
    done
    cp "$tools/m6.sge" isolated/
    ;;
  replay)
    event=00001
    mkdir replay
    nice -n 19 python3 -B "$tools/replay_m6.py" |tee replay/build.log
    sed -e 's/^ADAP_SUBITER= ( 2 )$/ADAP_SUBITER= ( 1 )/' \
        -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' run.cfg >replay/run.cfg
    for setting in 'ADAP_LOOP= YES' 'ADAP_SUBITER= ( 1 )' 'ADAP_FLOW_ITER= ( 500 )'; do
      grep -Fxq "$setting" replay/run.cfg
    done
    sed 's|"$study/build/SU2_CFD/src/SU2_CFD"|./replay_cfd|' "$tools/m6.sge" >replay/m6.sge
    grep -q './replay_cfd run.cfg' replay/m6.sge
    ;;
  *) exit 2;;
esac
cd "$1"
iges=AileM6_with_thick_TE.igs
for setting in "ADAP_CAD_FILE= $iges" 'RESTART_SOL= YES' 'READ_BINARY_RESTART= YES' \
               'MESH_FILENAME= mesh.su2' 'SOLUTION_FILENAME= restart.dat' 'ADAP_HAUSD= 1E-4'; do
  grep -Fxq "$setting" run.cfg
done
for suffix in '' .native_ref .native_bl_base; do
  cp "../adapted_mesh_adap_$event.su2$suffix" "mesh.su2$suffix"
done
cp "../restart_flow_adap_$event.dat" restart.dat
cp "../$iges" .
sed -n -e "s/  adapted_mesh_adap_$event\.su2/  mesh.su2/p" \
       -e "s/  restart_flow_adap_$event.dat/  restart.dat/p" ../outputs.sha256 >inputs.sha256
test "$(wc -l <inputs.sha256)" = 4
grep -F "  $iges" ../inputs.sha256 >>inputs.sha256
if test "$1" = replay; then
  sha256sum target.bin replay_cfd >>inputs.sha256
else
  grep '  /.*/SU2_CFD$' ../inputs.sha256 >>inputs.sha256
fi
sha256sum run.cfg m6.sge >>inputs.sha256
sha256sum -c inputs.sha256
qsub -terse m6.sge | tee job.id
