#!/bin/bash
set -euo pipefail
sha256sum check.sh bridges.py regions.py contour.py sections.py >check.sha256
(cd "$1"; sha256sum goal_relax2/goal_{iges,crm}3-{1,2}/quality-2/analysis.sha256) |sed 's@  goal@  ../goal@' >>check.sha256
