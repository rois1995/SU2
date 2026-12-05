#!/usr/bin/env bash
# Submit generated ES4 manifests from the SGE login node, or run one manifest row in its allocation.
set -euo pipefail
action=${1:?use submit STUDY PHASE or run STUDY PHASE CASE MESH VARIANT LIMIT}
study=${2:?missing study directory}
phase=${3:?missing phase}

labelled=
diagpairs=
campaign_arm=
p3=
manifest="$study/jobs/es4_runs_${phase}.txt"
case "$phase" in
  P1|P2) cases=cases_es4 ;;
  diagpairs) cases=cases_es4_diagpairs; diagpairs=yes ;;
  bitwise_r1) cases=cases_es4_bitwise_r1 ;;
  bitwise_r2) cases=cases_es4_bitwise_r2 ;;
  bitwise_diag_r1) cases=cases_es4_bitwise_diag_r1 ;;
  bitwise_diag_r2) cases=cases_es4_bitwise_diag_r2 ;;
  arm_finalp3|arm_finalp3_retry) cases="cases_es4_${phase}"; campaign_arm=yes; p3=yes ;;
  *)
    if [[ $phase =~ ^bitwise_diag_[a-z0-9]+_r[12]$ ]]; then
      labelled=yes
    elif [[ $phase =~ ^diagpairs_[a-z0-9]+$ ]]; then
      labelled=yes
      diagpairs=yes
    elif [[ $phase =~ ^arm_[a-z0-9]+$ ]]; then
      campaign_arm=yes
    else
      printf '%s\n' "Unknown phase $phase" >&2; exit 1
    fi
    cases="cases_es4_${phase}"
    ;;
esac

