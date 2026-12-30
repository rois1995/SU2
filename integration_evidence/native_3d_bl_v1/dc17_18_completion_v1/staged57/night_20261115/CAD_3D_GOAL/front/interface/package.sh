#!/bin/bash
set -euo pipefail
g=$(realpath "$1")
cmp "$g/../HLPW5_CAD8/cad9/build_h8.py" build_h8.py
cmp "$g/goal_crm1/stars.py" stars.py
cmp "$g/volume.py" volume.py
cmp "$g/front/interface/interface.py" interface.py
bash -n try.sh
bash -n outer.sge
(cd "$g";sha256sum --quiet -c goal_fans1/checked.sha256;cd goal_fans1;sha256sum --quiet -c receipt.list)
(cd "$g";sha256sum goal_build6/{runtime,candidate,checks}.sha256)|sed 's@  @  ../@' >inputs.sha256
awk '$2~/\/verified.sha256$/{print $1"  ../goal_fans1/" $2}' "$g/goal_fans1/receipt.list" >bases.sha256
test "$(wc -l <bases.sha256)" = 3
sha256sum *.py *.inc *.sh *.sge inputs.sha256 bases.sha256 >pin.sha256
sha256sum --quiet -c pin.sha256
