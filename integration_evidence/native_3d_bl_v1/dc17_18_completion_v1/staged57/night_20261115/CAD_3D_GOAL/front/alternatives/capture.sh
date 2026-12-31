#!/bin/bash
set -euo pipefail
id=$1
[[ "$id" =~ ^[0-9]{6}$ ]]
test "$(cat submit.log)" = "$id"
if qstat -j "$id" >/dev/null 2>&1;then exit 2;fi
if test -s receipt.list;then
  sha256sum --quiet -c receipt.list
  exit
fi
qacct -j "$id" >account.log
grep -qE "^jobnumber +$id" account.log
grep -E '^jobnumber |^failed |^exit_status |^ru_wallclock ' account.log
sha256sum --quiet -c driver.sha256 -c program.sha256 -c pin.sha256 -c bases.sha256
shopt -s nullglob
files=(account.log "cad_motion.o$id" submit.log build.log compile.log tests.log *.sha256 *-report.log)
for d in {m6,crm}{1,2}-{control,trial};do
  if ! test -d "$d";then continue;fi
  for f in "$d"/*.sha256;do (cd "$d";sha256sum --quiet -c "${f#*/}");done
  files+=("$d"/*.sha256 "$d"/*.log "$d"/*.kib "$d"/growth-*.csv "$d"/stops-*.csv "$d"/choices-*.csv "$d"/motion-*.csv)
  if test -s "$d/conflicts.csv";then files+=("$d/conflicts.csv");fi
done
sha256sum "${files[@]}" >receipt.tmp
mv receipt.tmp receipt.list
sha256sum --quiet -c receipt.list
du -sh .
date
