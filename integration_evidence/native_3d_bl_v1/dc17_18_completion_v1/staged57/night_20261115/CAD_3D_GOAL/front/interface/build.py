"""Use the saved BL front to distinguish interface triangles from MPI borders during migration."""
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, compile_copy, insert, read, root


name = 'native_local/CNativeLocalCore3DShift.cpp'
unit = read(name,'ebce0bab020754beea5106858047aee44dd3b742291c2133f720ad9855c5f7b0')
unit = insert(unit,'#include <tuple>','#include <set>')
unit = insert(unit,'std::vector<Announcement> LocalBorder(', 'std::set<std::array<Id,3>> fixed_front;')
assert unit.count('face.physical ? physical : border')==1
unit = unit.replace('face.physical ? physical : border','(face.physical || fixed_front.count(face.key)) ? physical : border')
for f in ('cavity.inc','controls.inc','closure.inc'):
    unit+='\n'+Path(f).read_text()
link = shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','SU2_CFD/src/SU2_CFD'],
    cwd=build,universal_newlines=True).splitlines()[-1])
assert link[1:3] == ['-o','SU2_CFD/src/SU2_CFD']
with tempfile.TemporaryDirectory(dir=root) as temp:
    Path('closure.cpp').write_text(unit)
    obj = compile_copy(name,unit,Path(temp))
    subprocess.run([link[0],'-o',str(root/'closure'),obj,*link[link.index('-Wl,--as-needed'):]],cwd=build,check=True)
