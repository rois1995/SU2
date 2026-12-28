"""Same cropped HLPW volume and private executable for normal selection and two fixed-rim proposals."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
from m6_rim_build import patch_object

build = Path(os.environ["STUDY"])/"build"
src = build.parent/"src/Common/src/adaptation/native_local"
work = Path.cwd()
fixture = work.parent.parent/"aft_patch.cpp"
assert hashlib.sha256(fixture.read_bytes()).hexdigest()=="39b19fa80acda8c5b7cfbc3bbf59f8e7ca1024cd848ad0d7b74c0f048e37b56b"
assert hashlib.sha256(fixture.with_name("aft_mpi.inc").read_bytes()).hexdigest()=="aae69e7f1f9310f00d840daef654fb9098ccd50b909271a1fd1c4482c0bfc9e0"
assert __debug__ and "PRIVATE_RIM_INPUT" not in os.environ and not Path("compare").exists()
program = fixture.read_text()
import re
program, count = re.subn(r"\b7\b", "fixture_face", program)
assert count == 14
program = "static int fixture_face;\n"+program
program = program.replace("{fixture_face, SU2NativeGeometry::", "{Id(fixture_face), SU2NativeGeometry::")
program = program.replace("argc == 2", "argc == 3").replace("auto model = CADModel3D::Load", """
  fixture_face = std::stoi(argv[2]);
  Require(fixture_face == 6 || fixture_face == 7, "unexpected support");
  auto model = CADModel3D::Load""")
settings = {
    "  CoreOptions o;": '\n  std::ifstream fixed("fixed.dat");\n  fixed.exceptions(std::ios::badbit | std::ios::failbit);\n  size_t records = 0;\n  fixed >> records;\n  Require(records > 0 && records <= nv, "fixed rows");\n  for (size_t i = 0; i < records; ++i) {\n    BoundaryPoint p{};\n    auto& x = p.node.p;\n    auto& b = p.binding;\n    fixed >> p.node.id >> b.feature >> b.version >> b.dimension >> b.u >> b.v >> x.x >> x.y >> x.z;\n    auto orig = vertices.at(p.node.id).first;\n    Require(x.x == orig.x && x.y == orig.y && x.z == orig.z, "fixed point coordinates");\n    Require(b.dimension <= 2 && g.points.emplace(p.node.id,p).second, "unexpected binding");\n  }\n  CoreOptions o;',
    "o.min_euclidean_tet_ratio = 1e-4;": "o.min_euclidean_tet_ratio = 1.0 / (50 * 5);",
    "for (bool selective : {false, true}) {": "for (bool proposal : {false, true}) {",
    'std::cout << "SELECTIVE " << selective': 'std::cout << "SUPPLIED_PLANS " << proposal',
    "auto accepted = SurfaceFixtureAccess::Replay(m, geometry, ids, 4 * owned.size(), selective);":
        """const bool first = proposal && step==1;
      if (first) Require(setenv("PRIVATE_RIM_INPUT","1",1)==0,"set mode");
      auto accepted = SurfaceFixtureAccess::Replay(m, geometry, ids, 4 * owned.size(), !first);
      if (first) Require(unsetenv("PRIVATE_RIM_INPUT")==0,"reset mode");"""
}
for old,new in settings.items():
    assert program.count(old)==1,old
    program=program.replace(old,new)
entry = next(e for e in json.loads((build/"compile_commands.json").read_text())
             if e["file"].endswith("/CNativeLocalCore3DPatch.cpp"))
flags = shlex.split(entry["command"])
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=work) as tmp:
    source = Path(tmp)/"aft.cpp"
    source.write_text(program)
    patch = patch_object(build, src, Path(tmp), compare=True)
    subprocess.run(flags[:flags.index("-MD")] + ["-I"+str(src), "-I../src/Common/include",
                   "-iquote",str(fixture.parent),str(source),patch,"-o",str(work/"compare")] +
                   link[link.index("-Wl,--as-needed"):],cwd=build,check=True)
