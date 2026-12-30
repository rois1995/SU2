#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h
sha256sum --quiet -c test.sha256
git -C "$1" show 4acdb5f431:SU2_CFD/src/solvers/CNSSolver.cpp >before.cpp
python3 -B check.py "$1"
c++ -std=c++17 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -O2 -I"$1" check.cpp -o check
./check
sha256sum before.cpp "$1"/SU2_CFD/src/solvers/CNSSolver.cpp before.inc after.inc check
date
