#!/bin/bash
set -euo pipefail
work="$PWD"
(cd ../cover1 && sha256sum --quiet -c runtime.sha256)
(cd ../control2 && sha256sum --quiet -c "$WP/m6bounds/recovered.sha256")
sha256sum observe_cover.cpp CNativeCADCoverage*.inc > inputs.sha256
cd "${STUDY:?}/build"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
name=observe_cover
nice -n 19 python3 - "$work" "$name" <<'PY'
import json,shlex,subprocess,sys
from pathlib import Path
src = next(e for e in json.load(open("compile_commands.json")) if e['file'].endswith('/CNativeCADReference3D.cpp'))
flags = shlex.split(src['command'])
link = shlex.split(subprocess.check_output(["../src/ninja", "-t", "commands", "UnitTests/test_driver"],
                                          text=True).splitlines()[-1])
p = Path(sys.argv[1])/sys.argv[2]
cmd = flags[:flags.index('-MD')] + ['-I../src/Common/include/adaptation', '-I../src/Common/include', "-O2", "-gdwarf-4", "-g", str(p.with_suffix('.cpp')),
                                    '-o', str(p)] + link[link.index('-Wl,--as-needed'):]
subprocess.run(cmd, check=True)
PY
cd "$work"
ulimit -c 0
nice -n 19 timeout -k 5 400 gdb -nx -batch -ex 'set pagination off' -ex 'set print elements 5' \
   -ex 'catch throw' -ex run -ex 'bt 24' -ex 'frame 3' -ex 'info locals' \
   -ex 'print $rbp' -ex 'x/9fg $rbx' \
   -ex 'dump binary memory witness-triangles.dat proxy.t._M_impl._M_start proxy.t._M_impl._M_finish' \
   --args ./observe_cover "$WP/AileM6_with_thick_TE.igs" ../control2/m6free/witness/changed.dat > trace.log 2>&1
sha256sum --quiet -c inputs.sha256
test -s witness-triangles.dat
nice -n 19 python3 -B witness_margin.py
