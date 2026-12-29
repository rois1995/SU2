#include <fstream>
#include <set>
#include <tuple>

namespace terminal {
using Id = uint64_t;
using Edge = std::array<Id,2>;
using Tet = std::array<Id,4>;
constexpr Id First = Id(1)<<63;
constexpr double Limit = 1.8;
constexpr std::array<Edge,6> sides = {{{0,1},{0,2},{0,3},{1,2},{1,3},{2,3}}};

struct Parent {
  Tet ids;
  Tetrahedron x;
  std::array<Tensor,4> m;
  Id layer, owner, terminal, fixed, bridge, flags;
};
static_assert(sizeof(Parent)==46*sizeof(Id));

Edge key(const Parent& p,unsigned k) {
  const auto i=p.ids[sides[k][0]],j=p.ids[sides[k][1]];
  return {std::min(i,j),std::max(i,j)};
}

struct Cut {
  Id id=0;
  Edge ends;
  double length=0.,t=0.;
  std::vector<Edge> link;
  std::vector<std::array<double,2>> rates;
  uint64_t ranks=0;
  bool blocked=false,bl=false,outer=false,bridge=false,marked=false;

  void add(const Parent& p,unsigned k) {
    auto i=sides[k][0],j=sides[k][1];
    if (p.ids[i]>p.ids[j]) std::swap(i,j);
    ends={p.ids[i],p.ids[j]};
    unsigned a=0;
    while(a==i || a==j) ++a;
    const unsigned b=6-i-j-a;
    const bool odd=((i>j)+(i>a)+(i>b)+(j>a)+(j>b))%2;
    link.push_back(odd ? Edge{p.ids[b],p.ids[a]} : Edge{p.ids[a],p.ids[b]});
    rates.push_back({NormSquared(p.x[i],p.x[j],p.m[i]),NormSquared(p.x[i],p.x[j],p.m[j])});
    blocked|=p.layer==1 || (p.fixed&(1u<<k));
    bl|=p.layer>0;
    outer|=p.layer==0;
    bridge|=bool(p.bridge&(1u<<k));
    ranks|=Id(1)<<p.owner;
  }

  bool closed() const {
    // The oriented link must be one cycle, including all owners on both sides.
    if(link.size()<3) return false;
    std::map<Id,Id> next;
    for(const auto& e:link) if(!next.emplace(e[0],e[1]).second) return false;
    auto u=link.front()[0];
    while(!next.empty()) {
      auto hit=next.find(u);
      if(hit==next.end()) return false;
      u=hit->second;
      next.erase(hit);
    }
    return u==link.front()[0];
  }

  void balance() {
    // The P1 integral increases strictly on the left and decreases on the right.
    auto arc=[](double a,double b) {
      return (2./3.)*(a+b+std::sqrt(a*b))/(std::sqrt(a)+std::sqrt(b));
    };
    double lo=0.,hi=1.;
    do {
      t=(lo+hi)*.5;
      if(t==lo || t==hi) break;
      double left=0.,right=0.;
      for(const auto& r:rates) {
        const double mid=(1.-t)*r[0]+t*r[1];
        left=std::max(left,t*arc(r[0],mid));
        right=std::max(right,(1.-t)*arc(mid,r[1]));
      }
      if(left<right) lo=t;
      else hi=t;
    } while(true);
    if(!(t>0 && t<1)) throw std::runtime_error("Invalid chord parameter");
  }
};

struct Vertex {
  Id id;
  Point x;
  Tensor m;
};

Vertex sample(Vertex a,Vertex b,const Cut& cut) {
  if(a.id>b.id) std::swap(a,b);
  if(a.id!=cut.ends[0] || b.id!=cut.ends[1]) throw std::runtime_error("Wrong edge");
  const auto mix=[&](double u,double v) {return (1.-cut.t)*u+cut.t*v;};
  return {cut.id,{mix(a.x.x,b.x.x),mix(a.x.y,b.x.y),mix(a.x.z,b.x.z)},
          {mix(a.m.xx,b.m.xx),mix(a.m.xy,b.m.xy),mix(a.m.xz,b.m.xz),
           mix(a.m.yy,b.m.yy),mix(a.m.yz,b.m.yz),mix(a.m.zz,b.m.zz)}};
}

double ratio(const Tetrahedron& x) {
  const auto ab=Sub(x[1],x[0]),ac=Sub(x[2],x[0]),ad=Sub(x[3],x[0]);
  const auto bc=Sub(x[2],x[1]),bd=Sub(x[3],x[1]),cd=Sub(x[3],x[2]);
  const double area=std::max({Norm(Cross(bc,bd)),Norm(Cross(ac,ad)),Norm(Cross(ab,ad)),Norm(Cross(ab,ac))});
  const double length=std::max({Norm(ab),Norm(ac),Norm(ad),Norm(bc),Norm(bd),Norm(cd)});
  return area>0 && length>0 ? std::abs(Dot(ab,Cross(ac,ad)))/(area*length) : 0.;
}

struct Quality {
  double q,j,length,euclidean;
  unsigned flags() const {
    return unsigned(q<MinimumMeanRatio)+2u*(j<MinimumScaledJacobian)+4u*(length>Limit);
  }
};
Quality measure(const Tetrahedron& x,const std::array<const Tensor*,4>& m) {
  const auto a=CheckedShape(x,m);
  double length=0.;
  for(auto [i,j]:sides)
    length=std::max(length,MetricLength(x[i],x[j],*m[i],*m[j]));
  return {a.mean_ratio,a.minimum_scaled_jacobian,length,ratio(x)};
}

using Local = std::array<unsigned,4>;
struct Children {
  std::array<Local,8> cells = {{{0,1,2,3}}};
  std::array<unsigned,8> flags{};
  unsigned count=1, bad=0, reasons=0;
};
enum Refusal { Sign=1, Physical=2, Shape=4, Size=8, Number=16 };

struct Stencil {
  Id parent;
  Quality old;
  std::array<Cut*,6> cut{};
  std::array<Vertex,10> point{};
  std::array<unsigned,6> order{};
  unsigned n=0;
  uint64_t known=1, feasible=1;

