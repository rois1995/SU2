#!/bin/bash
# Called with the local goal, disk test kit and two new destinations.
set -euo pipefail
g=$(realpath "$1")
r=$(realpath "$2")
sha256sum --quiet -c originals.sha256
bash -n events.sge
bash -n isolate.sh
bash -n quality.sh
(cd "$g/goal_iges1";sha256sum --quiet -c checker.sha256 -c prepare.sha256)
(cd "$g/goal_crm1";sha256sum --quiet -c pin.sha256)
(cd "$r";sha256sum --quiet -c replay.sha256)
for d in "$3" "$4";do
  test ! -e "$d"
  mkdir "$d"
  cp *.py *.inc *.sge isolate.sh quality.sh template.log originals.sha256 "$d"
  cp "$g/goal_crm1/"{check.py,check_fixture.py,capcheck.py,supports.py,stars.py} "$d"
  if [[ "$d" == "$3" ]];then
    echo goal_iges1 >"$d/origin.txt"
    cp "$g/goal_iges1/"{m6_check.py,run.cfg} "$d"
    cp "$r/replay_current.py" "$d"
    grep -E '  (AileM6_with_thick_TE.igs|mesh.su2|mesh.su2.native_ref)$' "$g/goal_iges1/case.sha256" >"$d/donor.sha256"
    sed -e 's/^ADAP_SUBITER= ( 2 )$/ADAP_SUBITER= ( 1 )/' -e 's/^RESTART_SOL= NO$/RESTART_SOL= YES/' "$d/run.cfg" >"$d/disk.cfg"
    (cd "$d";sed 's/  run.cfg$/  disk.cfg/' "$r/replay-config.sha256"|sha256sum --quiet -c -
     grep '  run.cfg$' "$g/goal_iges1/case.sha256"|sha256sum --quiet -c -)
  else
    echo goal_crm1 >"$d/origin.txt"
    cp "$g/goal_crm1/run.cfg" "$d"
    cp "$g/cycles/crm-disk/"{disk.cfg,disk_check.py} "$d"
    grep -v '  run.cfg$' "$g/goal_crm1/historical.sha256" >"$d/donor.sha256"
    (cd "$d";grep -E '  (restore.py|replay_m6.py|disk.cfg|disk_check.py)$' "$g/cycles/crm-disk/disk.sha256"|sha256sum --quiet -c -)
  fi
  (cd "$d";test "$(wc -l <donor.sha256)" = 3;sha256sum --quiet -c originals.sha256
   sha256sum *.inc *.py *.cfg *.sh *.sge *.txt *.sha256 template.log >pin.sha256
   sha256sum --quiet -c pin.sha256)
  cp "$g/front/dimensions/physical.py" "$g/volume.py" dimensional.sha256 "$d/"
  (cd "$d";sha256sum --quiet -c dimensional.sha256)
done
