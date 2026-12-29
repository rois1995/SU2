#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
G=$(realpath "$1")
base=$(realpath "$2")
export PYTHONPATH="$G:$G/../HLPW5_CAD8"
ulimit -c 0
ulimit -v $((19073*1024))
test ! -f run.log
(cd "$base"; sha256sum --quiet -c archive.sha256 -c checks.sha256; cd first; sha256sum --quiet -c outputs.sha256)
(cd "$base/paths1"; sha256sum --quiet -c in.sha256 -c out.sha256)
sha256sum tangent.cpp tangent.py run.sh "$G"/{front_paths,columns,volume}.py "$G"/../HLPW5_CAD8/stars.py "$base"/{checks,archive}.sha256 "$base/first/outputs.sha256" > input.sha256
g++ -std=c++17 -O3 -Wall -Wextra -Werror -fPIC -shared tangent.cpp -o tangent.so
sha256sum tangent.so > program.sha256
date; uptime; free -h
/usr/bin/time -v timeout -k 15 1800 python3 -Bu tangent.py "$base" "$G" 30 >run.log 2>&1 || { head -17 run.log; tail -10 run.log; exit 1; }
sha256sum --quiet -c program.sha256 -c input.sha256
sha256sum input.sha256 program.sha256 run.log position.npy > output.sha256
grep -E '^(initial|final|sweep (1 |5 |10 |20 |30 )|maximum|length|cleared)|resident set|Elapsed' run.log
date
