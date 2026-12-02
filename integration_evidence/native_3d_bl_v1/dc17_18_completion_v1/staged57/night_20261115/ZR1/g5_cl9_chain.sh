#!/bin/bash
# ZR1 gate 4 G5 S1, S2 (default NO), then the CL9 measurement (YES); one owned job at a time.
cd "$(dirname "$0")"
step() {
  local unit=$1; local dir=$2; shift 2
  echo "$(date '+%F %T') START $unit: $*"
  systemd-run --user --wait --collect --unit="$unit" --working-directory="$dir" /usr/bin/nice -n 19 "$@"
  local rc=$?
  echo "$(date '+%F %T') END $unit rc=$rc"
  return $rc
}
step su2-zr1-g5s1-692 "$PWD" python3 -B run_full.py 692 S1 || exit 5
step su2-zr1-g5s2-692 "$PWD" python3 -B run_full.py 692 S2 || exit 6
step su2-cl9 "$PWD/../CL9" /usr/bin/python3 -B run_cl9.py launch; echo "CL9 launch rc=$?"
echo "$(date '+%F %T') CHAIN DONE"
