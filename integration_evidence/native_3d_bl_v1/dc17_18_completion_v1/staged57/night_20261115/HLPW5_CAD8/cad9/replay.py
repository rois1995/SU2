"""Run current patch code on complete stars. No old/new cell list or replacement skin is read."""
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess

root = Path(os.environ["STUDY"])
build = root / "build"
src = root / "src/Common/src/adaptation/native_local"
work = Path.cwd()
wp = work.parent.parent
volume = wp / "aftplans"
fixture = wp / "aft_patch.cpp"
step = root / "hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
assert __debug__ and "PRIVATE_RIM_INPUT" not in os.environ
assert hashlib.sha256(fixture.read_bytes()).hexdigest()=="39b19fa80acda8c5b7cfbc3bbf59f8e7ca1024cd848ad0d7b74c0f048e37b56b"
assert hashlib.sha256((wp/"aft_mpi.inc").read_bytes()).hexdigest()=="aae69e7f1f9310f00d840daef654fb9098ccd50b909271a1fd1c4482c0bfc9e0"
program, count = re.subn(r"\b7\b", "fixture_face", fixture.read_text())
assert count == 14
program = "static int fixture_face;\n" + program.replace("{fixture_face, SU2NativeGeometry::", "{Id(fixture_face), SU2NativeGeometry::")
program = program.replace("argc == 2", "argc == 3").replace("auto model = CADModel3D::Load", """
  fixture_face = std::stoi(argv[2]);
  Require(fixture_face == 6 || fixture_face == 7, "unexpected support");
  auto model = CADModel3D::Load""")
program = program.replace("o.min_euclidean_tet_ratio = 1e-4;", "o.min_euclidean_tet_ratio = 1.0 / (50 * 5);")
assert program.count("o.min_euclidean_tet_ratio = 1.0 / (50 * 5);") == 1
program = program.replace("  CoreOptions o;", """
  if (fixture_face == 6) {
    std::ifstream fixed("fixed.dat");
    fixed.exceptions(std::ios::badbit | std::ios::failbit);
    size_t records = 0;
    fixed >> records;
    Require(records > 0 && records <= nv, "fixed rows");
    for (size_t i = 0; i < records; ++i) {
      BoundaryPoint p{};
      auto& x = p.node.p;
      auto& b = p.binding;
      fixed >> p.node.id >> b.feature >> b.version >> b.dimension >> b.u >> b.v >> x.x >> x.y >> x.z;
      const auto orig = vertices.at(p.node.id).first;
      Require(x.x == orig.x && x.y == orig.y && x.z == orig.z, "fixed coordinates");
      Require(b.dimension <= 2 && g.points.emplace(p.node.id,p).second, "unexpected binding");
    }
  }
  CoreOptions o;""")
driver = work/"driver.cpp"
driver.write_text(program)
unit = work/"CNativeLocalCore3DPatch.cpp"
entry = next(e for e in json.loads((build/"compile_commands.json").read_text()) if e["file"].endswith("/"+unit.name))
flags = shlex.split(entry["command"])
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
compile_flags = flags[:flags.index("-MD")] + ["-iquote",str(src),"-fdiagnostics-color=never"]
obj = work/"patch.o"
binary = work/"compare"
assert not obj.exists() and not binary.exists()
subprocess.run(compile_flags+["-c",str(unit),"-o",str(obj)],cwd=build,check=True)
subprocess.run(compile_flags+["-I../src/Common/include","-iquote",str(wp),str(driver),str(obj),"-o",str(binary)]
               +link[link.index("-Wl,--as-needed"):],cwd=build,check=True)
inputs = [driver,fixture,wp/"aft_mpi.inc",step,build/"Common/src/libSU2Common.a",binary,unit,*sorted(work.glob("*.inc")),Path(__file__)]
cases = [("vol6p",6),("face6west/vol6p",6),("vol7",7)]
for case, fid in cases:
    inputs.append(volume/case/"aft.dat")
    if fid==6: inputs.append(volume/case/"fixed.dat")
with open("inputs.sha256","x") as out:
    subprocess.run(["sha256sum",*map(str,inputs)],check=True,stdout=out)
for case, fid in cases:
    print("INPUT",case,fid,flush=True)
    subprocess.run([str(binary),str(step),str(fid)],cwd=volume/case,timeout=120,check=True)
