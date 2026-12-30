#!/bin/bash
set -euo pipefail
home=$(realpath "$1")
for i in 1 2;do
  test -s census-"$i"-0.csv || continue
  (
    mkdir "quality-$i"
    cd "quality-$i"
    for r in {0..5};do
      ln -s "../census-$i-$r.csv" "census-$r.csv"
      ln -s "../failed-$i-$r.bin" "failed-$r.bin"
      ln -s "../outer-after-$i-$r.csv" "outer-after-1-$r.csv"
    done
    for f in triangles columns stopping front panels markers;do ln -s "../$f-$i.csv" "$f.csv";done
    nice -n19 /usr/bin/time -v python3 -Bu "$home/regions.py" >analysis.log 2>analysis.time || { head -16 analysis.time;exit 1; }
    nice -n19 sha256sum *.csv *.bin analysis.log analysis.time >analysis.sha256
    tail -1 analysis.log
  )
done
