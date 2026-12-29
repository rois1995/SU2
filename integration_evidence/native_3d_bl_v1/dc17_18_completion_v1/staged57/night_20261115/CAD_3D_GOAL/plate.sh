#!/bin/bash
set -eo pipefail
ulimit -c 0
source_dir=$(realpath "$1")
root=$(dirname "$(realpath "$0")")
mkdir -p "$root/compile-tmp"
export TMPDIR="$root/compile-tmp"
cd "$2"
date; uptime; free -h
sha256sum "$root/plate.cpp" "$source_dir/CNativeCADCoverage3D.inc"
sed '/^#include "CNativeCADCoverageCharts3D.inc"/,$d' "$source_dir/CNativeCADCoverage3D.inc" >core.inc
printf '\n} }\n' >>core.inc
g++ -std=c++17 -O2 -ffp-contract=off -I. "$root/plate.cpp" -o test_plate
sha256sum core.inc test_plate
/usr/bin/time -v ./test_plate
