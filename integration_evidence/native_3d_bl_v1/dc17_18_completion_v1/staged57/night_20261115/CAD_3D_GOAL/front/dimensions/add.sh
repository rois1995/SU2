#!/bin/bash
set -euo pipefail
where=$(realpath "$(dirname "$0")")
g=$(realpath "$1")
for target in baseaudit fancheck;do
  d="$target-physical"
  mkdir "$d"
  cp "$target"/{*.py,*.inc,*.sge,package.sh,driver.sha256} "$where"/physical.py "$g"/{volume.py,goal_crm1/stars.py} "$d"/
  (cd "$d"
   sed -i "s/np[.]in1d(/np.isin(/g" regions.py
   sed -i '/^def check():/a\    from physical import check as verify_geometry\n    verify_geometry()' regions.py
   sed -i '/^    masks=classify(d)$/a\    from physical import report as dimensions\n    dimensions(d,panels,cols,masks,write)' regions.py
   sed -i "/^        r\['vol'\]=1\.$/a\        r['p'][:,1:]=np.diag([1.,2.,3.])" fixture.py
   sed -i '/^    os.chdir(root)$/i\    assert int(row("physical",zone="all",group="strict")["rows_BL"])==6\n    assert float(row("witness",zone="BL",criterion="q")["height_min_step"])>0' fixture.py
   cp "../$target/grow.cpp" .
   bash package.sh "$g"
   sha256sum --quiet -c pin.sha256 -c driver.sha256
  )
done
