"""Use the pinned build's compile and link commands with only the changed translation units."""
from pathlib import Path
import json
import os
import shlex
import subprocess

root = Path.cwd()
base = Path(os.environ["STUDY"])
build = base / "build"
commands = json.loads((build / "compile_commands.json").read_text())
objects = ["UnitTests/test_driver.p/test_driver.cpp.o",
           "UnitTests/test_driver.p/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o"]
subprocess.run(["sha256sum", *objects], cwd=build, check=True)
for path in sorted((root / "changes").rglob("*.cpp")):
    original = base / "src" / path.relative_to(root / "changes")
    entry, = [e for e in commands if e["file"].endswith("/" + path.name)]
    assert (build / entry["file"]).samefile(original)
    flags = shlex.split(entry["command"])
    obj = str(root / (path.name + ".o"))
    print("compile", path, flush=True)
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(original.parent), "-c", str(path), "-o", obj],
                   cwd=build, check=True)
    objects.append(obj)
assert len(objects) == 4
driver = shlex.split(subprocess.check_output(
    ["../src/ninja", "-f", "candidate.ninja", "-t", "commands", "UnitTests/test_driver"],
    cwd=build, universal_newlines=True).splitlines()[-1])
subprocess.run([driver[0], "-o", str(root / "cadcheck"), *objects, *driver[driver.index("-Wl,--as-needed"):]],
               cwd=build, check=True)
