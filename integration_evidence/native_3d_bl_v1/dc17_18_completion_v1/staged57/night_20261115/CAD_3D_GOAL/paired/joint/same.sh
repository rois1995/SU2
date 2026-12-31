#!/bin/bash
# Prepare a new continuous pair in a sibling of the signed original.
set -euo pipefail
source_dir=$1
case "$source_dir" in
  goal_iges6|goal_crm6) target=${source_dir%6}7; build=goal_build11 ;;
  goal_iges7|goal_crm7) target=${source_dir%7}8; build=goal_build12 ;;
  *) exit 2 ;;
esac
test ! -e "$target"
test ! -L "$target"
(
  cd "$source_dir"
  test -s account.log
  grep -Fxq 'CFD_RC=0' "cad_pair.o$(cat submit.log)"
  grep -Fq 'Exit Success (SU2_CFD)' run.log
  sha256sum --quiet -c receipt.list -c inputs.sha256 -c pin.sha256 -c results.sha256
)
mkdir "$target"
cd "$target"
src=../$source_dir
cp "$src/inputs.sha256" .
while read -r hash file; do
  [[ "$hash" =~ ^[0-9a-f]{64}$ ]]
  if [[ "$file" = /* || "$file" = ../"$build"/*.sha256 ]]; then continue; fi
  [[ "$file" =~ ^[A-Za-z0-9][A-Za-z0-9_.-]*$ ]]
  test ! -e "$file"
  cp "$src/$file" .
done < <(cat "$src/inputs.sha256" "$src/pin.sha256")
sha256sum --quiet -c inputs.sha256 -c pin.sha256
test -x observe_cfd
test ! -e start.sha256
test ! -e run.log
cmp inputs.sha256 "$src/inputs.sha256"
