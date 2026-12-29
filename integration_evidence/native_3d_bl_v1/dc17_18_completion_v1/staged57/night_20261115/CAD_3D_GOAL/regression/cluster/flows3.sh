#!/bin/bash
# Prepare both jobs under an empty directory from the repository root.
set -euo pipefail
scripts=$(realpath "$(dirname "$0")")
history=$(realpath "$scripts/../../../HLPW5_CAD8")
for spec in mapped:m6 g5:g5; do
  name=${spec%:*}
  stem=${spec#*:}
  dir="$1/reg-${name}3"
  mkdir "$dir"
  python3 -B "$scripts/prepare_flow.py" "$name" "$dir"
  cp "$scripts/freeze.sh" "$dir"
  (
    cd "$dir"
    sha256sum --quiet -c prepare.sha256
    for f in freeze.sh "$stem.sge"; do
      test "$(grep -cF ../goal_build2 "$f")" = 1
      sed -i 's|\.\./goal_build2|../goal_build3|' "$f"
    done
    files=(historical.sha256 case.sha256 source.txt)
    if [[ $name == mapped ]]; then
      cp "$history"/{m6_check.py,stars.py,supports.py} "$OLDPWD"/TestCases/adaptation/capability/capcheck.py .
      grep -E '  (capcheck|stars|supports|m6_check)\.py$' "$history"/cad9/mapped1/check.sha256 > checker.sha256
      test "$(wc -l < checker.sha256)" = 4
      sha256sum --quiet -c checker.sha256
      grep -E '  (adapted_mesh|restart_flow)_adap_0000[12]\.' "$history"/cad9/mapped1/outputs.sha256 > baseline.sha256
      test "$(wc -l < baseline.sha256)" = 8
      files+=(checker.sha256 baseline.sha256)
      sed -i '/^exit "\$rc"$/d' m6.sge
      cat >>m6.sge <<'CHECK'
test "$rc" = 0 || exit "$rc"
sha256sum --quiet -c checker.sha256
nice -n19 sha256sum adapted_mesh_adap_0000[12].su2* restart_flow_adap_0000[12].dat flow_adap_0000[12].vtu history.csv run.log > payloads.sha256
check=0
/usr/bin/time -v nice -n19 python3 -Bu m6_check.py continuous > check.log 2> check.time || check=$?
nice -n19 sha256sum --check baseline.sha256 > identity.log || check=1
nice -n19 sha256sum --quiet -c checker.sha256 -c inputs.sha256
cat check.log identity.log
date
exit "$check"
CHECK
    fi
    sed -i "s|^[a-f0-9]\{64\}  $stem.sge$|$(sha256sum "$stem.sge")|" case.sha256
    sha256sum "${files[@]}" > prepare.sha256
    bash -n "$stem.sge"
    grep -F "  $stem.sge" case.sha256 |sha256sum --quiet -c -
    sha256sum --quiet -c prepare.sha256
  )
done