  Stencil(Id i,const Parent& p) : parent(i) {
    std::array<const Tensor*,4> m;
    for(unsigned a=0;a<4;++a) {
      point[a]={p.ids[a],p.x[a],p.m[a]};
      m[a]=&point[a].m;
    }
    old=measure(p.x,m);
    if(old.flags()!=p.flags || !(Orientation(p.x[0],p.x[1],p.x[2],p.x[3])>0))
      throw std::runtime_error("Parent sign or metric mismatch at slot "+std::to_string(i));
    if(p.layer) old.euclidean=0.;
  }

  void attach(unsigned k,Cut& c) {
    cut[k]=&c;
    order[n++]=k;
    point[k+4]=sample(point[sides[k][0]],point[sides[k][1]],c);
  }

  void sort() {
    // All tets that contain a given face restrict to the same order on its three sides.
    std::sort(order.begin(),order.begin()+n,[&](unsigned a,unsigned b) {
      if(cut[a]->length!=cut[b]->length) return cut[a]->length>cut[b]->length;
      return cut[a]->ends<cut[b]->ends;
    });
  }

  unsigned mask() const {
    unsigned result=0;
    for(unsigned i=0;i<n;++i) if(cut[order[i]]->marked) result|=1u<<order[i];
    return result;
  }

  Children build(unsigned marks) const {
    Children out;
    for(unsigned i=0;i<n;++i) {
      const auto k=order[i];
      if(!(marks&(1u<<k))) continue;
      const auto stop=out.count;
      for(unsigned j=0;j<stop;++j) {
        auto& t=out.cells[j];
        const auto [a,b]=sides[k];
        const auto u=std::find(t.begin(),t.end(),a);
        const auto v=std::find(t.begin(),t.end(),b);
        if(u==t.end() || v==t.end()) continue;
        if(out.count>=out.cells.size()) throw std::runtime_error("Unexpected chord template");
        auto& other=out.cells[out.count++];
        other=t;
        other[u-t.begin()]=k+4;
        *v=k+4;
      }
    }
    for(unsigned i=0;i<out.count;++i) {
      Tetrahedron x;
      std::array<const Tensor*,4> m;
      for(unsigned j=0;j<4;++j) {
        const auto& v=point[out.cells[i][j]];
        x[j]=v.x;
        m[j]=&v.m;
      }
      if(!(Orientation(x[0],x[1],x[2],x[3])>0)) {
        out.reasons|=Sign;
        continue;
      }
      const auto a=measure(x,m);
      if(a.euclidean<std::min(1./(50*5),old.euclidean)) out.reasons|=Physical;
      if(a.q<std::min(old.q,MinimumMeanRatio) || a.j<std::min(old.j,MinimumScaledJacobian)) out.reasons|=Shape;
      if(a.length>std::max(old.length,Limit)) out.reasons|=Size;
      out.flags[i]=a.flags();
      out.bad+=bool(out.flags[i]);
    }
    if(out.bad>bool(old.flags())) out.reasons|=Number;
    return out;
  }

