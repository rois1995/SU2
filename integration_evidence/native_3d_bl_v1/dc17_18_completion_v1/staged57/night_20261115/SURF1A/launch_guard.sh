#!/bin/bash
# SURF1A exclusive launch guard (Codex SURF1A pass 1, blocker 5; pass 2, blocker 5), sourced by gate_chain.sh,
# ab_surf1a.sh and scratch_chain.sh so every entry point uses the same code. One owned heavy job at a time (R1: at most
# 6 heavy processes):
#   guard_refuse_inside_unit  exit 4 when this shell runs inside a gated (su2-*) user unit: a launch from there would
#                             wait for itself or overlap its own unit;
#   guard_lock                take an exclusive lock for the whole run of the calling script, so the gate chain, the
#                             A/B and the scratch chain never interleave (a later one waits until the first ends; the
#                             wait is logged); a failed open or lock call exits 2;
#   guard_query               the live gated units in GUARD_UNITS: every su2-* user unit whose ACTIVE state is not
#                             terminal (activating, active, reloading, deactivating, ...; terminal = inactive or
#                             failed). A failed systemctl query returns 1: it never means idle;
#   guard_wait_units          wait until no gated unit is live (all terminal); called before EACH launch; exits 2 when
#                             the unit query fails.
# The lock file lives in the user runtime directory (not in the repository).
# Rev 4 (Codex SURF1A pass 3, blocker 3): release_steps.sh sources this file and takes the lock before it changes the
# tree; CL13/run_cl13.py launch / relaunch applies the same rules in Python (same lock file and unit query); in the gate
# chain's CL13 step it is admitted through SU2_SURF1A_GUARD_HOLDER=<chain PID> (the chain holds the lock).
# Rev 5 (pass 4, blocker 6): a standalone CL13 launch takes the lock, then runs its controller and ranks in the unit
# su2-surf1a-cl13-698[-repeat] (holder marker = its own PID) and waits for it; the strict query sees that unit.
# Usage: source launch_guard.sh; guard_refuse_inside_unit; guard_lock; ...; guard_wait_units; <launch>
# 2026-12-07: services only. A waiting timer (su2-writer-study.timer of the user's writer study) is not a job; when
# its oneshot service runs, the service unit is live and gated.
GATED=('su2-*.service')
GUARD_LOCK=/run/user/$(id -u)/su2-surf1a-launch-guard.lock
[ -d "/run/user/$(id -u)" ] || GUARD_LOCK=/tmp/su2-surf1a-launch-guard-$(id -u).lock
GUARD_UNITS=

guard_log() { echo "$(date '+%F %T') $*"; }

guard_query() {
  local out
  if ! out=$(systemctl --user list-units --all --no-legend --plain --no-pager "${GATED[@]}" 2>&1); then
    guard_log "GUARD: the unit query failed: ${out:-no output}"
    return 1
  fi
  # Columns: UNIT LOAD ACTIVE SUB DESCRIPTION. A unit is live unless its ACTIVE state is terminal.
  GUARD_UNITS=$(printf '%s\n' "$out" | awk 'NF >= 3 && $3 != "inactive" && $3 != "failed" {print $1 "(" $3 "/" $4 ")"}' \
    | tr '\n' ' ')
  GUARD_UNITS=${GUARD_UNITS% }
  return 0
}

guard_wait_units() {
  local first=1
  while :; do
    guard_query || { guard_log "REFUSED: no launch without a successful unit query"; exit 2; }
    [ -z "$GUARD_UNITS" ] && break
    if [ $first = 1 ]; then guard_log "WAIT for live units: $GUARD_UNITS"; first=0; fi
    sleep 60
  done
  [ $first = 1 ] || guard_log "WAIT over"
}

guard_own_unit() {
  sed -n 's|.*/\([^/]*\.service\)$|\1|p' /proc/$$/cgroup | head -1
}

guard_refuse_inside_unit() {
  local own
  own=$(guard_own_unit)
  case "$own" in
    su2-*) guard_log "REFUSED: started inside the gated unit $own"; exit 4 ;;
  esac
}

guard_lock() {
  local rc
  exec 9>>"$GUARD_LOCK" || { guard_log "REFUSED: cannot open $GUARD_LOCK"; exit 2; }
  if flock -n -E 75 9; then rc=0; else rc=$?; fi  # safe under `set -e` (release_steps.sh)
  if [ $rc = 75 ]; then
    guard_log "WAIT for the launch lock $GUARD_LOCK (another gate chain, A/B or scratch chain runs)"
    flock 9 || { guard_log "REFUSED: waiting for the launch lock failed"; exit 2; }
    guard_log "launch lock taken"
  elif [ $rc != 0 ]; then
    guard_log "REFUSED: the launch lock call failed (flock rc=$rc)"
    exit 2
  fi
}
