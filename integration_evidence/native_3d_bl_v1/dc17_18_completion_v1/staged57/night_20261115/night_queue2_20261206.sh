#!/bin/bash
# Night queue 2: after night_queue_20261206.sh ends (FPB P0): CS1 M2 prototype (RMAX vs R125).
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
log() { echo "$(date '+%F %T') $*"; }
while pgrep -f "night_queue_20261206.sh" >/dev/null; do sleep 60; done
while systemctl --user list-units --state=active,activating --no-legend --plain 'su2-*' | grep -q .; do sleep 60; done
log "START m2_chain"; (cd $N/CS1/M2 && ./m2_chain.sh >> m2_chain.log 2>&1); log "END m2_chain rc=$?"
log "QUEUE2 DONE"
