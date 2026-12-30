"""Cross-check the schedule on each group of exact incident panels in 690380."""
from pathlib import Path
import json
import shlex
import subprocess
import sys
assert __debug__
d=Path.cwd()
study=d.parent/'goal_build7'
build=study/'build'
src=study/'src'
def run(*cmd,cwd=build):
    subprocess.run(cmd,cwd=cwd,check=True)
run('sha256sum','--quiet','-c','runtime.sha256','-c','checks.sha256',cwd=study)
run('sha256sum','--quiet','-c','../candidate.sha256',cwd=src)
run('sha256sum','--quiet','-c','pin.sha256',cwd=d)
rows=json.loads((build/'compile_commands.json').read_text())
row,=[x for x in rows if x['file'].endswith('/CNativeLocalBL3D.cpp')]
flags=shlex.split(row['command'])
link=shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
    cwd=build,universal_newlines=True).splitlines()[-1])
run(*flags[:flags.index('-MD')],'-UNDEBUG','-iquote',src/'Common/include/adaptation','-c',d/'check.cpp','-o',d/'check.o')
run(link[0],'-o',d/'check',d/'check.o',*link[link.index('-Wl,--as-needed'):])
paths=sorted(Path('../goal_relax2').glob('goal_?*-[12]'))
assert len(paths)==4
for p in paths:
    run('sha256sum','--quiet','-c','verified.sha256',cwd=p)
run('./check',*paths,cwd=d)
run('sha256sum','--quiet','-c','pin.sha256',cwd=d)
