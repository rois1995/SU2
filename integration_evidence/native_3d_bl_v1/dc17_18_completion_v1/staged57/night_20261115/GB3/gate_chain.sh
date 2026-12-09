#!/bin/bash
# GB3 gate chain. Copied from F1/gate_chain.sh; changed: labels (build 701, step units su2-gb3-*), the F1 build-700
# receipts as the identity baseline (F1/build700, F1/controls/build700, F1/G5/build700, F1/run_*700 replays,
# F1/accepted_reference.json), the archived build-700 test driver zr_drv/test_driver_f1_700 as the control driver, the
# focused tests with the GB3 tags [GB3] and hidden [.][GB3M6] (run_fixtures.py), the unchanged-path identity STRICT in
# every pair (no report rule: GB3 changes only seconds), CL16 in GB3/CL16 as a REPORT beside F1's CL15, and
# record_identity.py writes GB3/accepted_reference.json.
#   build 701 -> focused tests -> serial fixture identity (700 vs 701) -> scoped standing set (G1-G4 and the shared
#   safeguards, run_controls_runtime.py 701) -> G2 / GQ prefix identity against F1 700 (the PREP1 rule) -> explicit-NO /
#   witness-off / probe identity replays vs F1's build-700 replays (strict, FINAL_CERT rows exact) -> G5 OFF and G5 CORE
#   (identity with N/FP2_P3/accepted_reference.json) -> G5 S1 -> G5 S2 (each: six files identical to
#   F1/accepted_reference.json workflows.S; S2 = S1) -> CL16 (REPORT) -> record_identity.py.
# Time rule (report; a miss is OPEN for the user): the event-1 native time of S1 and S2 against F1's (F1/G5/build700/S1,
# S2) should fall by about 10-30 s (gb3_event1 in each summary, beside gb3_event1_proof_reused). The time A/B
# (ab_gb3.sh) runs separately.
# Memory incident 2026-12-07: every step unit carries --nice=19 -p MemoryMax=19G -p MemorySwapMax=0; the chain itself
# runs in a user unit, never under setsid / nohup:
#   systemd-run --user --unit=gb3-gate --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<GB3> <GB3>/.go_gate
# (.go_gate execs this script and appends to gate_chain.log). launch_guard.sh refuses only inside an su2-* unit and
# waits only for su2-*.service units, so the chain's own gb3-gate unit is neither refused nor waited for.
# Exit codes as F1's: 0 all required gates passed and the identity recorded; 2 preflight; 3 a pinned script not
# committed; 4 started inside a gated unit; 10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set;
# 16 prefix identity; 19 unchanged-path identity; 21 G5 OFF; 22 G5 CORE; 13 G5 S1; 14 G5 S2; 20 identity record.
# The F1 text follows (read F1 -> GB3, 700 -> 701, PREP1 699 -> F1 700, CL15 -> CL16).
# F1 gate chain. Copied from PREP1/gate_chain.sh; changed: labels (build 700, step units su2-f1-*), the PREP1 build-699
# receipts as the identity baseline, CL15 in F1/CL15 as a REPORT, record_identity.py writes F1/accepted_reference.json,
# and the F1 report rule (F1_PLAN.md R4-7, F1_READINGS.txt) in check_no_identity.py for the pairs NO and WOFF.
#   build 700 -> focused tests (PREP1's list unchanged: F1 adds no test) -> serial fixture identity (699 vs 700) ->
#   scoped standing set (G1-G4 and the shared safeguards, run_controls_runtime.py 700) -> G2 / GQ prefix identity
#   against PREP1 699 (the PREP1 rule; the prefix captures end before the final proof) -> explicit-NO / witness-off /
#   probe identity replays vs PREP1's build-699 replays (NO / WOFF: final_proof rows of R4-7 a report, FINAL_CERT rows
#   and every other row exact) -> G5 OFF and G5 CORE (identity with N/FP2_P3/accepted_reference.json) -> G5 S1 -> G5 S2
#   (each: six files identical to PREP1/accepted_reference.json workflows.S; S2 = S1) -> CL15 (REPORT: launch and
#   finish, F1/CL15; its result never stops the chain) -> record_identity.py (writes F1/accepted_reference.json only
#   when every required receipt passed).
# Time rule (report; a miss is OPEN for the user): the event-1 native time of S1 and S2 against PREP1's
# (PREP1/G5/build699/S1, S2) should fall by about 25-45 s; run_full.py writes it into each summary (f1_event1) beside
# the event-1 proof_reused per rank (f1_event1_proof_reused); record_identity.py copies both into the record's reports;
# the chain logs them. The time A/B (ab_f1.sh) runs separately.
# Expected run length: about 4 h (build ~6 min, fixtures ~15 min, scoped set ~60 min, identity replays ~30 min, G5 OFF
# ~50 min, CORE ~45 min, S1 / S2 ~20 min each, CL15 ~60 min), plus waits for other units.
# Stops at the first failure of a required step. Resumable: a passed build is verified instead of rebuilt; each step
# reuses its sealed receipt. One owned heavy job at a time (SURF1A/launch_guard.sh, the SAME lock as the SURF1A and
# PREP1 scripts, shared with ab_f1.sh): the chain holds the launch lock for its whole run, and before each step it waits
# until no su2-* user unit is active (it never stops one); each step is a systemd user unit (nice 19) awaited before
# the next.
# Memory incident 2026-12-07: every step unit carries --nice=19 -p MemoryMax=19G -p MemorySwapMax=0 (the controller and
# all its ranks share the cap; the job gate of 19073 MiB stays the gate), the build 700 included; the replays of
# run_replay.py and a standalone CL15 unit carry the same cap, and the chain itself runs in a user unit, never under
# setsid / nohup:
#   systemd-run --user --unit=f1-gate --collect --nice=19 -p MemoryMax=19G -p WorkingDirectory=<F1> <F1>/.go_gate
# (.go_gate execs this script and appends to gate_chain.log). launch_guard.sh refuses only inside an su2-* unit and
# waits only for su2-*.service units, so the chain's own f1-gate unit is neither refused nor waited for.
# Exit: 0 all required gates passed and the identity recorded (CL15 is a report: see the log line "CL15 (report)");
#       2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set; 16 prefix identity;
#       19 unchanged-path identity; 21 G5 OFF; 22 G5 CORE; 13 G5 S1; 14 G5 S2; 20 identity record.
set -u
cd "$(dirname "$0")" || exit 2
GB3=$PWD
NIGHT=$(cd .. && pwd)
S1A=$NIGHT/SURF1A
P1=$NIGHT/PREP1
F1=$NIGHT/F1
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=701
ZR_DRV=$REPO/integration_evidence/build-integrated-v2/compile-tmp/zr_drv
A_DRIVER=$ZR_DRV/test_driver_f1_700
BUILD_TREE=$REPO/integration_evidence/build-integrated-v3-p5-20261114
# The exclusive launch guard of SURF1A (reused by path, the same lock file): GATED, guard_wait_units (strict unit
# query; waits until every su2-* unit is terminal), guard_refuse_inside_unit, guard_lock.
. "$S1A/launch_guard.sh" || exit 2

