#!/bin/bash
set -euo pipefail
export TMPDIR="$PWD"
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$gcc/bin:$PATH" LD_LIBRARY_PATH="$gcc/lib64:${LD_LIBRARY_PATH:-}"
(cd ../goal_chord1; grep -E '  (trim|net)-[0-9]+.bin$' results.sha256|nice -n19 sha256sum --quiet -c -)
sha256sum --quiet -c audit.sha256
python3 -B observe.py
sha256sum observed.cpp observed.inc >observed.sha256
nice -n19 g++ -std=c++17 -O3 -Wall -Wextra -ffp-contract=off observed.cpp -o audit
sha256sum audit >program.sha256
wall=../goal_traceends2/prebl.csv
count=$(($(wc -l <"$wall")-1))
nice -n19 /usr/bin/time -v timeout -k 10 400 ./audit "$wall" ../goal_chord1 "$count" survey >survey.log 2>&1
grep 'inverse total' survey.log
sha256sum --quiet -c program.sha256
# Recover the failed direction on a sealed wall when the solver did not expose a continuous witness.
if grep -q '^PREBL_HAUSDORFF_CERT verdict=INCOMPLETE ' ../goal_traceends2/run.log && grep -q '^inverse total .* witnesses 0 ' survey.log; then
  cmp -n 21849 core.inc ../goal_traceends2/changes/Common/src/adaptation/CNativeCADCoverage3D.inc
  nice -n19 /usr/bin/time -v timeout -k 10 400 ./audit "$wall" ../goal_chord1 "$count" prove >coverage.log 2>&1
fi
