"""Use the compiled candidate for all but the instrumented OCCT promotion."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import tempfile
from build_h8 import build, root, read, insert, compile_copy

assert __debug__ and hashlib.sha256(Path("build_h8.py").read_bytes()).hexdigest()=="9d7ffeb3d2fa138c24ec48e34ea7f0d74323686872e21eb66830aed2e1e05a55"
name="CNativeCADReference3D.cpp"
cad=read(name,"783971ee6dab479960e4b39dd7bbe058b3d2493bd73a0e4dfd72d4095a7e5721")
code='#include <fstream>\n#include <iomanip>\n'+insert(cad,'  if (mpi_rank == 0 && std::getenv("SU2_NATIVE_CAD2_DIAG")) {\n    size_t n_cross',Path("refit.inc").read_text())
code+='\n'+Path('early.inc').read_text()
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-f", "candidate.ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj = compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"early"),obj,*libraries],cwd=build,check=True)
