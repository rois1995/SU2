"""Install the terminal length constraints into the sealed M6 growth and H8 program."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import sys
import tempfile

assert __debug__
code=Path("../goal_motion1/generated.cpp").read_text()
assert hashlib.sha256(code.encode()).hexdigest()=="eb4fce54230671c9ad539d61e35d65714666f9e16acb01739b6c6de77457f7fb"

def splice(before,after):
    global code
    assert code.count(before)==1,before
    code=code.replace(before,after)

marker="}  // namespace study\n}  // namespace SU2NativeLocal3D"
splice(marker,Path("limits.inc").read_text()+marker)
splice("const BLMultiStitchOptions& options) {","const BLMultiStitchOptions& options, const std::vector<unsigned>& available) {")
splice("if (rem <= 1e-15 || rem < 0.25 * next_step[v]) {\n        step_active[v] = 0;",
       "if (layer > available.at(v) || rem <= 1e-15 || rem < 0.25 * next_step[v]) {\n        step_active[v] = 0;")
splice("if (res.vertex_layers[v] > forecast.end[v])",
       "if (res.vertex_layers[v] > available.at(v) || available[v] > forecast.end[v])")
marker="      const auto ms = bl::ExtrudeAndStitchBLMultiLayer("
splice(marker,"""      const auto available = bl::study::CompatibleEnds(workers,working,wall,frame,specs,normal,mopts.max_layers);
      receipt(workers,"plan",start);
"""+marker)
splice("p_base + 10, c_base + 10, mopts);","p_base + 10, c_base + 10, mopts, available);")
Path("generated.cpp").write_text(code)
print(len(code),hashlib.sha256(code.encode()).hexdigest(),flush=True)
if sys.argv[1:]==["--assemble"]:
    sys.exit(0)
assert len(sys.argv)==1
name="native_local/CNativeLocalBL3D.cpp"
from build_h8 import build,root,compile_copy
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"grow"),obj,*libraries],cwd=build,check=True)
