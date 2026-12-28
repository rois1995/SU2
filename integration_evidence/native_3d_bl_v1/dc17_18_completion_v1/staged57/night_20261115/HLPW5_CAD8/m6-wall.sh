#!/bin/bash
# Run from the HLPW5 diagnostic directory with the path to the completed M6 case.
set -euo pipefail
ulimit -c 0
: "${STUDY:?}"
base=${1:?}
test "$(cat "$base/job.id")" = 688972
jobs=$(qstat -u arausa)
if grep -Eq 'cad8|hlpw5|cadcheck' <<<"$jobs"; then exit 3; fi
uptime
free -h
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
mkdir m6wall
echo 'ee7dc7687dd4062c69e1d9dbe8c82ae29a3dfaa012b8215e21daf1d34fb651fc  active/probe_main.inc
f286dc507fe26058934990608a6729fbc8e7ed10a8afbe250dfd1c7d72e8291f  active/build_probe.py' | sha256sum --quiet -c -
sha256sum m6-wall.sh m6_wall.py active/probe_main.inc active/build_probe.py stars.py "$base/prebl.bin" "$base/AileM6_with_thick_TE.igs" \
    "$STUDY/build/Common/src/libSU2Common.a"
cp active/build_probe.py m6wall
sed 's/Load(argv\[1\], "IN")/Load(argv[1], "M")/' active/probe_main.inc >m6wall/probe_main.inc
cd m6wall
grep -F 'Load(argv[1], "M")' probe_main.inc
nice -n 19 python3 -B ../m6_wall.py "$base/prebl.bin"
nice -n 19 python3 -B build_probe.py "$STUDY/build"
seq 0 7 >active.txt
sha256sum probe probe_main.inc wall.csv
nice -n 19 timeout -k 15 180 mpirun --bind-to none --mca btl self,vader,tcp -np 2 ./probe \
    "$base/AileM6_with_thick_TE.igs" wall.csv active.txt
nice -n 19 python3 -B ../stars.py . wall.csv "$base/prebl.bin" 1495
nice -n 19 python3 -B - <<'PY'
import csv
with open("witness.csv") as f:
    rows = list(csv.DictReader(f))
assert len(rows) == 1495 and max(float(r['distance']) for r in rows) == .00044271415943454042
PY
sha256sum witness.csv stars.csv
