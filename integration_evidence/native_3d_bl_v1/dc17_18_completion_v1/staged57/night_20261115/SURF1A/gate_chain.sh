#!/bin/bash
# SURF1A gate chain. Copied from PORT1A/gate_chain.sh (QC1's relabelled; the QC1 section 5 gates); changed: labels
# (build 698, step units su2-surf1a-*), the PORT1A build-697 receipts as the identity baseline, CL13 in SURF1A/CL13,
# and the gated units: every su2-* user unit (every unit of this project), so the chain never overlaps another owned job.
#   build 698 -> focused tests (5.2, plus [NativeLocalPort1Split], [NativeLocalSurf1], [NativeLocalSurf1MPI] and the serial surface tags) ->
#   identity of the unchanged paths (5.3: serial patch fixtures vs build 697, scoped standing set, G2/GQ strict prefix
#   identity against PORT1A 697, explicit-NO / witness-off / probe replays vs PORT1A's build-697 replays) -> G5 OFF
#   and G5 CORE (rev 2, Codex SURF1A pass 1 blocker 3: run_full.py OFF / CORE, the FP2-P3 runner of parts C5 / C6 with
#   this build, identity of the six files with N/FP2_P3/accepted_reference.json workflows.OFF / CORE; OFF keeps the C5
#   first-collapse admission; expected about 50 and 40-55 min, from the FP2-P3 C5 / C6 and FP3-A CORE receipts) ->
#   G5 S1 -> G5 S2 (5.4; S2 = S1 writes accepted_reference_candidate.json) -> CL13 (5.5: launch and finish,
#   SURF1A/CL13) -> adopt_reference.py (the candidate becomes the S reference only when every receipt passed, OFF and
#   CORE included). The time A/B (ab_surf1a.sh) runs separately (report) and uses the same launch guard.
# Stops at the first failure. Resumable: a passed build is verified instead of rebuilt; each step reuses its sealed
# receipt. One owned heavy job at a time (launch_guard.sh, shared with ab_surf1a.sh): the chain holds the launch lock
# for its whole run, and before each step it waits until no su2-* user unit is active (it never stops one); each step
# is a systemd user unit (nice 19) awaited before the next.
# Start it OUTSIDE any su2-* unit, for example:  cd <night>/SURF1A && nohup ./gate_chain.sh >> gate_chain.log 2>&1 &
# Exit: 0 all passed; 2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set; 16 prefix identity;
#       19 unchanged-path identity; 21 G5 OFF; 22 G5 CORE; 13 G5 S1; 14 G5 S2; 15 CL13; 20 adoption.
set -u
cd "$(dirname "$0")" || exit 2
S1A=$PWD
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=698
# The exclusive launch guard shared with ab_surf1a.sh and scratch_chain.sh (Codex SURF1A pass 1 and 2, blocker 5):
# GATED, guard_wait_units (strict unit query; waits until every su2-* unit is terminal), guard_refuse_inside_unit,
# guard_lock.
. "$S1A/launch_guard.sh" || exit 2

log() { guard_log "$@"; }
wait_units() { guard_wait_units; }

# STEP_SETENV: extra systemd-run options of one step (only the CL13 step sets it: the guard holder marker).
STEP_SETENV=()
step() {
  local unit=$1 dir=$2; shift 2
  wait_units
  log "START $unit: $*"
  systemd-run --user --wait --collect --unit="$unit" --working-directory="$dir" "${STEP_SETENV[@]}" \
    /usr/bin/nice -n 19 "$@"
  local rc=$?
  log "END $unit rc=$rc"
  return $rc
}

dry() {  # a dry self-check in this shell (nice 19), stopping the chain on failure
  local dir=$1; shift
  log "DRY $*"
  (cd "$dir" && nice -n 19 python3 -B "$@") || { log "PREFLIGHT FAILED: $*"; exit 2; }
}

own_unit=$(guard_own_unit)
guard_refuse_inside_unit
guard_lock

