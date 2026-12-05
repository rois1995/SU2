#!/bin/bash
# PORT1A gate chain (QC1/gate_chain.sh relabelled; the QC1 section 5 gates): build 697 -> focused tests (5.2, plus
# [NativeLocalPort1Split]) -> identity of the unchanged paths (5.3: serial patch fixtures vs build 696, scoped standing
# set, G2/GQ strict prefix identity against QC1 696, explicit-NO / witness-off / probe replays vs QC1's build-696
# replays) -> G5 S1 -> G5 S2 (5.4; S2 = S1 writes accepted_reference_candidate.json) -> CL12 (5.5: launch and finish,
# PORT1A/CL12) -> adopt_reference.py (the candidate becomes the S reference only when every receipt passed). The time
# A/B (ab_port1a.sh) runs separately (report).
# Stops at the first failure. Resumable: a passed build is verified instead of rebuilt; each step reuses its sealed
# receipt. One owned heavy job at a time: before each step the chain waits until no su2-zr1-*, su2-zr2-*, su2-co1-*,
# su2-co2-*, su2-qc0-*, su2-qc1-*, su2-p1a-* or su2-cl* user unit is active (it never stops one); each step is a systemd
# user unit (nice 19) awaited before the next.
# Start it OUTSIDE those unit names, for example:  cd <night>/PORT1A && nohup ./gate_chain.sh >> gate_chain.log 2>&1 &
# Exit: 0 all passed; 2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set; 16 prefix identity;
#       19 unchanged-path identity; 13 G5 S1; 14 G5 S2; 15 CL12; 20 adoption.
set -u
cd "$(dirname "$0")" || exit 2
P1A=$PWD
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=697
GATED=('su2-zr1-*' 'su2-zr2-*' 'su2-co1-*' 'su2-co2-*' 'su2-qc0-*' 'su2-qc1-*' 'su2-p1a-*' 'su2-cl*')

log() { echo "$(date '+%F %T') $*"; }

active_units() {
  systemctl --user list-units --state=active,activating --no-legend --plain --no-pager "${GATED[@]}"
}

wait_units() {
  local first=1
  while [ -n "$(active_units)" ]; do
    if [ $first = 1 ]; then log "WAIT for active units: $(active_units | awk '{print $1}' | tr '\n' ' ')"; first=0; fi
    sleep 60
  done
  [ $first = 1 ] || log "WAIT over"
}

step() {
  local unit=$1 dir=$2; shift 2
  wait_units
  log "START $unit: $*"
  systemd-run --user --wait --collect --unit="$unit" --working-directory="$dir" /usr/bin/nice -n 19 "$@"
  local rc=$?
  log "END $unit rc=$rc"
  return $rc
}

dry() {  # a dry self-check in this shell (nice 19), stopping the chain on failure
  local dir=$1; shift
  log "DRY $*"
  (cd "$dir" && nice -n 19 python3 -B "$@") || { log "PREFLIGHT FAILED: $*"; exit 2; }
}

own_unit=$(sed -n 's|.*/\([^/]*\.service\)$|\1|p' /proc/$$/cgroup | head -1)
case "$own_unit" in
  su2-zr1-*|su2-zr2-*|su2-co1-*|su2-co2-*|su2-qc0-*|su2-qc1-*|su2-p1a-*|su2-cl*) log "REFUSED: the chain runs inside the gated unit $own_unit"; exit 4 ;;
esac

log "PREFLIGHT (unit ${own_unit:-none})"
for need in "$P1A/build_fp3.py" "$P1A/run_controls_runtime.py" "$P1A/run_full.py" "$P1A/zr2_config.py" \
            "$P1A/compare_rows_strict.py" "$P1A/clock_fields_learned.json" "$P1A/check_prefix_identity.py" \
            "$P1A/runtime_pins.py" "$P1A/run_fixtures.py" "$P1A/check_serial_fixtures.py" "$P1A/check_no_identity.py" \
            "$P1A/run_replay.py" "$P1A/adopt_reference.py" "$P1A/identity_selfcheck.json" \
            "$P1A/CL12/run_cl12.py" "$P1A/CL12/finish_cl12.py" "$P1A/CL12/cap_checks.py" \
            "$P1A/CL12/cl11_report_sealed.json" \
            "$P1A/../QC1/runtime_20261204/loaded_runtime_pins.json" "$P1A/../QC1/runtime_20261204/change_record.json" \
            "$P1A/../QC1/controls/build696/no_identity.json" "$P1A/../QC1/controls/build696/prefix_identity.json" \
            "$P1A/../QC1/accepted_reference.json" "$P1A/../QC1/scratch_counters.json" \
            "$P1A/../ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$P1A" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$P1A" build_fp3.py $LABEL --check
fi
dry "$P1A" run_controls_runtime.py --self-check
dry "$P1A" run_full.py $LABEL --self-check
dry "$P1A" check_prefix_identity.py --self-check
dry "$P1A" check_no_identity.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-p1a-build$LABEL "$P1A" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
step su2-p1a-fixtures$LABEL "$P1A" python3 -B run_fixtures.py $LABEL || rc=17
[ $rc = 0 ] && { step su2-p1a-serial$LABEL "$P1A" python3 -B check_serial_fixtures.py $LABEL || rc=18; }
[ $rc = 0 ] && { step su2-p1a-scoped$LABEL "$P1A" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-p1a-prefix$LABEL "$P1A" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-p1a-noid$LABEL "$P1A" python3 -B check_no_identity.py $LABEL || rc=19; }
[ $rc = 0 ] && { step su2-p1a-g5s1-$LABEL "$P1A" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-p1a-g5s2-$LABEL "$P1A" python3 -B run_full.py $LABEL S2 || rc=14; }
CL12=$P1A/CL12
if [ $rc = 0 ]; then
  if [ -f "$CL12/run/terminal.json" ]; then
    log "CL12 run already terminal; finish only"
  else
    step su2-p1a-cl12-$LABEL "$CL12" python3 -B run_cl12.py launch || rc=15
  fi
  (cd "$CL12" && nice -n 19 python3 -B finish_cl12.py > finish_cl12.log 2>&1); f=$?
  log "finish_cl12 rc=$f: $(tail -1 "$CL12/finish_cl12.log")"
  [ $f = 0 ] || rc=15
fi
[ $rc = 0 ] && { (nice -n 19 python3 -B adopt_reference.py $LABEL) || rc=20; }
log "CHAIN DONE rc=$rc"
exit $rc