arm_options=()
if [[ $action == submit && $# -gt 3 ]]; then
  arm_options=("${@:4}")
elif [[ $action == run && $# -gt 7 ]]; then
  arm_options=("${@:8}")
fi
if ((${#arm_options[@]})); then
  if [[ ! $campaign_arm || $p3 ]] || ((${#arm_options[@]} != 4)) ||
     [[ ${arm_options[0]} != --variant || ${arm_options[1]} != CHORD_ROW_CLOSED ||
        ${arm_options[2]} != --slots || ( ${arm_options[3]} != 1 && ${arm_options[3]} != 10 ) ]]; then
    echo "Expected --variant CHORD_ROW_CLOSED --slots 1 or 10 for a closed campaign arm" >&2
    exit 1
  fi
fi

check_arm_allocation() {
  local cfg=$1 slots=$2 reference=${3:-} closed=
  if awk -F= '
      { sub(/%.*/, "") }
      $1 ~ /^[[:space:]]*JST_ES4_VARIANT[[:space:]]*$/ &&
      $2 ~ /^[[:space:]]*CHORD_ROW_CLOSED[[:space:]]*$/ { found = 1 }
      END { exit !found }' "$cfg"; then
    closed=yes
  fi
  if { [[ $closed ]] && ((${#arm_options[@]} == 0)); } ||
     { ((${#arm_options[@]})) && [[ ( ! $closed && $reference != reference ) || $slots != "${arm_options[3]}" ]]; }; then
    echo "CHORD_ROW_CLOSED requires --variant CHORD_ROW_CLOSED --slots 1 or 10 and matching manifest slots: $cfg" >&2
    exit 1
  fi
}

ramp_helper_path() {
  local helper="$study/jobs/extract_es4.py"
  if [[ ! -f $helper ]]; then helper="$(dirname -- "$(realpath "$0")")/extract_es4.py"; fi
  realpath "$helper"
}

if [[ $action == submit ]]; then
  script=$(realpath "$0")
  mkdir -p "$study/jobs/logs"
  job_log="$study/jobs/es4_${phase}.jobs"
  sa_jobs=()
  ramp_helper=
  if [[ $p3 ]]; then
    exec 9>>"$job_log"
    flock -n 9 || { echo "P3 submission is already running: $phase" >&2; exit 1; }
    python3 "$(ramp_helper_path)" --p3-check "$study/SimplexBL_Solver/$cases" >/dev/null
  fi
  while read -r case mesh variant slots limit _ role; do
    if [[ $p3 ]]; then
      if awk -v c="$case" -v m="$mesh" -v v="$variant" '
          $1 ~ /^[0-9]+$/ && $2==c && $3==m && $4==v { found=1 } END { exit !found }
        ' "$job_log"; then
        continue
      fi
    elif [[ $campaign_arm ]]; then
      dir="$study/SimplexBL_Solver/$cases/$case/${variant}__${mesh}"
      if [[ $case == T4_naca_a10 || $case == T4_naca_a10_sst ]]; then
        ramp_helper=${ramp_helper:-$(ramp_helper_path)}
        python3 "$ramp_helper" --ramp check "$dir"
      fi
      check_arm_allocation "$dir/config.cfg" "$slots" "$role"
    fi
    hold=()
    if [[ $p3 ]]; then hold=(-h u); fi
    if [[ $phase == P2 && $case == T4_naca_a10_sst ]]; then
      ((${#sa_jobs[@]} > 0)) || { echo "SA jobs must precede SST in the manifest" >&2; exit 1; }
      hold=(-hold_jid "$(IFS=,; echo "${sa_jobs[*]}")")
    fi
    if [[ $diagpairs ]]; then
      [[ $slots == 10 ]] || { echo "Expected 10 slots for $variant" >&2; exit 1; }
      hold=(-v "ES4_DIAG_TAG=${ES4_DIAG_TAG:-90e-es4-diag}")
    fi
    if [[ $labelled ]]; then
      hold=(-v "ES4_DIAG_TAG=${ES4_DIAG_TAG:?set the labelled candidate binary tag}"
            -v "ES4_REF_TAG=${ES4_REF_TAG:-}")
    fi
    queues=aero-ags.q,aero-aggpu.q
    if ((${#arm_options[@]})); then
      queues=aero-ags.q
    elif [[ $campaign_arm ]] && ((slots <= 40)); then
      queues+=,aero-ag.q
    fi
    job=$(qsub -terse -S /bin/bash -cwd -q "$queues" -pe smp "$slots" \
      -N "es4_${case%%_*}_${mesh}" -o "$study/jobs/logs/es4_${phase}_${case}_${variant}_${mesh}.log" -j y \
      ${hold[@]+"${hold[@]}"} "$script" run "$study" "$phase" "$case" "$mesh" "$variant" "$limit" ${arm_options[@]+"${arm_options[@]}"})
    if [[ $p3 && ! $job =~ ^[0-9]+$ ]]; then
      echo "Unexpected qsub job ID: $job" >&2; exit 1
    fi
    if [[ $phase == P2 && $case == T4_naca_a10 ]]; then sa_jobs+=("$job"); fi
    printf '%s %s %s %s\n' "$job" "$case" "$mesh" "$variant" | tee -a "$job_log"
  done < "$manifest"
  exit
fi

[[ $action == run ]] || { echo "Unknown action $action" >&2; exit 1; }
case=${4:?} mesh=${5:?} variant=${6:?} limit=${7:?}
set +u
# shellcheck disable=SC1091
source "$study/jobs/env.sh"
set -u
export OMP_NUM_THREADS=1
if [[ -n ${PE_HOSTFILE:-} ]] && [[ $(awk '{print $1}' "$PE_HOSTFILE" | sort -u | wc -l) != 1 ]]; then
  echo "ES4 timing requires a single host" >&2
  exit 1
fi
hostname
base="$study/SimplexBL_Solver/$cases/$case"
names=("$variant" "${variant}_es4")
if [[ $phase == bitwise_* && ! $labelled ]]; then
  names=("b0_$variant" "b1_$variant" "b2_$variant" "b3_$variant")
fi
staged=
settle=
# 3c R6: SST campaign arms use the staged chain. The original P2 pairs keep their schedule.
if [[ ( $case == T4_naca_a10 && $phase == P2 ) ||
      ( $campaign_arm && ( $case == T4_naca_a10 || $case == T4_naca_a10_sst ) ) ]]; then
  staged=yes
  # The stage chain lives in the campaign extractor (qsub runs this script from the SGE spool directory).
  ramp_helper=$(ramp_helper_path)
fi
if [[ $diagpairs || ( $campaign_arm && ! $p3 && ( $case == T2_lam_plate || $case == T4_naca_a10 || $case == T4_naca_a10_sst ) ) ]]; then
  settle=yes
fi
manifest_row() {
  awk -v c="$case" -v m="$mesh" -v p="$variant" '
    $1==c && $2==m && $3==p { print; ++matches }
    END { if (matches != 1) exit 1 }
  ' "$manifest"
}
if [[ $diagpairs || $labelled || $campaign_arm ]]; then
  row=$(manifest_row)
  read -r _ _ _ slots expected_limit arms <<< "$row"
  if [[ $campaign_arm ]]; then
    names=("$variant")
    read -r arm_tag arm_ref <<< "$arms"
    if [[ ! $arm_tag =~ ^[A-Za-z0-9][A-Za-z0-9._-]*$ ||
          ! $slots =~ ^[1-9][0-9]*$ || ! $expected_limit =~ ^[1-9][0-9]*$ ||
          ${NSLOTS:-} != "$slots" || $limit != "$expected_limit" ]]; then
      echo "Invalid campaign arm manifest row or allocation for $variant" >&2
      exit 1
    fi
    if [[ $p3 ]]; then
      read -r _ _ mode _ <<< "$arms"
      if [[ $mode == staged ]]; then
        staged=yes
        ramp_helper=$(ramp_helper_path)
      fi
      exec 9<"$base/${variant}__${mesh}"
      flock -n 9 || { echo "P3 run is already active: $case $mesh $variant" >&2; exit 1; }
      p3_sha=$(python3 "$(ramp_helper_path)" --p3-check "$study/SimplexBL_Solver/$cases" "$case" "$mesh" "$variant")
    fi
  else
    read -r -a names <<< "$arms"
  fi
  if [[ $diagpairs ]]; then
    count=2
    if [[ $variant == P-D ]]; then count=3; fi
    if [[ $variant == P-L1 ]]; then count=4; fi
    if [[ $slots != 10 || ${NSLOTS:-} != "$slots" || $limit != "$expected_limit" ||
          ${#names[@]} != "$count" || $(printf '%s\n' "${names[@]}" | sort -u | wc -l) != "$count" ]]; then
      echo "Invalid diagnostic manifest row or allocation for $variant" >&2
      exit 1
    fi
  elif [[ $labelled ]]; then
    count=${#names[@]}
    if [[ $slots != "${phase: -1}" || ${NSLOTS:-$slots} != "$slots" || $limit != "$expected_limit" ]] ||
       ((count < 4 || count % 2)); then
      echo "Invalid bitwise manifest row or allocation for $variant" >&2
      exit 1
    fi
    for index in "${!names[@]}"; do
      [[ ${names[index]} == "b${index}_$variant" ]] || {
        echo "Invalid bitwise manifest arm: ${names[index]}" >&2; exit 1;
      }
    done
  fi
fi
if [[ $staged && $phase == P2 ]]; then
  row=$(manifest_row)
  read -r _ _ _ slots expected_limit role <<< "$row"
  if [[ ! $slots =~ ^[1-9][0-9]*$ || ! $expected_limit =~ ^[1-9][0-9]*$ ||
        ${NSLOTS:-1} != "$slots" || $limit != "$expected_limit" ]]; then
    echo "Invalid staged P2 manifest row or allocation for $variant" >&2
    exit 1
  fi
  if [[ $role == reference ]]; then names=("$variant"); fi
fi
for name in "${names[@]}"; do
  dir="$base/${name}__${mesh}"
  if [[ $diagpairs ]]; then
    [[ $name =~ ^[A-Za-z0-9_-]+$ && $name == "${variant}_"* &&
       -f $dir/settle/config.cfg && ! -e $dir/settle/run.log ]] || {
      echo "Invalid diagnostic arm or existing continuation: $name" >&2; exit 1;
    }
    tag=$(sed -n '1s/.*binary tag p1v\/\([^ ]*\).*/\1/p' "$dir/config.cfg")
    [[ $tag == "${ES4_DIAG_TAG:-90e-es4-diag}" ]] || {
      echo "Unexpected diagnostic binary tag $tag in $dir" >&2; exit 1;
    }
  fi
  if [[ $campaign_arm && ! $p3 ]]; then
    check_arm_allocation "$dir/config.cfg" "$slots" "$arm_ref"
    tag=$(sed -n '1s/.*binary tag p1v\/\([^ ]*\).*/\1/p' "$dir/config.cfg")
    [[ $tag == "$arm_tag" && ! -e $dir/DONE && ! -e $dir/ENDED ]] || {
      echo "Unexpected campaign tag or existing results: $dir" >&2; exit 1;
    }
    if [[ $settle ]]; then
      settle_tag=$(sed -n '1s/.*binary tag p1v\/\([^ ]*\).*/\1/p' "$dir/settle/config.cfg")
      [[ $settle_tag == "$arm_tag" && ! -e $dir/settle/run.log &&
         ! -e $dir/settle/DONE && ! -e $dir/settle/ENDED ]] || {
        echo "Invalid or existing campaign continuation: $dir/settle" >&2; exit 1;
      }
    fi
  fi
  [[ -f $dir/config.cfg && ! -e $dir/run.log && ! -e $dir/es4_status.csv ]] || {
    echo "Missing config or existing results in $dir" >&2
    exit 1
  }
  if [[ $staged && ! $p3 ]]; then python3 "$ramp_helper" --ramp check "$dir"; fi
done

failed=0
for name in "${names[@]}"; do
  cd "$base/${name}__${mesh}"
  tag=$(sed -n '1s/.*binary tag p1v\/\([^ ]*\).*/\1/p' config.cfg)
  allowed_diag_tag=${ES4_DIAG_TAG:-90-es4-diag}
  if [[ $campaign_arm ]]; then allowed_diag_tag=$arm_tag; fi
  if [[ $diagpairs ]]; then allowed_diag_tag=${ES4_DIAG_TAG:-90e-es4-diag}; fi
  case "$tag" in
    85-c9|89b-es4|89c-es4|"$allowed_diag_tag") ;;
    *)
      [[ $labelled && $tag && $tag == "${ES4_REF_TAG:-}" ]] || {
        echo "Unexpected binary tag $tag" >&2; exit 1;
      }
      ;;
  esac
  bin="$study/bin/$tag/bin/SU2_CFD"
  [[ -x $bin ]] || { echo "Missing binary $bin" >&2; exit 1; }
  if [[ $p3 ]]; then sha=$p3_sha; else sha=$(sha256sum "$bin"); fi
  ranks=${NSLOTS:-1}
  if [[ $phase == bitwise_*r1 ]]; then ranks=1; fi
  if [[ $phase == bitwise_*r2 ]]; then ranks=2; fi
  if [[ $staged ]]; then
    if ! python3 "$ramp_helper" --ramp run "$PWD" "$bin" "$limit" "$name" "$tag" "$ranks" "${JOB_ID:-manual}" "${sha%% *}"; then
      failed=1
    fi
    continue
  fi
  start=$(date +%s.%N)
  rc=0
  if [[ $p3 ]]; then
    LC_ALL=C timeout --verbose --kill-after=5 "$limit" mpirun -n "$ranks" --bind-to none "$bin" config.cfg > run.log 2>&1 || rc=$?
  else
    timeout "$limit" mpirun -n "$ranks" --bind-to none "$bin" config.cfg > run.log 2>&1 || rc=$?
  fi
  finish=$(date +%s.%N)
  seconds=$(awk -v a="$start" -v b="$finish" 'BEGIN {printf "%.3f", b-a}')
  printf 'variant,tag,rc,seconds,ranks,job,binary_sha256\n%s,%s,%s,%s,%s,%s,%s\n' \
    "$name" "$tag" "$rc" "$seconds" "$ranks" "${JOB_ID:-manual}" "${sha%% *}" > es4_status.csv
  if ((rc == 0)); then touch DONE; else touch ENDED; failed=1; fi
done
if [[ $staged ]]; then
  for name in "${names[@]}"; do
    dir="$base/${name}__${mesh}"
    [[ -f $dir/DONE ]] || continue
    tag=$(sed -n '1s/.*binary tag p1v\/\([^ ]*\).*/\1/p' "$dir/config.cfg")
    if ! python3 "$ramp_helper" --ramp settle "$dir" "$study/bin/$tag/bin/SU2_CFD" "$ranks"; then failed=1; fi
  done
elif [[ $settle ]]; then
  # Continue only after every timed arm has run, keeping continuation work out of the timings.
  for name in "${names[@]}"; do
    dir="$base/${name}__${mesh}"
    [[ -f $dir/DONE ]] || continue
    cd "$dir/settle"
    if timeout "$limit" mpirun -n "$ranks" --bind-to none "$bin" config.cfg > run.log 2>&1; then
      touch DONE
    else
      touch ENDED
      failed=1
    fi
  done
fi
exit "$failed"
