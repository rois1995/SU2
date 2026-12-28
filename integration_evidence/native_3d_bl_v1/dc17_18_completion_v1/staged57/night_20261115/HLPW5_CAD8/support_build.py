"""Link a private reader into the same SU2_CFD executable at the pre-BL load boundary."""
import csv
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

build = Path(os.environ["STUDY"]) / "build"
root = Path.cwd()
assert __debug__ and not Path("run.log").exists()
item = next(e for e in json.loads((build/"compile_commands.json").read_text())
            if e["file"].endswith("/CNativeRemesher3D.cpp"))
cpp = (build/item["file"]).resolve()
inc = cpp.parent/"native_engine3d"/"NativeRemeshRun.inc"
assert hashlib.sha256(cpp.read_bytes()).hexdigest() == "2a4221c252de487462a240754e5324b7667049f2828b160bd3e386bbe30a8834"
assert sys.argv[1:] in ([], ["--diagnose"], ["--reference"], ["--m6"], ["--m6-stage"], ["--m6-rim"])
rim = sys.argv[1:] == ["--m6-rim"]
stage = rim or sys.argv[1:] == ["--m6-stage"]
m6 = stage or sys.argv[1:] == ["--m6"]
reference = sys.argv[1:] == ["--reference"]
expected = ("0216ecc543cd999535b5425e681fff147e062568596a32ac6c2be548e4262389" if reference else
            "480f64b90498b0296e7c7127ef69eeb25dbfe44562a4bc5424dc1edf331286d1")
if m6:
    expected = "91aac4de82cc8b838af51261903eed1c9ef1cff81a43f4e159ff5579bc31b5ac"
assert hashlib.sha256(inc.read_bytes()).hexdigest() == expected
with open("../m6-angle-witness.csv" if m6 else "../witness.csv") as f, open("queries.txt", "w") as out:
    table = list(csv.DictReader(f))
    assert len({row["tri"] for row in table}) == len(table) == (18 if m6 else 404)
    for row in table:
        if m6:
            assert int(row["sample"]) == 4 + int(row["edge"]) and 0 <= int(row["edge"]) < 3
        print(*(row[key] for key in ["tri","a","b","c","edge"]), file=out)
flags = shlex.split(item["command"])
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build, text=True).splitlines()[-1])
assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
with tempfile.TemporaryDirectory(dir=root) as tmp:
    source = Path(tmp)/cpp.name
    if reference:
        hook = "\n  *reference=std::move(pending);"
        assert cpp.read_text().count(hook) == 1
        code = cpp.read_text().replace(hook, "\n"+Path("../authority_check.inc").read_text()+hook)
        source.write_text('#include "../../include/adaptation/CNativeLocalSurface3D.hpp"\n'+code)
    else:
        stub = Path(tmp)/inc.name
        hook = "        if (!loaded_prebl) {"
        assert inc.read_text().count(hook) == 1
        check = Path("../m6_support.inc" if m6 else "../support_check.inc").read_text()
        stub.write_text(inc.read_text().replace(hook, check+"\n"+hook))
        code = cpp.read_text().replace('"native_engine3d/NativeRemeshRun.inc"', '"NativeRemeshRun.inc"')
        if stage:
            fixture = Path("../m6_fixture.hpp").resolve()
            code = '#define M6_PRIVATE_STAGE\n#include "' + str(fixture) + '"\n' + code
            if rim:
                code = "#define M6_PRIVATE_RIM\n" + code
        source.write_text(code)
    obj = str(source.with_suffix(".o"))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(cpp.parent), "-iquote", str(inc.parent),
                   "-c", str(source), "-o", obj], cwd=build, check=True)
    objs = [obj]
    if rim:
        from m6_rim_build import patch_object
        objs.append(patch_object(build, cpp.parent/"native_local", Path(tmp)))
    if sys.argv[1:] == ["--diagnose"]:
        unit = cpp.parent/"CNativeBoundaryParameters3D.cpp"
        assert hashlib.sha256(unit.read_bytes()).hexdigest() == "8c6206956fb5c3bdd84f541eb87a32d4e8050a8f2a7ca1fa146398c0150150df"
        failure = 'throw std::invalid_argument("Invalid boundary parameter point/geometry contract.");'
        assert unit.read_text().count(failure) == 1
        priv = Path(tmp)/unit.name
        priv.write_text("#include <sstream>\n" + unit.read_text().replace(failure, Path("../binding_check.inc").read_text()))
        command = next(e["command"] for e in json.loads((build/"compile_commands.json").read_text())
                       if e["file"].endswith("/"+unit.name))
        flags = shlex.split(command)
        objs.append(str(priv.with_suffix(".o")))
        subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(cpp.parent), "-c", str(priv), "-o", objs[-1]],
                       cwd=build, check=True)
    subprocess.run([link[0], "-o", str(root/"support_cfd")] + objs + link[3:], cwd=build, check=True)
