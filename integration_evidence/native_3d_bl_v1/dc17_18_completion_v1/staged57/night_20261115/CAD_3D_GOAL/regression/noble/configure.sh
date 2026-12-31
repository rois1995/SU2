#!/bin/bash
# Inside the project container, from a private copy with its own build directory.
set -euo pipefail
test -d src
test ! -e build
(cd src; sha256sum --quiet -c ../candidate.sha256)
uname -r
g++ --version
mpirun --version
python3 --version
"$NINJA" --version
g++ -Q -march=skylake --help=target >isa.log
test "$(g++ -dumpfullversion)" = 13.3.0
ldd "$OCCT/lib/libTKDESTEP.so" >libraries.log
if grep 'not found' libraries.log; then exit 6; fi
cd src
python3 -B externals/meson/meson.py setup ../build --wrap-mode=nodownload -Dwith-mpi=enabled \
  -Dwith-omp=false -Denable-cgns=false -Denable-tecio=false -Denable-tests=true -Denable-mmg=false \
  -Doptimization=2 -Ddebug=false -Db_ndebug=false -Denable-occt=true -Docct_root="$OCCT" -Dcpu-arch=skylake
sha256sum --quiet -c ../candidate.sha256
cd ../build
"$NINJA" -n -j4 SU2_CFD/src/SU2_CFD Common/src/libSU2AccurateSum.a >dry.log
cp build.ninja candidate.ninja
python3 -B - <<'PY'
import json
cmds = json.load(open('compile_commands.json'))
for name in ['CNativeMetric3D', 'CNativeEngine3D', 'CSinglezoneDriver']:
    entry, = [c for c in cmds if c['file'].endswith('/' + name + '.cpp')]
    flags = entry['command'].split()
    print(name, *(s for s in flags if s.startswith(('-D','-O','-march','-f'))))
    assert set(['-O2','-march=skylake','-DHAVE_OCCT','-DHAVE_MPI','-D_GLIBCXX_ASSERTIONS=1']) <= set(flags)
    assert '-O3' not in flags
    if name.startswith('CNative'):
        assert '-ffp-contract=off' in flags and '-fno-fast-math' in flags
PY
tail -1 dry.log
sha256sum build.ninja candidate.ninja compile_commands.json ../libraries.log ../isa.log >plan.sha256
