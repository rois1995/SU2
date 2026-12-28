"""Compile private M6 plans into the production patch translation unit in a temporary directory."""
import hashlib
import json
from pathlib import Path
import shlex
import subprocess


def patch_object(build, src, tmp, compare=False):
    unit = src/"CNativeLocalCore3DPatch.cpp"
    impl = src/"CNativeLocalCore3DCADPatch.inc"
    assert hashlib.sha256(unit.read_bytes()).hexdigest()=="1f6493d0f459a02442acda3f99ae56d16c3143f06345f0b458a51afa05a68f5f"
    assert hashlib.sha256(impl.read_bytes()).hexdigest()=="7fc220a58d1fc1f1d846a796c882591b0bf3cc5a12a6847269f9fcbe4dda2d34"
    body = impl.read_text()
    start = body.index("      Attempt patch;",body.index("// Full PatchRepair atomic transaction:"))
    stop = body.index("          ++accepted;",start)
    transaction = body[start:stop]
    for step in ("Copy(", "Relabel(", "Interface(", "StageSurfaceCells(", "RemovesFixedPoint(",
                 "Fits(", "Prepare(", "ExactlyPositive(", "FreshCellsTouch(", "OnEntityFace(", "Install("):
        assert transaction.count(step)==1, step
    site = "  // CAD-6A timing & diagnostic counters"
    private = Path("../m6_rim.inc").read_text()
    assert body.count(site)==1 and private.count("// PRODUCTION TRANSACTION")==1
    fragment = private.replace("// PRODUCTION TRANSACTION",transaction)
    if compare:
        fragment = '  if (std::getenv("PRIVATE_RIM_INPUT"))\n'+fragment
    body = body.replace(site,fragment+"\n"+site)
    assert unit.read_text().count('#include "'+impl.name+'"')==1
    (tmp/impl.name).write_text(body)
    copy = tmp/unit.name
    copy.write_text("#include <fstream>\n"+unit.read_text())
    command = next(r["command"] for r in json.loads((build/"compile_commands.json").read_text())
                   if r["file"].endswith("/"+unit.name))
    flags = shlex.split(command)
    obj = str(copy.with_suffix(".o"))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote",str(src),"-c",str(copy),"-o",obj],
                   cwd=build,check=True)
    return obj
