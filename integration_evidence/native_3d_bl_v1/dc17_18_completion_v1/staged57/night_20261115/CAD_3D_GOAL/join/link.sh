#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h; df -h .
test ! -e results.sha256
sha256sum --quiet -c design.sha256
(cd "$1";sha256sum --quiet -c "$OLDPWD/outer.sha256")
(cd ../offset;sha256sum --quiet -c checked.sha256 -c sections.sha256)
c++ -std=c++17 -O3 -DEIGEN_DONT_PARALLELIZE -isystem "$2/externals/eigen" -fPIC -ffp-contract=off -fno-fast-math -shared fixture.cpp -o front.so
sha256sum front.so >kernel.sha256
rc=0
/usr/bin/time -v timeout -k 15 1800 python3 -Bu link.py "$1" >link.log 2>link.time || rc=$?
sha256sum --quiet -c design.sha256
if [[ $rc == 0 || $rc == 2 ]]; then
    grep '^joined orientation ' link.log
    sha256sum link.log link.time kernel.sha256 design.sha256 >results.sha256
else
    tail -22 link.log; head -23 link.time
fi
exit "$rc"
