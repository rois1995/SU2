#!/bin/bash
# QC1 gate chain (QC1_PLAN.md section 5; CO2/gate_chain.sh extended): build 696 -> focused tests (5.2) -> identity of the
# unchanged paths (5.3: serial patch fixtures vs build 695, scoped standing set, G2/GQ strict prefix identity against
# ZR2 693, explicit-NO replay vs build 695) -> G5 S1 -> G5 S2 (5.4; S2 = S1 writes accepted_reference.json).
# -> CL11 (5.5: launch and finish, N/CL11) -> adopt_reference.py (the candidate becomes the S reference only when
# every receipt passed). The time A/B (5.6) runs separately (report).
# Stops at the first failure. Resumable: a passed build is verified instead of rebuilt; each step reuses its sealed
# receipt. One owned heavy job at a time: before each step the chain waits until no su2-zr1-*, su2-zr2-*, su2-co1-*,
# su2-co2-*, su2-qc0-*, su2-qc1-* or su2-cl* user unit is active (it never stops one); each step is a systemd user unit
# (nice 19) awaited before the next.
# Start it OUTSIDE those unit names, for example:  cd <night>/QC1 && nohup ./gate_chain.sh >> gate_chain.log 2>&1 &
# Exit: 0 all passed; 2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 17 focused tests; 18 serial fixture identity; 12 scoped set; 16 prefix identity;
#       19 unchanged-path identity; 13 G5 S1; 14 G5 S2; 15 CL11; 20 adoption.
set -u
cd "$(dirname "$0")" || exit 2
QC1=$PWD
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=696
GATED=('su2-zr1-*' 'su2-zr2-*' 'su2-co1-*' 'su2-co2-*' 'su2-qc0-*' 'su2-qc1-*' 'su2-cl*')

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
  su2-zr1-*|su2-zr2-*|su2-co1-*|su2-co2-*|su2-qc0-*|su2-qc1-*|su2-cl*) log "REFUSED: the chain runs inside the gated unit $own_unit"; exit 4 ;;
esac

log "PREFLIGHT (unit ${own_unit:-none})"
for need in "$QC1/build_fp3.py" "$QC1/run_controls_runtime.py" "$QC1/run_full.py" "$QC1/zr2_config.py" \
            "$QC1/compare_rows_strict.py" "$QC1/clock_fields_learned.json" "$QC1/check_prefix_identity.py" \
            "$QC1/runtime_pins.py" "$QC1/run_fixtures.py" "$QC1/check_serial_fixtures.py" "$QC1/check_no_identity.py" \
            "$QC1/run_replay.py" "$QC1/adopt_reference.py" \
            "$QC1/../CL11/run_cl11.py" "$QC1/../CL11/finish_cl11.py" "$QC1/../CL11/cap_checks.py" \
            "$QC1/../CO1/runtime_20261202b/loaded_runtime_pins.json" "$QC1/../CO1/runtime_20261202b/change_record.json" \
            "$QC1/../ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$QC1" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$QC1" build_fp3.py $LABEL --check
fi
dry "$QC1" run_controls_runtime.py --self-check
dry "$QC1" run_full.py $LABEL --self-check
dry "$QC1" check_prefix_identity.py --self-check
dry "$QC1" check_no_identity.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-qc1-build$LABEL "$QC1" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
step su2-qc1-fixtures$LABEL "$QC1" python3 -B run_fixtures.py $LABEL || rc=17
[ $rc = 0 ] && { step su2-qc1-serial$LABEL "$QC1" python3 -B check_serial_fixtures.py $LABEL || rc=18; }
[ $rc = 0 ] && { step su2-qc1-scoped$LABEL "$QC1" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-qc1-prefix$LABEL "$QC1" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-qc1-noid$LABEL "$QC1" python3 -B check_no_identity.py $LABEL || rc=19; }
[ $rc = 0 ] && { step su2-qc1-g5s1-$LABEL "$QC1" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-qc1-g5s2-$LABEL "$QC1" python3 -B run_full.py $LABEL S2 || rc=14; }
CL11=$(cd ../CL11 && pwd)
if [ $rc = 0 ]; then
  if [ -f "$CL11/run/terminal.json" ]; then
    log "CL11 run already terminal; finish only"
  else
    step su2-qc1-cl11-$LABEL "$CL11" python3 -B run_cl11.py launch || rc=15
  fi
  (cd "$CL11" && nice -n 19 python3 -B finish_cl11.py > finish_cl11.log 2>&1); f=$?
  log "finish_cl11 rc=$f: $(tail -1 "$CL11/finish_cl11.log")"
  [ $f = 0 ] || rc=15
fi
[ $rc = 0 ] && { (nice -n 19 python3 -B adopt_reference.py $LABEL) || rc=20; }
log "CHAIN DONE rc=$rc"
exit $rc
