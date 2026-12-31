"""Reproduce the two production link environments outside the pinned builds."""
from pathlib import Path
import json
import shlex
import subprocess
import sys
assert __debug__
root=Path.cwd()
local=Path('Common/src/adaptation/native_local')
def run(*cmd,cwd=root):
    subprocess.run(cmd,cwd=cwd,check=True)
for version in (11,):
    study=(root.parent/f'goal_build{version}').resolve()
    src=study/'src'
    build=study/'build'
    run('sha256sum','--quiet','-c','runtime.sha256','-c','checks.sha256',cwd=study)
    run('sha256sum','--quiet','-c','../candidate.sha256',cwd=src)
    run(sys.executable,'-B','replay.py',src)
    run('sha256sum','--quiet','-c','driver.sha256')
    commands=json.loads((build/'compile_commands.json').read_text())
    def compile_unit(name,base):
        row,=[c for c in commands if c["file"].endswith('/'+base.name)]
        assert (build/row['file']).samefile(base)
        flags=shlex.split(row['command'])
        obj=root/'compile-tmp'/(name+'.o')
        run(*flags[:flags.index('-MD')],'-iquote',src/local,'-iquote',base.parent,'-iquote',src/'Common/include/adaptation','-c',root/(name+'.cpp'),'-o',obj,cwd=build)
        return obj
    obj=compile_unit('grow',src/local/'CNativeLocalBL3D.cpp')
    driver=compile_unit('driver',src/local.parent/'CNativeRemesher3D.cpp')
    model=compile_unit('collective',src/local.parent/'CNativeCADReference3D.cpp')
    link=shlex.split(subprocess.check_output(
        ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
        cwd=build,universal_newlines=True).splitlines()[-1])
    patch=compile_unit('patch',src/local/'CNativeLocalCore3DPatch.cpp')
    collapse=compile_unit('collapse',src/local/'CNativeLocalCore3DCollapse.cpp')
    test=compile_unit('patch_test',src/'UnitTests/Common/adaptation/CNativeCADPatch3D_tests.cpp')
    runner='UnitTests/test_driver.p/test_driver.cpp.o'
    assert runner in link
    for target,objects in [('unit',[runner,test]),(f'grow{version}',[obj,model,driver])]:
        run(link[0],'-o',root/target,*objects,patch,collapse,*link[link.index('-Wl,--as-needed'):],cwd=build)
