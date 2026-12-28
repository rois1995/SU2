"""Link a private probe with a rank-one exception at the BL bind call. Run from channel/."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


def build():
    build_dir = Path(os.environ["STUDY"]) / "build"
    db = json.loads((build_dir / "compile_commands.json").read_text())
    src, = (e for e in db if e["file"].endswith("/CNativeRemesher3D.cpp"))
    path = (build_dir / src["file"]).resolve()
    inc = path.parent / "native_engine3d/NativeRemeshRun.inc"
    unit = path.read_text()
    raw = inc.read_text()
    print("release", hashlib.sha256(unit.encode()).hexdigest(), hashlib.sha256(raw.encode()).hexdigest())
    hook = "const Node bound_nd = priv_ref->BindNewPoint(nd, pf.second);"
    include = '#include "native_engine3d/NativeRemeshRun.inc"'
    assert unit.count(include) == raw.count(hook) == 1
    edit = """if (workers.rank == 1) {
                std::cerr << "REFRESH_FAULT rank=1 vertex=" << pid << std::endl;
                throw std::runtime_error("Injected worker-one bind failure.");
              }
              """
    flags = shlex.split(src["command"])
    link = shlex.split(subprocess.check_output(
        ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build_dir, text=True).splitlines()[-1])
    assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as tmp:
        private = Path(tmp) / path.name
        private.write_text(unit.replace(include, raw.replace(hook, edit + hook)))
        obj = str(private.with_suffix(".o"))
        subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(path.parent), "-iquote", str(inc.parent),
                       "-c", str(private), "-o", obj], cwd=build_dir, check=True)
        subprocess.run([link[0], "-o", str(Path.cwd() / "fault_cfd"), obj] + link[3:], cwd=build_dir, check=True)


if __name__ == "__main__":
    assert __debug__ and not Path("fault_cfd").exists()
    build()