log() { guard_log "$@"; }
wait_units() { guard_wait_units; }

# STEP_SETENV: extra systemd-run options of one step (only the CL15 step sets it: the guard holder marker).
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
for need in "$GB3/build_fp3.py" "$GB3/staged.py" "$GB3/staged_files.txt" "$GB3/staged_files.sh" \
            "$GB3/run_controls_runtime.py" "$GB3/run_full.py" "$GB3/check_prefix_identity.py" \
            "$GB3/run_fixtures.py" "$GB3/check_serial_fixtures.py" "$GB3/check_no_identity.py" "$GB3/run_replay.py" \
            "$GB3/record_identity.py" "$GB3/GB3_READINGS.txt" "$GB3/results.json" "$GB3/scratch_chain2.log" \
            "$GB3/unit_rerun.log" "$GB3/inputs/GB3_PLAN.sha256" "$GB3/ab_gb3.sh" \
            "$GB3/CL16/run_cl16.py" "$GB3/CL16/finish_cl16.py" "$GB3/CL16/cl15_report_sealed.json" \
            "$S1A/launch_guard.sh" "$S1A/compare_rows_strict.py" "$S1A/clock_fields_learned.json" \
            "$S1A/zr2_config.py" "$S1A/identity_selfcheck.json" "$S1A/adopt_reference.py" \
            "$S1A/CL13/cap_checks.py" "$S1A/accepted_reference.json" \
            "$S1A/G5/build698/S1/trial1/collection.json" "$S1A/G5/build698/S2/trial1/collection.json" \
            "$S1A/controls/build698/G2/case_summary.json" "$S1A/controls/build698/GQ/case_summary.json" \
            "$P1/prep_identity.py" "$P1/runtime_pins.py" \
            "$P1/runtime_20261208/loaded_runtime_pins.json" "$P1/runtime_20261208/change_record.json" \
            "$GB3/runtime_pins.py" "$GB3/runtime_20261209/loaded_runtime_pins.json" \
            "$GB3/runtime_20261209/change_record.json" "$GB3/runtime_20261209/NOTE.txt" \
            "$GB3/GB3_READINGS_R4-G11.txt" \
            "$P1/build699/build_status.json" "$P1/controls/build699/prefix_identity.json" \
            "$P1/controls/build699/G2/case_summary.json" "$P1/controls/build699/GQ/case_summary.json" \
            "$P1/accepted_reference.json" "$P1/G5/build699/S1/trial1/collection.json" "$P1/G5/build699/S2/trial1/collection.json" \
            "$F1/build700/build_status.json" "$F1/build700/source_pins.json" \
            "$F1/controls/build700/no_identity.json" "$F1/controls/build700/prefix_identity.json" \
            "$F1/controls/build700/G2/case_summary.json" "$F1/controls/build700/GQ/case_summary.json" \
            "$F1/accepted_reference.json" \
            "$F1/G5/build700/S1/case_summary.json" "$F1/G5/build700/S2/case_summary.json" \
            "$F1/G5/build700/OFF/case_summary.json" "$F1/G5/build700/CORE/case_summary.json" \
            "$F1/G5/build700/S1/trial1/collection.json" "$F1/G5/build700/S2/trial1/collection.json" \
            "$F1/CL15/run/run.cfg" "$F1/CL15/run/launch.json" "$F1/CL15/reports/CL15_700.json.gz" \
            "$F1/CL15/run/rank_output/1/rank.0/stdout.gz" \
            "$NIGHT/QC1/scratch_counters.json" "$NIGHT/PORT1A/CL12/cl11_report_sealed.json" \
            "$NIGHT/FP2_P3/accepted_reference.json" "$NIGHT/FP2_P3/build673/build_status.json" \
            "$NIGHT/ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
