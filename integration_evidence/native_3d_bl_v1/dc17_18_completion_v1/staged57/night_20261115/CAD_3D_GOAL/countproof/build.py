"""Instrument a copy. Query proxy distances only after recording the original rejection set."""
from pathlib import Path
assert __debug__

def once(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

s=Path("candidate.inc").read_text().split('#include "CNativeCADCoverageCharts3D.inc"')[0]+"} }\n"
s=once(s,"  const BVH& dst;\n  size_t visits = 0;", """  const BVH& dst;
  size_t visits = 0;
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
s=once(s,'      work = forward.visits;',r'''      work = forward.visits;
      if (count>1) {
        std::cout << "Coarse visits=" << work << " clip=" << edge_work << " panels=" << count
                  << " open=" << open.size() << " tiles=" << tiles << " targets=" << proxy.t.size()
                  << " splits=" << splits << " inverse=" << inverse.visits << std::endl;
        assert(count==168649 && open.size()==13 && open.front()==3380 && work==133313181 &&
               edge_work==28027814 && splits==2465992 && proxy.t.size()==1014708 && inverse.visits==37646604);
      }''')
s=once(s,'    for (auto i : open) Check(forward.prove(wall(i), tolerance(i)));',r'''    assert(forward.visits==work);
    std::map<size_t,P> miss;
    for (auto i : open) {
      auto valid=forward.prove(wall(i),tolerance(i));
      if (!valid) miss[i]=forward.missing;
      if (count>1)
        std::cout<<"Check panel="<<i<<" complete="<<valid<<" level="<<forward.level<<" visits="<<forward.visits
                 <<" clips="<<edge_work<<std::endl;
    }
    if (count>1) {
      assert(forward.visits==133313181+43883);
      std::cout<<"Local targets="<<proxy.t.size()<<" open="<<miss.size()<<" visits="<<forward.visits
               <<" clip="<<edge_work<<" splits="<<splits<<" inverse="<<inverse.visits<<std::endl;
      for (const auto& pair:miss) {
        double best=double(Q)*Q;
        Hit h;
        proxy.search(pair.second,Q,proxy.nodes.size()-1,h,best);
        std::cout << std::setprecision(17) << "Missing "<<pair.first;
        for (auto c:pair.second) std::cout<<' '<<c/grid.scale;
        std::cout<<" tol="<<tolerance(pair.first)/grid.scale<<" bound="<<std::sqrt(best)/grid.scale
                 <<" error="<<(h.t ? h.t->error/grid.scale : -1.)<<std::endl;
      }
    }
    Check(miss.empty());''')
s=once(s,"if (!ok) throw Incomplete{};",'''if (!ok) {
    std::cerr<<"Incomplete"<<std::endl;
    throw Incomplete{};
  }''')
s=once(s,'void Check(bool ok) {','void Check(bool ok,int line=__builtin_LINE()) {')
s=once(s,'std::cerr<<"Incomplete"','std::cerr<<"Incomplete line "<<line')
Path('core.inc').write_text(s)
r=Path("reader.cpp").read_text()
assert r.count("int main(")==1
r=once(r,"  assert(!missing.prove(cross[0],k/128));",'''  assert(!missing.prove(cross[0],k/128));
''' + Path("example.inc").read_text())
r=once(r,'  try {\n    for (int id=6;', '''  auto load=[&] {
    nj=0;
    for (int id=6;''')
r=once(r,'      assert(survey || atlas.inside.size()>base);','      assert(atlas.pending || survey || atlas.inside.size()>base);')
r=once(r,'  } catch (Incomplete&) {\n    std::cout << "inverse incomplete', '''    assert(nj==144098);
  };
  try {
    load();
  } catch (Incomplete&) {
    std::cout << "inverse incomplete''')
r=r[:r.index('  if (survey) {\n    std::ofstream out')]+'''  assert(!survey && atlas.tiles==865253);
  try {
    atlas.Forward(wall.size(),[&](size_t i){ return wall.at(i); },[&](size_t i){ return radii.at(i); },load);
  } catch (Incomplete&) {
    std::cout<<"Rejected splits="<<atlas.splits<<" targets="<<atlas.inside.size()<<" clip="<<atlas.edge_work<<std::endl;
    return 5;
  }
  std::cout<<"Both directions proved in "<<Seconds(Clock::now()-start).count()<<std::endl;
}
'''
Path('proof.cpp').write_text(r)
