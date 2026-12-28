#!/bin/bash
set -euo pipefail
ulimit -c 0
ulimit -v $((19073*1024))
test ! -e discrepancy
test ! -e binary.sha256
sha256sum --quiet -c inputs.sha256
base="$STUDY/deps/occt-7.8.1"
nice -n19 /usr/bin/time -v -o direct.time timeout -k 5 120 g++ -std=c++17 -O1 -isystem "$base/include/opencascade" -L"$base/lib" -Wl,-rpath-link,"$base/lib" discrepancy.cpp -o discrepancy -lTKDEIGES -lTKDESTEP -lTKXSBase -lTKTopAlgo -lTKBRep -lTKG3d -lTKG2d -lTKGeomBase -lTKMath -lTKernel >direct.log 2>&1 || { tail -7 direct.log;exit 1; }
sha256sum discrepancy >binary.sha256
grep -E 'Elapsed|status' direct.time
