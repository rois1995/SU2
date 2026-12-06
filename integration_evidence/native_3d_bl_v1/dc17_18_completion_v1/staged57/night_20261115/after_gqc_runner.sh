#!/bin/bash
# After the GQC probe: CS1 M2 variant R125 once on today and once on cyl (M2 driver; RMAX stopped for split/collapse churn).
set -u
N=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
log() { echo "$(date '+%F %T') $*"; }
sleep 120
while pgrep -f "after_m2_runner|gqc_chain" >/dev/null; do sleep 60; done
while systemctl --user list-units --state=active,activating --no-legend --plain 'su2-*' | grep -q .; do sleep 60; done
[ "$(sha256sum /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_cs1m2 | cut -d' ' -f1)" = "$(cut -d' ' -f1 $N/CS1/M2/m2_driver.sha256)" ] || { log "driver sha mismatch"; exit 2; }
for t in today cyl; do
  if [ $t = today ]; then s=$N/FP0/cases/B/sensor.bin; else s=$N/QC3/geo/sensor_cyl.bin; fi
  log "START m2_R125_${t}_1"
  (cd $N/PORT1 && timeout 1800 nice -n 19 python3 -B run_replay.py m2_R125_${t}_1 --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_cs1m2 --sensor $s --env SU2_NATIVE_CS1_SPOKE=R125 > $N/CS1/M2/launch_m2_R125_${t}_1.log 2>&1)
  log "END m2_R125_${t}_1 rc=$?"
  systemctl --user stop su2-port1-m2_R125_${t}_1.service 2>/dev/null
done
log "AFTER_GQC DONE"
