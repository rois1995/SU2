#include "../../../include/geometry/primal_grid/CTetrahedron.hpp"
#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include <climits>
#include <optional>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <tuple>

namespace SU2NativeLocal3D {
namespace packing {
using Vector=std::array<double,3>;
using Panel=std::array<unsigned,3>;
using Side=std::array<unsigned,2>;
static Side side(unsigned a,unsigned b) {return {std::min(a,b),std::max(a,b)};}
static Point add(Point a,Point v,double s) {return {a.x+s*v.x,a.y+s*v.y,a.z+s*v.z};}
static Point cross(Point u,Point v) {return {u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};}
static double dot(Point u,Point v) {return u.x*v.x+u.y*v.y+u.z*v.z;}
static double norm(Point v) {return std::sqrt(dot(v,v));}
static Point unit(Point v) {
  const double l=norm(v);
  if (!(l>0.)) throw std::logic_error("Null area");
  return {v.x/l,v.y/l,v.z/l};
}
static Point area(Point a,Point b,Point c) {return cross(Difference(b,a),Difference(c,a));}
// constraint

struct Level {
  Point x,mid;
  double h,stamp;
};
struct Site {
  unsigned order,end;
  double thickness;
  bool fixed;
  Tensor m,terminal;
  std::vector<Level> path;
};
struct Load {
  unsigned invalid=0,h9=0,bad=0,poor=0,longest=0,first=0;
  double peak=0.,size=0.;
  Load& operator+=(const Load& other) {
    invalid+=other.invalid;
    h9+=other.h9;
    bad+=other.bad;
    poor+=other.poor;
    longest+=other.longest;
    first+=other.first;
    peak=std::max(peak,other.peak);
    size=std::max(size,other.size);
    return *this;
  }
  bool operator<(const Load& other) const {
    return std::tie(invalid,h9,bad,first,peak)<std::tie(other.invalid,other.h9,other.bad,other.first,other.peak);
  }
  bool replaces(const Load& old) const {
    return invalid==0 && h9==0 && noWorse(old);
  }
  bool noWorse(const Load& old) const {
    return invalid<=old.invalid && h9<=old.h9 && size<=std::max(SU2Native3D::MaximumMetricEdge,old.size) && bad<=old.bad && first<=old.first && poor<=old.poor &&
           longest<=old.longest && peak<=std::max(1.,old.peak);
  }
};
struct FacePlan {
  Panel t;
  unsigned patch;
  double budget;
  Load cost;
};

struct Planner {
  std::vector<Site> sites;
  std::vector<FacePlan> faces;
  std::vector<std::set<unsigned>> star;
  std::map<Side,unsigned> refs;
  std::set<Side> fixed;
  std::map<Panel,std::pair<unsigned,Load>> cache;
  std::vector<unsigned> version;
  unsigned serial=0,denied=0;
  std::ofstream edits{"edits.csv"};

