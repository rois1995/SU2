"""Compile the signed overlay with the same commands and libraries as the CAD replay."""
from pathlib import Path
import os,json,shlex,subprocess
import shutil
assert __debug__
root=Path.cwd()
study=Path(os.environ['STUDY'])
src=study/'src'
build=study/'build'
overlay=root/'candidate'
work=root/'compile-tmp'
commands=json.loads((build/'compile_commands.json').read_text())
link=shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
    cwd=build,universal_newlines=True).splitlines()[-1])
runner="UnitTests/test_driver.p/test_driver.cpp.o"
assert runner in link
def compile_file(name):
    target=overlay/name
    base=src/name
    if not target.is_file():
        target.parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(base,target)
    item,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/item['file']).samefile(base)
    flags=shlex.split(item['command'])
    obj=str(work/(base.stem+'.o'))
    print(name,flush=True)
    subprocess.run(flags[:flags.index('-MD')]+['-iquote',str(base.parent),'-c',str(target),'-o',obj],cwd=build,check=True)
    return obj
# Include each untouched header through its own original path. Resolve the controlled replacements first.
for p in ('Common','Common/include','Common/include/adaptation','Common/src','Common/src/adaptation','Common/src/adaptation/native_engine3d'):
    for path in (src/p).iterdir():
        where=overlay/p/path.name
        if not where.exists() and path.name!='CNativeRemesher3D.cpp': where.symlink_to(path)
target="Common/src/adaptation"
old=root.parent/"goal_coupled1"
subprocess.run(["sha256sum","--quiet","-c","objects.sha256"],cwd=old,check=True)
proof=lambda folder: {name:h for h,name in (r.split() for r in (folder/'candidate.sha256').read_text().splitlines())}
before,after=proof(old),proof(root)
assert before.keys()==after.keys()
assert [name for name in after if after[name]!=before[name]]==['Common/src/adaptation/native_engine3d/NativeRemeshRun.inc']
wall=str(work/'CNativeLocalBL3D.o')
tests=str(work/'CNativeLocalBL3D_tests.o')
for obj in (wall,tests): shutil.copyfile(old/'compile-tmp'/Path(obj).name,obj)
subprocess.run(["sha256sum","--quiet","-c",str(old/"objects.sha256")],cwd=root,check=True)
engine=compile_file(target+"/CNativeRemesher3D.cpp")
subprocess.run([link[0],"-o",str(root/"check"),runner,tests,wall,engine,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
