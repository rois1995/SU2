#include "CNativeLocalBL3D.hpp"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
using namespace SU2Native3D;
using Triangle = std::array<uint32_t, 3>;
using SU2NativeLocal3D::WallSurfaceMesh;
bool IsPositiveTet(Point a, Point b, Point c, Point d) { return Orientation(a,b,c,d)>0; }
#include "sequence.inc"

struct Input {
  WallSurfaceMesh wall;
  std::vector<Point> above;
  std::vector<uint8_t> active;
  std::vector<unsigned> first;
  std::vector<double> mid,zero;
  std::vector<std::vector<uint32_t>> incident;
  unsigned Run(AdvanceSchedule& s, unsigned k, const Triangle& t, int expected) {
    const auto key=[&](uint32_t v){return s.Key(k,v,mid[v]);};
    const auto original=s.revised;
    const auto take=s.Recover(k,t,wall,incident,active,mid,zero,above);
    if(k==1||expected<0) assert(original==s.revised);
    const auto kept=std::count(take.begin(),take.end(),true);
    assert(kept==std::max(0,expected));
    if(k==1||expected<0) return 0;
    for(unsigned j=0;j<3;++j) active.at(t[j])=take[j];
    // Independently emit the cells under the chosen order on both sides of each lateral face.
    for(auto f:wall.triangles) {
      auto a=f;
      std::sort(a.begin(),a.end(),[&](uint32_t u,uint32_t v){return key(u)<key(v);});
      Point p[]{wall.coords[f[0]],wall.coords[f[1]],wall.coords[f[2]]};
      for(auto v:a) if(active.at(v)) {
        assert(Orientation(p[0],p[1],p[2],above[v])>0);
        p[std::find(f.begin(),f.end(),v)-f.begin()]=above[v];
      }
    }
    std::set<std::pair<double,unsigned>> ranks;
    for(unsigned v=0;v<first.size();++v) assert(ranks.insert(key(v)).second);
    return kept;
  }
};

void Controls() {
  Input p;
  for(unsigned i:{0,4}) {
    const double x=i;
    p.wall.coords.insert(p.wall.coords.end(),{{x,0,0},{x+1,0,0},{x,1,0},{x+1,-1,0}});
    p.above.insert(p.above.end(),{{x+1.4,0,1},{x+1,0,.5},{x,1,1},{x+1,-1,1}});
    p.wall.triangles.push_back({i,i+1,i+2});
    p.wall.triangles.push_back({i+1,i,i+3});
    p.first.insert(p.first.end(),{i,i+1,i+2,i+3});
    p.active.insert(p.active.end(),{1,1,0,0});
  }
  p.mid.assign(8,1.);
  p.zero.assign(8,0.);
  p.incident.resize(8);
  for(unsigned j=0;j<4;++j)
    for(auto v:p.wall.triangles[j]) p.incident[v].push_back(j);
  AdvanceSchedule seq{p.first};
  // This control has two disjoint failures. Activate them one at a time.
  p.active[4]=p.active[5]=0;
  p.Run(seq,1,p.wall.triangles[0],0);
  p.Run(seq,2,p.wall.triangles[0],2);
  p.active[4]=p.active[5]=1;
  p.Run(seq,2,p.wall.triangles[2],2);
  assert(seq.Key(2,1,1)<seq.Key(2,0,1)&&seq.Key(2,5,1)<seq.Key(2,4,1));
  assert(seq.Key(3,0,1)<seq.Key(3,1,1));
  p.active[4]=p.active[5]=0;
  p.above[1]=p.wall.coords[1];
  p.Run(seq,3,p.wall.triangles[0],1);
  p.above[0].z=-1.;
  p.Run(seq,4,p.wall.triangles[0],0);
}

void Check(std::string dir) {
  std::ifstream input(dir+"/slabs.csv"),reference(dir+"/schedules.csv");
  assert(input&&reference);
  std::string line,truth;
  std::getline(reference,truth);
  unsigned groups=0,stops=0,recovered=0;
  while(std::getline(reference,truth)) {
    std::istringstream ref(truth);
    std::string col[9];
    for(auto& c:col) assert(std::getline(ref,c,','));
    const auto k=std::stoul(col[0]), panel=std::stoul(col[2]);
    std::map<unsigned,unsigned> ids;
    Input data;
    Triangle seed{};
    for(unsigned j=0;j<std::stoul(col[7]);++j) {
      Triangle t;
      unsigned f=0;
      for(auto& index:t) {
        assert(std::getline(input,line));
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream r(line);
        unsigned layer,retry,s,v,a,o;
        double middle,anchor,h;
        Point x,y;
        assert(r>>layer>>retry>>s>>f>>v>>a>>o>>middle>>anchor>>h>>x.x>>x.y>>x.z>>y.x>>y.y>>y.z);
        assert(k==layer&&panel==s&&std::stoul(col[1])==retry);
        auto it=ids.emplace(v,ids.size());
        index=it.first->second;
        if(it.second) {
          data.first.push_back(o);
          data.active.push_back(a);
          data.wall.coords.push_back(x);
          data.above.push_back(y);
          data.mid.push_back(middle);
          data.zero.push_back(0.);
          data.incident.emplace_back();
        }
        data.incident[index].push_back(j);
      }
      data.wall.triangles.push_back(t);
      if(f==panel) seed=t;
    }
    assert(seed[0]!=seed[1] && seed[1]!=seed[2] && seed[0]!=seed[2]);
    for(auto v:seed) stops+=data.active[v];
    ++groups;
    AdvanceSchedule seq{data.first};
    recovered+=data.Run(seq,k,seed,std::stoi(col[4]));
  }
  assert(groups&&stops&&!std::getline(input,line));
  std::cout<<dir<<" groups="<<groups<<" stops="<<stops<<" local="<<recovered<<std::endl;
}
int main(int argc,char** argv) {
  Controls();
  for(int j=1;j<argc;++j) Check(argv[j]);
  std::cout<<"checked "<<argc-1<<" cases and sign, first level, both sides, repeated order controls"<<std::endl;
}
