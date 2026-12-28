#!/bin/bash
# Rebuild the private comparison, preserving every file from the earlier contact and solver tests.
set -euo pipefail
set -o noclobber
: "${WP:?}"
test "$PWD" = "$WP/cad9/control2"
ln -s "$WP/m6bounds/recover.sh" recover.sh
export PYTHONPATH=$WP/aftplans:$WP/m6free:$WP
(cd "$WP";sha256sum --quiet -c m6free/inputs.sha256;sha256sum --quiet -c m6free/frozen.sha256)
mkdir m6free
for name in six-rims m6plans m6-angle-witness.csv m6free/prebl.bin m6free/5972.bounded;do ln -s "$WP/$name" "$name";done
(cd m6free;nice -n 19 python3 -B "$WP/m6_wall.py" prebl.bin)
nice -n 19 timeout 120 python3 -B "$WP/aftplans/m6_seven.py"
(cd m6free/witness;head -2 "$WP/m6second/m6free/witness/outputs.sha256" |sha256sum --check -)
sha256sum --quiet -c "$WP/m6bounds/recovered.sha256"
sha256sum m6free/{prebl.bin,wall.csv,changed.dat,witness/changed.dat}
