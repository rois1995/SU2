#!/bin/bash
# ZR2 gate chain (ZR2_PLAN.md rev 3, section 4):
#   build 693 (4.1) -> config fixtures and rejection (4.2) -> scoped standing set (4.3, 4.4) -> G5 S1 -> G5 S2 (4.5,
#   writes accepted_reference.json) -> CL10 launch, finish and cap checks (4.6).
# Stops at the first failure, except CL10, which always runs once the build passed. Resumable: every step reuses its
# sealed receipt (the build is verified instead of rebuilt; a finished CL10 run is only finished again).
# One owned heavy job at a time: before each step the chain waits until no su2-zr1-*, su2-zr2-* or su2-cl* user unit
# is active (it never stops one), and each step is a systemd user unit (nice 19) awaited before the next.
# Start it OUTSIDE those unit names (run_cl10.py refuses while an su2-zr1-*/su2-zr2-* unit is active), for example
#   cd <night>/ZR2 && nohup ./gate_chain.sh >> gate_chain.log 2>&1 &
# Exit: 0 all passed; 2 preflight; 3 ZR2/build_fp3.py or ZR1/run_controls_runtime_g3.py not committed; 4 started inside a gated unit;
#       10 build; 11 gate 4.2; 12 scoped set; 13 G5 S1; 14 G5 S2; 15 CL10 (launch, finish or cap checks).
set -u
cd "$(dirname "$0")" || exit 2
ZR2=$PWD
CL10=$(cd ../CL10 && pwd) || exit 2
REPO=$(git rev-parse --show-toplevel) || exit 2
LABEL=693
GATED=('su2-zr1-*' 'su2-zr2-*' 'su2-cl*')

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
  su2-zr1-*|su2-zr2-*|su2-cl*) log "REFUSED: the chain runs inside the gated unit $own_unit"; exit 4 ;;
esac

log "PREFLIGHT (unit ${own_unit:-none})"
# run_cl10.py authenticates the ZR2 build module as committed; run_controls_runtime.py loads ZR1's G3 rebinding only
# when it is committed (and equal to its pinned digest).
for need in "$ZR2/build_fp3.py" "$ZR2/../ZR1/run_controls_runtime_g3.py"; do
  if ! git -C "$REPO" ls-files --error-unmatch "$need" >/dev/null 2>&1 || ! git -C "$REPO" diff --quiet HEAD -- "$need"; then
    log "REFUSED: $need must be committed at HEAD"
    exit 3
  fi
done
wait_units
if [ -f "build$LABEL/build_status.json" ]; then
  dry "$ZR2" -c "import build_fp3; build_fp3.verify_build($LABEL); print('build$LABEL receipt verified (resume)')"
else
  dry "$ZR2" build_fp3.py $LABEL --check
fi
dry "$ZR2" run_controls_runtime.py --self-check
dry "$ZR2" run_full.py $LABEL --self-check
dry "$ZR2" run_config_reject.py --self-check
dry "$CL10" run_cl10.py self-check
dry "$CL10" finish_cl10.py --self-check
dry "$CL10" cap_checks.py --self-check

if [ -f "build$LABEL/build_status.json" ]; then
  log "build$LABEL already terminal and verified; not rebuilt"
else
  step su2-zr2-build$LABEL "$ZR2" python3 -B build_fp3.py $LABEL || { log "STOP: build failed"; log "CHAIN DONE rc=10"; exit 10; }
fi

rc=0
step su2-zr2-config$LABEL "$ZR2" python3 -B run_config_reject.py $LABEL || rc=11
[ $rc = 0 ] && { step su2-zr2-scoped$LABEL "$ZR2" python3 -B run_controls_runtime.py $LABEL || rc=12; }
[ $rc = 0 ] && { step su2-zr2-g5s1-$LABEL "$ZR2" python3 -B run_full.py $LABEL S1 || rc=13; }
[ $rc = 0 ] && { step su2-zr2-g5s2-$LABEL "$ZR2" python3 -B run_full.py $LABEL S2 || rc=14; }
[ $rc = 0 ] || log "STOP before CL10 gates: rc=$rc (CL10 still runs: the build passed)"

cl10=0
if [ -f "$CL10/run/terminal.json" ]; then
  log "CL10 run already terminal; finish only"
else
  step su2-cl10-zr2 "$CL10" python3 -B run_cl10.py launch || cl10=15
fi
(cd "$CL10" && nice -n 19 python3 -B finish_cl10.py > finish_cl10.log 2>&1); f=$?
log "finish_cl10 rc=$f: $(tail -1 "$CL10/finish_cl10.log")"
(cd "$CL10" && nice -n 19 python3 -B cap_checks.py run --zr1 > cap_checks_zr2.log 2>&1); c=$?
log "cap_checks rc=$c"
[ $f = 0 ] && [ $c = 0 ] || cl10=15
[ $rc = 0 ] && rc=$cl10
log "CHAIN DONE rc=$rc"
exit $rc
