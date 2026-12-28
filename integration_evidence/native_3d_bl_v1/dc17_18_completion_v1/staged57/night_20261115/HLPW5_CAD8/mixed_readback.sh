#!/bin/bash
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'cad8|cadcheck|hlpw5|m6_' <<<"$live"; then exit 2; fi
date
uptime
free -h
nice -n 19 sha256sum --quiet -c inputs.sha256
nice -n 19 sha256sum --quiet -c outputs.sha256
# Reuse the standalone OCCT probe's compiler flags and link line.
sed -e 's/curve_probe/mixed_readback/g' -e '/^cd "\$work"/,$d' curve_probe.sh | bash
sha256sum mixed_readback
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
nice -n 19 timeout -k 15 90 mpirun --bind-to none --mca btl self,vader,tcp -np 2 ./mixed_readback \
  ../block.stp continuous/mesh_out_adap_0000{1,2}.su2.native_ref prefix/mesh_out_adap_00001.su2.native_ref \
  isolated/mesh_out_adap_00001.su2.native_ref
nice -n 19 sha256sum --quiet -c outputs.sha256
date
