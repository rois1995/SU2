#!/bin/bash
# Read the matched M6 angular control. Measure changed faces only, on a private copy.
set -euo pipefail
ulimit -c 0
base=${1:?}
test "$(cat "$base/job.id")" = 688973
live=$(qstat -u arausa)
if grep -Eq 'cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
sha256sum m6-one.sh m6_one_tet.py m6-angle-stars.csv m6_wall.py link_check.py stars.py "$base/prebl.bin" \
    "$base/AileM6_with_thick_TE.igs" "$STUDY/build/Common/src/libSU2Common.a"
mkdir one-tet
cd one-tet
sed 's/if (tri_has_valid \&\& tri_max > tol_i)/if (tri_has_valid)/' ../wall-688973/build_probe.py >build_probe.py
test "$(grep -c 'if (tri_has_valid)' build_probe.py)" = 1
cp ../wall-688973/{probe_main.inc,active.txt} .
nice -n 19 python3 -B ../m6_wall.py "$base/prebl.bin"
nice -n 19 python3 -B ../m6_one_tet.py ../m6-angle-stars.csv "$base/prebl.bin"
sha256sum build_probe.py probe_main.inc active.txt compare.csv
nice -n 19 python3 -B build_probe.py "$STUDY/build"
sha256sum probe
nice -n 19 timeout -k 15 180 mpirun --bind-to none --mca btl self,vader,tcp -np 1 ./probe \
    "$base/AileM6_with_thick_TE.igs" compare.csv active.txt
nice -n 19 python3 -B ../m6_one_tet.py ../m6-angle-stars.csv
