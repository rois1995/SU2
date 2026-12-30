#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$gcc/bin:$PATH"
export LD_LIBRARY_PATH="$gcc/lib64:${LD_LIBRARY_PATH:-}"
export TMPDIR="$PWD/compile-tmp"
mkdir -p "$TMPDIR"
date;hostname;uptime;free -h;df -h .
sha256sum --quiet -c pin.sha256 -c bases.sha256
nice -n19 /usr/bin/time -v timeout -k 2 43 c++ -std=c++17 -O3 -ffp-contract=off -fno-fast-math -DEIGEN_DONT_PARALLELIZE \
  -isystem ../goal_build6/src/externals/eigen -fPIC -shared motion.cpp -o motion.so > build.log 2>&1 || { head -19 build.log;exit 1; }
nice -n19 /usr/bin/time -v timeout -k 2 43 c++ -std=c++17 -O2 -ffp-contract=off -fno-fast-math fixture.cpp -o framecheck >frame-build.log 2>&1 || { head -19 frame-build.log;exit 1; }
nice -n19 timeout -k 2 30 ./framecheck >frame.log
cat frame.log
sha256sum motion.so framecheck >kernel.sha256
nice -n19 /usr/bin/time -v timeout -k 2 43 python3 -Bu check.py >test.log 2>test.time || { head -14 test.time;exit 1; }
cat test.log
