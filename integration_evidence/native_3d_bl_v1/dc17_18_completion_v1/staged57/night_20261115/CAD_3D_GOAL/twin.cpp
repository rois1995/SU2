#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

struct Point { double x, y, z; };
#include "core.inc"

using namespace coverage;
using Seconds = std::chrono::duration<double>;
using Clock = std::chrono::steady_clock;

struct Input : std::ifstream {
  explicit Input(const std::string& path) : std::ifstream(path,std::ios::binary) { exceptions(failbit|badbit); }
  template <class T> T get() {
    T t;
    read(reinterpret_cast<char*>(&t),sizeof t);
    return t;
  }
  void ring(Trim& trim, bool outer, size_t& count) {
    trim.band=get<I>();
    const auto n=get<uint64_t>(), gaps=get<uint64_t>();
    if (outer) count=get<uint64_t>();
    assert(n>=3 && n<=65536 && gaps<=n && count<=MaxTargets);
    for (size_t i=0;i<n;++i) trim.ring.push_back(get<UV>());
    for (size_t i=0;i<gaps;++i) trim.gaps.push_back(get<Param>());
    trim.index(0,n);
  }
  void end() { assert(peek()==EOF); }
};

void test() {
  const I k = 1<<20;
  const P a{0,0,0},b{4*k,0,0},c{4*k,4*k,0};
  Trim t;
  t.ring={{k,0},{4*k,0},{4*k,4*k},{k,4*k}};
  t.index(0,4);
  t.holes.resize(1);
  auto& hole=t.holes.back();
  hole.ring={{2*k,k/2},{3*k,k/2},{3*k,3*k/2},{2*k,3*k/2}};
  hole.index(0,4);
  size_t visits=0;
  Clip cut{&t, {{{0,0},{4*k,0},{4*k,4*k}}}, &visits};
  const BVH tree(Targets{{{a,b,c},0,&cut}});
  assert(tree.find({k,k/4,0},k/8).t);
  assert(!tree.find({k/2,k/4,0},k/8).t);
  assert(!tree.find({5*k/2,k,0},k/8).t);
  assert(tree.find({3*k,2*k,k/8-1},k/8).t);
  assert(!tree.find({3*k,2*k,k/8+1},k/8).t);
  const Hull over_hole{{{3*k/2,k/4},{7*k/2,k/4},{7*k/2,3*k}}};
  const Hull diagonal{{{3*k/2,7*k/5},{7*k/2,17*k/5},{7*k/2,16*k/5}}};
  for (const auto& test : {over_hole,diagonal})
    for (auto v:test) assert(t.classify({v.x,v.x,v.y,v.y})==1);
  assert(!inside(cut,over_hole));
  assert(inside(cut,diagonal));
  Cover punched{tree};
  assert(!punched.prove({{{{3*k/2,k/4,0},{7*k/2,k/4,0},{7*k/2,3*k,0}}},0}, k/16));
  assert(punched.prove({{{{3*k/2,7*k/5,0},{7*k/2,17*k/5,0},{7*k/2,16*k/5,0}}},0}, k/16));
  const BVH flat(Targets{{{a,b,c},0}});
  Cover proof{flat};
  assert(proof.prove({{a,b,c},k-Reserve-1},k));
  assert(!proof.prove({{a,b,c},k-Reserve+1},k));
  const P d{0,4*k,0}, e{4*k,2*k,0}, f{2*k,4*k,0};
  const Targets aligned{{{a,b,c},0},{{a,c,d},0}}, cross{{{a,b,d},0},{{b,c,d},0}};
  const BVH ac(aligned), bd(cross), gap(Targets{{{a,b,e},0},{{a,f,d},0}});
  Cover from_ac{bd}, from_bd{ac}, missing{gap};
  for (const auto& t:aligned) assert(from_ac.prove(t,k/128));
  for (const auto& t:cross) assert(from_bd.prove(t,k/128));
  assert(from_ac.visits==6 && from_bd.visits==6);
  assert(!missing.prove(cross[0],k/128));
  const Target oblique{{{{k,k,0},{3*k,2*k,0},{2*k,3*k,0}}},0};
  Cover joined{bd};
  assert(joined.prove(oblique,k/128) && joined.pairs==1 && joined.visits==3);
  const P b2{4*k,k/4,0}, d2{k/4,4*k,0};
  const BVH slit(Targets{{{a,b,d},0},{{b2,c,d2},0}});
  Cover open{slit};
  for (auto v:oblique.t) assert(slit.find(v,k/128).t);
  assert(!open.prove(oblique,k/128));
  const BVH partial(Targets{{{a,b,c},0,&cut},{{a,c,d},0}});
  const Target across{{{{2*k,3*k,0},{3*k/2,k/4,0},{7*k/2,k/4,0}}},0};
  Cover excluded{partial};
  for (auto v:across.t) assert(partial.find(v,k/128).t);
  assert(!excluded.prove(across,k/128));
}

