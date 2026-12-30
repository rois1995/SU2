#!/bin/bash
set -euo pipefail
ulimit -c 0
root=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
export STUDY="$(realpath ../goal_build5)"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="$root/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt TMPDIR="$PWD/compile-tmp"
date; hostname; uptime; free -h; df -h .
nice -n19 sha256sum --quiet -c pin.sha256
(cd "$STUDY";nice -n19 sha256sum --quiet -c runtime.sha256 -c checks.sha256;cd src;sha256sum --quiet -c ../candidate.sha256)
if [[ "$1" == build ]]; then
  test ! -e published
  mkdir "$TMPDIR"
  nice -n19 /usr/bin/time -v python3 -Bu build.py
  sha256sum published >program.sha256
  exit 0
fi
nice -n19 sha256sum --quiet -c program.sha256 -c meshes.sha256
nice -n19 python3 -Bu selfcheck.py >controls.log || exit 3
cat controls.log
failed=0
while read -r hash file; do
  tag=$(basename "$(dirname "$file")")-$(basename "$file" .su2)
  test ! -e "$tag.log"
  echo "$tag"
  nice -n19 /usr/bin/time -v ./published "$file" >"$tag.log" 2>"$tag.time" || failed=1
  cat "$tag.log"
  grep -E '^invalid|Elapsed|Maximum resident|Exit status' "$tag.time"
  nice -n19 sha256sum "$tag".{time,log} >"$tag.sha256"
done <meshes.sha256
if grep -q goal_resume1/replay meshes.sha256; then
  (cd ../goal_resume1; nice -n19 sha256sum --quiet -c disk.sha256)
  nice -n19 /usr/bin/time -v python3 -Bu actual.py >actual.log 2>actual.time || failed=1
  tail -6 actual.log; head -6 actual.time
  sha256sum actual.log actual.time >actual.sha256
fi
nice -n19 sha256sum --quiet -c pin.sha256 -c program.sha256 -c meshes.sha256
date;uptime;free -h
exit "$failed"
