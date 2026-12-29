"""Use the exact flags and object libraries of each 3D build."""
import json
from pathlib import Path
import shlex
import subprocess
import sys
assert __debug__
home=Path.cwd()
label=sys.argv[1]
assert label in ("initial","candidate")
root=(home.parent/"goal_build3" if label=="initial" else home)
src=root/"src"
build=root/"build"
commands=json.loads((build/"compile_commands.json").read_text())
key="SU2_CFD/src/drivers/CSinglezoneDriver.cpp"
cfg,=[x for x in commands if x["file"].endswith(key)]
assert (build/cfg["file"]).samefile(src/key)
flags=shlex.split(cfg["command"])
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
    cwd=build,universal_newlines=True).splitlines()[-1])
obj=str(home/(label+".o"))
extra=["-iquote",str(src/"UnitTests"),"-iquote",str(src/"Common/include/linear_algebra")]
if label=="candidate": extra+=["-DRETIRE_DONOR=1"]
subprocess.run(flags[:flags.index("-MD")]+extra+["-c",str(home/"basis.cpp"),"-o",obj],cwd=build,check=True)
subprocess.run([link[0],"-o",str(home/(label+".exe")),obj,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
