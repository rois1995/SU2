#!/bin/bash
set -euo pipefail
ulimit -c 0
root=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
export STUDY="$(realpath ../goal_build11)"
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
nice -n19 /usr/bin/time -v python3 -Bu state.py >state.log 2>state.time || failed=1
cat state.log
grep -E "Elapsed|Maximum resident|Exit status" state.time
sha256sum state.{time,log} >state.sha256
while read -r hash file; do
  tag=$(basename "$(dirname "$file")")-$(basename "$file" .su2)
  test ! -e "$tag.log"
  n=${file%.su2}
  e=${n: -1}
  [[ $e == [12] ]]
  folder=$(dirname "$file")
  (cd "$folder"; sha256sum --quiet -c receipt.list
    for rank in {0..5}; do grep "  failed-$e-$rank.bin$" results.sha256|sha256sum --quiet -c -;done)
  echo "$tag"
  nice -n19 /usr/bin/time -v ./published "$file" "$folder/failed-$e-"{0..5}.bin >"$tag.log" 2>"$tag.time" || failed=1
  cat "$tag.log"
  grep -E '^invalid|Elapsed|Maximum resident|Exit status' "$tag.time"
  nice -n19 sha256sum "$tag".{time,log} >"$tag.sha256"
done <meshes.sha256
for donor in goal_iges6 goal_crm6;do
  for event in 1 2;do
    t="$donor-$event-nodal"
    nice -n19 /usr/bin/time -v python3 -Bu nodal.py "../$donor" "$event" >"$t.log" 2>"$t.time" || failed=1
    cat "$t.log"
    grep -E "Elapsed|Maximum resident|Exit status" "$t.time"
    foot="$donor-$event-foot.csv"
    if test -s "$t.csv" && test -s "$foot";then
      sha256sum "$t".{time,log,csv} "$foot" >"$t.sha256"
    else
      failed=1
    fi
  done
done
nice -n19 sha256sum --quiet -c pin.sha256 -c program.sha256 -c meshes.sha256
for event in 1 2;do
  t="goal_crm6-$event-layers"
  nice -n19 /usr/bin/time -v bash layers.sh ../goal_crm6 "$event" >"$t.log" 2>"$t.time" || failed=1
  cat "$t.log"
  grep -E "Elapsed|Maximum resident|Exit status" "$t.time"
done
date;uptime;free -h
exit "$failed"
