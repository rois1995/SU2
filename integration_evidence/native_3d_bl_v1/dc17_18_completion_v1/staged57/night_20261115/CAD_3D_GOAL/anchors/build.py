"""One unmodified layer kernel. Rebuild only the two CAD units and driver."""
from pathlib import Path
import json
import os
import shlex
import subprocess
import sys
assert __debug__
root=Path.cwd()
study=Path(os.environ['STUDY'])
src=study/'src'
build=study/'build'
local=Path('Common/src/adaptation/native_local')
model=src/local.parent/'CNativeCADReference3D.cpp'
subprocess.run([sys.executable,'-B','prepare.py',str(model),str(Path('../goal_integral1/candidate')/local/'observe.cpp')],check=True)
subprocess.run(['sha256sum','--quiet','-c','source.sha256'],check=True)
commands=json.loads((build/'compile_commands.json').read_text())
link=shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
    cwd=build,universal_newlines=True).splitlines()[-1])
def compile_unit(name,base):
    item,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/item['file']).samefile(base)
    flags=shlex.split(item['command'])
    obj=str(root/'compile-tmp'/(name+'.o'))
    print(name,flush=True)
    subprocess.run([*flags[:flags.index('-MD')],'-iquote',str(base.parent),'-c',str(root/(name+'.cpp')),'-o',obj],cwd=build,check=True)
    return obj
main=compile_unit('driver',src/local/'CNativeLocalBL3D.cpp')
for name in ['original','trial']:
    subprocess.run([link[0],'-o',str(root/name),main,compile_unit(name,model),*link[link.index('-Wl,--as-needed'):]],cwd=build,check=True)
