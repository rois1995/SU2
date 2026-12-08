#!/bin/bash
# PREP1 gate chain. Copied from SURF1A/gate_chain.sh (PORT1A's and QC1's relabelled; the QC1 section 5 gates); changed:
# labels (build 699, step units su2-prep1-*), the SURF1A build-698 receipts as the identity baseline, CL14 in PREP1/CL14
# as a REPORT, and record_identity.py instead of adopt_reference.py (PREP1 is an identity item: no payload change).
#   build 699 -> focused tests (SURF1A's list plus [NativePrep1], [NativePrep1MPI] at 1 / 2 / 4 ranks,
#   [.][NativePrep1M6] at 2 / 4 ranks, [.][NativeFX2Memo]) -> serial fixture identity (698 vs 699) -> scoped standing
#   set (G1-G4 and the shared safeguards, run_controls_runtime.py 699) -> G2 / GQ prefix identity against SURF1A 698
#   (strict, with the N22 part C report fields; mobility_policy calls and the setup_work line exact) -> explicit-NO /
#   witness-off / probe identity replays vs SURF1A's build-698 replays -> G5 OFF and G5 CORE (identity with
#   N/FP2_P3/accepted_reference.json) -> G5 S1 -> G5 S2 (each: six files identical to SURF1A/accepted_reference.json
#   workflows.S; S2 = S1) -> CL14 (REPORT: launch and finish, PREP1/CL14; its result never stops the chain) ->
#   record_identity.py (writes PREP1/accepted_reference.json only when every required receipt passed).
# Time rule (report; a miss is OPEN for the user): the event-1 native time of S1 and S2 against SURF1A's
# (SURF1A/G5/build698/S1, S2) should fall by about 15-25 s; run_full.py writes it into each summary (prep1_event1) and
# record_identity.py into the record's reports; the chain logs it. The time A/B (ab_prep1.sh) runs separately.
# Expected run length: about 4 h (build ~6 min, fixtures ~15 min, scoped set ~60 min, identity replays ~30 min, G5 OFF
# ~50 min, CORE ~45 min, S1 / S2 ~20 min each, CL14 ~60 min), plus waits for other units.
# Stops at the first failure of a required step. Resumable: a passed build is verified instead of rebuilt; each step
# reuses its sealed receipt. One owned heavy job at a time (SURF1A/launch_guard.sh, the SAME lock as the SURF1A
# scripts, shared with ab_prep1.sh and scratch_chain.sh): the chain holds the launch lock for its whole run, and before
# each step it waits until no su2-* user unit is active (it never stops one); each step is a systemd user unit (nice 19)
# awaited before the next.
# Memory incident 2026-12-07 (rev 1b): every step unit carries --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 (the
# controller and all its ranks share the cap; the job gate of 19073 MiB stays the gate), the replays of run_replay.py
# and a standalone CL14 unit carry the same cap, and the chain itself runs in a user unit, never under setsid / nohup:
#   systemd-run --user --unit=prep1-gate --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<PREP1> <PREP1>/.go_gate
# (.go_gate execs this script and appends to gate_chain.log). launch_guard.sh refuses only inside an su2-* unit and
# waits only for su2-*.service units, so the chain's own prep1-gate unit is neither refused nor waited for.
# Exit: 0 all required gates passed and the identity recorded (CL14 is a report: see the log line "CL14 (report)");
#       2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set; 16 prefix identity;
#       19 unchanged-path identity; 21 G5 OFF; 22 G5 CORE; 13 G5 S1; 14 G5 S2; 20 identity record.
set -u
cd "$(dirname "$0")" || exit 2
P1=$PWD
NIGHT=$(cd .. && pwd)
S1A=$NIGHT/SURF1A
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=699
ZR_DRV=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
A_DRIVER=$ZR_DRV/test_driver_surf1a_698
BUILD_TREE=$REPO/integration_evidence/build-integrated-v3-p5-20261114
# The exclusive launch guard of SURF1A (reused by path, the same lock file): GATED, guard_wait_units (strict unit
# query; waits until every su2-* unit is terminal), guard_refuse_inside_unit, guard_lock.
. "$S1A/launch_guard.sh" || exit 2

