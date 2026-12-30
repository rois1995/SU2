#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h
sha256sum --quiet -c design.sha256 -c phase.sha256 -c trial-motion.sha256 -c programme.sha256 -c trial.sha256
(cd "$2";sha256sum --quiet -c "$OLDPWD/inputs.sha256")
c++ -std=c++17 -O3 -ffp-contract=off -fno-fast-math -DEIGEN_DONT_PARALLELIZE -fPIC -shared -isystem "$1/externals/eigen" step.cpp -o step.so
sha256sum step.so >kernel.sha256
rc=0
/usr/bin/time -v timeout -k 15 1500 python3 -Bu audit.py "$2" >audit.log 2>audit.time || rc=$?
sha256sum --quiet -c kernel.sha256 -c design.sha256 -c phase.sha256
if [[ $rc == 0 || $rc == 2 ]]; then
    grep '^complete quality ' audit.log
    sha256sum section-1.npz section-2.npz >sections.sha256
    sha256sum sections.sha256 [12]-*.csv audit.log audit.time >checked.sha256
fi
exit "$rc"
