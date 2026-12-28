"""Link a private reader into the same SU2_CFD executable at the pre-BL load boundary."""
import csv
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

build = Path(os.environ["STUDY"]) / "build"
root = Path.cwd()
assert __debug__ and not Path("run.log").exists()
item = next(e for e in json.loads((build/"compile_commands.json").read_text())
            if e["file"].endswith("/CNativeRemesher3D.cpp"))
cpp = (build/item["file"]).resolve()
inc = cpp.parent/"native_engine3d"/"NativeRemeshRun.inc"
assert hashlib.sha256(cpp.read_bytes()).hexdigest() == "2a4221c252de487462a240754e5324b7667049f2828b160bd3e386bbe30a8834"
assert hashlib.sha256(inc.read_bytes()).hexdigest() == "480f64b90498b0296e7c7127ef69eeb25dbfe44562a4bc5424dc1edf331286d1"
with open("../witness.csv") as f, open("queries.txt", "w") as out:
    table = list(csv.DictReader(f))
    assert len({row["tri"] for row in table}) == len(table) == 404
    for row in table:
        print(*(row[key] for key in ["tri","a","b","c","edge"]), file=out)
flags = shlex.split(item["command"])
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build, text=True).splitlines()[-1])
assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
with tempfile.TemporaryDirectory(dir=root) as tmp:
    source = Path(tmp)/cpp.name
    stub = Path(tmp)/inc.name
    hook = "        if (!loaded_prebl) {"
    assert inc.read_text().count(hook) == 1
    stub.write_text(inc.read_text().replace(hook, Path("../support_check.inc").read_text()+"\n"+hook))
    source.write_text(cpp.read_text().replace('"native_engine3d/NativeRemeshRun.inc"', '"NativeRemeshRun.inc"'))
    obj = str(source.with_suffix(".o"))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(cpp.parent), "-iquote", str(inc.parent),
                   "-c", str(source), "-o", obj], cwd=build, check=True)
    subprocess.run([link[0], "-o", str(root/"support_cfd"), obj] + link[3:], cwd=build, check=True)