  Point x(unsigned a) const {return sites[a].path[0].x;}
  Point normal(Panel t) const {return area(x(t[0]),x(t[1]),x(t[2]));}
  static Tensor plus(Tensor a,Tensor b) {
    return {a.xx+b.xx,a.xy+b.xy,a.xz+b.xz,a.yy+b.yy,a.yz+b.yz,a.zz+b.zz};
  }
  // Score the whole column stack in a common order on all shared curtain faces.
  Load price(Panel t) const {
    Load load;
    const auto at=[&](unsigned j)->const Site&{return sites[t[j]];};
    const auto count=[&](unsigned j){return at(j).end;};
    const auto last=std::max({count(0),count(1),count(2)});
    const auto w=unit(normal(t));
    const auto mean=(at(0).path[1].h+at(1).path[1].h+at(2).path[1].h)/3.;
    for(unsigned k=1;k<=last;++k) {
      const auto step=[&](unsigned j)->const Level&{return at(j).path[k];};
      const auto n=unit(area(step(0).mid,step(1).mid,step(2).mid));
      Panel slots{0,1,2};
      const auto time=[&](unsigned j){return std::make_pair(step(j).stamp,at(j).order);};
      std::sort(slots.begin(),slots.end(),[&](unsigned a,unsigned b){return time(a)<time(b);});
      SU2Native3D::Tetrahedron tet{};
      std::array<Tensor,4> field{};
      const std::array<const Tensor*,4> m{&field[0],&field[1],&field[2],&field[3]};
      for(unsigned j=0;j<3;++j) {
        tet[j]=at(j).path[k-1].x;
        field[j]=at(j).m;
        Constrain(field[j],{n.x,n.y,n.z},step(j).h);
        if(k>count(j)) field[j]=plus(field[j],at(j).terminal);
      }
      for(auto j:slots) {
        if(k>count(j)) continue;
        tet[3]=step(j).x;
        field[3]=k==count(j)?plus(field[j],at(j).terminal):field[j];
        if(k==1 && j==slots[0]) {
          const auto ratio=dot(w,Difference(tet[3],tet[j]))/mean;
          load.h9+=!(ratio>=.9 && ratio<=1.08);
        }
        if(SU2Native3D::Orientation(tet[0],tet[1],tet[2],tet[3])<=0) ++load.invalid;
        else {
          const auto shape=NodalShape(tet,m);
          const auto margin=ShapeMargin(shape);
          double length=0.;
          for(unsigned b=1;b<4;++b)for(unsigned a=0;a<b;++a)
            length=std::max(length,MetricLength(tet[a],tet[b],field[a],field[b]));
          const bool poor=margin<1.,large=length>SU2Native3D::MaximumMetricEdge;
          load.poor+=poor;
          load.longest+=large;
          load.bad+=poor || large;
          load.first+=k==1 && (poor || large);
          load.peak=std::max(load.peak,1./margin);
          load.size=std::max(load.size,length);
        }
        tet[j]=tet[3];
        field[j]=field[3];
      }
    }
    return load;
  }
  Load load(Panel t) {
    // Preserve orientation and the node order used for the metric sum.
    auto& q=cache[t];
    const auto stamp=std::max({version[t[0]],version[t[1]],version[t[2]]});
    if(q.first!=stamp) q={stamp,price(t)};
    return q.second;
  }
  static Side edge(Panel t,unsigned i) {return side(t[i],t[(i+1)%3]);}
  void attach(unsigned i) {
    for(unsigned j=0;j<3;++j) {
      auto t=faces[i].t;
      if(!star[t[j]].insert(i).second || ++refs[edge(t,j)]>2) throw std::logic_error("Overlapping walls");
    }
  }
  void detach(unsigned i) {
    auto t=faces[i].t;
    for(unsigned j=0;j<3;++j) {
      if(!star[t[j]].erase(i)) throw std::logic_error("Broken star");
      auto s=edge(t,j);
      if(!--refs.at(s)) refs.erase(s);
    }
    faces[i].t={};
  }
  void read(bool control) {
    std::ifstream input("plan.dat");
    input.exceptions(std::ios::badbit|std::ios::failbit);
    unsigned nv,nt,ne;
    input>>nv>>nt>>ne;
    sites.resize(nv);
    version.assign(nv,++serial);
    star.resize(nv);
    faces.resize(nt);
    for(auto& v:sites) {
      Point p,d;
      double scale,h,g,T;
      const auto tensor=[&](Tensor& t){input>>t.xx>>t.xy>>t.xz>>t.yy>>t.yz>>t.zz;};
      input>>p.x>>p.y>>p.z>>d.x>>d.y>>d.z>>scale>>h>>g>>T>>v.order>>v.end>>v.fixed;
      tensor(v.m);
      tensor(v.terminal);
      if(!(h>0 && g>1 && T>=h && v.end>=1 && v.end<=48)) throw std::runtime_error("Invalid schedule");
      v.thickness=T;
      v.path.push_back({p,p,0.,0.});
      double depth=0.,dh=h;
      for(unsigned k=1;k<=48;++k) {
        const double step=k<=v.end?std::min(dh,T-depth):0.;
        const double mid=(dh-h)/(g-1)+.5*dh;
        const double m=std::min(scale,2.85);
        const auto ref=add(p,d,std::min(mid,h)*scale+std::max(0.,mid-h)*m);
        v.path.push_back({add(v.path.back().x,d,(k==1?scale:m)*step),ref,dh,k==1?0.:depth+.5*step});
        depth+=step;
        dh*=g;
      }
    }
    for(unsigned i=0;i<nt;++i) {
      auto& f=faces[i];
      input>>f.t[0]>>f.t[1]>>f.t[2]>>f.patch>>f.budget;
      if(*std::max_element(f.t.begin(),f.t.end())>=nv || !(f.budget>0)) throw std::logic_error("Invalid face");
      attach(i);
      if(!control) f.cost=load(f.t);
    }
    for(unsigned i=0;i<ne;++i) {
      Side e;
      input>>e[0]>>e[1];
      if(!refs.count(e) || !fixed.insert(e).second) throw std::logic_error("Invalid feature");
    }
    for(const auto& [e,n]:refs) if(n==1) fixed.insert(e);
    for(auto e:fixed) sites[e[0]].fixed=sites[e[1]].fixed=true;
    edits<<"action,site,other,faces_before,miss_before,miss_after,surface_delta,budget_left\n"<<std::setprecision(17);
  }

