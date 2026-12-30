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
def compile_file(name,driver=False):
    target=overlay/name
    base=src/name
    if not target.is_file():
        target.parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(base,target)
    item,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/item['file']).samefile(base)
    flags=shlex.split(item['command'])
    if driver:
        target=target.with_name("replay.cpp")
        shutil.copyfile(root/"replay.cpp",target)
    obj=str(work/(target.stem+'.o'))
    print(name,flush=True)
    subprocess.run(flags[:flags.index('-MD')]+['-iquote',str(base.parent),'-c',str(target),'-o',obj],cwd=build,check=True)
    return obj
# Include each untouched header through its own original path. Resolve the controlled replacements first.
for p in ('Common','Common/include','Common/include/adaptation','Common/src','Common/src/adaptation','Common/src/adaptation/native_engine3d'):
    for path in (src/p).iterdir():
        where=overlay/p/path.name
        if not where.exists() and path.name!='CNativeRemesher3D.cpp': where.symlink_to(path)
adap="Common/src/adaptation/"
wall=adap+"native_local/CNativeLocalBL3D.cpp"
common=[compile_file(wall),compile_file(adap+"native_local/CNativeLocalCore3DMeasures.cpp")]
engine=compile_file(adap+"CNativeRemesher3D.cpp")
tests=compile_file("UnitTests/Common/adaptation/CNativeLocalBL3D_tests.cpp")
driver=compile_file(wall,driver=True)
for target,objects in [("check",[runner,tests,engine]),("apply",[driver])]:
    subprocess.run([link[0],"-o",str(root/target),*objects,*common,*link[link.index("-Wl,--as-needed"):]],
                   cwd=build,check=True)
