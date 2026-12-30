#!/bin/bash
set -euo pipefail
g=$(realpath "$1")
r=$(realpath "$2")
(cd "$r";sha256sum --quiet -c "$g/goal_build7/candidate.sha256")
for f in quality.sh physical.py volume.py stars.py regions.py wall_depth.py;do
  (cd "$g/goal_iges3";grep -E "  $f$" receipt.list|sha256sum --quiet -c -)
  cp "$g/goal_iges3/$f" .
done
(cd "$g/sector";grep '  forced.csv$' results.sha256|sha256sum --quiet -c -)
(cd "$g/opening";grep '  limit.py$' ../goal_opening1/pin.sha256|sha256sum --quiet -c -)
cp "$g/opening/limit.py" .
cut -d, -f1-4 "$g/sector/forced.csv" >reference.csv
test "$(wc -l <reference.csv)" = 603
grep '  columns.csv$' "$g/goal_integral2/results.sha256" |sed 's,  ,  ../goal_integral2/,' >history.sha256
grep '  prebl.bin$' "$g/goal_traceends2/results.sha256" |sed 's,  ,  ../goal_traceends2/,' >>history.sha256
test "$(wc -l <history.sha256)" = 2
python3 -B overlay.py "$r" "$g/goal_iges3"
bash assemble.sh "$r"
sha256sum src/Common/src/adaptation/native_local/* patch.cpp patch_test.cpp grow.cpp CNativeLocalBLRows.inc collective.cpp driver.cpp >driver.sha256
sha256sum *.py original.cpp original.sha256 certificate.inc assemble.sh fan.inc pivot.inc probe.inc rebuild.inc reference.csv history.sha256 checks.inc equilibrium.inc station.inc route.inc reinsert.inc obstacles.inc slab.inc run.inc quality.sh sections.sge package.sh driver.sha256 >pin.sha256
if test "${3:-}" == sources;then exit;fi
for k in goal_iges3 goal_crm3;do
  (cd "$g/$k"
   sha256sum --quiet -c receipt.list -c report.sha256
   (cd counts;sha256sum --quiet -c receipt.list)
   for f in inputs.sha256 results.sha256;do
     key=$(sha256sum "$f")
     grep -Fxq "$key" receipt.list
     printf "%s  ../%s/%s\n" "${key%% *}" "$k" "$f"
   done)
done >bases.sha256
test "$(wc -l <bases.sha256)" = 4
