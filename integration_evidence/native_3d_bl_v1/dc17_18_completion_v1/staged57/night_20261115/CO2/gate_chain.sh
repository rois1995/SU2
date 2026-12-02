#!/bin/bash
# CO2 gate chain (CO2_PLAN.md section 4; CO1/gate_chain.sh with labels changed): build 695 -> scoped standing set (gate 1) -> G2/GQ strict prefix identity
# against ZR2 build 693 (gate 1b) -> G5 S1 (gate 2).
# Stops at the first failure. Resumable: a passed build is verified instead of rebuilt; each step reuses its sealed
# receipt. One owned heavy job at a time: before each step the chain waits until no su2-zr1-*, su2-zr2-*, su2-co1-*, su2-co2-* or
# su2-cl* user unit is active (it never stops one); each step is a systemd user unit (nice 19) awaited before the next.
# Start it OUTSIDE those unit names, for example:  cd <night>/CO2 && nohup ./gate_chain.sh >> gate_chain.log 2>&1 &
# Exit: 0 all passed; 2 preflight; 3 a pinned script not committed; 4 started inside a gated unit;
#       10 build; 12 scoped set; 16 prefix identity; 13 G5 S1.
set -u
cd "$(dirname "$0")" || exit 2
CO2=$PWD
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=695
GATED=('su2-zr1-*' 'su2-zr2-*' 'su2-co1-*' 'su2-co2-*' 'su2-cl*')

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
  su2-zr1-*|su2-zr2-*|su2-co1-*|su2-co2-*|su2-cl*) log "REFUSED: the chain runs inside the gated unit $own_unit"; exit 4 ;;
esac

log "PREFLIGHT (unit ${own_unit:-none})"
for need in "$CO2/build_fp3.py" "$CO2/run_controls_runtime.py" "$CO2/run_full.py" "$CO2/zr2_config.py" \
            "$CO2/compare_rows_strict.py" "$CO2/clock_fields_learned.json" "$CO2/check_prefix_identity.py" \
            "$CO2/runtime_pins.py" "$CO2/../CO1/runtime_20261202b/loaded_runtime_pins.json" "$CO2/../CO1/runtime_20261202b/change_record.json" \
            "$CO2/../ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$CO2" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$CO2" build_fp3.py $LABEL --check
fi
dry "$CO2" run_controls_runtime.py --self-check
dry "$CO2" run_full.py $LABEL --self-check
dry "$CO2" check_prefix_identity.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-co2-build$LABEL "$CO2" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
step su2-co2-scoped$LABEL "$CO2" python3 -B run_controls_runtime.py $LABEL || rc=12
[ $rc = 0 ] && { step su2-co2-prefix$LABEL "$CO2" python3 -B check_prefix_identity.py $LABEL || rc=16; }
[ $rc = 0 ] && { step su2-co2-g5s1-$LABEL "$CO2" python3 -B run_full.py $LABEL S1 || rc=13; }
log "CHAIN DONE rc=$rc"
exit $rc
