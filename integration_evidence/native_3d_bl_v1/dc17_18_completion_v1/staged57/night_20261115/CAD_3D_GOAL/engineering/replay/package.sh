#!/bin/bash
set -euo pipefail
test -s "$1/goal_crm2/account.log"
sha256sum --quiet -c driver.sha256
for folder in goal_iges2 goal_crm1 goal_crm2;do
  for list in inputs.sha256 results.sha256;do
    row=$(cd "$1/$folder";sha256sum "$list")
    grep -Fxq "$row" "$1/$folder/receipt.list"
    printf "%s  ../%s/%s\n" "${row%% *}" "$folder" "$list"
  done
done > bases.sha256
sha256sum *.py *.inc *.sge package.sh driver.sha256 bases.sha256 >pin.sha256
