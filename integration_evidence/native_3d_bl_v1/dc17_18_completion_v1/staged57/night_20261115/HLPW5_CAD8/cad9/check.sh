#!/bin/bash
set -euo pipefail
ulimit -c 0
ulimit -v 19530752
sed -n '/^double CADTetRatio(/,/^}/p' CNativeLocalCore3DCADPatch.inc >ratio.inc
sed 's/full_cert/fill_check/g' ../../curve_probe.sh | timeout -k 10 150 nice -n 19 bash -s -- fill_check
dirs=../../aftplans
timeout -k 10 90 nice -n 19 ./fill_check "$dirs/vol6p" "$dirs/face6west/vol6p" "$dirs/vol7"
