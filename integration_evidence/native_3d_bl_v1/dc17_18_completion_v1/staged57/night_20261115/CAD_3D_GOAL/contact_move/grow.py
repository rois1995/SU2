"""Compile the 689885 motion driver with an independent check of all protected cells."""
from pathlib import Path
import sys,hashlib
import shlex
import subprocess
import tempfile
assert __debug__
code=Path("../goal_motion1/generated.cpp").read_text()
from row_metric import instrument as measure_rows
code=measure_rows(code)
def before(anchor,name):
    global code
    assert code.count(anchor)==1
    code=code.replace(anchor,Path(name+".inc").read_text()+"\n"+anchor)

assert hashlib.sha256(Path("../goal_motion1/generated.cpp").read_bytes()).hexdigest()=="eb4fce54230671c9ad539d61e35d65714666f9e16acb01739b6c6de77457f7fb"
code='#include "Eigen/Cholesky"\n'+code
before("BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(","project")
before("  unsigned assembled_layer = 0;","control")
before("        size_t newly_stopped = 0;","rejected")
a=code.index("      // Reduce the linearized violations together")
b=code.index("      std::vector<uint8_t> stop_wall_local",a)
assert hashlib.sha256(code[a:b].rstrip().encode()).hexdigest()=="62056d7f5d6cdac67ab600f96476343f9cc16a561aeda57c5059524144a65836"
code=code[:a]+Path("solve.inc").read_text()+code[b:]
print(hashlib.sha256(code.encode()).hexdigest(),"contact.cpp",flush=True)
Path("contact.cpp").write_text(code)
if sys.argv[1:]==["--source"]:sys.exit()

name="native_local/CNativeLocalBL3D.cpp"
from build_h8 import build,root,compile_copy
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"grow"),obj,*libraries],cwd=build,check=True)
