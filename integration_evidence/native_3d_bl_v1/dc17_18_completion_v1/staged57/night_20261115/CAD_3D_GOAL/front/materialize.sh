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
cp "$g"/front/bridge.sge .
sha256sum --quiet -c "$g"/goal_capvol2/pin.sha256
mkdir projection
cp "$g"/front/projection/* join/base.inc projection/
cp private/CNativeLocalBLStars.inc projection/original.inc
(cd projection;sha256sum --quiet -c pin.sha256;python3 -B prepare.py "$repo";sha256sum -c source.sha256)
mkdir adaptive
cp private/*.inc private/*.py private/package.sh adaptive/
cp projection/CNativeLocalBLStars.inc adaptive/
cp "$g"/front/adaptive/* adaptive/
(cd adaptive; python3 -B observe.py "$repo" "$prior";sha256sum -c driver.sha256;bash package.sh "$g";cmp pin.sha256 "$g"/front/adaptive/pin.sha256)
mkdir damping
cp projection/{*.inc,*.py,project.cpp,bases.sha256} damping/
cp "$g"/goal_clear2/conflict-117869.npz damping/input.npz
cp "$g"/front/damping/* damping/
(cd damping;sha256sum --quiet -c pin.sha256;python3 -B prepare.py "$repo";sha256sum -c source.sha256)
mkdir driver
cp adaptive/{*.inc,*.py,package.sh,sections.sge} driver/
cp damping/CNativeLocalBLStars.inc "$g"/front/driver/* driver/
(cd driver;python3 -B observe.py "$repo" "$prior";sha256sum -c driver.sha256;bash package.sh "$g";cmp pin.sha256 "$g"/front/driver/pin.sha256)
mkdir guard
cp damping/{*.inc,*.py,clear.sge,project.cpp,bases.sha256,input.npz} guard/
cp "$g"/front/guard/{coupled.py,guard.inc,pin.sha256,source.sha256} guard/
(cd guard;patch --batch -s -p0 < "$g"/front/guard/changes.patch;sha256sum --quiet -c pin.sha256;python3 -B prepare.py "$repo";sha256sum -c source.sha256)
mkdir guardstage
cp driver/{*.inc,*.py,sections.sge,package.sh} guardstage/
cp "$g"/front/guardstage/* guardstage/
(cd guardstage;python3 -B attach.py ../guard;python3 -B observe.py "$repo" "$prior";sha256sum -c driver.sha256;bash package.sh "$g";cmp pin.sha256 "$g"/front/guardstage/pin.sha256)
merge="$g/front/compress"
(cd "$merge";sha256sum --quiet -c trial.sha256 -c checked.sha256)
bash "$merge/add.sh" replay baseaudit "$repo" "$prior" "$g"
cmp baseaudit/pin.sha256 "$merge/baseaudit.sha256"
bash "$merge/add.sh" guardstage fanaudit "$repo" "$prior" "$g"
cmp fanaudit/pin.sha256 "$merge/fanaudit.sha256"
mkdir fancheck
cp fanaudit/{*.inc,*.py,sections.sge,package.sh} "$g"/front/incidence/* fancheck/
(cd fancheck; python3 -B verify.py; python3 -B observe.py "$repo" "$prior"; sha256sum -c driver.sha256; bash package.sh "$g"; cmp pin.sha256 "$g"/front/incidence/pin.sha256)
bash "$g"/front/dimensions/add.sh "$g"
for variant in baseaudit fancheck; do
  cmp "$variant-physical/pin.sha256" "$g/front/dimensions/$variant.sha256"
done
mkdir fanmerge
cp fancheck-physical/{*.py,*.inc,sections.sge,package.sh} "$g"/front/terminal/{*.inc,driver.sha256} fanmerge/
(cd fanmerge
 patch --batch -s -p0 < "$g"/front/terminal/integration.patch
 python3 -B observe.py "$repo" "$prior"
 bash package.sh "$g"
 sha256sum --quiet -c driver.sha256 -c pin.sha256
 cmp pin.sha256 "$g/front/terminal/pin.sha256")
mkdir joint-step
cp fanmerge/{*.py,*.inc,sections.sge,package.sh} "$g"/front/advance/{*.inc,move.py,driver.sha256} "$g"/front/smooth/wall.inc joint-step/
(cd joint-step
 patch --batch -s -p0 < "$g"/front/advance/integration.patch
 python3 -B observe.py "$repo" "$prior"
 bash package.sh "$g"
 sha256sum --quiet -c driver.sha256 -c pin.sha256
 cmp pin.sha256 "$g/front/advance/pin.sha256")
mkdir graded
cp joint-step/{*.py,*.inc,sections.sge,package.sh} "$g"/front/support/{check_support.inc,driver.sha256} graded/
(cd graded
 patch --batch -s -p0 < "$g"/front/support/integration.patch
 python3 -B observe.py "$repo" "$prior"
 bash package.sh "$g"
 sha256sum --quiet -c driver.sha256 -c pin.sha256
 cmp pin.sha256 "$g/front/support/pin.sha256")
mkdir sweep
cp graded/{*.py,*.inc,sections.sge,package.sh} "$g"/front/volume/{CNativeLocalBLVolume.inc,check_volume.inc,retiling.py,driver.sha256} sweep/
(cd sweep
 patch --batch -s -p0 < "$g"/front/volume/integration.patch
 python3 -B observe.py "$repo" "$prior"
 bash package.sh "$g"
 sha256sum --quiet -c driver.sha256 -c pin.sha256
 cmp pin.sha256 "$g/front/volume/pin.sha256")
