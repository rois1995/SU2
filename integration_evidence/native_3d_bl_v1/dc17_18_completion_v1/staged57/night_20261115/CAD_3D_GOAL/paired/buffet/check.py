"""Isolate the actual velocity and friction expressions from CNSSolver on both revisions."""
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
root=Path(sys.argv[1])
file=Path("SU2_CFD/src/solvers/CNSSolver.cpp")
tool=root/"Common/include/toolboxes/geometry_toolbox.hpp"
assert sha256(tool.read_bytes()).hexdigest()=="698a40cd529e561854d4f2306135349a9c9dd1f230c98e3d48a8dc1139adcb18"
initial=Path("before.cpp").read_text()
assert sha256(initial.encode()).hexdigest()=="1544790bca4f90ced01409e39365fd881a78ee641f011e0c694847c5fd0bceb5"
def sensor(src):
    f=src.split("void CNSSolver::Buffet_Monitoring(")[1]
    first=f.split("Sref = config->GetRefArea();")[1].split("/*-- Variables initialization")[0]
    second=f.split("iVertex < geometry->nVertex[iMarker]; iVertex++) {")[1].split("/*--- Integrate buffet sensor")[0]
    return first.strip()+"\n"+second.strip()
target=sensor((root/file).read_text())
assert target!=sensor(initial)
Path('before.inc').write_text(sensor(initial)+'\n')
Path('after.inc').write_text(target+'\n')
