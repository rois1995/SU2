"""Use the compiled candidate for all but the instrumented OCCT promotion."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import tempfile
from build_h8 import build, root, read, insert, compile_copy

assert __debug__ and hashlib.sha256(Path("build_h8.py").read_bytes()).hexdigest()=="9d7ffeb3d2fa138c24ec48e34ea7f0d74323686872e21eb66830aed2e1e05a55"
name="CNativeCADReference3D.cpp"
code=Path("authority.cpp").read_text()
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-f", "candidate.ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj = compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"early"),obj,*libraries],cwd=build,check=True)
