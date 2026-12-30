#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
here=$PWD
sha256sum --quiet -c check.sha256
for f in goal_iges3-1 goal_iges3-2 goal_crm3-1 goal_crm3-2;do
  (
    mkdir "$f"
    cd "$f"
    base="$here/../goal_relax2/$f/quality-2"
    (cd "$base";sha256sum --quiet -c analysis.sha256)
    for pattern in columns.csv edges.csv stopping.csv failed-{0..5}.bin census-{0..5}.csv outer-after-1-{0..5}.csv;do
      test -s "$base/$pattern"
      ln -s "$base/$pattern" .
    done
    /usr/bin/time -v python3 -Bu ../bridges.py >report.log 2>resources.log || { head -18 resources.log; exit 1; }
    head -7 report.log
    sha256sum bridge.csv resources.log report.log >verified.sha256
  )
done
sha256sum --quiet -c check.sha256
for f in goal_crm3-1 goal_iges3-2;do
  (
    cd "$f"
    (cd "$here/../goal_wall5/$f/quality-2";sha256sum --quiet -c analysis.sha256)
    /usr/bin/time -v python3 -Bu ../paired.py "$f" >walls.log 2>walls.time || { head -18 walls.time;exit 1; }
    cat walls.log
    sha256sum control.csv wall.csv control-depth.csv wall-depth.csv walls.log walls.time >>verified.sha256
  )
done
sha256sum --quiet -c check.sha256
