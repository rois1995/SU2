#!/bin/bash
# GB3 scratch 2 unit-test rerun (R3 harness fix): the same scratch driver test_driver_gb3s (sha fdc6644b...), the same
# tags and environment as scratch_chain.sh, plus OMPI_MCA_osc=pt2pt (the first run lacked it: MPI_ERR_WIN at start).
cd "$(dirname "$0")" || exit 2
G=$PWD
eval "$(grep -E '^(REPO|NIGHT|D|DRIVER|M6_REFERENCE|O)=' scratch_chain.sh)"
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 TMPDIR=$REPO/integration_evidence/build-integrated-v2/compile-tmp OMPI_MCA_osc=pt2pt SU2_NATIVE_GB3_REFERENCE=$M6_REFERENCE
echo "driver $(sha256sum $DRIVER)"
mkdir -p unit_tests_rerun && cd unit_tests_rerun
for tag in '[GB3]' '[.][GB3M6]' '[NativeAffineGeometry]'; do
  name=$(echo "$tag" | tr -d '[].')
  echo "$(date '+%T') unit $tag load=$(cut -d' ' -f1-3 /proc/loadavg)"
  /usr/bin/time -v -o time_$name.txt $DRIVER "$tag" > unit_$name.log 2>&1; urc=$?
  echo "$(date '+%T') unit $tag rc=$urc: $(grep -E 'test cases|All tests passed' unit_$name.log | tail -1)"
  grep -h '^GB3_M6' unit_$name.log || true
done
