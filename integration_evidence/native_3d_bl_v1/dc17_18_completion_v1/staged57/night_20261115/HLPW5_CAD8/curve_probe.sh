#!/bin/bash
set -euo pipefail
work="$PWD"
cd "${STUDY:?}/build"
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export PATH="$mpi/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
name=${1:-curve_probe}
[[ "$name" == curve_probe || "$name" == trim_probe || "$name" == domain_probe || "$name" == aft_patch || "$name" == full_cert ]]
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
if [[ "$name" == full_cert ]]; then exit 0; fi  # The full case runs under SGE.
if [[ "$name" == aft_patch && ${AFT_RANKS:-1} = 2 ]]; then
  exec nice -n 19 timeout -k 30 360 mpirun --bind-to none --mca btl self,vader,tcp -np 2 \
    ./aft_patch "$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
fi
nice -n 19 "./$name" "$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
