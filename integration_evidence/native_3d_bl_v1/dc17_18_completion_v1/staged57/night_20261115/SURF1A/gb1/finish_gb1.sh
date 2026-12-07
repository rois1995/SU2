#!/bin/bash
# GB1: redo only the analysis and the receipt of gb1_chain.sh on the existing runs (no build, no replay).
# The receipt code is taken verbatim from gb1_chain.sh (the heredoc after "Analysis and receipt"); the scratch driver
# sha is read from gb1_chain.log ("scratch test_driver <sha>"); replay failures are none when every run has a mesh.
# Usage: cd <night>/SURF1A/gb1 && ./finish_gb1.sh [--with-cyl]
set -u
cd "$(dirname "$0")" || exit 2
LABELS="GT1"; [ "${1:-}" = --with-cyl ] && LABELS="GT1 GC1"
DRV=$(grep -o 'scratch test_driver [0-9a-f]\{64\}' gb1_chain.log | tail -1 | cut -d' ' -f3)
[ -n "$DRV" ] || { echo "no scratch driver sha in gb1_chain.log"; exit 2; }
bad=; for label in $LABELS; do [ -s run_$label/frozen_geometry_accepted.su2 ] || bad="$bad $label:mesh"; done
require=$(for label in $LABELS; do printf -- '--require %s ' $label; done)
python3 -B analyse_gb1.py $require > analyse.log 2>&1; arc=$?
tail -25 analyse.log
RECEIPT=$(awk '/^python3 - "\$DRV" "\$arc" "\$bad" \$LABELS <<.PYEOF./{on=1; next} on && /^PYEOF$/{exit} on' gb1_chain.sh)
[ -n "$RECEIPT" ] || { echo "receipt code not found in gb1_chain.sh"; exit 2; }
python3 - "$DRV" "$arc" "$bad" $LABELS <<< "$RECEIPT" || { echo "GB1 FAILED: receipt"; exit 1; }
python3 -c "import json,sys; sys.exit(0 if json.load(open('gb1_result.json'))['passed'] else 1)" && echo "GB1 PASSED (analysis and receipt redone)" || { echo "GB1 FAILED: analysis checks"; exit 1; }
