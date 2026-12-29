"""Use the stored CAD nets to exercise construction probes or both continuous proofs."""
from pathlib import Path
import sys
unit = Path(sys.argv[1])
core, sep, _ = unit.read_text().partition('#include "CNativeCADCoverageCharts3D.inc"')
assert sep
Path("core.inc").write_text(core+'\n} }\n')
src = Path(__file__).with_name('proof.cpp').read_text()
def replace(a,b):
    global src
    assert src.count(a)==1, a
    src = src.replace(a,b)
replace("assert(argc==3);",'''assert(argc==5);
  const bool survey=std::string(argv[4])=="survey";
  assert(survey || std::string(argv[4])=="prove");''')
replace("==214110","==std::stoul(argv[3])")
replace("  size_t nj=0;",'''  WallGaps gaps{1280,0.,{}};
  if (survey) atlas.gaps=&gaps;
  size_t nj=0;''')
replace("      atlas.trim={};",'''      gaps.tolerance=0;
      for(double d : {.005,.01,.02,.05}) if(atlas.radius==grid.Radius(d)) gaps.tolerance=d;
      assert(gaps.tolerance>0);''')
replace('      atlas.boundaries.back()=std::move(atlas.trim);','')
src = src.replace('atlas.trim', 'atlas.boundaries.back()')
replace("f=atlas.failed, u=atlas.uncertain, ","")
replace('assert(atlas.inside.size()>base);','assert(survey || atlas.inside.size()>base);')
replace('''" failed " << atlas.failed-f
                << " uncertain " << atlas.uncertain-u''','''" witnesses " << gaps.peaks.size()''')
replace('atlas.failed>0 && ', '')
replace('''" failed " << atlas.failed << " uncertain " << atlas.uncertain''','''" witnesses " << gaps.peaks.size()''')
replace('  const BVH proxy',r'''  if (survey) {
    std::ofstream out("gaps.csv");
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out << "tri,tol,x,y,z,ratio\n" << std::setprecision(17);
    for (size_t i=0;i<wall.size();++i) {
      auto hit=gaps.peaks.find(wall[i].t);
      if (hit==gaps.peaks.end()) continue;
      const auto& sample=hit->second;
      assert(sample.ratio>1.);
      out << i << ',' << sample.tolerance;
      for (auto v:sample.p) out << ',' << v/grid.scale;
      out << ',' << sample.ratio << '\n';
      gaps.peaks.erase(hit);
    }
    out.close();
    assert(gaps.peaks.empty());
    return 0;
  }
  const BVH proxy''')
replace('assert(miss>0);','return miss ? 5 : 0;')
Path("audit.cpp").write_text("#include <map>\n#include <iomanip>\n"+src)
