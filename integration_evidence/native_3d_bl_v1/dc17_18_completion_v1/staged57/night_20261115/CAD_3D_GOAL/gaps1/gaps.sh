#!/bin/bash
set -euo pipefail
ulimit -c 0
home=$(dirname "$(realpath "$0")")
unit=$(realpath "$1")
trial=$(realpath "$2")
dir=$(realpath "$3")
mkdir -p "$home/compile-tmp"
export TMPDIR="$home/compile-tmp" OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
cd "$dir"
test ! -e leaves.csv && test ! -e audit || exit 3
date; hostname; uptime; free -h
(cd "$trial/goal_chord1"; grep -E '  (trim|net)-[0-9]+.bin$' results.sha256 |sha256sum --quiet -c -)
(cd "$trial/goal_rim1"; sha256sum --quiet -c results.sha256)
sha256sum "$unit" "$home"/{gaps.py,gaps.sh,proof.cpp} "$trial"/{goal_chord1,goal_rim1}/results.sha256 "$trial/goal_rim1/prebl.csv" >inputs.sha256
python3 -B "$home/gaps.py" "$unit"
g++ -std=c++17 -O3 -Wall -Wextra -ffp-contract=off audit.cpp -o audit
sha256sum core.inc audit.cpp audit >program.sha256
/usr/bin/time -v timeout -k 10 2700 ./audit "$trial/goal_rim1/prebl.csv" "$trial/goal_chord1"
sha256sum inputs.sha256 program.sha256 leaves.csv uncovered.csv >results.sha256
date
