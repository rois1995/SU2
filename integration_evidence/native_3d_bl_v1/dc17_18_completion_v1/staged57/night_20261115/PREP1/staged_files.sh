#!/bin/bash
# PREP1: the staged-file table for the bash scripts, read from staged_files.txt (the one table of the harness).
# Sourced by scratch_chain.sh and release_steps.sh. Defines
#   STAGED_TARGET   associative array: file name -> destination folder
#   STAGED_PATHS    the eight repository paths (destination/name), in table order
#   STAGED_COUNT    8
# A malformed table (not exactly eight unique names, a destination outside Common / UnitTests, a missing tracked
# destination is checked by the callers) makes `staged_load` return 1.
STAGED_TABLE="$(dirname "${BASH_SOURCE[0]}")/staged_files.txt"
declare -A STAGED_TARGET=()
STAGED_PATHS=()
STAGED_COUNT=8

staged_load() {
  local name dest
  STAGED_TARGET=()
  STAGED_PATHS=()
  while read -r name dest; do
    [ -z "$name" ] && continue
    case "$name" in \#*) continue ;; esac
    case "$dest" in Common/*|UnitTests/*) ;; *) echo "staged_files.txt: bad destination '$dest' for $name"; return 1 ;; esac
    [ -z "${STAGED_TARGET[$name]:-}" ] || { echo "staged_files.txt: duplicate $name"; return 1; }
    STAGED_TARGET[$name]=$dest
    STAGED_PATHS+=("$dest/$name")
  done < "$STAGED_TABLE"
  [ "${#STAGED_TARGET[@]}" = "$STAGED_COUNT" ] && [ "${#STAGED_PATHS[@]}" = "$STAGED_COUNT" ] \
    || { echo "staged_files.txt must name exactly $STAGED_COUNT files (found ${#STAGED_TARGET[@]})"; return 1; }
}
