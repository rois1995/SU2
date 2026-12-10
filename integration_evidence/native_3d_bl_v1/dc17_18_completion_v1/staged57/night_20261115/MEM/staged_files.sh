#!/bin/bash
# MEM: GB3/staged_files.sh with the count 25 (MEM1..MEM4 staged set; no new file). GB3 text:
# GB3: the staged-file table for the bash scripts, read from staged_files.txt (the one table of the harness).
# Sourced by scratch_chain.sh, make_diff.sh and release_steps.sh. Defines
#   STAGED_TARGET   associative array: file name -> destination folder (release_steps.sh)
#   STAGED_PATHS    the repository paths (destination/name) of all staged files, in table order
#   STAGED_TRACKED  the paths of the files tracked at HEAD (restore: git checkout)
#   STAGED_NEW      the paths of the files GB3 adds (restore: delete; they must not exist before the apply)
#   STAGED_COUNT    25 (MEM)
# A malformed table makes `staged_load` return 1.
STAGED_TABLE="$(dirname "${BASH_SOURCE[0]}")/staged_files.txt"
declare -A STAGED_TARGET=()
STAGED_PATHS=()
STAGED_TRACKED=()
STAGED_NEW=()
STAGED_COUNT=25

staged_load() {
  local name dest kind
  declare -A seen=()
  STAGED_TARGET=()
  STAGED_PATHS=()
  STAGED_TRACKED=()
  STAGED_NEW=()
  while read -r name dest kind; do
    [ -z "$name" ] && continue
    case "$name" in \#*) continue ;; esac
    case "$dest" in Common/*|UnitTests/*) ;; *) echo "staged_files.txt: bad destination '$dest' for $name"; return 1 ;; esac
    [ -z "${seen[$name]:-}" ] || { echo "staged_files.txt: duplicate $name"; return 1; }
    seen[$name]=1
    STAGED_TARGET[$name]=$dest
    STAGED_PATHS+=("$dest/$name")
    case "$kind" in
      tracked) STAGED_TRACKED+=("$dest/$name") ;;
      new) STAGED_NEW+=("$dest/$name") ;;
      *) echo "staged_files.txt: kind '$kind' of $name is not tracked or new"; return 1 ;;
    esac
  done < "$STAGED_TABLE"
  [ "${#STAGED_PATHS[@]}" = "$STAGED_COUNT" ] \
    || { echo "staged_files.txt must name exactly $STAGED_COUNT files (found ${#STAGED_PATHS[@]})"; return 1; }
}
