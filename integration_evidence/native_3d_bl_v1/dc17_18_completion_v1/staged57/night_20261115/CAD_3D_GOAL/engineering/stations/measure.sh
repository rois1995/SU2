#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
d=$1; e=$2; event=$3
mkdir "$event"
(cd "$d";sha256sum --quiet -c "event-$e.sha256" -c "affine-$e.sha256")
python3 -B affine.py "$d" "$e" >"$event/plane.log"
python3 -B shape.py "$d" "$e" "$event/physical.csv" >"$event/shape.log"
python3 -B sections_actual.py "$d" "$e" "$event/physical.csv" >"$event/sections.log"
python3 -B probe.py "$d" "$e" >"$event/severe.log"
(cd "$event";sha256sum *.log physical.csv >measure.sha256;sha256sum --quiet -c measure.sha256)
head -5 "$event/shape.log"
grep -E '^(panel|mid|top) ' "$event/sections.log" |head -12
