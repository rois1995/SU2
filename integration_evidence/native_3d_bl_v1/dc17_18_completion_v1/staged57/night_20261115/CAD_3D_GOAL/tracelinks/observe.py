"""Instrument a copy. Query proxy distances only after recording the original rejection set."""
from pathlib import Path
assert __debug__

def once(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

s=Path("core.inc").read_text()
s=once(s,"  const BVH& dst;", """  const BVH& dst;
  P missing{};
  int level=-1;""")
s=once(s,'''    for (auto index : hit)
      if (!index.t) return false;''','''    for (int i=0;i<3;++i)
      if (!hit[i].t) {
        missing=t[i];
        level=depth;
        return false;
      }''')
needle='if (depth >= 55 || p == t[i] || p == t[j]) {'
s=once(s,needle,needle+'\n      missing=p; level=-depth-1;')
s=once(s,'  bool prove(const Target& source, I tol) {','  bool prove(const Target& source, I tol) {\n    level=-99;')
Path("observed.inc").write_text(s)
s=once(Path("audit.cpp").read_text(),'#include "core.inc"','#include "observed.inc"')
s=once(s,"  size_t i=0,miss=0;",'''  size_t i=0,miss=0;
  struct Failure { size_t face; P point; int depth; };
  std::vector<Failure> failures;''')
s=once(s,'        ++miss;', '''        assert(forward.level!=-99);
        failures.push_back({i,forward.missing,forward.level});
        ++miss;''')
s=once(s,'  return miss ? 5 : 0;',r'''  std::ofstream detail("locations.csv");
  detail.exceptions(std::ios::failbit|std::ios::badbit);
  detail<<"tri,x,y,z,tol,level,cost,allowance,clipped"<<std::endl<<std::setprecision(17);
  for (const auto& f : failures) {
    const auto r=radii.at(f.face);
    const auto x=f.point;
    Hit hit;
    double best=double(Q)*Q;
    proxy.search(x,Q,proxy.nodes.size()-1,hit,best);
    assert(hit.t);
    detail<<f.face;
    for (auto v:x) detail<<','<<v/grid.scale;
    detail<<','<<r/grid.scale<<','<<f.depth<<','<<std::sqrt(best)/grid.scale<<','<<hit.t->error/grid.scale
          <<','<<(hit.t->clip!=nullptr)<<std::endl;
  }
  detail.close();
  return miss ? 5 : 0;''')
Path("observed.cpp").write_text(s)
