#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
test ! -e rim_support
sha256sum rim-support.sh rim_support.{py,cpp} fixed_rim.py m6_region.py rim_volume.py curve_probe.sh "$STUDY/build/Common/src/libSU2Common.a"
# Reuse the standalone diagnostic link command without changing the prior hash.
sed 's/full_cert/rim_support/g' curve_probe.sh | bash -s -- rim_support
sha256sum rim_support
inspect_case() {
  local name=$1 source=$2 units=$3 volume=$4
  test -s "$volume" && test -s "$source"
  nice -n 19 python3 -B rim_support.py "$name" "$volume" write
  nice -n 19 timeout -k 15 120 ./rim_support "$source" "$units" "$name-support.in" "$name-support.out"
  sha256sum "$source" "$name-support.in" "$name-support.out"
  nice -n 19 python3 -B rim_support.py "$name" "$volume" check
}
inspect_case M6 AileM6_with_thick_TE.igs M "$STUDY/cases/m6_cad8_iges_4c4367acf2_r6_fresh_angleoff/prebl.bin"
inspect_case HLPW5 "$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp" IN ../prebl_ckpt_cad8.bin
