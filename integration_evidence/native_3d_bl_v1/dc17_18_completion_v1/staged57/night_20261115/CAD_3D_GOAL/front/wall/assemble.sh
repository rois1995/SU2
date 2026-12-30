#!/bin/bash
set -euo pipefail
repo=$(realpath "$1")
p=Common/src/adaptation/native_local
test -e "$repo/$p/CNativeLocalCore3DPatch.cpp"
for f in $(awk '{print $2}' original.sha256);do
  mkdir -p "$(dirname "$f")"
  cp "$repo/${f#src/}" "$f"
done
sha256sum --quiet -c original.sha256
python3 -B candidate.py
python3 -B connect.py "$repo"
