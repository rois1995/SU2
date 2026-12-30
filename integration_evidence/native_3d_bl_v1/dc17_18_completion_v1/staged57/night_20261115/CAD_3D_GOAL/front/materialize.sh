#!/bin/bash
# Reconstruct the two private checks and both versions of the stage driver.
set -euo pipefail
g=$(realpath "$(dirname "$0")/..")
repo=$(git -C "$g" rev-parse --show-toplevel)
test -s "$2"
prior=$(realpath "$2")
mkdir "$1"
cd "$1"
mkdir offset join replay private
cp "$g"/{columns.py,volume.py,goal_crm1/stars.py,goal_opening1/hlp/forced-initial.csv} offset/
cp "$g"/fan/{fan.py,inputs.sha256,trial.sha256} "$g"/sector/{programme.sha256,transport.py} offset/
cp "$g"/untangle/{mesh.py,solve.py,trial-motion.sha256} "$g"/stations/{quality.py,step.cpp,trial.sh,phase.sha256} offset/
cp "$g"/offset/{offset.py,audit.py,offset.sh,design.sha256} offset/
(cd offset; sha256sum --quiet -c design.sha256 -c phase.sha256 -c trial.sha256 -c programme.sha256 -c trial-motion.sha256)
cp offset/{columns.py,fan.py,mesh.py,solve.py,stars.py,transport.py,volume.py} join/
cp "$g"/join/{compare.py,link.py,CNativeLocalBLFront.inc,base.inc,fixture.cpp,link.sh,design.sha256,outer.sha256} join/
(cd join; sha256sum --quiet -c design.sha256)
cp "$g"/engineering/replay/{*.py,*.inc,*.sge,package.sh,driver.sha256} replay/
cp replay/* private/
cp "$g"/front/private/* join/CNativeLocalBLFront.inc private/
(cd replay; python3 -B assemble.py "$repo/Common/src/adaptation/native_local" "$prior";sha256sum -c driver.sha256)
(cd private; python3 -B observe.py "$repo" "$prior";sha256sum -c driver.sha256)
