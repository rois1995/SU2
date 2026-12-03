#!/bin/bash
cd /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/QC2
for v in 3 4; do
  python3 -B run_replay.py M$v --no-perf --driver /media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_qc2move --env SU2_NATIVE_QC2_MOVE=$v > launch_M$v.log 2>&1
  echo "M$v $(cat run_M$v/construction_result.json) $(sha256sum run_M$v/frozen_geometry_accepted.su2 | cut -c1-12) free=$(df -h /media/rausa/4TB | tail -1 | awk '{print $4}')"
done
