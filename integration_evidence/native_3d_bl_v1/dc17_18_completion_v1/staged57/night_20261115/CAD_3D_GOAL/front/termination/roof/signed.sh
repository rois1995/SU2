#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
d=$1; e=$2; event=$3; mode=$4; bound=$5
(cd "$d";sha256sum --quiet -c "event-$e.sha256")
dest="$event/$mode-$bound"
python3 -B trials.py "$d" "$e" "$dest.csv" "$mode" "$bound" |tee "$dest.log"
(cd "$event";sha256sum "$mode-$bound."{csv,log} >"$mode-$bound.sha256")
