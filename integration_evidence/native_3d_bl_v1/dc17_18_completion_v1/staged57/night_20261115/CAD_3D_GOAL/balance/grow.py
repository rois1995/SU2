"""Compile the original indexed H8 and constrained motion driver with no changes."""
from pathlib import Path
import shlex
import subprocess
import tempfile
assert __debug__
code=Path("../goal_motion1/generated.cpp").read_text()
name="native_local/CNativeLocalBL3D.cpp"
from build_h8 import build,root,compile_copy
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"grow"),obj,*libraries],cwd=build,check=True)
