#!/bin/bash
set -euo pipefail
test ! -e inputs.sha256
sha256sum --quiet -c prepare.sha256
case_dir=$PWD
baseline=$(cat source.txt)
candidate=$(realpath ../goal_build5)
(cd "$baseline"; nice -n19 sha256sum --quiet -c "$case_dir/historical.sha256")
(cd "$candidate"; nice -n19 sha256sum --quiet -c runtime.sha256 -c checks.sha256
 cd src
 sha256sum --quiet -c ../candidate.sha256)
while read -r hash file;do
  if ! test -f "$file";then
    case "$file" in
      AileM6_with_thick_TE.igs) nice -n19 cp "../../$file" "$file" ;;
      m6.su2|m6.su2.native_ref|baseline_euler_seed.dat|mesh.su2|mesh.su2.native_ref|TestCases/adaptation/capability/capcheck.py|staged57/*)
        test ! -L "$file"
        mkdir -p "$(dirname "$file")"
        nice -n19 cp "$baseline/$file" "$file" ;;
      *) exit 5 ;;
    esac
  fi
done <case.sha256
nice -n19 sha256sum --quiet -c case.sha256
cat case.sha256 >inputs.sha256
nice -n19 sha256sum freeze.sh source.txt case.sha256 prepare.sha256 historical.sha256 "$candidate"/{runtime.sha256,build/SU2_CFD/src/SU2_CFD} >>inputs.sha256
nice -n19 sha256sum --quiet -c inputs.sha256
