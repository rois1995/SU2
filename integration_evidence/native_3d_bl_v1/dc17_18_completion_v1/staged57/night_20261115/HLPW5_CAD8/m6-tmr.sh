#!/bin/bash
set -euo pipefail
work="$PWD"
cd "${STUDY:?}/build"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
name=m6_tmr
nice -n 19 python3 - "$work" "$name" <<'PY'
import json,shlex,subprocess,sys
from pathlib import Path
src = next(e for e in json.load(open("compile_commands.json")) if e['file'].endswith('/CNativeCADReference3D.cpp'))
flags = shlex.split(src['command'])
link = shlex.split(subprocess.check_output(["../src/ninja", "-t", "commands", "UnitTests/test_driver"],
                                          text=True).splitlines()[-1])
p = Path(sys.argv[1])/sys.argv[2]
cmd = flags[:flags.index('-MD')] + ['-I../src/Common/include/adaptation', '-I../src/Common/include', str(p.with_suffix('.cpp')),
                                    '-o', str(p)] + link[link.index('-Wl,--as-needed'):]
subprocess.run(cmd, check=True)
PY
cd "$work"
mesh="$STUDY/cases/m6_cad4_reg/run/mesh.su2"
export OMPI_MCA_osc=pt2pt
grep ' mesh.su2$' m6-inputs.sha256 | (cd "${mesh%/*}" && sha256sum --check)
sha256sum --check m6-tmr.sha256
sha256sum "$mesh" m6_tmr "$STUDY/build/Common/src/libSU2Common.a"
nice -n 19 timeout -k 15 300 mpirun --bind-to none --mca btl self,vader,tcp -np 4 ./m6_tmr \
    "$mesh" AileM6_with_sharp_TE.stp AileM6_with_thick_TE.igs
