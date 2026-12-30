#!/bin/bash
# Keep the six signed source partitions read-only. Work in a separate directory.
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
d=$1
case "$d" in goal_sections[0-9]|goal_fans[0-9]) ;; *) exit 64 ;; esac
n=$2
case "$n" in goal_iges2-[12]|goal_crm[12]-[12]) ;; *) exit 64 ;; esac
date;uptime;free -h|head -2;df -h .|tail -1
sha256sum --quiet -c program.sha256 -c parents.sha256
original="${n%-*}"
parent="../$original"
src="../$d/$n"
test -s "$src/verified.sha256"
sha256sum "$src/verified.sha256"
(cd "$src";sha256sum --quiet -c verified.sha256)
mkdir -p "$original" "checkpoints/$d" "$d/$n"
link() {
  local name=$1 dir=$2 file
  file="$dir/${name##*/}"
  if [[ -L $file ]]; then test "$file" -ef "$name";else ln -s "$(realpath "$name")" "$file";fi
}
for f in "$parent"/{receipt.list,results.sha256,growth-*.csv,stops-*.csv,columns-*.csv}; do
  if [[ -s $f ]];then link "$f" "$original";fi
done
link "$src" "checkpoints/$d"
for f in "$src"/{verified.sha256,raw.sha256,inputs.sha256,ends-*.bin,*.csv};do link "$f" "$d/$n";done
run_check() {
  local prefix=$1 script=$2
  shift 2
  prefix="$d/$n/$prefix"
  if [[ -s $prefix.sha256 ]];then sha256sum --quiet -c "$prefix.sha256";return;fi
  /usr/bin/time -v timeout -k 2 43 python3 -Bu "$script" "$@" "$d/$n" >"$prefix.log" 2>"$prefix.time" || {
    head -16 "$prefix.time";exit 1;
  }
  tail -2 "$prefix.log"
  local result=("$prefix.log" "$prefix.time")
  case "${prefix##*/}" in
    states) test ! -f "$d/$n/field_changes.csv" || result+=("$d/$n/field_changes.csv") ;;
    merge) test ! -f "$d/$n/mergers.csv" || result+=("$d/$n/mergers.csv") ;;
    *) test ! -f "$prefix.csv" || result+=("$prefix.csv") ;;
  esac
  sha256sum "${result[@]}" >"$prefix.sha256"
}
if [[ "$d/$n" != goal_sections1/goal_crm2-1 ]];then
  run_check states engineering/states.py
  run_check merge front/compress/audit.py .
  run_check line front/compress/line.py .
  run_check rings engineering/rings.py
fi
run_check compatible front/compress/compatible.py .
sha256sum --quiet -c program.sha256 -c parents.sha256
date
