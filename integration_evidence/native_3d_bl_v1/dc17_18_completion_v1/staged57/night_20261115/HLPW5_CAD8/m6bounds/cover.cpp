// Independent M6 surface comparison. Inputs are in metres. Only integer witnesses can prove coverage.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

using I = std::int64_t;
using Wide = __int128;
constexpr I Q = I{1} << 40, W = I{1} << 21;
constexpr I tol = Q / 10000, budget = tol - 2048;
using P = std::array<I,3>;
using Tri = std::array<P,3>;
struct Target {
  Tri t;
  I error;
};
using Targets = std::vector<Target>;

void checked(bool valid, int line) {
  if (!valid) throw std::runtime_error("M6 invariant at line " + std::to_string(line));
}

#define check(cond) checked((cond), __LINE__)

P operator-(P a, P b) { return {a[0]-b[0], a[1]-b[1], a[2]-b[2]}; }
P mid(P a, P b) { return {(a[0]+b[0])/2, (a[1]+b[1])/2, (a[2]+b[2])/2}; }
I l1(P p) { return std::abs(p[0])+std::abs(p[1])+std::abs(p[2]); }
double dot(P a, P b) { return double(a[0])*b[0]+double(a[1])*b[1]+double(a[2])*b[2]; }
double sq(P a) { return dot(a,a); }

// Approximate nearest point for choosing a witness. Any nonnegative barycentric combination works.
struct Weights { double b, c; };

Weights project(P x, const Tri& t) {
  const P ab=t[1]-t[0], ac=t[2]-t[0], ap=x-t[0];
  const double u=dot(ab,ap), v=dot(ac,ap);
  if (u<=0 && v<=0) return {0,0};
  const double s=dot(ab,x-t[1]), r=dot(ac,x-t[1]);
  if (s>=0 && r<=s) return {1,0};
  const double z=u*r-v*s;
  if (z<=0 && u>=0 && s<=0 && u>s) return {u/(u-s),0};
  const double g=dot(ab,x-t[2]), h=dot(ac,x-t[2]);
  if (h>=0 && g<=h) return {0,1};
  const double y=g*v-u*h;
  if (y<=0 && v>=0 && h<=0 && v>h) return {0,v/(v-h)};
  const double a=s*h-g*r;
  if (a<=0 && r>=s && g>=h && r-s+g-h>0) return {(g-h)/(r-s+g-h),(r-s)/(r-s+g-h)};
  if (a+y+z<=0) return {0,0};
  return {y/(a+y+z),z/(a+y+z)};
}

bool witnesses(P x, const Target& target, I radius, double *score=nullptr) {
  const I rem=radius-target.error;
  if (rem<0) return false;
  const auto& t=target.t;
  auto w=project(x,t);
  if (!(w.b>=0 && w.b<=1 && w.c>=0 && w.c<=1)) return false;
  const I b=std::llround(w.b*W), c=std::min(W-b, I(std::llround(w.c*W)));
  const I a=W-b-c;
  const I limit=rem*W;
  Wide d=0;
  for (int j=0;j<3;++j) {
    // All coordinates are checked in [-1.5Q,1.5Q]. The weighted difference fits in int64.
    I e=x[j]*W-t[0][j]*a-t[1][j]*b-t[2][j]*c;
    if (e < -limit || e>limit) return false;
    d+=Wide(e)*e;
  }
  if (d>Wide(limit)*limit) return false;
  if (score) *score=std::sqrt(double(d))/W+target.error;
  return true;
}

struct Box {
  P lo{2*Q,2*Q,2*Q}, hi{-2*Q,-2*Q,-2*Q};
  void add(P x) {
    for (int j=0;j<3;++j) {
      lo[j]=std::min(lo[j],x[j]);
      hi[j]=std::max(hi[j],x[j]);
    }
  }
  double dist2(P x) const {
    P d;
    for (int j=0;j<3;++j) d[j]=std::max<I>({lo[j]-x[j], x[j]-hi[j], 0});
    return sq(d);
  }
  int longest() const {
    P d=hi-lo;
    return int(std::max_element(d.begin(),d.end())-d.begin());
  }
};