  unsigned choose(std::array<Id,32>& statistics) {
    const unsigned active=mask();
    unsigned best=0;
    for(unsigned s=active;s;s=(s-1)&active) {
      if(__builtin_popcount(s)<__builtin_popcount(best)) continue;
      const Id bit=Id(1)<<s;
      if(!(known&bit)) {
        const auto trial=build(s);
        ++statistics[trial.reasons];
        known|=bit;
        if(!trial.reasons) feasible|=bit;
      }
      if(!(feasible&bit)) continue;
      if(s==active) return active;
      if(__builtin_popcount(s)>__builtin_popcount(best)) best=s;
      else {
        for(unsigned j=0;j<n;++j) if((s^best)&(1u<<order[j])) {
          if(s&(1u<<order[j])) best=s;
          break;
        }
      }
    }
    return best;
  }
};

template<class T>
void write(std::ofstream& stream,const T& item) {
  stream.write(reinterpret_cast<const char*>(&item),sizeof(T));
  if(!stream) throw std::runtime_error("Cannot save terminal star");
}
void solve(const Parent* cells,Id size) {
  std::map<Edge,Cut> cuts;
  // Include all incident sides when balancing even if one of them is below the gate.
  for(Id j=0;j<size;++j) {
    const auto& p=cells[j];
    if(!p.terminal || p.owner>=64) throw std::runtime_error("Invalid band");
    if(!(p.flags&4)) continue;
    for(unsigned k=0;k<6;++k) {
      const auto [a,b]=sides[k];
      if(!(p.terminal&((1u<<a)|(1u<<b)))) continue;
      const double length=MetricLength(p.x[a],p.x[b],p.m[a],p.m[b]);
      if(length>Limit) {
        auto& item=cuts[key(p,k)];
        item.length=std::max(item.length,length);
      }
    }
  }
  std::vector<std::pair<Id,unsigned>> hits;
  for(Id j=0;j<size;++j) {
    const auto& p=cells[j];
    unsigned mask=0;
    for(unsigned k=0;k<6;++k) {
      const auto [a,b]=sides[k];
      if(!(p.terminal&((1u<<a)|(1u<<b)))) continue;
      auto hit=cuts.find(key(p,k));
      if(hit==cuts.end()) continue;
      hit->second.add(p,k);
      mask|=1u<<k;
    }
    if(mask) hits.emplace_back(j,mask);
  }
  Id locked=0,open=0,candidate=0,bridges=0,both=0,wide=0;
  for(auto& entry:cuts) {
    auto& c=entry.second;
    bridges+=c.bridge;
    both+=c.outer && c.bl;
    wide+=c.length>2*Limit;
    if(c.blocked) {++locked; continue;}
    if(!c.closed()) {++open; continue;}
    c.balance();
    c.id=First+ ++candidate;
    c.marked=true;
  }
  std::cout<<"EDGES band="<<size<<" long="<<cuts.size()<<" bridge="<<bridges<<" both="<<both
           <<" over_two="<<wide<<" fixed="<<locked<<" open="<<open<<" active="<<candidate<<std::endl;
  std::vector<Stencil> work;
  work.reserve(hits.size());
  for(const auto& [j,mask]:hits) {
    const auto& p=cells[j];
    work.emplace_back(j,p);
    auto& s=work.back();
    for(unsigned k=0;k<6;++k) if(mask&(1u<<k)) {
      auto& c=cuts.at(key(p,k));
      if(c.marked) s.attach(k,c);
    }
    if(s.n) s.sort();
    else work.pop_back();
  }
  unsigned rounds=0;
  std::array<Id,32> stats{};
  while(true) {
    std::vector<Cut*> drop;
    for(auto& s:work) {
      unsigned del=s.mask() & ~s.choose(stats);
      while(del) {
        drop.push_back(s.cut[__builtin_ctz(del)]);
        del&=del-1;
      }
    }
    if(drop.empty()) break;
    for(auto* c:drop) c->marked=false;
    ++rounds;
  }
  for(unsigned i=0;i<stats.size();++i) if(stats[i]) std::cout<<"PATTERN "<<i<<" "<<stats[i]<<'\n';

  std::ofstream a("knots.bin",std::ios::binary), b("new.bin",std::ios::binary);
  Id kept=0,shared=0,interface=0,bridged=0,modified=0,emitted=0,multiple=0;
  for(const auto& entry:cuts) {
    const auto& c=entry.second;
    if(!c.marked) continue;
    write(a,c.id);
    write(a,c.ends);
    write(a,c.t);
    ++kept;
    shared+=(c.ranks&(c.ranks-1))!=0;
    interface+=c.outer && c.bl;
    bridged+=c.bridge;
  }
  for(const auto& s:work) if(unsigned marks=s.mask()) {
    const auto out=s.build(marks);
    if(out.reasons) throw std::runtime_error("Unstable stencil");
    ++modified;
    multiple+=__builtin_popcount(marks)>1;
    for(unsigned i=0;i<out.count;++i) {
      write(b,s.parent);
      for(auto j:out.cells[i]) write(b,s.point[j].id);
      write(b,Id(out.flags[i]));
      ++emitted;
    }
  }
  a.close();
  b.close();
  if(!a || !b) throw std::runtime_error("Incomplete output");
  std::cout<<"KNOTS kept="<<kept<<" cross_owner="<<shared<<" interface="<<interface<<" bridge="<<bridged
           <<" modified="<<modified<<" multi="<<multiple<<" new="<<emitted<<" rounds="<<rounds<<std::endl;
}
}  // namespace terminal

extern "C" int improve(const terminal::Parent* cells, uint64_t size) {
  try {
    terminal::solve(cells,size);
    return 0;
  } catch(const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 1;
  }
}
