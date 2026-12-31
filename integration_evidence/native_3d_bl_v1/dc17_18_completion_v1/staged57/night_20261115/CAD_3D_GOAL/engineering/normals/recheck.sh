#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONPATH=$PWD/..
folder=$1
event=$2
[[ $folder == goal_iges6 || $folder == goal_crm6 ]]
[[ $event == 1 || $event == 2 ]]
(cd "$folder";sha256sum --quiet -c files.sha256)
sha256sum --quiet -c scripts.sha256
key=$folder-$event
/usr/bin/time -f 'real %e user %U rss_KiB %M' python3 -Bu normal.py "$folder" "$event" 2>&1 |tee "$key.log"
head -4 "$key.csv" |cut -c1-105
