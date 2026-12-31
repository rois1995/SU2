#!/bin/bash
# Prepare the CI toolchain once, without reusing a user cache or executing a runscript.
set -euo pipefail
ulimit -c 0
test ! -e su2.sif
sha256sum --quiet -c package.sha256
mkdir home cache tmp
export HOME=$PWD/home SINGULARITY_CACHEDIR=$PWD/cache SINGULARITY_TMPDIR=$PWD/tmp TMPDIR=$PWD/tmp
export GOMAXPROCS=2 OMP_NUM_THREADS=1
digest=sha256:8dc6f035de165a1e7c2e62c33e274ede60947d8a204b9dd2ae806fa12ccb9a72
image=docker://ghcr.io/su2code/su2/build-su2@$digest
echo "$image"
singularity --version
cpus=$(python3 -c 'import os; print(",".join(map(str,sorted(os.sched_getaffinity(0))[:2])))')
test -n "$cpus"
/usr/bin/time -v taskset -c "$cpus" timeout 900 singularity pull --disable-cache su2.sif "$image"
sha256sum su2.sif >image.sha256
du -sh home cache tmp su2.sif
