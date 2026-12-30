"""Rebuild the private units against the same candidate and runner, outside the installed source tree."""
from pathlib import Path
import os,json,shlex,subprocess
import shutil
import sys
assert __debug__
root=Path.cwd()
study=Path(os.environ['STUDY'])
src=study/'src'
build=study/'build'
overlay=root/'candidate'
work=root/'compile-tmp'
local=Path('Common/src/adaptation/native_local')
def run(*cmd, cwd=build):
    subprocess.run(cmd,cwd=str(cwd),check=True)
run('sha256sum','--quiet','-c',str(root/'base.sha256'),cwd=src)
overlay.mkdir()
for row in (root/'base.sha256').read_text().splitlines():
    rel=row.split()[1]
    (overlay/rel).parent.mkdir(exist_ok=True,parents=True)
    shutil.copyfile(src/rel,overlay/rel)
run('patch','--batch','--fuzz=0','-p1','-i',str(root/'trial.patch'),cwd=overlay)
run('sha256sum','--quiet','-c',str(root/'trial.sha256'),cwd=overlay)
run(sys.executable,'-B','assemble.py',str(src/local),str(Path('../goal_integral1/candidate')/local/'observe.cpp'),cwd=root)
run('sha256sum','--quiet','-c','driver.sha256',cwd=root)
shutil.copyfile(root/'grow.cpp',overlay/local/'grow.cpp')
with (overlay/local/'CNativeLocalCore3DPatch.cpp').open('a') as unit:
    unit.write("""
namespace SU2NativeLocal3D {
double WallPriceProbe(const PointRow& a, const PointRow& b, const PointRow& c) {
  return PrismCost(a, b, c);
}
}
""")
for p in ('Common','Common/include','Common/include/adaptation','Common/src','Common/src/adaptation',str(local),
          'UnitTests/Common/adaptation'):
    for path in (src/p).iterdir():
        where=overlay/p/path.name
        if not where.exists() and not where.is_symlink(): where.symlink_to(path)
commands=json.loads((build/'compile_commands.json').read_text())
link=shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','UnitTests/test_driver'],
    cwd=build,universal_newlines=True).splitlines()[-1])
runner="UnitTests/test_driver.p/test_driver.cpp.o"
assert runner in link
def compile_file(name,driver=False):
    base=src/name
    target=overlay/local/'grow.cpp' if driver else overlay/name
    assert target.is_file() and not target.is_symlink()
    item,=[c for c in commands if c["file"].endswith('/'+base.name)]
    assert (build/item['file']).samefile(base)
    flags=shlex.split(item['command'])
    obj=str(work/(target.stem+'.o'))
    print(name,flush=True)
    run(*flags[:flags.index('-MD')],'-iquote',str(base.parent),'-c',str(target),'-o',obj)
    return obj
common=[compile_file(local/('CNativeLocalCore3D'+part+'.cpp')) for part in ('Collapse','Patch')]
test=compile_file('UnitTests/Common/adaptation/CNativeCADPatch3D_tests.cpp')
driver=compile_file(local/'CNativeLocalBL3D.cpp',True)
for target,objects in [('unit',[runner,test]),('grow',[driver])]:
    run(link[0],'-o',str(root/target),*objects,*common,*link[link.index('-Wl,--as-needed'):])
