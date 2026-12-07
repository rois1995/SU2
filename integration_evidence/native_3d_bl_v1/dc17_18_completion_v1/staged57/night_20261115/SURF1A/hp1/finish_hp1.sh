#!/bin/bash
# HP1: redo only the analysis and the receipt of hp1_chain.sh on the existing runs (no build, no replay).
# The receipt code is taken verbatim from hp1_chain.sh (the heredoc after "Analysis and receipt"); the scratch driver
# sha is read from hp1_chain.log ("scratch test_driver <sha>"); replay failures are none when every run has a mesh.
# Usage: cd <night>/SURF1A/hp1 && ./finish_hp1.sh [--cyl-only]
set -u
cd "$(dirname "$0")" || exit 2
LABELS="HC1 HT1"; [ "${1:-}" = --cyl-only ] && LABELS="HC1"
DRV=$(grep -o 'scratch test_driver [0-9a-f]\{64\}' hp1_chain.log | tail -1 | cut -d' ' -f3)
[ -n "$DRV" ] || { echo "no scratch driver sha in hp1_chain.log"; exit 2; }
bad=; for label in $LABELS; do [ -s run_$label/frozen_geometry_accepted.su2 ] || bad="$bad $label:mesh"; done
require=$(for label in $LABELS; do printf -- '--require %s ' $label; done)
python3 -B analyse_hp1.py $require > analyse.log 2>&1; arc=$?
tail -25 analyse.log
RECEIPT=$(awk '/^python3 - "\$DRV" "\$arc" "\$bad" \$LABELS <<.PYEOF./{on=1; next} on && /^PYEOF$/{exit} on' hp1_chain.sh)
[ -n "$RECEIPT" ] || { echo "receipt code not found in hp1_chain.sh"; exit 2; }
python3 - "$DRV" "$arc" "$bad" $LABELS <<< "$RECEIPT" || { echo "HP1 FAILED: receipt"; exit 1; }
python3 -c "import json,sys; sys.exit(0 if json.load(open('hp1_result.json'))['passed'] else 1)" && echo "HP1 PASSED (analysis and receipt redone)" || { echo "HP1 FAILED: analysis checks"; exit 1; }
