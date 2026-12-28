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
    const auto bs = Handle(Geom_BSplineSurface)::DownCast(rec.surface);
    if (!bs) continue;
    const int nu = bs->NbUKnots(), nv = bs->NbVKnots();
    const double u0 = bs->UKnot(1), u1 = bs->UKnot(nu), v0 = bs->VKnot(1), v1 = bs->VKnot(nv);
    const double us = std::min(bs->UKnot(2)-u0,u1-bs->UKnot(nu-1));
    const double vs = std::min(bs->VKnot(2)-v0,v1-bs->VKnot(nv-1));
    double gap = 0, gap3 = 0, over = 0, outside = 0, outside_ends = 0, box_gap3 = 0;
    int count_edge = 0;
    auto outside_ratio = [&](gp_Pnt2d p) {
      return std::max(std::max(u0-p.X(),p.X()-u1)/us, std::max(v0-p.Y(),p.Y()-v1)/vs);
    };
    auto point = [&](gp_Pnt2d p) { return bs->Value(p.X(),p.Y()); };
    f.Orientation(TopAbs_FORWARD);
    gp_Pnt2d first, previous;
    auto join = [&](gp_Pnt2d p) {
      gap = std::max(gap, previous.Distance(p));
      gap3 = std::max(gap3, point(previous).Distance(point(p)));
    };
    for (BRepTools_WireExplorer e(BRepTools::OuterWire(f),f);e.More();e.Next()) {
      double lo,hi;
      auto curve = BRep_Tool::CurveOnSurface(e.Current(),f,lo,hi);
      gp_Pnt2d begin=curve->Value(lo), end=curve->Value(hi);
      if (e.Current().Orientation()==TopAbs_REVERSED) std::swap(begin,end);
      if (!count_edge++) first=begin;
      else join(begin);
      previous=end;
      for (const auto& p : {begin,end}) {
        outside_ends = std::max(outside_ends,outside_ratio(p));
        const gp_Pnt2d clipped(std::clamp(p.X(),u0,u1), std::clamp(p.Y(),v0,v1));
        box_gap3 = std::max(box_gap3,point(p).Distance(point(clipped)));
      }
      if (auto t=Handle(Geom2d_TrimmedCurve)::DownCast(curve)) curve=t->BasisCurve();
      if (auto spline=Handle(Geom2d_BSplineCurve)::DownCast(curve)) {
        const int n=spline->NbKnots();
        over=std::max({over,(spline->Knot(1)-lo)/(spline->Knot(2)-spline->Knot(1)),
                      (hi-spline->Knot(n))/(spline->Knot(n)-spline->Knot(n-1))});
        for (int k=1;k<=spline->NbPoles();++k) outside=std::max(outside,outside_ratio(spline->Pole(k)));
      }
    }
    if (!count_edge || us<=0 || vs<=0) return 7;
    join(first);
    std::cout << "bounds " << i << " spans " << (nu-1)*(nv-1) << " edges " << count_edge
              << " gap " << gap << " gap3 " << gap3 << " extra " << over << " hull " << outside
              << " tips " << outside_ends << " box3 " << box_gap3 << " band " << a.trim.band << std::endl;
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
