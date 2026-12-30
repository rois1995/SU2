#!/bin/bash
# Keep the signed stage summaries and leave the large partitions on the cluster.
set -euo pipefail
id=$1
[[ "$id" =~ ^[0-9]{6}$ && "$(cat submit.log)" = "$id" ]]
if qstat -j "$id" >/dev/null 2>&1; then exit 2; fi
if test -s receipt.list;then
  nice -n19 sha256sum --quiet -c receipt.list
  exit
fi
qacct -j "$id" >account.log
grep -qE "^jobnumber +$id" account.log
grep -E '^jobnumber |^ru_wallclock|^exit_status|^failed ' account.log
shopt -s nullglob
log=(cad_*.o"$id")
test "${#log[@]}" = 1
nice -n19 sha256sum --quiet -c pin.sha256 -c program.sha256
files=("${log[0]}" *.log *.time *.sha256 *.csv)
if test -s meshes.sha256;then
  for f in meshes.sha256 state.sha256 goal_*.sha256;do
    if test -s "$f";then nice -n19 sha256sum --quiet -c "$f";fi
  done
else
  nice -n19 sha256sum --quiet -c bases.sha256 -c driver.sha256 -c history.sha256
  for d in goal_*-?;do
    (cd "$d"
     for f in verified.sha256 partial.sha256 inputs.sha256 raw.sha256 failed.sha256;do
       if test -f "$f";then nice -n19 sha256sum --quiet -c "$f";fi
     done)
    files+=("$d"/*.log "$d"/*.kib "$d"/*.sha256 "$d"/comparison.csv "$d"/changes.csv "$d"/span.time "$d"/schedules.csv "$d"/slabs.csv "$d"/obstructions.csv "$d"/obstructions.time "$d"/historical.csv "$d"/actual.csv "$d"/forced-current.csv)
    for q in "$d"/quality-?;do
      if test -s "$q/analysis.sha256";then (cd "$q";nice -n19 sha256sum --quiet -c analysis.sha256);fi
      for f in "$q"/*.csv "$q"/analysis.*;do if ! test -L "$f";then files+=("$f");fi;done
    done
  done
fi
for f in "${files[@]}";do
  if test -f "$f";then nice -n19 sha256sum "$f";fi
done >receipt.tmp
mv receipt.tmp receipt.list
nice -n19 sha256sum --quiet -c receipt.list
du -sh .
tail -4 "${log[0]}"
date
