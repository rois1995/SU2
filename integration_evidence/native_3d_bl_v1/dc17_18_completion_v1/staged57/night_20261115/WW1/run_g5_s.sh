#!/bin/bash
# Run G5 S1, G5 S2, and isolated event-2 disk restart on WW1 production SU2_CFD (max 6 cores, nice 19, MemoryMax=19G).
set -euo pipefail
REPO=/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated
NIGHT=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115
N=$NIGHT/WW1
SRC_S1=$NIGHT/MEM/G5/build702/S1/trial1/full702_run1
SRC_RST=$NIGHT/MEM/G5/build702/S1/trial1/disk_restart_full702_run1_event2
INP=$REPO/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/m6_inputs/euler_original_force_seed_v1
SU2=$REPO/integration_evidence/build-integrated-v3-p5-20261114/SU2_CFD/src/SU2_CFD
TMP=$REPO/integration_evidence/build-integrated-v2/compile-tmp

. "$NIGHT/SURF1A/launch_guard.sh"
guard_refuse_inside_unit
guard_lock

run_s() {
  local tag=$1
  local dir="$N/G5/$tag"
  if [ -f "$dir/.done" ]; then
    echo "$(date '+%T') SKIP existing $tag"
    return 0
  fi
  rm -rf "$dir"
  mkdir -p "$dir"
  ln -s "$INP/m6.su2" "$dir/m6.su2"
  ln -s "$INP/m6.su2.native_ref" "$dir/m6.su2.native_ref"
  ln -s "$INP/baseline_euler_seed.dat" "$dir/baseline_euler_seed.dat"
  cp "$SRC_S1/run.cfg" "$dir/run.cfg"
  guard_wait_units
  echo "$(date '+%T') START G5 $tag load=$(cut -d' ' -f1-3 /proc/loadavg)"
  systemd-run --user --wait --collect --unit="su2-ww1-g5-$tag" --working-directory="$dir" \
    -p MemoryMax=19G -p MemorySwapMax=0 \
    --setenv=OMP_NUM_THREADS=1 --setenv=OPENBLAS_NUM_THREADS=1 --setenv=MKL_NUM_THREADS=1 \
    --setenv=OMPI_MCA_osc=pt2pt --setenv=TMPDIR="$TMP" \
    --setenv=SU2_NATIVE_GEOMETRY_WORK_TRACE=0 \
    nice -n 19 /usr/bin/time -v -o "$dir/time.txt" timeout 11400 \
    mpirun --bind-to none --timestamp-output -n 6 \
      -x OMP_NUM_THREADS -x OPENBLAS_NUM_THREADS -x MKL_NUM_THREADS -x OMPI_MCA_osc -x TMPDIR -x SU2_NATIVE_GEOMETRY_WORK_TRACE \
      --output-filename "$dir/rank_output" "$SU2" "$dir/run.cfg" > "$dir/launch.log" 2>&1
  touch "$dir/.done"
  echo "$(date '+%T') END G5 $tag load=$(cut -d' ' -f1-3 /proc/loadavg)"
}

run_restart() {
  local s1="$N/G5/S1"
  local dir="$N/G5/S1_restart"
  if [ -f "$dir/.done" ]; then
    echo "$(date '+%T') SKIP existing S1_restart"
    return 0
  fi
  rm -rf "$dir"
  mkdir -p "$dir"
  cp "$s1/adapted_mesh_adap_00002.su2" "$dir/accepted508.su2"
  cp "$s1/adapted_mesh_adap_00002.su2.native_ref" "$dir/accepted508.su2.native_ref"
  cp "$s1/restart_flow_adap_00002.dat" "$dir/accepted508_input.dat"
  cp "$SRC_RST/run.cfg" "$dir/run.cfg"
  guard_wait_units
  echo "$(date '+%T') START G5 S1_restart load=$(cut -d' ' -f1-3 /proc/loadavg)"
  systemd-run --user --wait --collect --unit="su2-ww1-g5-S1rst" --working-directory="$dir" \
    -p MemoryMax=19G -p MemorySwapMax=0 \
    --setenv=OMP_NUM_THREADS=1 --setenv=OPENBLAS_NUM_THREADS=1 --setenv=MKL_NUM_THREADS=1 \
    --setenv=OMPI_MCA_osc=pt2pt --setenv=TMPDIR="$TMP" \
    --setenv=SU2_NATIVE_GEOMETRY_WORK_TRACE=0 \
    nice -n 19 /usr/bin/time -v -o "$dir/time.txt" timeout 3600 \
    mpirun --bind-to none --timestamp-output -n 6 \
      -x OMP_NUM_THREADS -x OPENBLAS_NUM_THREADS -x MKL_NUM_THREADS -x OMPI_MCA_osc -x TMPDIR -x SU2_NATIVE_GEOMETRY_WORK_TRACE \
      --output-filename "$dir/rank_output" "$SU2" "$dir/run.cfg" > "$dir/launch.log" 2>&1
  touch "$dir/.done"
  echo "$(date '+%T') END G5 S1_restart load=$(cut -d' ' -f1-3 /proc/loadavg)"
}

run_s S1
run_restart
run_s S2
python3 -B "$N/verify_g5_s.py" | tee "$N/G5/verify_summary.txt"
