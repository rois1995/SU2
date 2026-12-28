#!/bin/bash
# From the private HLPW5 study directory containing aftplans, before queue submission.
set -euo pipefail
ulimit -c 0
ulimit -v $((19073*1024))
set -o noclobber
export WP=$PWD
export CASE=$(dirname "$WP")
export PYTHONPATH="$WP:$WP/aftplans"
export CPLUS_INCLUDE_PATH="$STUDY/src/Common/src/adaptation"
sed -n '2,8p' bidir.sha256 | sha256sum --quiet -c -
cd aftplans
sha256sum --quiet -c neighbors-bounded.sha256
sed -n '5,10p' replay.sha256 | sha256sum --quiet -c -
sed -n '2,7p' params.sha256 | sha256sum --quiet -c -
mkdir paired
cd paired
sha256sum ../rim_{inward.py,contact.cpp,global.sh} ../vol{6p,7}/{proposals.dat,trial.log} \
  ../rim_verify.py ../../stars.py "$STUDY/src/Common/src/adaptation/"{CNativePredicates3D,CNativeCADReference3D}.cpp \
  "$STUDY/build/Common/src/libSU2Common.a" >checks.sha256
python3 -u -B ../rim_inward.py
# Reuse compilation flags and libraries from the prior full surface audit.
cp ../rim_contact.cpp trim_probe.cpp
bash ../../curve_probe.sh trim_probe
# The previous fixture counts 405. A change to this input affects 24 of those triangles.
test "$(grep -c 'c.mesh_exceeding_tol != 405' ../../full_cert.cpp)" = 1
sed 's/c.mesh_exceeding_tol != 405/c.mesh_exceeding_tol + 24 != 405/' ../../full_cert.cpp >full_cert.cpp
bash ../../curve_probe.sh full_cert
sed -e 's/hlpw5_bidir/hlpw5_joint/' -e 's|$CASE/prebl_surface_cad8ab.csv|merged.csv|' \
  -e 's|"authority3/initial.csv"|"../../authority3/initial.csv"|' ../../bidir.sge >bidir.sge
grep -q 'merged.csv.*../../authority3/initial.csv' bidir.sge
sha256sum --quiet -c checks.sha256
sha256sum full_cert full_cert.cpp bidir.sge merged.csv ../../authority3/initial.csv \
  "$CASE/run_cad8a_ckpt/config_aft_fix.cfg" "$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp" >bidir.sha256
sha256sum pairs.dat trim_probe trim_probe.cpp >>checks.sha256
