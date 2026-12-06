#!/bin/bash
# After the R125 runs: GQA stall census only (variant 0 replays, print-only).
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
log() { echo "$(date '+%F %T') $*"; }
while pgrep -f "after_gqc_runner" >/dev/null; do sleep 60; done
while systemctl --user list-units --state=active,activating --no-legend --plain 'su2-*' | grep -q .; do sleep 60; done
log "START gqa census"; (cd $N/GQA && ./gqa_chain.sh --census-only >> gqa_chain.log 2>&1); log "END gqa census rc=$?"
