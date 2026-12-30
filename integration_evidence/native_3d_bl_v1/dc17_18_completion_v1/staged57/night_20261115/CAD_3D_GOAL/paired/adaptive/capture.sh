#!/bin/bash
# Run in the finished job directory. Keep the donor and large binary records on CFDHub.
set -euo pipefail
id=$1
[[ "$id" =~ ^[0-9]{6}$ ]]
test "$(cat submit.log)" = "$id"
if qstat -j "$id" >/dev/null 2>&1; then exit 2; fi
if test -s receipt.list;then
  nice -n19 sha256sum --quiet -c receipt.list
  exit
fi
qacct -j "$id" >account.log
grep -E "^jobnumber +$id|^ru_wallclock|^exit_status|^failed " account.log
grep -qE "^jobnumber +$id" account.log
test -s "cad_pair.o$id"
shopt -s nullglob
if test -s pin.sha256;then sha256sum --quiet -c dimensional.sha256;else (cd ..;sha256sum --quiet -c dimensional.sha256);fi
for f in pin.sha256 start.sha256 inputs.sha256 results.sha256 checks.sha256;do
  if test -s "$f";then nice -n19 sha256sum --quiet -c "$f";fi
done
files=("cad_pair.o$id" *.py *.sge *.inc *.cfg *.sh *.log *.time *.sha256 *.txt *.kib *.csv)
for d in quality-?;do
  if test -f "$d/analysis.sha256";then (cd "$d";nice -n19 sha256sum --quiet -c analysis.sha256);fi
  for f in "$d"/*.csv "$d"/analysis.*;do if ! test -L "$f";then files+=("$f");fi;done
done
nice -n19 sha256sum "${files[@]}" >receipt.tmp
mv receipt.tmp receipt.list
nice -n19 sha256sum --quiet -c receipt.list
du -sh .
tail -4 "cad_pair.o$id"
date
