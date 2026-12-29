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
    tmp=Path(work)
    obj=compile_copy(name,code,tmp)
    wall=compile_copy("native_local/CNativeLocalBL3D.cpp",Path("CNativeLocalBL3D.cpp").read_text(),tmp)
    def build_one(dest,*objects):
        subprocess.run([link[0],"-o",str(root/dest),*objects,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
    build_one("plan",obj,wall)
    import json
    units=json.loads((build/"compile_commands.json").read_text())
    target="CNativeLocalBL3D_tests.cpp"
    cfg,=[u for u in units if u["file"].endswith("/"+target)]
    flags=shlex.split(cfg["command"])
    test=str(tmp/"test.o")
    original=(build/cfg["file"]).resolve()
    assert original.is_file()
    subprocess.run(flags[:flags.index("-MD")]+["-iquote",str(original.parent),"-c",str(root/target),"-o",test],
                   cwd=build,check=True)
    runner="UnitTests/test_driver.p/test_driver.cpp.o"
    assert runner in link
    (tmp/"baseline").mkdir()
    baseline=compile_copy("native_local/CNativeLocalBL3D.cpp",Path("old.cpp").read_text(),tmp/"baseline")
    build_one("before",runner,test,baseline)
    build_one("after",runner,test,wall)