log "PREFLIGHT (unit ${own_unit:-none})"
for need in "$S1A/build_fp3.py" "$S1A/run_controls_runtime.py" "$S1A/run_full.py" "$S1A/zr2_config.py" \
            "$S1A/compare_rows_strict.py" "$S1A/clock_fields_learned.json" "$S1A/check_prefix_identity.py" \
            "$S1A/runtime_pins.py" "$S1A/run_fixtures.py" "$S1A/check_serial_fixtures.py" "$S1A/check_no_identity.py" \
            "$S1A/run_replay.py" "$S1A/adopt_reference.py" "$S1A/identity_selfcheck.json" "$S1A/launch_guard.sh" \
            "$S1A/CL13/run_cl13.py" "$S1A/CL13/finish_cl13.py" "$S1A/CL13/cap_checks.py" \
            "$S1A/CL13/cl12_report_sealed.json" \
            "$S1A/../QC1/runtime_20261204/loaded_runtime_pins.json" "$S1A/../QC1/runtime_20261204/change_record.json" \
            "$S1A/../PORT1A/build697/build_status.json" "$S1A/../PORT1A/build697/source_pins.json" \
            "$S1A/../PORT1A/controls/build697/no_identity.json" "$S1A/../PORT1A/controls/build697/prefix_identity.json" \
            "$S1A/../PORT1A/accepted_reference.json" "$S1A/../QC1/scratch_counters.json" \
            "$S1A/../PORT1A/CL12/cl11_report_sealed.json" \
            "$S1A/../FP2_P3/accepted_reference.json" "$S1A/../FP2_P3/build673/build_status.json" \
            "$S1A/../ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$S1A" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$S1A" build_fp3.py $LABEL --check
fi
dry "$S1A" run_controls_runtime.py --self-check
dry "$S1A" run_full.py $LABEL --self-check
dry "$S1A" check_prefix_identity.py --self-check
dry "$S1A" check_no_identity.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-surf1a-build$LABEL "$S1A" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
step su2-surf1a-fixtures$LABEL "$S1A" python3 -B run_fixtures.py $LABEL || rc=17
[ $rc = 0 ] && { step su2-surf1a-serial$LABEL "$S1A" python3 -B check_serial_fixtures.py $LABEL || rc=18; }
[ $rc = 0 ] && { step su2-surf1a-scoped$LABEL "$S1A" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-surf1a-prefix$LABEL "$S1A" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-surf1a-noid$LABEL "$S1A" python3 -B check_no_identity.py $LABEL || rc=19; }
[ $rc = 0 ] && { step su2-surf1a-g5off-$LABEL "$S1A" python3 -B run_full.py $LABEL OFF || rc=21; }
[ $rc = 0 ] && { step su2-surf1a-g5core-$LABEL "$S1A" python3 -B run_full.py $LABEL CORE || rc=22; }
[ $rc = 0 ] && { step su2-surf1a-g5s1-$LABEL "$S1A" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-surf1a-g5s2-$LABEL "$S1A" python3 -B run_full.py $LABEL S2 || rc=14; }
CL13=$S1A/CL13
if [ $rc = 0 ]; then
  if [ -f "$CL13/run/terminal.json" ]; then
    log "CL13 run already terminal; finish only"
  else
    # (Codex SURF1A pass 3, blocker 3) run_cl13.py launch applies the launch_guard.sh rules itself. This chain holds
    # the lock (descriptor 9) for its whole run; the lock cannot pass into a systemd unit, so the step carries this
    # chain's PID, and run_cl13.py admits the launch in su2-surf1a-cl13-<label> only when that PID is a running
    # gate_chain.sh whose descriptor 9 is the held lock (no second lock call: no deadlock).
    STEP_SETENV=("--setenv=SU2_SURF1A_GUARD_HOLDER=$$")
    step su2-surf1a-cl13-$LABEL "$CL13" python3 -B run_cl13.py launch || rc=15
    STEP_SETENV=()
  fi
  (cd "$CL13" && nice -n 19 python3 -B finish_cl13.py > finish_cl13.log 2>&1); f=$?
  log "finish_cl13 rc=$f: $(tail -1 "$CL13/finish_cl13.log")"
  [ $f = 0 ] || rc=15
fi
[ $rc = 0 ] && { (nice -n 19 python3 -B adopt_reference.py $LABEL) || rc=20; }
log "CHAIN DONE rc=$rc"
exit $rc
