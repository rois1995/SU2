#!/bin/bash
# Night queue 2026-12-06: after the PORT1A gate chain ends with rc=0: PORT1A time A/B (report), CS1 M1 probe, FPB P0.
# One heavy job at a time; each script has its own preflight. Stops the queue on a failed gate chain.
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
log() { echo "$(date '+%F %T') $*"; }
while pgrep -f "PORT1A/gate_chain.sh|night_20261115/PORT1A/./gate_chain.sh|gate_chain.sh" >/dev/null; do sleep 60; done
last=$(grep "CHAIN DONE" $N/PORT1A/gate_chain.log | tail -1)
log "gate chain: $last"
case "$last" in *"rc=0"*) ;; *) log "STOP: gate chain not passed"; exit 1;; esac
while systemctl --user list-units --state=active,activating --no-legend --plain 'su2-*' | grep -q .; do sleep 60; done
log "START ab_port1a"; (cd $N/PORT1A && ./ab_port1a.sh > ab_port1a.log 2>&1); log "END ab_port1a rc=$?"
log "START m1_chain"; (cd $N/CS1/M1 && ./m1_chain.sh >> m1_chain.log 2>&1); log "END m1_chain rc=$?"
log "START p0_chain"; (cd $N/FPB && ./p0_chain.sh >> p0_chain.log 2>&1); log "END p0_chain rc=$?"
log "QUEUE DONE"
