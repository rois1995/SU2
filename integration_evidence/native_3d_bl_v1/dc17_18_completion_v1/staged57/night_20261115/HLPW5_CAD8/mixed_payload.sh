#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
for item in channel/{payone,paytwo}; do (cd "$item" && nice -n 19 sha256sum --quiet -c outputs.sha256); done
sed -e 's/curve_probe/mixed_payload/g' -e '/^cd "\$work"/,$d' channel/paytwo/curve_probe.sh | bash
sha256sum mixed_payload mixed_payload.cpp
rc=0
for ranks in 1 2; do
  d=channel/payone
  if [[ $ranks == 2 ]]; then d=channel/paytwo; fi
  nice -n 19 timeout -k 15 90 mpirun --bind-to none --mca btl self,vader,tcp -np "$ranks" ./mixed_payload channel/block.stp \
    "$d/continuous/mesh_out_adap_00002.su2" "$d/isolated/mesh_out_adap_00001.su2" || rc=$?
done
exit "$rc"
