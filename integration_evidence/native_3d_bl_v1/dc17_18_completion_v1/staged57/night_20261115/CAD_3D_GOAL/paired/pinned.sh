#!/bin/bash
# Keep all 111 historical G1 inputs while linking to the new libraries and headers.
set -euo pipefail
candidate=$(realpath "$1")
previous=$(realpath "$2")
fixture=UnitTests/Common/adaptation/CNativeGeometryBackend3D_tests.cpp
test ! -e pinned
mkdir pinned
ln -s "$candidate/Common" pinned/Common
while read -r hash file;do
  [[ $file == UnitTests/* && $file != *..* ]]
  mkdir -p "pinned/$(dirname "$file")"
  if [[ "$file" == "$fixture" ]];then
    cp "$previous/$file" "pinned/$file"
  else
    ln -s "$candidate/$file" "pinned/$file"
  fi
done <g1-tests.sha256
(cd pinned;sha256sum --quiet -c ../g1-tests.sha256)
