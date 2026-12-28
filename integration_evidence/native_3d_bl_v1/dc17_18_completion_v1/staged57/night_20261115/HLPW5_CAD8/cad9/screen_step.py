"""Check OCCT chart representations on the 27 active STEP faces without attempting a distance proof."""
import csv
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(os.environ["STUDY"])
work = Path(os.environ["WP"])
step = root / "hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
facets = work / "authority3/initial.csv"
cfg = Path(os.environ["CASE"]) / "run_cad8a_ckpt/config_aft_fix.cfg"
assert __debug__
for path, digest in (
    (step, "13a5ea75499026b9f4799451cd498c6e16a86368a01ffd3204077a9cf782afd9"),
    (facets, "7d6e9249daba2cd96f5556ea594e68239e2024a3b2cfdf459ae36c8f7706f67f"),
    (cfg, "30f8f6517bc415c806446811ef42f5a129220ae27f5f7fac9ad3065424e06906"),
):
    assert hashlib.sha256(path.read_bytes()).hexdigest() == digest
settings = dict(s.split("=", 1) for s in cfg.read_text().splitlines() if s.startswith("ADAP_"))
items = settings["ADAP_HAUSD"].strip(" ()").replace(",", " ").split()
limits = {key: float(d) for key, d in zip(items[::2], items[1::2])}
active = {}
with facets.open() as f:
    for row in csv.reader(f):
        if row[0] == "F":
            fid = int(row[4])
            tol = limits[row[2]]
            active[fid] = min(tol, active.get(fid, tol))
assert len(active) == 27 and min(active.values()) == .005

# Use the same reader and conversion as CADModel3D::Load. The probe ends before any mesh queries.
source = Path("observe_cover.cpp").read_text().split("  std::vector<std::array<Point,3>> wall(")[0]
source = source.replace("IGESControl_Reader", "STEPControl_Reader").replace("1./1000.", "1./25.4")
source = source.replace("  if (reader.ReadFile", "  reader.SetSystemLengthUnit(1.0);\n  if (reader.ReadFile")
source = source.replace("  if (faces.Extent()!=8 || edges.Extent()!=30) return 4;", r"""
  int curves=0;
  for (int i=1;i<=edges.Extent();++i) {
    auto edge=TopoDS::Edge(edges(i));
    double a=0,b=0;
    if (!BRep_Tool::Degenerated(edge) && !BRep_Tool::Curve(edge,a,b).IsNull() && b>a) ++curves;
  }
  std::cout << "faces " << faces.Extent() << " raw edges " << edges.Extent() << " curves " << curves << std::endl;
  if (faces.Extent()!=33 || curves!=144) return 4;""")
source += r"""
  using namespace coverage;
  std::ifstream in(argv[2]);
  int count=0, supported=0;
  int i;
  double tol;
  const Grid grid(2435.);
  const BVH tree(Targets(1));
  while (in >> i >> tol) {
    ++count;
    auto f = TopoDS::Face(faces(i+1));
    FaceRecord rec{f,BRep_Tool::Surface(f),0,0,0,0};
    BRepTools::UVBounds(f,rec.umin,rec.umax,rec.vmin,rec.vmax);
    Atlas a(grid,tree,grid.Radius(.005));
    a.radius=grid.Radius(tol);
    std::cout << "face " << i << " tol " << tol << " type " << rec.surface->DynamicType()->Name();
    try {
      if (auto bs = Handle(Geom_BSplineSurface)::DownCast(rec.surface))
        Spline(a,rec,bs);
      else if (auto p = Handle(Geom_Plane)::DownCast(rec.surface))
        Plane(a,rec,p);
      else throw Incomplete{};
      ++supported;
      std::cout << " domains " << a.tiles << " full " << a.splits;
    } catch (const Incomplete&) {
      std::cout << " unsupported_at " << last_line;
    }
    std::cout << " trim_points " << a.trim.ring.size() << std::endl;
  }
  std::cout << "inputs " << count << " ready_for_subdivision " << supported << std::endl;
  return count==27 && in.eof() ? 0 : 1;
}
"""
core = Path("CNativeCADCoverage3D.inc").read_text()
i, j = core.index("  void Tile("), core.index("  }\n};\n\n#include \"CNativeCADCoverageCharts3D.inc\"")
core = core[:i] + "  void Tile(const Net&, bool full) { ++tiles; splits += full;\n" + core[j:]
core = core.replace("void Check(bool ok) {", "int last_line=0;\n#define Check(ok) checkAt((ok),__LINE__)\n"
                    "void checkAt(bool ok,int line) {\n  last_line=line;")
build = root / "build"
row = next(r for r in json.loads((build/"compile_commands.json").read_text())
           if r["file"].endswith("/CNativeCADReference3D.cpp"))
flags = shlex.split(row["command"])
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
    tmp = Path(temp)
    (tmp / "CNativeCADCoverage3D.inc").write_text(core)
    (tmp / "check.cpp").write_text(source)
    (tmp / "limits.txt").write_text("".join(f"{i} {active[i]}\n" for i in sorted(active)))
    subprocess.run(flags[:flags.index("-MD")] + ["-iquote", str(Path.cwd()), "-O1", str(tmp/"check.cpp"),
                   "-o", str(tmp/"check")] + link[link.index("-Wl,--as-needed"):], cwd=build, check=True)
    subprocess.run([tmp/"check", step, tmp/"limits.txt"], check=True)
