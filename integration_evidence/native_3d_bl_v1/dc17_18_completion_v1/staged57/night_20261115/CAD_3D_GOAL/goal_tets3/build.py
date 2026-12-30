"""Use the production orientation, closed-box search and contact predicates on the emitted mesh."""
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, compile_copy, read, root

name = 'native_local/CNativeLocalContact3D.cpp'
unit = read(name, 'a8e7e11ffc8000925cd73790402e4f59ca5fb42cb50ed42d508c2163e903d478')
link = shlex.split(subprocess.check_output(
    ['../src/ninja', '-f', 'candidate.ninja', '-t', 'commands', 'SU2_CFD/src/SU2_CFD'],
    cwd=build, universal_newlines=True).splitlines()[-1])
assert link[1:3] == ['-o', 'SU2_CFD/src/SU2_CFD']
with tempfile.TemporaryDirectory(dir=root) as temp:
    obj = compile_copy(name, unit + Path('published.inc').read_text(), Path(temp))
    subprocess.run([link[0], '-o', str(root/'published'), obj, *link[link.index('-Wl,--as-needed'):]],
                   cwd=build, check=True)
