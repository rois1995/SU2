"""Link the existing G4 regression cases with the same libraries and Catch main as G1."""
import json
from pathlib import Path
import os
import shlex
import subprocess as sp

root = Path.cwd()
build = Path(os.environ["STUDY"]) / "build"
target = root / "checks2d"
assert __debug__ and not target.exists()
db = json.loads((build / "compile_commands.json").read_text())
main = root / "test_driver.cpp.o"
assert main.stat().st_size
objects = [str(main)]
for line in (root / "g4-tests.sha256").read_text().splitlines():
    source = "../src/" + line.split()[-1]
    command, = (row["command"] for row in db if row["file"] == source and "UnitTests/test_driver.p/" in row["command"])
    flags = shlex.split(command)
    obj = root / Path(flags[flags.index("-o") + 1]).name
    assert not obj.exists()
    sp.run(flags[:flags.index("-MD")] + ["-c", source, "-o", str(obj)], cwd=build, check=True)
    objects.append(str(obj))
assert len(objects) == 4
line = sp.check_output(["../src/ninja", "-f", "candidate.ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True)
link = shlex.split(line.splitlines()[-1])
sp.run([link[0], "-o", str(target)] + objects + link[link.index("-Wl,--as-needed"):], cwd=build, check=True)
