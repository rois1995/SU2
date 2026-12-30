#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h
sha256sum --quiet -c phase.sha256 -c trial-motion.sha256 -c programme.sha256 -c trial.sha256
(cd "$2";sha256sum --quiet -c "$OLDPWD/inputs.sha256")
c++ -std=c++17 -O3 -ffp-contract=off -fno-fast-math -DEIGEN_DONT_PARALLELIZE -fPIC -shared -isystem "$1/externals/eigen" step.cpp -o step.so
sha256sum step.so >kernel.sha256
/usr/bin/time -v timeout -k 15 1500 python3 -Bu quality.py "$2" >quality.log 2>quality.time
sha256sum --quiet -c kernel.sha256 -c phase.sha256
sha256sum quality-{1,2}.csv quality.log quality.time >checked.sha256
