#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
for item in channel/{mixsingle,mixresume}; do (cd "$item" && nice -n 19 sha256sum --quiet -c outputs.sha256); done
sed -e 's/curve_probe/base_probe/g' -e '/^cd "\$work"/,$d' channel/mixsingle/curve_probe.sh | bash
sha256sum base_probe base_probe.cpp
nice -n 19 timeout -k 15 90 mpirun --bind-to none --mca btl self,vader,tcp -np 1 ./base_probe channel/block.stp \
  channel/{mixsingle,mixresume}/prefix/mesh_out_adap_00001.su2
