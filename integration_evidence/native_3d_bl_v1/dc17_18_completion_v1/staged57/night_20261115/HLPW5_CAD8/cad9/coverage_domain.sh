#!/bin/bash
set -euo pipefail
set -o noclobber
echo 'e396c5821b203e539fc6539de1c0b2e18b19689a0045078c6d871dd346b5a1a6  original.cpp' | sha256sum --quiet -c -
sed '/const bool bump = CheckBump();/r extra_domain.inc' original.cpp > domain_probe.cpp
grep -q 'missing_half=' domain_probe.cpp
sha256sum domain_probe.cpp extra_domain.inc curve_probe.sh coverage_domain.sh "$STUDY"/build/Common/src/libSU2Common.a > inputs.sha256
bash curve_probe.sh domain_probe > test.log 2>&1 || { tail -7 test.log;exit 1; }
sha256sum --quiet -c inputs.sha256
sha256sum domain_probe *.stp test.log > results.sha256
grep -E '^(domain |planar )' test.log
