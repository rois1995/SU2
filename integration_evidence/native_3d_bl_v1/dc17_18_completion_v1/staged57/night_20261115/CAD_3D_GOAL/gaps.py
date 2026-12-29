"""Replay continuous coverage using archived STEP nets. Keep every failure, including failures at trims."""
from pathlib import Path
import sys

home = Path(__file__).resolve().parent
assert __debug__
unit = Path(sys.argv[1]).read_text().split('#include "CNativeCADCoverageCharts3D.inc"')[0] + '} }\n'
driver = (home / 'proof.cpp').read_text()


def once(text, key, new):
    assert text.count(key) == 1, key
    return text.replace(key, new)


unit = once(unit, 'struct Atlas {', r'''
std::map<Tri,size_t> indices;
std::ofstream leaves;

struct Atlas {
  size_t failed = 0, uncertain = 0;
  int face = -1;
  void log(const Net& n, int depth, int kind, I error) {
    if (failed + uncertain == 0) {
      auto x = n.c[0][0];
      std::cout << std::setprecision(17) << "first: face=" << face << " depth=" << depth << " scale=" << grid.scale
                << " x=" << x[0]/grid.scale << ' ' << x[1]/grid.scale << ' ' << x[2]/grid.scale
                << " error=" << error/grid.scale << " reserve=" << Reserve/grid.scale << std::endl;
      assert(depth==24 && kind==1 && grid.Position({858.54766809381545,93.507902236655354,142.78001906909049})==x);
    }
    kind ? ++failed : ++uncertain;
    // Keep the four corners, four edge midpoints and center. Use the same nearest-panel index as the proof BVH.
    Net l,r,ll,lr,rl,rr;
    n.halve(true,l,r);
    l.halve(false,ll,lr);
    r.halve(false,rl,rr);
    double max_d = -1;
    P top{};
    size_t nearest = SIZE_MAX;
    for (auto p : {ll.c[0][0], ll.c[0][5], lr.c[0][5], ll.c[5][0], ll.c[5][5], lr.c[5][5],
                   rl.c[5][0], rl.c[5][5], rr.c[5][5]}) {
      auto hit = inverse.dst.find(p,2*radius);
      assert(hit.t && !hit.t->clip && !hit.t->error);
      const auto& t = hit.t->t;
      auto w = project(p,t);
      double d2=0;
      for (int j=0;j<3;++j) {
        double z=(p[j]-t[0][j]) - w.b*(t[1][j]-t[0][j]) - w.c*(t[2][j]-t[0][j]);
        d2+=z*z;
      }
      const double d=std::sqrt(d2);
      if (d>max_d) {
        max_d=d;
        top=p;
        nearest=indices.at(t);
      }
    }
    leaves << face << ',' << depth << ',' << kind << ',' << nearest << ',' << max_d/grid.scale << ','
           << radius/grid.scale << ',' << error/grid.scale << ',' << Reserve/grid.scale << ','
           << top[0]/grid.scale << ',' << top[1]/grid.scale << ',' << top[2]/grid.scale << '\n';
  }
''')
unit = once(unit, '      Check(!stop && depth < 48);', '''      if (stop || depth >= 48) {
        log(n,depth,kind,error);
        // A failed leaf has no certified proxy. Continue to inventory the other supports only.
        return;
      }''')
driver = '#include <map>\n#include <iomanip>\n' + driver
driver = once(driver, 'wall.size()==214110','wall.size()==168040')
driver = once(driver, '  const BVH tree(wall);', '''  for (size_t i=0;i<wall.size();++i) assert(indices.emplace(wall[i].t,i).second);
  leaves.open("leaves.csv");
  leaves.exceptions(std::ios::failbit|std::ios::badbit);
  leaves << "face,depth,kind,tri,d,tol,error,reserve,x,y,z\\n" << std::setprecision(17);
  const BVH tree(wall);''')
driver = once(driver, '      atlas.trim={};', '      atlas.face=id;')
driver = once(driver, '      atlas.boundaries.back()=std::move(atlas.trim);', '      leaves.flush();')
driver = driver.replace('atlas.trim', 'atlas.boundaries.back()')
driver = once(driver, '      atlas.boundaries.emplace_back();',
              '      atlas.inside.clear(); // Per-face inventory only.\n      atlas.boundaries.emplace_back();')
driver = driver[:driver.index('  assert(nj==144098')] + '''  leaves.close();
  assert(nj == 144098 && atlas.failed>0);
  std::cout << "inventory roots " << nj << " resolved tiles " << atlas.tiles << " interior " << atlas.failed
            << " boundary " << atlas.uncertain << " projected records " << 2*atlas.tiles << std::endl;
}
'''
Path('core.inc').write_text(unit)
Path('audit.cpp').write_text(driver)