  // Height disagreement on the overlay peaks at a crossing or the removed centre.
  double crossing(Side old,Side next,Point n) const {
    for(auto a:old) for(auto b:next) if(a==b) return 0.;
    const auto p=x(old[0]),q=x(next[0]);
    const auto u=Difference(x(old[1]),p),v=Difference(x(next[1]),q),w=Difference(q,p);
    const double det=dot(cross(u,v),n);
    if(det==0.) return dot(cross(w,u),n)==0.?std::numeric_limits<double>::infinity():0.;
    const double a=dot(cross(w,v),n)/det, b=dot(cross(w,u),n)/det;
    if(a<0. || a>1. || b<0. || b>1.) return 0.;
    return norm(Difference(add(q,v,b),add(p,u,a)));
  }

  bool compatible(Side e) const {
    const auto& a=sites[e[0]];const auto& b=sites[e[1]];
    const auto length=norm(Difference(x(e[1]),x(e[0])));
    const double h=std::min(a.path[1].h,b.path[1].h),H=std::max(a.path[1].h,b.path[1].h);
    return std::min(h+.05*length,1.14*h)>=H*(1.-1.e-6) &&
           std::min(a.thickness,b.thickness)+.4*length>=std::max(a.thickness,b.thickness)*(1.-1.e-6);
  }