struct BVH {
  struct Node {
    Box box;
    size_t left=0, right=0;
    size_t begin=0, end=0;
  };
  Targets t;
  std::vector<Node> nodes;
  size_t build(size_t a, size_t b) {
    Node n;
    for (size_t i=a;i<b;++i) for (auto x:t[i].t) n.box.add(x);
    if (b-a<=6) {
      n.begin=a;
      n.end=b;
    } else {
      const auto axis=n.box.longest();
      const auto key=[axis](const Target& p) { return p.t[0][axis]+p.t[1][axis]+p.t[2][axis]; };
      const size_t m=(a+b)/2;
      std::nth_element(t.begin()+a,t.begin()+m,t.begin()+b,
                       [&](const Target& p,const Target& q){ return key(p)<key(q); });
      n.left=build(a,m);
      n.right=build(m,b);
    }
    nodes.push_back(n);
    return nodes.size()-1;
  }
  explicit BVH(Targets v) : t(std::move(v)) {
    check(!t.empty());
    build(0,t.size());
  }
  void search(P x, I radius, size_t index, size_t& found, double& best2) const {
    const auto& n=nodes[index];
    if (n.end) {
      for (size_t i=n.begin;i<n.end;++i) {
        double cost;
        if (witnesses(x,t[i],radius,&cost) && cost*cost<=best2) {
          found=i;
          best2=cost*cost;
        }
      }
      return;
    }
    size_t a=n.left,b=n.right;
    double d=nodes[a].box.dist2(x), e=nodes[b].box.dist2(x);
    if (e<d) { std::swap(d,e); std::swap(a,b); }
    if (d<=best2) search(x,radius,a,found,best2);
    if (e<=best2) search(x,radius,b,found,best2);
  }
  size_t find(P x, I r) const {
    size_t hit=t.size();
    double cost=double(r)*r;
    search(x,r,nodes.size()-1,hit,cost);
    return hit;
  }
};

struct Cover {
  const BVH& dst;
  P missing{};
  I visits=0, leaves=0;
  int deepest=0;

  // A single convex offset of a target triangle contains the full source triangle.
  bool cover(const Tri& t, std::array<size_t,3> hit, I r, int depth=0) {
    ++visits;
    deepest=std::max(deepest,depth);
    for (int i=0;i<3;++i) {
      if (hit[i]==dst.t.size()) {
        missing=t[i];
        return false;
      }
    }
    for (int i=0;i<3;++i) {
      if ((i && hit[i]==hit[0]) || (i==2 && hit[2]==hit[1])) continue;
      const int j=(i+1)%3,k=(i+2)%3;
      const auto& a=dst.t[hit[i]];
      if ((hit[i]==hit[j] || witnesses(t[j],a,r)) && (hit[i]==hit[k] || witnesses(t[k],a,r))) {
        ++leaves;
        return true;
      }
    }
    int i=0;
    for (int n=1;n<3;++n) if (sq(t[n]-t[(n+1)%3])>sq(t[i]-t[(i+1)%3])) i=n;
    const int j=(i+1)%3, k=(i+2)%3;
    const P p=mid(t[i],t[j]);
    if (depth>=55 || p==t[i] || p==t[j]) {
      missing=p;
      return false;
    }
    const size_t id=dst.find(p,r);
    return cover({t[i],p,t[k]},{hit[i],id,hit[k]},r,depth+1) &&
           cover({p,t[j],t[k]},{id,hit[j],hit[k]},r,depth+1);
  }

  bool prove(const Target& source) {
    const I r=budget-source.error;
    check(r>0);
    const auto& t=source.t;
    return cover(t,{dst.find(t[0],r),dst.find(t[1],r),dst.find(t[2],r)},r);
  }
};

struct UV { I x,y; };
struct Param { I u0,u1,v0,v1; };
Wide side(UV a, UV b, UV p) {
  return Wide(b.x-a.x)*(p.y-a.y)-Wide(b.y-a.y)*(p.x-a.x);
}

struct Trim {
  std::vector<UV> ring;
  I band=0;
  // 0 is an uncertain tile. It participates as a CAD source, never as a CAD target.
  int classify(const Param& t) const {
    if (ring.empty()) return 1;
    const I g=band+128;
    const I u=t.u0-g, U=t.u1+g, v=t.v0-g, V=t.v1+g;
    int winding=0;
    UV a=ring.back();
    for (UV b:ring) {
      if (std::min(a.y,b.y)<=V && std::max(a.y,b.y)>=v && std::max(a.x,b.x)>=u) {
        const auto d=side(a,b,{u,v});
        if (std::min(a.x,b.x)<=U) {
          const auto e=side(a,b,{U,v}), f=side(a,b,{U,V}), h=side(a,b,{u,V});
          if (std::min({d,e,f,h})<=0 && std::max({d,e,f,h})>=0) return 0;
        }
        if (a.y<=v && b.y>v && d>0) ++winding;
        if (a.y>v && b.y<=v && d<0) --winding;
      }
      a=b;
    }
    return winding ? 1 : -1;
  }
};

