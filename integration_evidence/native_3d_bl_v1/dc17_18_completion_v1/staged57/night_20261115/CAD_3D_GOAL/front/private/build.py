"""Reproduce the two production link environments outside the pinned builds."""
from pathlib import Path
import json
import shlex
import subprocess
import sys
assert __debug__
root=Path.cwd()
local=Path('Common/src/adaptation/native_local')
prev=Path('../goal_integral1/candidate')/local/'observe.cpp'
def run(*cmd,cwd=root):
    subprocess.run(cmd,cwd=cwd,check=True)
for version in (6,):
    study=(root.parent/f'goal_build{version}').resolve()
    src=study/'src'
    build=study/'build'
    run('sha256sum','--quiet','-c','runtime.sha256','-c','checks.sha256',cwd=study)
    run('sha256sum','--quiet','-c','../candidate.sha256',cwd=src)
    run(sys.executable,'-B','observe.py',src,prev)
    run('sha256sum','--quiet','-c','driver.sha256')
    base=src/local/'CNativeLocalBL3D.cpp'
    commands=json.loads((build/'compile_commands.json').read_text())
    row,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/row['file']).samefile(base)
    flags=shlex.split(row['command'])
    obj=root/'compile-tmp'/f'grow{version}.o'
    run(*flags[:flags.index('-MD')],'-iquote',base.parent,'-iquote',src/'Common/include/adaptation','-c',root/'grow.cpp','-o',obj,cwd=build)
    link=shlex.split(subprocess.check_output(
        ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
        cwd=build,universal_newlines=True).splitlines()[-1])
    run(link[0],'-o',root/f'grow{version}',obj,*link[link.index('-Wl,--as-needed'):],cwd=build)
