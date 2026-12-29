"""Use the solver's wall ordering, symmetry and differential geometry on both saved pre-BL meshes."""
import hashlib
import os
from pathlib import Path
import runpy

assert __debug__ and not Path("early").exists()
for path in ("../goal_pair2/run.cfg","../goal_direct1/run.cfg"):
    assert hashlib.sha256(Path(path).read_bytes()).hexdigest()=="4ed6394497818a72985e87b8a66276efa491af06e13c6c66130275dcafd7ba1a"
src=Path(os.environ["STUDY"])/"src/Common/src/adaptation/native_engine3d/NativeRemeshRun.inc"
assert hashlib.sha256(src.read_bytes()).hexdigest()=="e51625145ee4f66ff0fed896607258f763c147d033f3319cd4e18948fd74ac47"
code=src.read_text()


def section(start,end):
    assert code.count(start)==1
    offset=code.index(start)
    return code[offset:code.index(end,offset)]


scan=section("    // 2. Scan distributed BL-free working mesh","    // Opt-in reusable pre-BL")
diff=section("    // CAD-3D / CAD-4A: populate exact OCCT","    const double h_tol =")
index=section("    const std::array<std::array<unsigned, 3>, 4> fidx",";")+";"
body=Path("frames.cpp").read_text()
assert body.count("// solver wall")==1
with open("authority.cpp","x") as f:
    f.write(body.replace("// solver wall",index+"\n"+scan+diff.replace("preparation.pending->state.original","base.reference")))
runpy.run_path("authority.py")
