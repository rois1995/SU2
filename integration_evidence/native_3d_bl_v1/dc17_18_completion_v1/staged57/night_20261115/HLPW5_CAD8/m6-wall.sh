#!/bin/bash
# Run from the HLPW5 diagnostic directory with the path to the completed M6 case.
set -euo pipefail
ulimit -c 0
: "${STUDY:?}"
base=${1:?}
job=$(cat "$base/job.id")
case "$job" in
  688972) count=1495; worst=.00044271415943454042 ;;
  688973) count=18; worst=.00048524677305297715 ;;
  *) exit 2 ;;
esac
jobs=$(qstat -u arausa)
if grep -Eq 'cad8|hlpw5|cadcheck' <<<"$jobs"; then exit 3; fi
uptime
free -h
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
work="wall-$job"
mkdir "$work"
echo 'ee7dc7687dd4062c69e1d9dbe8c82ae29a3dfaa012b8215e21daf1d34fb651fc  active/probe_main.inc
f286dc507fe26058934990608a6729fbc8e7ed10a8afbe250dfd1c7d72e8291f  active/build_probe.py' | sha256sum --quiet -c -
sha256sum m6-wall.sh m6_wall.py active/probe_main.inc active/build_probe.py stars.py "$base/prebl.bin" "$base/AileM6_with_thick_TE.igs" \
    "$STUDY/build/Common/src/libSU2Common.a"
cp active/build_probe.py "$work"
sed 's/Load(argv\[1\], "IN")/Load(argv[1], "M")/' active/probe_main.inc >"$work/probe_main.inc"
cd "$work"
grep -F 'Load(argv[1], "M")' probe_main.inc
nice -n 19 python3 -B ../m6_wall.py "$base/prebl.bin"
nice -n 19 python3 -B build_probe.py "$STUDY/build"
seq 0 7 >active.txt
sha256sum probe probe_main.inc wall.csv
nice -n 19 timeout -k 15 180 mpirun --bind-to none --mca btl self,vader,tcp -np 2 ./probe \
    "$base/AileM6_with_thick_TE.igs" wall.csv active.txt
nice -n 19 python3 -B ../stars.py . wall.csv "$base/prebl.bin" "$count"
nice -n 19 python3 -B - "$count" "$worst" <<'PY'
import csv
import sys
with open("witness.csv") as f:
    rows = list(csv.DictReader(f))
assert len(rows) == int(sys.argv[1]) and max(float(r['distance']) for r in rows) == float(sys.argv[2])
PY
sha256sum witness.csv stars.csv
mkdir angles
cd angles
nice -n 19 python3 -B ../../m6_wall.py "$base/prebl.bin" ../stars.csv
cmp wall.csv ../wall.csv
