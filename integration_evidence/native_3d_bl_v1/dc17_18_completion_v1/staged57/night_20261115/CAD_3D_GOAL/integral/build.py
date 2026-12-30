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
    subprocess.run(flags[:flags.index('-MD')]+['-iquote',str(base.parent),'-c',str(target.with_name("observe.cpp")),'-o',obj],cwd=build,check=True)
    return obj
# Include each untouched header through its own original path. Resolve the controlled replacements first.
for p in ('Common','Common/include','Common/include/adaptation','Common/src','Common/src/adaptation','Common/src/adaptation/native_engine3d'):
    for path in (src/p).iterdir():
        where=overlay/p/path.name
        if not where.exists() and path.name!='CNativeRemesher3D.cpp': where.symlink_to(path)
from observe import compose
name="Common/src/adaptation/native_local/CNativeLocalBL3D.cpp"
source=overlay/name
out=source.with_name("observe.cpp")
out.write_text(compose(source.read_text(),(root.parent/'goal_disk1/contact.cpp').read_text(),
                       (root.parent/'goal_qualified1/step.cpp').read_text()))
wall=compile_file(name)
subprocess.run([link[0],"-o",str(root/"grow"),wall,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
