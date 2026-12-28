"""Private reference and joint surface-volume experiment linked to the same CFDHub build."""
import hashlib
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, root, read, compile_copy

assert __debug__
trace = Path("build_trace.py").read_bytes()
assert hashlib.sha256(trace).hexdigest()=="bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f"
exec(compile(trace.decode().split("unit = ")[0],"build_trace.py","exec"))
# Use the full forward sampling on surviving witnesses and all new wall faces. Do not execute the inverse search.
code = "#include <cstdio>\nstatic FILE *forward, *inverse, *coverage_file;\nstatic bool coarse=true;\n" + cad
code += "\n" + Path("replay_wall.inc").read_text()
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
libraries = link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    tmp = Path(work)
    for part,sha in (("Patch.cpp","e351c088171b7c5a7141a530dc33c155c392ab2f74fdd9d09df2fe9417036e7a"),
                     ("CADPatch.inc","420e0298d869f338702be9f7683dc98dddf508aaa062f604ba4edccd04ce48b2"),
                     ("CADDisk.inc","3361964db40feb55ecfe83c50443654a392fe1b38a93368fbd5055d4f73d5ab8"),
                     ("CADFill.inc","70a297c08bfd2080b5113375cc09efbe14ee0122577fde1c58248e987ab9d536")):
        filename = "CNativeLocalCore3D"+part
        (tmp/filename).write_text(read("native_local/"+filename,sha))
    subprocess.run(["patch","-p1","--fuzz=0","-i",str(root/"volume_wall.patch")], cwd=tmp, check=True)
    for f in sorted(tmp.iterdir()):
        print(hashlib.sha256(f.read_bytes()).hexdigest(),f.name)
    unit = "CNativeLocalCore3DPatch.cpp"
    obj = compile_copy("native_local/"+unit,(tmp/unit).read_text(),tmp)
    def link_exe(path, objects):
        subprocess.run([link[0],"-o",str(root/path),*objects,*libraries],cwd=build,check=True)
    tests = ["UnitTests/test_driver.p/test_driver.cpp.o","UnitTests/test_driver.p/Common_adaptation_CNativeCADPatch3D_tests.cpp.o"]
    link_exe("patch_tests",tests+[obj])
    driver = compile_copy(name,code,tmp)
    link_exe("direct",[driver])
    link_exe("joint",[driver,obj])
