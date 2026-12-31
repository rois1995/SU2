"""Recompile the coupled growth unit and test. Reuse the signed driver objects of 690452."""
import json
from pathlib import Path
import shlex
import subprocess as sp
import sys
assert __debug__
root=Path.cwd()
study=root.parent/'goal_build11'
pilot=root.parent/'goal_motion13'
src,build=study/'src',study/'build'
local=src/'Common/src/adaptation/native_local'
def run(*argv,cwd=root):
    print(*argv,flush=True)
    sp.run([str(x) for x in argv],cwd=cwd,check=True)
run('sha256sum','--quiet','-c','runtime.sha256','-c','checks.sha256',cwd=study)
run('sha256sum','--quiet','-c','../candidate.sha256',cwd=src)
run(sys.executable,'-B','make.py',src,pilot/'grow.cpp')
run('sha256sum','--quiet','-c','driver.sha256')
run('g++','-std=c++17','-O1','-Wall','-Wextra','check.cpp','-o','check')
commands=json.loads((build/'compile_commands.json').read_text())
def unit(name,base,source):
    row,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/row['file']).samefile(base)
    flags=shlex.split(row['command'])
    obj=root/'compile-tmp'/(name+'.o')
    run(*flags[:flags.index('-MD')],'-iquote',local,'-iquote',base.parent,'-iquote',src/'Common/include/adaptation','-c',source,'-o',obj,cwd=build)
    return obj
growth=unit('coupled',local/'CNativeLocalBL3D.cpp',root/'coupled.cpp')
test=src/'UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp'
tests=unit('abort',test,test)
patch=unit('patch',local/'CNativeLocalCore3DPatch.cpp',root/'patch.cpp')
cad=unit('cad',test.with_name('CNativeCADPatch3D_tests.cpp'),root/'patch_test.cpp')
link=shlex.split(sp.check_output(['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
                               cwd=build,universal_newlines=True).splitlines()[-1])
runner='UnitTests/test_driver.p/test_driver.cpp.o'
assert runner in link
objects=pilot/'compile-tmp'
for exe,others in [('unit',[runner,tests,cad]),('replay',[objects/'driver.o',objects/'collective.o'])]:
    run(link[0],'-o',root/exe,growth,patch,objects/'collapse.o',*others,*link[link.index('-Wl,--as-needed'):],cwd=build)
