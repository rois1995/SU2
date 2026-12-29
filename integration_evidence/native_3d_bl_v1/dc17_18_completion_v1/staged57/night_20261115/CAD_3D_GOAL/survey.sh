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
mkdir curve rim
date; hostname; uptime; free -h
(cd "$trial/goal_chord1"; grep -E '  (trim|net)-[0-9]+.bin$' results.sha256 |sha256sum --quiet -c -)
for case in goal_curve1 goal_rim1; do (cd "$trial/$case"; sha256sum --quiet -c results.sha256); done
sha256sum "$unit" "$home"/{survey.py,survey.sh,proof.cpp,plate.cpp,gaps2/panels.csv} "$trial"/{goal_chord1,goal_curve1,goal_rim1}/results.sha256 "$trial"/{goal_curve1,goal_rim1}/prebl.csv >inputs.sha256
python3 -B "$home/survey.py" "$unit"
g++ -std=c++17 -O3 -Wall -Wextra -ffp-contract=off audit.cpp -o audit
g++ -std=c++17 -O2 -ffp-contract=off -I. -include map "$home/plate.cpp" -o test_plate
sha256sum core.inc audit.cpp audit test_plate >program.sha256
/usr/bin/time -v ./test_plate
(cd rim; /usr/bin/time -v timeout -k 10 2700 ../audit "$trial/goal_rim1/prebl.csv" "$trial/goal_chord1" 168040 survey)
(cd curve; /usr/bin/time -v timeout -k 10 2700 ../audit "$trial/goal_curve1/prebl.csv" "$trial/goal_chord1" 168028 survey)
diff <(tail -n+2 "$home/gaps2/panels.csv"|cut -d, -f3|sort -n) <(tail -n+2 rim/gaps.csv|cut -d, -f1)
sha256sum inputs.sha256 program.sha256 {rim,curve}/gaps.csv >results.sha256
date