  bool flip(unsigned a,unsigned b) {
    if(fixed.count(side(a,b))) return false;
    unsigned right=unsigned(faces.size()),left=right,c=0,d=0;
    for(auto id:star[a]) {
      const auto t=faces[id].t;
      for(unsigned j=0;j<3;++j) {
        if(edge(t,j)!=side(a,b)) continue;
        if(t[j]==a) {left=id;c=t[(j+2)%3];}
        else {right=id;d=t[(j+2)%3];}
      }
    }
    if(left>=faces.size() || right>=faces.size() || c==d || refs.count(side(c,d)) || !compatible(side(c,d))) return false;
    auto& p=faces[left]; auto& q=faces[right];
    if(p.patch!=q.patch) return false;
    Load was=p.cost; was+=q.cost;
    if(!(was.bad || was.invalid || was.h9)) return false;
    const auto n=add(normal(p.t),normal(q.t),1.);
    const Panel t{a,d,c},u{b,c,d};
    for(auto tri:{p.t,q.t,t,u}) if(!(dot(normal(tri),n)>0)) return false;
    const auto shift=crossing(side(a,b),side(c,d),n);
    const double left_over=std::min(p.budget,q.budget)-shift;
    if(!(left_over>=0.)) return false;
    Load now=load(t); now+=load(u);
    if(!(now<was && now.replaces(was))) return false;
    if(!replace({left,right},{t,u},p.patch,left_over)) return false;
    edits<<"swap,"<<a<<','<<b<<",2,"<<was.bad<<','<<now.bad<<','<<shift<<','<<left_over<<'\n';
    return true;
  }
  bool drop(unsigned a) {
    auto& incident=star[a];
    if(sites[a].fixed || incident.size()<3) return false;
    const auto patch=faces[*incident.begin()].patch;
    std::map<unsigned,unsigned> next;
    Point n{};
    double room=std::numeric_limits<double>::infinity();
    Load before{};
    for(auto i:incident) {
      auto& f=faces[i];
      if(f.patch!=patch) return false;
      n=add(n,normal(f.t),1.);
      before+=f.cost;
      room=std::min(room,f.budget);
      unsigned j=0;
      while(j<3 && f.t[j]!=a) ++j;
      if(j==3 || !next.emplace(f.t[(j+1)%3],f.t[(j+2)%3]).second) return false;
    }
    for(auto i:incident) if(!(dot(normal(faces[i].t),n)>0)) return false;
    n=unit(n);
    std::vector<unsigned> ring;
    unsigned current=next.begin()->first;
    while(!next.empty()) {
      if(!next.count(current)) return false;
      ring.push_back(current);
      auto node=next.extract(current);
      current=node.mapped();
    }
    if(current!=ring.front()) return false;
    const unsigned size=ring.size();
    const auto start=Difference(x(ring[0]),x(a));
    unsigned winding=0;
    for(unsigned i=0;i<size;++i) {
      auto y=[&](unsigned j){return dot(cross(start,Difference(x(ring[j%size]),x(a))),n);};
      winding+=y(i)<=0 && y(i+1)>0;
    }
    if(winding!=1) return false;
    struct Interval {bool ok=false; unsigned cut=0; Load cost{}; double delta=0.;};
    std::vector<std::vector<Interval>> best(size,std::vector<Interval>(size));
    for(unsigned i=1;i<size;++i) best[i-1][i].ok=true;
    for(unsigned width=2;width<size;++width) {
      for(unsigned i=0;i+width<size;++i) {
        const auto j=i+width;
        const Side diagonal=side(ring[i],ring[j]);
        const bool closed=i==0 && j+1==size;
        if(!closed && (refs.count(diagonal) || !compatible(diagonal))) continue;
        double drift=0.;
        if(!closed) {
          for(auto v:ring) drift=std::max(drift,crossing(side(a,v),diagonal,n));
          if(!(drift<=room)) continue;
        }
        auto& current_best=best[i][j];
        for(unsigned k=i+1;k<j;++k) {
          const auto& left=best[i][k];const auto& right=best[k][j];
          if(!(left.ok && right.ok)) continue;
          Panel t{ring[i],ring[k],ring[j]};
          const auto area_vector=normal(t);
          if(!(dot(area_vector,n)>0.)) continue;
          bool covers=true;
          for(unsigned l=0;l<3;++l)
            covers&=dot(n,area(x(t[l]),x(t[(l+1)%3]),x(a)))>=0.;
          double delta=std::max({left.delta,right.delta,drift});
          if(covers) delta=std::max(delta,std::abs(dot(area_vector,Difference(x(a),x(t[0])))/dot(area_vector,n)));
          if(!(delta<=room)) continue;
          Load candidate=left.cost;
          candidate+=right.cost;
          if(!candidate.replaces(before)) continue;
          candidate+=load(t);
          if(!candidate.replaces(before)) continue;
          if(!current_best.ok || candidate<current_best.cost) current_best={true,k,candidate,delta};
        }
      }
    }
    const auto& pick=best[0][size-1];
    if(!pick.ok) return false;
    std::vector<unsigned> ids(incident.begin(),incident.end());
    std::vector<Panel> next_faces;
    const auto emit=[&](auto& recurse,unsigned i,unsigned j)->void {
      if(i+1==j) return;
      unsigned k=best[i][j].cut;
      const Panel t{ring[i],ring[k],ring[j]};
      next_faces.push_back(t);
      recurse(recurse,i,k);
      recurse(recurse,k,j);
    };
    emit(emit,0,size-1);
    if(!replace(ids,next_faces,patch,room-pick.delta)) return false;
    if(!incident.empty() || ids.size()!=next_faces.size()+2) throw std::logic_error("Incomplete disk");
    edits<<"drop,"<<a<<','<<a<<','<<size<<','<<before.bad<<','<<pick.cost.bad<<','<<pick.delta<<','<<room-pick.delta<<'\n';
    return true;
  }
  // frame data
  // stencil update
  // motion
  void report(const char* label) const {
    Load sum{};
    unsigned count=0;
    size_t rows=0;
    for(auto& f:faces) if(f.t!=Panel{}) {sum+=f.cost;++count;}
    for(unsigned a=0;a<sites.size();++a) if(star[a].size()) rows+=sites[a].end;
    std::cout<<label<<" faces="<<count<<" rows="<<rows<<" invalid="<<sum.invalid<<" h9="<<sum.h9
             <<" bad="<<sum.bad<<" shape="<<sum.poor<<" long="<<sum.longest<<" first="<<sum.first
             <<" peak="<<sum.peak<<" max_L="<<sum.size<<" denied="<<denied<<" priced="<<cache.size()<<std::endl;
  }
  void improve() {
    readFrame();

    report("initial");
    for(int pass=0;pass<2;++pass) {
      std::vector<Side> opportunities;
      for(auto& [e,count]:refs) if(count==2) opportunities.push_back(e);
      unsigned swaps=0,drops=0;
      for(auto e:opportunities) if(refs.count(e)) swaps+=flip(e[0],e[1]);
      report("rotated");
      if(pass) break;
      // Try the most compressed stars first, breaking ties by the signed input order.
      std::vector<std::pair<double,unsigned>> work;
      for(unsigned v=0;v<sites.size();++v) {
        if(sites[v].fixed || star[v].empty()) continue;
        double shortest=std::numeric_limits<double>::infinity();
        for(auto i:star[v]) for(auto b:faces[i].t) if(b!=v)
          shortest=std::min(shortest,MetricLength(x(v),x(b),sites[v].m,sites[b].m));
        work.emplace_back(shortest,v);
      }
      std::sort(work.begin(),work.end());
      for(auto [_,a]:work) drops+=drop(a);
      std::cout<<"choices="<<work.size()<<" swaps="<<swaps<<" drops="<<drops<<std::endl;
      report("packed");
      unsigned moved=0;
      for(auto [_,a]:work) moved+=relocate(a);
      std::cout<<"relocated "<<moved<<std::endl;
      report("redistributed");
    }
    for(auto e:fixed) if(!refs.count(e)) throw std::logic_error("Lost trace");
    wallFrame("current");
    std::ofstream out("triangles.csv");
    out<<std::setprecision(17);
    for(const auto& f:faces) if(f.t!=Panel{})
      out<<f.t[0]<<','<<f.t[1]<<','<<f.t[2]<<','<<f.patch<<','<<f.budget<<'\n';
    out.close();
    edits.close();
    if(!out || !edits) throw std::runtime_error("Writing wall");
  }
};
} // namespace packing
} // namespace SU2NativeLocal3D
int main(int argc,char** argv) {
  try {
    std::cout<<"tet bytes object, nodes, neighbours, pointer "<<sizeof(CTetrahedron)<<" "
             <<4*sizeof(unsigned long)<<" "<<4*sizeof(long)<<" "<<sizeof(CPrimalGrid*)<<std::endl;
    SU2NativeLocal3D::packing::Planner work;
    const bool control=argc==2 && std::string(argv[1])=="frame";
    work.read(control);
    if(control) {work.readFrame();work.wallFrame("control");return 0;}
    work.improve();
  } catch(const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
}
