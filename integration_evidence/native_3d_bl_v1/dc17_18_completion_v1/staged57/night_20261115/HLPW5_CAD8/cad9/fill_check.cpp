// Read the prescribed outer skin. Ignore both lists of volume tetrahedra in the comparison.
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include "adaptation/CNativeMesh3D.hpp"
#include "adaptation/CNativeCavity3D.hpp"
using namespace SU2Native3D;
using Ids = std::array<Id,3>;
#include "ratio.inc"
#include "CNativeLocalCore3DCADFill.inc"

static void Check(bool ok) {
  if (!ok) throw std::runtime_error("invalid reconstruction");
}
static Ids Key(Ids t) { std::sort(t.begin(),t.end()); return t; }
static auto Skin(const std::vector<Cell>& cells) {
  std::map<Ids,Ids> s;
  for (const auto& cell: cells) {
    auto& t=cell.v;
    Check(Orientation(t[0].p,t[1].p,t[2].p,t[3].p)>0);
    for (auto k : {Ids{1,2,3},Ids{0,3,2},Ids{0,1,3},Ids{0,2,1}}) {
      Ids f{t[k[0]].id,t[k[1]].id,t[k[2]].id};
      auto p=std::min_element(f.begin(),f.end());
      std::rotate(f.begin(),p,f.end());
      if (s.count(Key(f))) {
        std::swap(f[1],f[2]);
        Check(s.at(Key(f))==f);
        s.erase(Key(f));
      } else s[Key(f)]=f;
    }
  }
  return s;
}
static void Run(std::string dir) {
  std::ifstream in(dir+"/aft.dat"), plan(dir+"/proposals.dat");
  size_t nv,nc,nf,ng,last;
  in>>nv>>nc>>nf>>ng>>last;
  Check(bool(in));
  std::map<Id,Point> nodes;
  std::vector<Cell> cells(nc);
  for(size_t i=0;i<nv;++i) {
    Id id;
    in>>id;
    auto& p=nodes[id];
    in>>p.x>>p.y>>p.z;
    in.ignore(4096,'\n');
  }
  for(auto& c:cells) {
    in>>c.id;
    for(auto& n:c.v) {in>>n.id;n.p=nodes.at(n.id);}
    in.ignore(4096,'\n');
  }
  size_t count,label,fid,nold,nnew,rem,add;
  plan>>count>>label>>fid>>nold>>nnew>>rem>>add;
  Check(bool(plan)&&count==1);
  plan.ignore(4096,'\n');
  for(size_t i=0;i<nold+nnew;++i) plan.ignore(4096,'\n');
  std::vector<Ids> remove(rem),fresh(add);
  std::map<std::pair<Id,Id>,unsigned> edges;
  for(auto& t:remove) {
    plan>>t[0]>>t[1]>>t[2];
    for(int i=0;i<3;++i) ++edges[std::minmax(t[i],t[(i+1)%3])];
  }
  for(auto& t:fresh) plan>>t[0]>>t[1]>>t[2];
  Check(bool(plan));
  std::vector<Cell> region,other;
  for(const auto& c:cells) {
    bool affected=false;
    for(const auto& a:c.v) for(const auto& b:c.v)
      if(a.id<b.id && edges[{a.id,b.id}]==2) affected=true;
    (affected?region:other).push_back(c);
  }
  const auto core=region.size();
  auto interface=Skin(region);
  for(unsigned threshold:{2u,1u}) {
  region.resize(core);
  for(const auto& c:other) {
    unsigned shared=0;
    for(const auto& f:Skin({c})) shared+=interface.count(f.first);
    if(shared>=threshold) region.push_back(c);
  }
  auto surface=Skin(region);
  for(auto& t:remove) Check(surface.erase(Key(t))==1);
  for(auto& t:fresh) {
    std::rotate(t.begin(),std::min_element(t.begin(),t.end()),t.end());
    Check(surface.emplace(Key(t),t).second);
  }
  std::vector<Ids> shell;
  for(auto& f:surface) shell.push_back(f.second);
  std::vector<Cell> solution;
  auto start=std::chrono::steady_clock::now();
  const bool solved=CADCavityFill().Solve(region,shell,0.004,solution);
  std::cout<<label<<" base="<<core<<" total="<<region.size()<<" shell="<<shell.size()<<" solved="<<solved
           <<" out="<<solution.size()<<" seconds="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<std::endl;
  if (!solved) continue;
  Check(Skin(solution)==surface);
  unsigned kept=0;
  auto key=[](const Cell& t) {
    std::array<Id,4> k{};
    for(int i=0;i<4;++i) k[i]=t.v[i].id;
    std::sort(k.begin(),k.end());
    return k;
  };
  for(size_t i=0;i<solution.size();++i) {
    auto& t=solution[i].v;
    Check(CADTetRatio(t[0].p,t[1].p,t[2].p,t[3].p)>=0.004);
    for(size_t j=0;j<i;++j) Check(ConformingDisjoint(solution[i],solution[j]));
    for(const auto& old:region) kept+=key(old)==key(solution[i]);
  }
  std::cout<<"interfaces=ok pairs=ok active="<<region.size()-kept<<" retained="<<kept<<std::endl;
  return;
  }
  throw std::runtime_error("no fill");
}
int main(int argc,char** argv) {
  for(int i=1;i<argc;++i) Run(argv[i]);
}
