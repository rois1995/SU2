#!/bin/bash
set -euo pipefail
d=$1
event=$2
[[ $event == 1 || $event == 2 ]]
t="$(basename "$d")-$event-layers"
test ! -e "$t-physical.csv" && test ! -e "$t-sweep.csv"
export PYTHONPATH="$(realpath "$d")"
grep -E "  ((failed|neighbours)-$event-[0-5].bin|(columns|triangles)-$event.csv)$" "$d/results.sha256" >"$t-inputs.sha256"
test "$(wc -l <"$t-inputs.sha256")" -eq 14
(cd "$d"; sha256sum --quiet -c receipt.list -c "$OLDPWD/$t-inputs.sha256")
python3 -Bu -c 'from stars_at_end import load,Path
import sys
load(Path(sys.argv[1]), int(sys.argv[2]))' "$d" "$event"
python3 -Bu shape.py "$d" "$event" "$t-physical.csv"
python3 -Bu sweep.py "$d" "$event" "$t-sweep.csv"
sha256sum "$t-inputs.sha256" "$t-physical.csv" "$t-sweep.csv" >"$t.sha256"
