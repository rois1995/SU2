#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
sha256sum --quiet -c check.sha256
for f in goal_iges3-1 goal_iges3-2 goal_crm3-1 goal_crm3-2; do
  (
    mkdir "$f"
    cd "$f"
    base="../../goal_relax2/$f/quality-2"
    (cd "$base";sha256sum --quiet -c analysis.sha256)
    /usr/bin/time -v python3 -Bu ../sections.py "$base" >report.log 2>resources.log || { head -17 resources.log;exit 1; }
    echo "$f"
    cat report.log
    sha256sum bounds.csv resources.log report.log >verified.sha256
  )
done
sha256sum --quiet -c check.sha256
