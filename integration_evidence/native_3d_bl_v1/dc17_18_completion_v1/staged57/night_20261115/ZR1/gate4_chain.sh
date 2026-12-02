#!/bin/bash
# ZR1 gate 4 chain: build 692, scoped standing set, G5 S1, G5 S2 (one owned job at a time; stop at the first non-zero exit).
cd "$(dirname "$0")"
step() {
  local unit=$1; shift
  echo "$(date '+%F %T') START $unit: $*"
  systemd-run --user --wait --collect --unit="$unit" --working-directory="$PWD" /usr/bin/nice -n 19 "$@"
  local rc=$?
  echo "$(date '+%F %T') END $unit rc=$rc"
  return $rc
}
python3 -B build_fp3.py 692 --check || exit 2
step su2-zr1-build692 python3 -B build_fp3.py 692 || exit 3
step su2-zr1-scoped692 python3 -B run_controls.py 692 || exit 4
step su2-zr1-g5s1-692 python3 -B run_full.py 692 S1 || exit 5
step su2-zr1-g5s2-692 python3 -B run_full.py 692 S2 || exit 6
echo "$(date '+%F %T') CHAIN DONE"
