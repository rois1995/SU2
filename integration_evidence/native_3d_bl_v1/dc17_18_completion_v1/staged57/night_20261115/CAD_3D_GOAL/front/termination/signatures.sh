#!/bin/bash
set -euo pipefail
sha256sum check.sh bridges.py regions.py stars.py foot.py paired.py >check.sha256
(
  cd ../..
  sha256sum goal_relax2/goal_{iges,crm}3-{1,2}/quality-2/analysis.sha256 goal_{iges,crm}3/run.cfg
  for event in goal_iges3-2 goal_crm3-1;do
    sha256sum "goal_relax2/$event/inputs.sha256" "goal_wall5/$event/raw.sha256" "goal_wall5/$event/quality-2/analysis.sha256"
  done
) |sed 's@  goal@  ../goal@' >>check.sha256
