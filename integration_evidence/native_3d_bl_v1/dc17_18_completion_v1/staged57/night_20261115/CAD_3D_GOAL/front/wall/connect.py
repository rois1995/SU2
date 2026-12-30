"""Install measured wall preparation into the isolated growth fixture."""
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
src=Path(sys.argv[1]).resolve()
local=Path('Common/src/adaptation/native_local')
def read(p):return Path(p).read_text()
def before(marker,name):
    global s
    assert s.count(marker)==1
    s=s.replace(marker,read(name)+'\n'+marker)
s=read('original.cpp')
assert sha256(s.encode()).hexdigest()=='0b03404066a760a39d74b8e391fdcf797b4f25ed6311102aa24975a82ef9d980'
before('int main(', 'probe.inc')
before('    const std::array<std::array<unsigned, 3>, 4> fidx','rebuild.inc')
before('    // CAD-3D / CAD-4A:', 'certificate.inc')
Path('driver.cpp').write_text(s)
d=Path('src')/local
for p in d.iterdir():
    if p.name in ['CNativeLocalCore3DBLFootprint.inc','CNativeLocalCore3DCADDisk.inc','CNativeLocalCore3DPatch.cpp']:continue
    assert p.read_bytes()==(src/local/p.name).read_bytes()
p=d/'CNativeLocalCore3DPatch.cpp'
q=d/'CNativeLocalCore3DCADPatch.inc'
for suffix in ['CNativeLocalCore3DCADDisk.inc','CNativeLocalCore3DBLFootprint.inc']:
    assert read(q).count('#include "'+suffix+'"')==1
Path('patch.cpp').write_text(read(p)+"""
namespace SU2NativeLocal3D {
double WallPriceProbe(const PointRow& a, const PointRow& b, const PointRow& c) {
  return PrismCost(a,b,c);
}
}
""")
Path('patch_test.cpp').write_text(read(src/'UnitTests/Common/adaptation/CNativeCADPatch3D_tests.cpp')+read('pivot.inc'))