# The archived build-700 test driver (the control side of the serial fixture identity, check_no_identity.py and
# ab_gb3.sh). F1's ab_f1.sh archived it (zr_drv/test_driver_f1_700); the build replaces the build-700 binaries in the
# shared tree, so when the copy is absent it is made BEFORE the build, from the tree while it still holds the build-700
# test driver (its digest = the F1 build-700 receipt's).
A_SHA=$(python3 -B -c "import json;print(json.load(open('$F1/build700/build_status.json'))['test_binary_sha256'])") || exit 2
if [ ! -f "$A_DRIVER" ]; then
  [ "$(sha256sum "$BUILD_TREE/UnitTests/test_driver" | cut -d' ' -f1)" = "$A_SHA" ] \
    || { log "PREFLIGHT FAILED: $A_DRIVER is absent and the build tree no longer holds the build-700 test driver"; exit 2; }
  nice -n 19 cp "$BUILD_TREE/UnitTests/test_driver" "$A_DRIVER" || { log "PREFLIGHT FAILED: copy of the build-700 driver"; exit 2; }
  log "archived the build-700 test driver as $A_DRIVER"
fi
[ "$(sha256sum "$A_DRIVER" | cut -d' ' -f1)" = "$A_SHA" ] || { log "PREFLIGHT FAILED: $A_DRIVER is not the build-700 test driver"; exit 2; }
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$GB3" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$GB3" build_fp3.py $LABEL --check
fi
dry "$GB3" staged.py --self-check
dry "$GB3" run_fixtures.py --self-check
dry "$GB3" run_controls_runtime.py --self-check
dry "$GB3" run_full.py $LABEL --self-check
dry "$GB3" check_prefix_identity.py --self-check
dry "$GB3" check_no_identity.py --self-check
dry "$GB3" record_identity.py --self-check
(cd "$GB3/CL16" && nice -n 19 python3 -B run_cl16.py self-check > /dev/null && nice -n 19 python3 -B finish_cl16.py --self-check > /dev/null) \
  || { log "PREFLIGHT FAILED: CL16 self-checks"; exit 2; }

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-gb3-build$LABEL "$GB3" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
# (Codex PREP1 pass 1, blocker 7) run_fixtures.py starts each hidden M6 run in its own capped unit
# su2-gb3-fixture-prep1_m6_<n> (unit peak and rank peaks recorded; both <= 19073 MiB or the step fails, rc 17).
step su2-gb3-fixtures$LABEL "$GB3" python3 -B run_fixtures.py $LABEL || rc=17
[ $rc = 0 ] && { step su2-gb3-serial$LABEL "$GB3" python3 -B check_serial_fixtures.py $LABEL || rc=18; }
[ $rc = 0 ] && { step su2-gb3-scoped$LABEL "$GB3" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-gb3-prefix$LABEL "$GB3" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-gb3-noid$LABEL "$GB3" python3 -B check_no_identity.py $LABEL || rc=19; }
[ $rc = 0 ] && { step su2-gb3-g5off-$LABEL "$GB3" python3 -B run_full.py $LABEL OFF || rc=21; }
[ $rc = 0 ] && { step su2-gb3-g5core-$LABEL "$GB3" python3 -B run_full.py $LABEL CORE || rc=22; }
[ $rc = 0 ] && { step su2-gb3-g5s1-$LABEL "$GB3" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-gb3-g5s2-$LABEL "$GB3" python3 -B run_full.py $LABEL S2 || rc=14; }
if [ $rc = 0 ]; then  # the time rule (report): event-1 seconds against F1
  for part in S1 S2; do
    log "time rule (report) $part: $(python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(d.get('gb3_event1'), 'event-1 proof_reused', d.get('gb3_event1_proof_reused'))" "G5/build$LABEL/$part/case_summary.json")"
  done
