"""Replay the three measured defects on a deterministic two-rank cut, then the existing shifts."""
import json
import os
from pathlib import Path
import shlex
import subprocess as sp
work = Path.cwd()
wp = work.parent.parent
source = work.parent / "joint1"
build = Path(os.environ["STUDY"]) / "build"
sp.run(["sha256sum","--quiet","-c","inputs.sha256"],cwd=source,check=True)
driver = work/"driver.cpp"
driver.write_bytes((source/"driver.cpp").read_bytes())
original = (wp/"aft_mpi.inc").read_text()
cut = "const double cut = (g.points.at(323).node.p.x + g.points.at(368).node.p.x) / 2;"
assert original.count(cut) == 1
body = original.replace(cut, """Require(!focus.empty(), "no guide edges");
  double maximum = -1., cut = 0.;
  for (auto e : focus) {
    auto p = g.points.at(e[0]).node.p, q = g.points.at(e[1]).node.p;
    Point mid{(p.x+q.x)/2, (p.y+q.y)/2, (p.z+q.z)/2};
    const auto proj = g.model.ProjectOnSpecificFace(mid,fixture_face,false,false);
    Require(proj.valid && proj.in_trim, "missing cut");
    if (proj.distance > maximum) {maximum = proj.distance; cut = mid.x;}
  }""")
(work/"aft_mpi.inc").write_text(body)
entry = next(r for r in json.loads((build/"compile_commands.json").read_text())
             if r["file"].endswith("/CNativeLocalCore3DPatch.cpp"))
flags = shlex.split(entry["command"])
link = shlex.split(sp.check_output(["../src/ninja", "-t", "commands", "UnitTests/test_driver"],
                                    cwd=build,universal_newlines=True).splitlines()[-1])
binary = work/"partition"
sp.run(flags[:flags.index("-MD")] + ["-I../src/Common/include",str(driver),str(source/"patch.o"),"-o",str(binary)]
       + link[link.index("-Wl,--as-needed"):],cwd=build,check=True)
with open("mpi.sha256","x") as f:
    sp.run(["sha256sum",driver,work/"aft_mpi.inc",source/"patch.o",binary,Path(__file__),work/"partition.sge"],
           check=True,stdout=f)
