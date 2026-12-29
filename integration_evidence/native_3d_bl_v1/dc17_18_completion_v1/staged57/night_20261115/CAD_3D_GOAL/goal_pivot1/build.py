"""Use the exact BL and shape objects of 689971, compiling just the sweep and its tests."""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess as sp

root=Path.cwd()
study=Path(os.environ["STUDY"])
build=study/"build"
commands=json.loads((build/"compile_commands.json").read_text())
link=shlex.split(sp.check_output(["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
                                 cwd=build,universal_newlines=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
objects=["UnitTests/test_driver.p/test_driver.cpp.o"]
prior=root.parent/"goal_condition1"
for row in (prior/"program.sha256").read_text().splitlines():
    path=row.split()[-1]
    if path.endswith(".o"): objects.append(str(prior/path))
assert len(objects)==5
for row in (root/"changes.sha256").read_text().splitlines():
    path=Path(row.split()[-1])
    if path.suffix==".inc":
        unit=path.with_name("CNativeLocalCore3DSurface.cpp")
        shutil.copyfile(study/"src"/unit,root/"new"/unit)
        assert '#include "'+path.name+'"' in (root/"new"/unit).read_text()
        path=unit
    source=study/"src"/path
    entry,=(e for e in commands if e["file"]=="../src/"+str(path))
    flags=shlex.split(entry["command"])
    obj=root/(path.name+".o")
    assert not obj.exists()
    sp.run(flags[:flags.index("-MD")]+["-iquote",str(source.parent),"-c",str(root/"new"/path),"-o",str(obj)],
           cwd=build,check=True)
    objects.append(str(obj))
    print("Compiled",path,flush=True)
sp.run([link[0],"-o",str(root/"cadcheck"),*objects,*libraries],cwd=build,check=True)
