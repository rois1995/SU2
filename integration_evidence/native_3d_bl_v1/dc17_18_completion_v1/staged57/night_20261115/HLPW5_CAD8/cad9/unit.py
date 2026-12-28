"""Link the production patch object and the CAD Catch2 tests against SU2's pinned build."""
from pathlib import Path
import json
import os
import shlex
import subprocess as sp

work = Path.cwd()
build = Path(os.environ["STUDY"])/"build"
db = json.loads((build/"compile_commands.json").read_text())
ref = work.parent/"joint1"
sp.run(["sha256sum","--quiet","-c","inputs.sha256"],cwd=ref,check=True)
patch = ref/"patch.o"
objects = [str(patch)]
for name in ("test_driver.cpp", "CNativeCADPatch3D_tests.cpp"):
    item, = (r for r in db if r["file"].endswith("/"+name) and " -o UnitTests/test_driver.p/" in r["command"])
    flags = shlex.split(item["command"])
    source = (build/item["file"]).resolve()
    obj = work/(name+".o")
    local = work/name
    cmd = flags[:flags.index("-MD")] + ["-iquote",str(source.parent),"-fdiagnostics-color=never",
          "-c",str(local if local.exists() else source),"-o",str(obj)]
    sp.run(cmd,check=True,cwd=build)
    objects.append(str(obj))
link = shlex.split(sp.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],
                                    cwd=build,universal_newlines=True).splitlines()[-1])
test = str(work/"test_driver")
sp.run([link[0],"-o",test]+objects+link[link.index("-Wl,--as-needed"):],check=True,cwd=build)
with open("unit.sha256","x") as f:
    sp.run(["sha256sum",test,str(patch),*sorted(work.glob("*.cpp")),*work.glob("*.hpp"),Path(__file__)],check=True,stdout=f)
for filters in ("[CAD-9]", "[CAD-5],[CAD-6],[CAD-7D]"):
    sp.run([test,filters],check=True,timeout=120)
