#!/bin/bash
# ZR1 gate 4 (rerun with the new runtime manifest): scoped set, G5 S1, S2; then the CL9 measurement (YES).
cd "$(dirname "$0")"
step() {
  local unit=$1; local dir=$2; shift 2
  echo "$(date '+%F %T') START $unit: $*"
  systemd-run --user --wait --collect --unit="$unit" --working-directory="$dir" /usr/bin/nice -n 19 "$@"
  local rc=$?
  echo "$(date '+%F %T') END $unit rc=$rc"
  return $rc
}
step su2-zr1-scoped692 "$PWD" python3 -B run_controls_runtime.py 692
step su2-zr1-g5s1-692 "$PWD" python3 -B run_full.py 692 S1 && step su2-zr1-g5s2-692 "$PWD" python3 -B run_full.py 692 S2
step su2-cl9 "$PWD/../CL9" /usr/bin/python3 -B run_cl9.py launch
echo "$(date '+%F %T') CHAIN DONE"
