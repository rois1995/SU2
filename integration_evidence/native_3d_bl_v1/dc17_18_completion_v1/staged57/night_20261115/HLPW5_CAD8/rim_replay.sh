#!/bin/bash
# Private copies only. Extend the single-support driver to the two recorded STEP faces.
set -euo pipefail
ulimit -c 0
ulimit -v $((19073*1024))
test ! -e vol7/compare && test ! -e vol7/m6_rim.inc
set -o noclobber
sha256sum --quiet -c halo.sha256
sha256sum --quiet -c neighbors-bounded.sha256
(cd trial; sed -n '1,9p;11,12p' inputs.sha256 | sha256sum --quiet -c -)
step=$(awk 'NR==9 {print $2}' trial/inputs.sha256)
test "$(grep -cw 7 ../aft_patch.cpp)" = 14
test "$(grep -c 'n != 3 && n != 2' m6_rim.inc)" = 1
# Only one proposal per physical face in this comparison.
sed 's/(n != 3 \&\& n != 2)/n != 1/' m6_rim.inc >vol7/m6_rim.inc
sed 's|../m6_rim.inc|m6_rim.inc|' m6_rim_build.py >vol7/m6_rim_build.py
sed '/^program = fixture.read_text()/a\
import re\
program, count = re.subn(r"\\b7\\b", "fixture_face", program)\
assert count == 14\
program = "static int fixture_face;\\n"+program\
program = program.replace("{fixture_face, SU2NativeGeometry::", "{Id(fixture_face), SU2NativeGeometry::")\
program = program.replace("argc == 2", "argc == 3").replace("auto model = CADModel3D::Load", """\
  fixture_face = std::stoi(argv[2]);\
  Require(fixture_face == 6 || fixture_face == 7, "unexpected support");\
  auto model = CADModel3D::Load""")' aft_rim.py >vol7/build.py
sha256sum rim_replay.sh vol7/{m6_rim.inc,m6_rim_build.py,build.py} vol{6,7}/{aft.dat,proposals.dat} \
  "$STUDY/build/Common/src/libSU2Common.a" "$step" >replay.sha256
(cd vol7 && timeout -k 15 360 python3 -B build.py)
sha256sum vol7/compare >>replay.sha256
rc=0
for f in 6 7; do
    (cd "vol$f" && timeout -k 15 120 ../vol7/compare "$step" "$f") >"vol$f/trial.log" 2>&1 || rc=$?
    grep -E 'SUPPLIED_PLANS|STATE step|CAD_RIM|PATCH step|what\(\)' "vol$f/trial.log" || :
done
sha256sum --quiet -c replay.sha256
exit "$rc"