fi
CL16=$GB3/CL16
if [ $rc = 0 ]; then
  cl=0
  if [ -f "$CL16/run/terminal.json" ]; then
    log "CL16 run already terminal; finish only"
  else
    # (Codex SURF1A pass 3, blocker 3) run_cl16.py launch applies the launch_guard.sh rules itself. This chain holds
    # the lock (descriptor 9) for its whole run; the lock cannot pass into a systemd unit, so the step carries this
    # chain's PID, and run_cl16.py admits the launch in su2-gb3-cl16-<label> only when that PID is a running
    # gate_chain.sh whose descriptor 9 is the held lock (no second lock call: no deadlock).
    STEP_SETENV=("--setenv=SU2_GB3_GUARD_HOLDER=$$")
    step su2-gb3-cl16-$LABEL "$CL16" python3 -B run_cl16.py launch || cl=$?
    STEP_SETENV=()
  fi
  (cd "$CL16" && nice -n 19 python3 -B finish_cl16.py > finish_cl16.log 2>&1); f=$?
  log "CL16 (report, not a gate) launch rc=$cl finish rc=$f: $(tail -1 "$CL16/finish_cl16.log")"
fi
[ $rc = 0 ] && { (nice -n 19 python3 -B record_identity.py $LABEL) || rc=20; }
log "CHAIN DONE rc=$rc"
exit $rc