int main(int argc, char** argv) {
  static_assert(sizeof(Net)==896);
  test();
  assert(argc==3);
  const auto start=Clock::now();
  std::ifstream input(argv[1]);
  std::string row;
  std::getline(input,row);
  assert(row=="tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd");
  Grid grid(2435.);
  Targets wall;
  std::vector<I> radii;
  while (std::getline(input,row)) {
    std::replace(row.begin(),row.end(),',',' ');
    std::istringstream data(row);
    unsigned id,a,b,c,spec;
    double tol;
    data>>id>>a>>b>>c;
    Target face{};
    for (auto& vertex:face.t) {
      Point p;
      data>>p.x>>p.y>>p.z;
      vertex=grid.Position(p);
    }
    data>>spec>>tol;
    assert(data && id==wall.size());
    wall.push_back(face);
    radii.push_back(grid.Radius(tol));
  }
  assert(input.eof() && wall.size()==214110);
  const BVH tree(wall);
  Atlas atlas(grid,tree,grid.Radius(.005));
  size_t nj=0;
  try {
    for (int id=6;id<=32;++id) {
      auto name=std::to_string(id)+".bin";
      Input attr(std::string(argv[2])+"/trim-"+name), nets(std::string(argv[2])+"/net-"+name);
      assert(attr.get<double>()==grid.scale && attr.get<double>()>0 && attr.get<I>()==atlas.goal);
      atlas.radius=attr.get<I>();
      atlas.extra=attr.get<I>();
      assert(atlas.radius>=atlas.goal);
      atlas.trim={};
      atlas.boundaries.emplace_back();
      size_t count=0;
      attr.ring(atlas.trim,true,count);
      atlas.trim.holes.resize(attr.get<uint64_t>());
      for (auto& hole:atlas.trim.holes) attr.ring(hole,false,count);
      attr.end();
      const auto base=atlas.inside.size(), f=atlas.failed, u=atlas.uncertain, v=atlas.inverse.visits;
      for (size_t i=0;i<count;++i) {
        const auto full=nets.get<uint64_t>();
        assert(full<=1);
        atlas.Tile(nets.get<Net>(),full);
        ++nj;
      }
      nets.end();
      atlas.boundaries.back()=std::move(atlas.trim);
      assert(atlas.inside.size()>base);
      std::cout << "surface " << id << " proxies " << atlas.inside.size()-base << " failed " << atlas.failed-f
                << " uncertain " << atlas.uncertain-u << " visits " << atlas.inverse.visits-v << " cumulative "
                << atlas.inverse.visits << " pairs " << atlas.inverse.pairs << " splits " << atlas.splits << " elapsed " << Seconds(Clock::now()-start).count() << std::endl;
    }
  } catch (Incomplete&) {
    std::cout << "inverse incomplete at root " << nj << " count " << atlas.inside.size() << " visits "
              << atlas.inverse.visits << " pairs " << atlas.inverse.pairs << " splits " << atlas.splits << std::endl;
    return 3;
  }
  assert(nj==144098 && atlas.failed>0 && atlas.inside.size()<=MaxTargets);
  std::cout << "inverse total " << atlas.tiles << " failed " << atlas.failed << " uncertain " << atlas.uncertain
            << " proxies " << atlas.inside.size() << " boundary " << atlas.clipped.size() << std::endl;
  const BVH proxy(std::move(atlas.inside));
  Cover forward{proxy};
  size_t i=0,miss=0;
  std::ofstream out("uncovered.csv");
  out.exceptions(std::ios::failbit|std::ios::badbit);
  out << "tri,tol\n";
  try {
    for (;i<wall.size();++i) {
      if (!forward.prove(wall[i],radii[i])) {
        out << i << ',' << radii[i]/grid.scale << '\n';
        ++miss;
      }
      if ((i+1)%20000==0 || i+1==wall.size())
        std::cout << "forward " << i+1 << " failed " << miss << " visits " << forward.visits
                  << " pairs " << forward.pairs << " clip " << atlas.edge_work << " elapsed " << Seconds(Clock::now()-start).count() << std::endl;
    }
  } catch (Incomplete&) {
    std::cout << "forward incomplete at face " << i << " visits " << forward.visits << " pairs " << forward.pairs << " clip " << atlas.edge_work << std::endl;
    return 4;
  }
  out.close();
  assert(miss>0);
}
