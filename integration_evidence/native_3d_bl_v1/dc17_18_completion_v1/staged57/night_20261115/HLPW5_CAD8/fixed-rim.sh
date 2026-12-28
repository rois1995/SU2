#!/bin/bash
# Fixed boundary feasibility on the eight HLPW5 regions with a measured excess above ten times tolerance.
set -euo pipefail
ulimit -c 0
: "${STUDY:?}"
base=$PWD/..
live=$(qstat -u arausa)
if grep -Eq 'cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
step=$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp
echo "8a322e1b2f7805c5f2d583796b4f993e4de535694d071208c8c3cc16174a709e  active-witness.csv
a659956afd463f792ab3343f977035f101ece74418c7276454b667bb45b4c715  active/active.txt
13a5ea75499026b9f4799451cd498c6e16a86368a01ffd3204077a9cf782afd9  $step
dbd7d0432e64296e7f20ec9d712e09c00922b0fb4bc5a7c2fc6b908e2b8a40b2  $base/prebl_ckpt_cad8.bin" | sha256sum --quiet -c -
sha256sum fixed-rim.sh fixed_rim.py m6_region.py link_check.py stars.py "$STUDY/build/Common/src/libSU2Common.a"
mkdir eight-rims
cd eight-rims
sed 's/if (tri_has_valid \&\& tri_max > tol_i)/if (tri_has_valid)/' ../active/build_probe.py >build_probe.py
test "$(grep -c 'if (tri_has_valid)' build_probe.py)" = 1
cp ../active/{probe_main.inc,active.txt} .
nice -n 19 python3 -B ../fixed_rim.py ../active-witness.csv "$base/prebl_ckpt_cad8.bin"
sha256sum build_probe.py probe_main.inc active.txt compare.csv
nice -n 19 python3 -B build_probe.py "$STUDY/build"
sha256sum probe
nice -n 19 timeout -k 15 240 mpirun --bind-to none --mca btl self,vader,tcp -np 2 ./probe "$step" compare.csv active.txt
nice -n 19 python3 -B ../fixed_rim.py ../active-witness.csv
