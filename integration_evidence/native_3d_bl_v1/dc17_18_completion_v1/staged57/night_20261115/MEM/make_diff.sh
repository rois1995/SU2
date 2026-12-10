#!/bin/bash
# MEM: GB3/make_diff.sh unchanged except this line (25 tracked staged files of MEM1..MEM4, no new file). GB3 text:
# GB3: writes production.diff (the staged files against HEAD; new files against /dev/null) as a unified diff with
# a/ b/ labels (git apply -p1 applies it to a clean tree at the build-701 source). Read-only for the tree.
# Usage: make_diff.sh [output]   (default: production.diff in this folder)
set -eu
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO=$(cd "$HERE/../../../../../.." && pwd)
OUT=${1:-$HERE/production.diff}
. "$HERE/staged_files.sh"
staged_load
TMP=$(mktemp)
trap 'rm -f "$TMP"' EXIT
: > "$OUT"
for path in "${STAGED_TRACKED[@]}"; do
  git -C "$REPO" show "HEAD:$path" > "$TMP"
  diff -u --label "a/$path" --label "b/$path" "$TMP" "$HERE/staged_code/$(basename "$path")" >> "$OUT" || true
done
for path in "${STAGED_NEW[@]}"; do
  diff -u --label /dev/null --label "b/$path" /dev/null "$HERE/staged_code/$(basename "$path")" >> "$OUT" || true
done
echo "production.diff: $(grep -c '^+' "$OUT") added, $(grep -c '^-' "$OUT") removed lines (with headers), sha256 $(sha256sum < "$OUT" | cut -c1-16)"
