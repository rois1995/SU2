#!/bin/bash
set -euo pipefail
repo=$(realpath "$1")
g=$(realpath "$2")
src="$g/front/folds/trial"
(cd "$g/goal_build11";sha256sum --quiet -c archive.sha256 -c report.sha256)
(cd "$repo";sha256sum --quiet -c "$g/goal_build11/candidate.sha256")
for case in goal_iges6 goal_crm6;do
  (cd "$g/$case";sha256sum --quiet -c receipt.list -c report.sha256)
done
cp "$src"/{candidate.py,replay.py,build.py,compare.py,move.inc,within.inc,sweep.inc,tangent.inc,disk.inc,sections.sge,capture.sh} .
cp "$g"/front/wall/{probe,rebuild,certificate}.inc "$g"/goal_iges6/{sites.inc,growth.py,stage.inc,columns.inc} .
# Both sources are products of the previous control and travel with the trial.
for f in stage.cpp collective.cpp;do
  grep -h -E "  $f$" "$g"/goal_motion11/{driver,pin}.sha256 |sha256sum --quiet -c -
done
bash -n sections.sge
bash -n capture.sh
python3 -B replay.py "$repo"
sha256sum candidate/Common/src/adaptation/native_local/* candidate/Common/include/adaptation/* candidate/UnitTests/Common/adaptation/* >candidate-files.sha256
sha256sum CNativeLocalCore3D*.inc patch.cpp collapse.cpp patch_test.cpp driver.cpp grow.cpp >driver.sha256
cat candidate-files.sha256 >> driver.sha256
cmp driver.sha256 "$src/driver.sha256"
{
  for case in goal_iges6 goal_crm6;do
    e=1
    if [[ $case == goal_iges6 ]];then e=2;fi
    awk -v folder="../$case/" -v e="$e" '$2 == "adapted_mesh_adap_00001.su2.native_ref" ||
      $2 ~ ("^height-" e "-[0-5].bin$") || $2 ~ ("^prebl-" e ".bin$") ||
      $2 ~ ("^(columns|triangles|panels|stopping)-" e ".csv$") || $2 ~ ("^(growth|stops)-" e "-[0-5].csv$") {
         print $1"  "folder $2
      }' "$g/$case/results.sha256"
  done
  awk '$2 ~ /[.]igs$/ {print $1"  ../goal_iges6/"$2}' "$g/goal_iges6/inputs.sha256"
  awk '$2 ~ /[.]stp$/ {print $1"  "$2}' "$g/goal_crm6/inputs.sha256"
  grep 'goal_build11' "$g/front/openings/trial/bases.sha256"
} >bases.sha256
test "$(wc -l <bases.sha256)" -eq 53
sha256sum build.py candidate.py replay.py compare.py capture.sh sections.sge growth.py \
  stage.cpp collective.cpp {probe,rebuild,certificate,move,within,sweep,tangent,disk,sites,stage,columns}.inc \
  driver.sha256 candidate-files.sha256 bases.sha256 >pin.sha256
sha256sum --quiet -c driver.sha256 -c pin.sha256
{ awk '{print $2}' pin.sha256; echo pin.sha256; } > upload.list