using Row=std::array<P,6>;
struct Net {
  Param box;
  std::array<Row,6> c;

  void halve(bool alongU, Net& left, Net& right) const {
    left.box=right.box=box;
    if (alongU) left.box.u1=right.box.u0=(box.u0+box.u1)/2;
    else left.box.v1=right.box.v0=(box.v0+box.v1)/2;
    for (int j=0;j<=5;++j) {
      Row a;
      for (int i=0;i<=5;++i) a[i]=alongU ? c[i][j] : c[j][i];
      for (int k=0;k<=5;++k) {
        if (alongU) {
          left.c[k][j]=a[0];
          right.c[5-k][j]=a[5-k];
        } else {
          left.c[j][k]=a[0];
          right.c[j][5-k]=a[5-k];
        }
        for (int i=0;i<5-k;++i) a[i]=mid(a[i],a[i+1]);
      }
    }
  }

  I error(bool uncertain, bool& alongU) const {
    I du=0,dv=0,su=0,sv=0;
    for (int i=0;i<=5;++i) {
      su=std::max(su,l1(c[5][i]-c[0][i]));
      sv=std::max(sv,l1(c[i][5]-c[i][0]));
      for (int j=1;j<=4;++j) {
        P u,v;
        for (int k=0;k<3;++k) {
          u[k]=5*c[j][i][k]-(5-j)*c[0][i][k]-j*c[5][i][k];
          v[k]=5*c[i][j][k]-(5-j)*c[i][0][k]-j*c[i][5][k];
        }
        du=std::max(du,l1(u));
        dv=std::max(dv,l1(v));
      }
    }
    du=(du+4)/5;
    dv=(dv+4)/5;
    const I cross=(l1((c[5][5]-c[5][0])-(c[0][5]-c[0][0]))+3)/4;
    alongU=(uncertain || std::max(du,dv)<=cross) ? su>sv : du>dv;
    return du+dv+cross;
  }
  std::array<Target,2> pair(I err) const {
    return {Target{{c[0][0],c[5][0],c[5][5]},err},Target{{c[0][0],c[5][5],c[0][5]},err}};
  }
};

void show(P p) {
  std::cout.precision(12);
  for (auto v:p) std::cout<<' '<<double(v)/Q;
  std::cout<<'\n';
}

struct Compare {
  Cover inverse;
  Targets inside;
  Trim trim;
  int face=0;
  I outer=0, skipped=0, unknown=0, refines=0, total=0;

  explicit Compare(const BVH& mesh):inverse{mesh} {}

  void tile(const Net& n, bool exact, int depth=0) {
    check(depth<=54);
    const int kind=exact ? 1 : trim.classify(n.box);
    if (kind==-1) { ++skipped; return; }
    bool alongU;
    const I error=n.error(!kind,alongU);
    bool split=error>tol/5;
    if (!kind && !split) {
      Box bounds;
      for (auto& row:n.c) for (auto x:row) bounds.add(x);
      split=l1(bounds.hi-bounds.lo)>tol/25;
    }
    if (!split) {
      const auto pair=n.pair(error);
      const bool ok=inverse.prove(pair[0]) && inverse.prove(pair[1]);
      if (!ok && error>tol/2500 && depth<48) {
        ++refines;
      } else {
        if (!ok) {
          if (unknown<8) {
            std::cout<<"unproved s2m face="<<face<<" allowance="<<double(error)/Q<<" at";
            show(inverse.missing);
          }
          ++unknown;
        }
        if (kind) inside.insert(inside.end(),pair.begin(),pair.end());
        else ++outer;
        ++total;
        return;
      }
    }
    Net a,b;
    n.halve(alongU,a,b);
    tile(a,kind==1,depth+1);
    tile(b,kind==1,depth+1);
  }

