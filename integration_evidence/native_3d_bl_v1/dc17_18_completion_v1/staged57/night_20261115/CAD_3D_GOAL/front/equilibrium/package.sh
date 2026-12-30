#!/bin/bash
set -euo pipefail
g=$(realpath "$1")
r=$(realpath "$2")
(cd "$r";sha256sum --quiet -c "$g/goal_build7/candidate.sha256")
for f in quality.sh physical.py volume.py stars.py regions.py wall_depth.py;do
  (cd "$g/goal_iges3";grep -E "  $f$" receipt.list|sha256sum --quiet -c -)
  cp "$g/goal_iges3/$f" .
done
python3 -B overlay.py "$r" "$g/goal_iges3"
sha256sum grow.cpp CNativeLocalBLRows.inc collective.cpp driver.cpp >driver.sha256
sha256sum *.py checks.inc equilibrium.inc route.inc reinsert.inc run.inc quality.sh sections.sge package.sh driver.sha256 >pin.sha256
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
