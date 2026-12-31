#!/bin/bash
set -euo pipefail
repo=$(realpath "$1")
g=$(realpath "$2")
src="$g/front/alternatives"
pilot="$g/goal_motion13"
(cd "$g/goal_build11";sha256sum --quiet -c archive.sha256 -c report.sha256)
(cd "$repo";sha256sum --quiet -c "$g/goal_build11/candidate.sha256")
(cd "$pilot";sha256sum --quiet -c receipt.list)
cp "$src"/{choice.patch,choices.inc,compare.inc,make.py,verify.py,build.py,sections.sge,capture.sh} .
cp "$g"/front/{withdrawal/trial/choices.cpp,folds/trial/compare.py} .
cp "$src"/../folds/partition/{partition.py,border.inc} .
cp "$src"/../folds/trial/{candidate.py,disk.inc,move.inc,within.inc,sweep.inc,tangent.inc} .
python3 -B partition.py
python3 -B candidate.py "$repo"
sha256sum candidate/Common/src/adaptation/native_local/* candidate/Common/include/adaptation/* candidate/UnitTests/Common/adaptation/* >candidate-files.sha256
cmp candidate-files.sha256 "$src/../folds/partition/candidate-files.sha256"
bash -n sections.sge
bash -n capture.sh
python3 -B make.py "$repo" ../fold11/grow.cpp
sha256sum coupled.cpp check.cpp proposed.inc CNativeLocalBLVolume.inc constraints.inc CNativeLocalCore3D*.inc patch.cpp patch_test.cpp >driver.sha256
cmp driver.sha256 "$src/driver.sha256"
test -s input.list
test "$(sort -u input.list|wc -l)" = "$(wc -l <input.list)"
grep -E 'height-|native_ref|\.(stp|igs)$|goal_build11|/goal_crm6/prebl-[12].bin' "$pilot/bases.sha256" >bases.sha256
(
 cd "$pilot"
 test "$(cat submit.log)" = 690452
 awk '$2=="grow.cpp"||$2=="driver.cpp"||$2=="patch.cpp"||$2=="collapse.cpp"' driver.sha256
 awk '$2=="collective.cpp"' pin.sha256
 sha256sum program.sha256 receipt.list
 cat objects.sha256
 while read -r d;do
   [[ "$d" =~ ^(m61-trial|crm1-control|crm1-trial|crm2-trial)$ ]]
   sha256sum "$d/done.sha256"
   awk -v d="$d/" '$2 ~ /^(columns.csv|result.bin|stopping-1.csv|triangles.csv|panels.csv|growth-1-[0-5].csv|run.log|peak-[0-5].kib|stops-1-[0-5].csv)$/ {print $1"  "d $2}' "$d/done.sha256"
 done < "$OLDPWD/input.list"
) |awk '{print $1"  ../goal_motion13/"$2}' >>bases.sha256
grep -q '  ../goal_motion13/m61-trial/result.bin$' bases.sha256
sha256sum candidate-files.sha256 CNativeLocalCore3D*.inc patch.cpp patch_test.cpp compare.py choices.cpp choice.patch choices.inc compare.inc make.py verify.py build.py sections.sge capture.sh input.list bases.sha256 driver.sha256 >pin.sha256
sha256sum --quiet -c driver.sha256 -c pin.sha256
{ awk '{print $2}' pin.sha256; echo pin.sha256; } > upload.list