  void read(std::istream& in) {
    int count=0;
    for (face=0;face<8;++face) {
      int id=0, n=0, spans=0;
      in>>id>>n>>trim.band>>spans;
      check(in && id==face && spans>0 && spans<=40 && n>=0 && n<=2000 && trim.band>=0 && trim.band<Q);
      trim.ring.resize(n);
      for (auto& p:trim.ring) {
        in>>p.x>>p.y;
        check(in && p.x>=-10*Q && p.x<=10*Q && p.y>=-10*Q && p.y<=10*Q);
      }
      const auto was=inside.size(), before=static_cast<size_t>(outer);
      for (int i=0;i<spans;++i) {
        Net net;
        auto& b=net.box;
        in>>b.u0>>b.u1>>b.v0>>b.v1;
        check(in && b.u0>=-2000*Q && b.u0<b.u1 && b.u1<=2000*Q &&
                    b.v0>=-2000*Q && b.v0<b.v1 && b.v1<=2000*Q);
        for (auto& row:net.c) for (auto& p:row) for (auto& x:p) {
          in>>x;
          check(in && x>=-3*Q/2 && x<=3*Q/2);
        }
        tile(net,trim.ring.empty());
        ++count;
      }
      check(inside.size()>was);
      std::cout<<"face="<<face<<" inside_pairs="<<(inside.size()-was)/2<<" boundary_pairs="<<outer-before
               <<" unproved_cumulative="<<unknown<<" visits_cumulative="<<inverse.visits<<std::endl;
    }
    check(count==102 && (in>>std::ws).eof());
  }
};

void tests() {
  const P a{}, b{Q,0,0}, c{0,Q,0};
  const Target flat{{a,b,c},0};
  BVH mesh({flat});
  Cover proof{mesh};
  check(proof.prove(flat));
  check(!proof.prove({{a,b,P{Q,Q,0}},0}));
  check(witnesses({0,0,budget},flat,budget));
  check(!witnesses({0,0,budget+1},flat,budget));
  check(!witnesses({0,0,budget},Target{flat.t,1},budget));
  const Trim trim{{{0,0},{Q,0},{Q,Q},{0,Q}},500};
  check(trim.classify({2000,Q-2000,2000,Q-2000})==1);
  check(trim.classify({300,Q-2000,2000,Q-2000})==0);
  check(trim.classify({Q+1000,2*Q,2000,Q})==-1);
  Net n{};
  n.box={0,5,0,5};
  for (I i=0;i<=5;++i) for (I j=0;j<=5;++j) n.c[i][j]={32*i,32*j,0};
  bool dir;
  check(n.error(false,dir)==0);
  n.c[2][3][2]=500;
  check(n.error(false,dir)>=500);
  Net l,r;
  // Repeated integer midpoints truncate at each level, giving 155 versus 156.25 exact.
  n.halve(true,l,r);
  check(l.c[5]==r.c[0] && l.c[5][3][2]==155);
  n.halve(false,l,r);
  check(l.c[2][5]==r.c[2][0] && l.c[2][5][2]==155);
}

int main(int argc, char **argv) {
  tests();
  if (argc==1) return 0;
  check(argc==2);
  std::ifstream meshfile(argv[1]), charts("nets.txt");
  Targets wall(15833);
  for (auto& tri:wall) for (auto& p:tri.t) for (auto& x:p) {
    double y;
    meshfile>>y;
    check(meshfile && std::abs(y)<=1.5);
    x=std::llround(y*Q);
  }
  check((meshfile>>std::ws).eof());
  const BVH mesh(wall);
  Compare cert(mesh);
  cert.read(charts);
  std::cout<<"s2m tiles="<<cert.total<<" uncertain="<<cert.outer<<" skipped="<<cert.skipped
           <<" refines="<<cert.refines<<" unproved="<<cert.unknown<<" leaves="<<cert.inverse.leaves
           <<" depth="<<cert.inverse.deepest<<std::endl;
  const BVH proxy(std::move(cert.inside));
  Cover forward{proxy};
  size_t pending=0;
  for (size_t i=0;i<wall.size();++i) if (!forward.prove(wall[i])) {
    if (pending<25) {
      std::cout<<"unproved m2s tri="<<i<<" at";
      show(forward.missing);
    }
    ++pending;
  }
  std::cout<<"m2s triangles="<<wall.size()<<" unproved="<<pending<<" visits="<<forward.visits
           <<" leaves="<<forward.leaves<<" depth="<<forward.deepest<<'\n';
  std::cout<<"comparison="<<(pending || cert.unknown ? "INCOMPLETE" : "COVERED")<<std::endl;
}
