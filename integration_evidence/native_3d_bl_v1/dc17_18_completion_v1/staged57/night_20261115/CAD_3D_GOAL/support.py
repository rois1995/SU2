"""Measure the STEP trim enclosure and export the exact integer nets for offline proof work."""
from pathlib import Path
import hashlib

assert __debug__
screen = Path("screen_step.py").read_bytes()
assert hashlib.sha256(screen).hexdigest()=="f34ca1c04b4e09cb566d00aaf707799fb4884f3dc8624c9218b5a2246c8ec59b"
screen = screen.decode()
exec(compile(screen[:screen.index('source += r"""')],"screen_step.py","exec"))
source = "#include <BRepTopAdaptor_FClass2d.hxx>\n#include <Bnd_Box2d.hxx>\n"+source
source += Path("support.inc").read_text()
core = Path("CNativeCADCoverage3D.inc").read_text()
legacy = Path("../step3/CNativeCADCoverage3D.inc").read_text()
start = legacy.index('  int classify(')
old = legacy[start:legacy.index("\n};",start)].replace("classify(","baseline(")
core = core.replace("  int classify(",old+"\n  int classify(")
core = core.replace("struct Atlas {","""struct Atlas {
  std::ofstream out;
  double uv_scale = 0;
  size_t inside_count = 0, boundary = 0, outside = 0, roots = 0, full_count = 0;
  size_t baseline_checks = 0, edge_samples = 0;
  I largest_roundoff = 0;
  void sample(const Net& n, const Handle(Geom_BSplineSurface)& s, double a,double b,double c,double d) {
    for (int i : {0, 5}) for (int j : {0, 5}) {
      const auto p = s->Value(i ? b : a, j ? d : c);
      const auto error = l1(n.c[i][j]-grid.Position({p.X(),p.Y(),p.Z()}));
      largest_roundoff = std::max(largest_roundoff,error);
      ++edge_samples;
    }
  }
  template<class T> void write(const T& t) { out.write(reinterpret_cast<const char*>(&t), sizeof t); }
""")
# Count the interior children needed for a face-specific geometry bound. No mesh witnesses are asserted.
i = core.index("  void Tile(")
j = core.index('\n};\n\n#include "CNativeCADCoverageCharts3D.inc"',i)
core = core[:i]+"""
  void Tile(const Net& n, bool full, int depth=0) {
    Check(depth<=54 && ++splits<=MaxVisits/8);
    if (!depth) {
      write(uint64_t(full));
      write(n);
      full_count += full;
      ++roots;
    }
    const int kind = full ? 1 : trim.classify(n.box);
    if (!full && (roots<3 || splits%1024==0) && baseline_checks<256) {
      int control = trim.baseline(n.box);
      for (const auto& hole : trim.holes) {
        const auto h = hole.baseline(n.box);
        if (h>=0) control=-h;
      }
      if (kind!=0 && kind!=control) throw std::logic_error("Indexed winding mismatch");
      ++baseline_checks;
    }
    if (kind<0) { ++outside; return; }
    bool along;
    const auto flat = n.error(false,along)+extra<=radius/5;
    // A flat affine piece still needs an interior rectangle to be a witness.
    // If none exists yet, bisect the longest physical direction down to the local radius.
    bool need_inside = false;
    if (flat && !kind && !inside_count) {
      Box bounds;
      for (const auto& row : n.c) for (auto v : row) bounds.add(v);
      need_inside = l1(bounds.hi - bounds.lo) > radius;
      n.error(true,along);
    }
    if (flat && !need_inside) {
      if (kind) ++inside_count; else ++boundary;
      ++tiles;
      return;
    }
    Net a,b;
    n.halve(along,a,b);
    Tile(a,kind==1,depth+1);
    Tile(b,kind==1,depth+1);
  }
""" + core[j:]
core = core.replace("void Check(bool ok) {", "int last_line=0;\n#define Check(ok) checkAt((ok),__LINE__)\n"
                    "void checkAt(bool ok,int line) {\n  last_line=line;")
charts = Path("CNativeCADCoverageCharts3D.inc").read_text()
assert charts.count("Outline(face, uv, trim);")==1 and charts.count("apply(net);")==1
charts = charts.replace("        apply(net);","        atlas.sample(net,s,a,b,c,d);\n        apply(net);")
charts = charts.replace("Outline(face, uv, trim);","atlas.uv_scale = uv.scale; Outline(face, uv, trim);")
charts = charts.replace("const auto quad = Outline","atlas.uv_scale = uv.scale; const auto quad = Outline")
assert "atlas.sample(net,s," in charts
tail = screen[screen.index("build = root /"):].replace(
    '(tmp / "CNativeCADCoverage3D.inc").write_text(core)',
    '(tmp / "CNativeCADCoverage3D.inc").write_text(core)\n    (tmp / "CNativeCADCoverageCharts3D.inc").write_text(charts)')
exec(compile(tail,"screen_step.py","exec"))
