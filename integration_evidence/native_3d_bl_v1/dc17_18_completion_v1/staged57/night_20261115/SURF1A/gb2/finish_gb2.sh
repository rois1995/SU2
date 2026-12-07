#!/bin/bash
# GB2: redo only the analysis and the receipt of gb2_chain.sh on the existing runs (no build, no replay).
# The receipt code is taken verbatim from gb2_chain.sh (the heredoc after "Analysis and receipt"); the scratch driver
# sha is read from gb2_chain.log ("scratch test_driver <sha>"); replay failures are none when every run has a mesh.
# Usage: cd <night>/SURF1A/gb2 && ./finish_gb2.sh
set -u
cd "$(dirname "$0")" || exit 2
LABELS="GT1"
DRV=$(grep -o 'scratch test_driver [0-9a-f]\{64\}' gb2_chain.log | tail -1 | cut -d' ' -f3)
[ -n "$DRV" ] || { echo "no scratch driver sha in gb2_chain.log"; exit 2; }
bad=; for label in $LABELS; do [ -s run_$label/frozen_geometry_accepted.su2 ] || bad="$bad $label:mesh"; done
require=$(for label in $LABELS; do printf -- '--require %s ' $label; done)
python3 -B analyse_gb2.py $require > analyse.log 2>&1; arc=$?
tail -25 analyse.log
RECEIPT=$(awk '/^python3 - "\$DRV" "\$arc" "\$bad" \$LABELS <<.PYEOF./{on=1; next} on && /^PYEOF$/{exit} on' gb2_chain.sh)
[ -n "$RECEIPT" ] || { echo "receipt code not found in gb2_chain.sh"; exit 2; }
python3 - "$DRV" "$arc" "$bad" $LABELS <<< "$RECEIPT" || { echo "GB2 FAILED: receipt"; exit 1; }
python3 -c "import json,sys; sys.exit(0 if json.load(open('gb2_result.json'))['passed'] else 1)" && echo "GB2 PASSED (analysis and receipt redone)" || { echo "GB2 FAILED: analysis checks"; exit 1; }
