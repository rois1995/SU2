"""Use the integrated local-core translation unit and the signed transition constraint."""
from pathlib import Path
import tempfile
import shlex
import subprocess
from build_h8 import root,src,build,compile_copy
assert __debug__
name="native_local/CNativeLocalCore3DMeasures.cpp"
base=(src/name).read_text()
assert "SU2Native3D::Measure(tet, m)" in base
block=Path("coordinate.inc").read_text()
assert block.count("void Constrain(Tensor& t,")==1
constrain=block[block.index("void Constrain(Tensor& t,"):block.index("}  // namespace study")]
plan=Path("plan.inc").read_text()
assert plan.count("// constraint")==1
for label,filename in (("frame data","frame"),("stencil update","stencil"),("motion","move")):
    token="  // "+label
    assert plan.count(token)==1
    plan=plan.replace(token,Path(filename+".inc").read_text())
code=base+"\n"+plan.replace("// constraint",constrain)
Path("plan.cpp").write_text(code)
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
    cwd=build,universal_newlines=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"plan"),obj,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
