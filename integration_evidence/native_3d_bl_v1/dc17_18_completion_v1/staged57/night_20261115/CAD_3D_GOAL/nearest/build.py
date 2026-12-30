"""Link both searches against the frozen 690042 solver objects."""
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, compile_copy, insert, read, root

name = 'CNativeCADReference3D.cpp'
unit = read(name, '40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c')
read('CNativeCADCoverage3D.inc','8399e3e47896069ef7424fa1f1e53497156b9972eb212735c5880c411421d14f')
from pair import pair
unit = pair(unit)
link = shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','SU2_CFD/src/SU2_CFD'],
    cwd=build,universal_newlines=True).splitlines()[-1])
assert link[1:3] == ['-o','SU2_CFD/src/SU2_CFD']
with tempfile.TemporaryDirectory(dir=root) as temp:
    Path('nearest.cpp').write_text(unit)
    obj = compile_copy(name,unit,Path(temp))
    subprocess.run([link[0],'-o',str(root/'nearest'),obj,*link[link.index('-Wl,--as-needed'):]],cwd=build,check=True)
