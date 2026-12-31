#!/bin/bash
#$ -S /bin/bash
#$ -cwd
#$ -N cad_motion
#$ -q aero-ags.q
#$ -j y
set -euo pipefail
ulimit -c 0
root=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="$root/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
export TMPDIR="$PWD/compile-tmp"
date;hostname;uptime;free -h;df -h .
test ! -e single.log
sha256sum --quiet -c program.sha256 -c driver.sha256
mkdir single
cd single
export STUDY_REPLAY=1
rc=0
nice -n19 timeout 45 mpirun -np 1 -x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS -x STUDY_REPLAY ../unit 'A CAD wall can move*' -c 'regular closed fan' --use-colour no >../single.log 2>&1 || rc=$?
echo "$rc"
head -9 ../single.log
cat motion-0.csv
sha256sum ../single.sh ../single.log motion-0.csv
exit "$rc"