log() { guard_log "$@"; }
wait_units() { guard_wait_units; }

# STEP_SETENV: extra systemd-run options of one step (only the CL14 step sets it: the guard holder marker).
STEP_SETENV=()
step() {
  local unit=$1 dir=$2; shift 2
  wait_units
  # R1 (Codex PREP1 pass 5, blocker 4): the host load and the available memory just before each step's launch.
  log "START $unit: $* load=$(cut -d' ' -f1-3 /proc/loadavg) $(grep MemAvailable /proc/meminfo | tr -s ' ')"
  systemd-run --user --wait --collect --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 --unit="$unit" \
    --working-directory="$dir" "${STEP_SETENV[@]}" /usr/bin/nice -n 19 "$@"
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
for need in "$P1/build_fp3.py" "$P1/staged.py" "$P1/staged_files.txt" "$P1/staged_files.sh" \
            "$P1/run_controls_runtime.py" "$P1/run_full.py" "$P1/check_prefix_identity.py" "$P1/prep_identity.py" \
            "$P1/reference_streams.json" "$P1/run_fixtures.py" "$P1/check_serial_fixtures.py" \
            "$P1/check_no_identity.py" "$P1/run_replay.py" "$P1/record_identity.py" \
            "$P1/CL14/run_cl14.py" "$P1/CL14/finish_cl14.py" "$P1/CL14/cl13_report_sealed.json" \
            "$S1A/launch_guard.sh" "$S1A/compare_rows_strict.py" "$S1A/clock_fields_learned.json" \
            "$S1A/zr2_config.py" "$S1A/runtime_pins.py" "$S1A/identity_selfcheck.json" "$S1A/adopt_reference.py" \
            "$S1A/CL13/cap_checks.py" "$S1A/CL13/run/run.cfg" "$S1A/CL13/run/launch.json" \
            "$S1A/build698/build_status.json" "$S1A/build698/source_pins.json" \
            "$S1A/controls/build698/no_identity.json" "$S1A/controls/build698/prefix_identity.json" \
            "$S1A/controls/build698/G2/case_summary.json" "$S1A/controls/build698/GQ/case_summary.json" \
            "$S1A/accepted_reference.json" "$S1A/scratch_result.json" \
            "$S1A/G5/build698/S1/case_summary.json" "$S1A/G5/build698/S2/case_summary.json" \
            "$S1A/G5/build698/S1/trial1/collection.json" "$S1A/G5/build698/S2/trial1/collection.json" \
            "$NIGHT/QC1/runtime_20261204/loaded_runtime_pins.json" "$NIGHT/QC1/runtime_20261204/change_record.json" \
            "$NIGHT/QC1/scratch_counters.json" "$NIGHT/PORT1A/CL12/cl11_report_sealed.json" \
            "$NIGHT/FP2_P3/accepted_reference.json" "$NIGHT/FP2_P3/build673/build_status.json" \
            "$NIGHT/ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
# The archived build-698 test driver (the control side of the serial fixture identity, check_no_identity.py and
# ab_prep1.sh). The build replaces the build-698 binaries in the shared tree, so the copy is made BEFORE the build, from
# the tree while it still holds the build-698 test driver (its digest = the SURF1A build-698 receipt's).
A_SHA=$(python3 -B -c "import json;print(json.load(open('$S1A/build698/build_status.json'))['test_binary_sha256'])") || exit 2
if [ ! -f "$A_DRIVER" ]; then
  [ "$(sha256sum "$BUILD_TREE/UnitTests/test_driver" | cut -d' ' -f1)" = "$A_SHA" ] \
    || { log "PREFLIGHT FAILED: $A_DRIVER is absent and the build tree no longer holds the build-698 test driver"; exit 2; }
  nice -n 19 cp "$BUILD_TREE/UnitTests/test_driver" "$A_DRIVER" || { log "PREFLIGHT FAILED: copy of the build-698 driver"; exit 2; }
  log "archived the build-698 test driver as $A_DRIVER"
fi
[ "$(sha256sum "$A_DRIVER" | cut -d' ' -f1)" = "$A_SHA" ] || { log "PREFLIGHT FAILED: $A_DRIVER is not the build-698 test driver"; exit 2; }
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$P1" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$P1" build_fp3.py $LABEL --check
fi
dry "$P1" staged.py --self-check
dry "$P1" prep_identity.py --self-check
dry "$P1" run_fixtures.py --self-check
dry "$P1" run_controls_runtime.py --self-check
dry "$P1" run_full.py $LABEL --self-check
dry "$P1" check_prefix_identity.py --self-check
dry "$P1" check_no_identity.py --self-check
dry "$P1" record_identity.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-prep1-build$LABEL "$P1" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
# (Codex PREP1 pass 1, blocker 7) run_fixtures.py starts each hidden M6 run in its own capped unit
# su2-prep1-fixture-prep1_m6_<n> (unit peak and rank peaks recorded; both <= 19073 MiB or the step fails, rc 17).
step su2-prep1-fixtures$LABEL "$P1" python3 -B run_fixtures.py $LABEL || rc=17
[ $rc = 0 ] && { step su2-prep1-serial$LABEL "$P1" python3 -B check_serial_fixtures.py $LABEL || rc=18; }
[ $rc = 0 ] && { step su2-prep1-scoped$LABEL "$P1" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-prep1-prefix$LABEL "$P1" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-prep1-noid$LABEL "$P1" python3 -B check_no_identity.py $LABEL || rc=19; }
[ $rc = 0 ] && { step su2-prep1-g5off-$LABEL "$P1" python3 -B run_full.py $LABEL OFF || rc=21; }
[ $rc = 0 ] && { step su2-prep1-g5core-$LABEL "$P1" python3 -B run_full.py $LABEL CORE || rc=22; }
[ $rc = 0 ] && { step su2-prep1-g5s1-$LABEL "$P1" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-prep1-g5s2-$LABEL "$P1" python3 -B run_full.py $LABEL S2 || rc=14; }
if [ $rc = 0 ]; then  # the time rule (report): event-1 seconds against SURF1A
  for part in S1 S2; do
    log "time rule (report) $part: $(python3 -c "import json,sys;print(json.load(open(sys.argv[1])).get('prep1_event1'))" "G5/build$LABEL/$part/case_summary.json")"
  done
fi
CL14=$P1/CL14
if [ $rc = 0 ]; then
  cl=0
  if [ -f "$CL14/run/terminal.json" ]; then
    log "CL14 run already terminal; finish only"
  else
    # (Codex SURF1A pass 3, blocker 3) run_cl14.py launch applies the launch_guard.sh rules itself. This chain holds
    # the lock (descriptor 9) for its whole run; the lock cannot pass into a systemd unit, so the step carries this
    # chain's PID, and run_cl14.py admits the launch in su2-prep1-cl14-<label> only when that PID is a running
    # gate_chain.sh whose descriptor 9 is the held lock (no second lock call: no deadlock).
    STEP_SETENV=("--setenv=SU2_PREP1_GUARD_HOLDER=$$")
    step su2-prep1-cl14-$LABEL "$CL14" python3 -B run_cl14.py launch || cl=$?
    STEP_SETENV=()
  fi
  (cd "$CL14" && nice -n 19 python3 -B finish_cl14.py > finish_cl14.log 2>&1); f=$?
  log "CL14 (report, not a gate) launch rc=$cl finish rc=$f: $(tail -1 "$CL14/finish_cl14.log")"
fi
[ $rc = 0 ] && { (nice -n 19 python3 -B record_identity.py $LABEL) || rc=20; }
log "CHAIN DONE rc=$rc"
exit $rc
