#!/bin/bash
# After CS1 M2 (night_queue2): GQC print-only probe P1/P2.
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
log() { echo "$(date '+%F %T') $*"; }
while pgrep -f "night_queue2_20261206" >/dev/null; do sleep 60; done
while systemctl --user list-units --state=active,activating --no-legend --plain 'su2-*' | grep -q .; do sleep 60; done
log "START gqc_chain"; (cd $N/GQC && ./gqc_chain.sh >> gqc_chain.log 2>&1); log "END gqc_chain rc=$?"
