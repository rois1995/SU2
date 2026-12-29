namespace balance {
using V = forecast::Vector;
static V diff(Point a, Point b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
static V combine(double a, V u, double b, V v) {
  return {a*u[0]+b*v[0],a*u[1]+b*v[1],a*u[2]+b*v[2]};
}
static double dot(V u, V v) { return u[0]*v[0]+u[1]*v[1]+u[2]*v[2]; }
static V cross(V u, V v) {
  return {u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
}
static V unit(V x) {
  const auto l=std::sqrt(dot(x,x));
  if (!(l>0)) throw std::invalid_argument("No tangent frame");
  return combine(1./l,x,0.,{});
}
static Point translate(Point a, V x) { return {a.x+x[0],a.y+x[1],a.z+x[2]}; }
using Frame=std::array<V,2>;
static Frame frame(Point normal) {
  const auto n=unit({normal.x,normal.y,normal.z});
  const auto u=unit(cross(n,std::abs(n[0])<std::abs(n[1])?V{1,0,0}:V{0,1,0}));
  return {u,cross(n,u)};
}

struct System {
  double cost=0, g[2]{}, h[2][2]{};
  V solve(const Frame& t) const {
    const double d=h[0][0]*h[1][1]-h[0][1]*h[1][0];
    if (!(h[0][0]>0 && d>0)) throw std::logic_error("Nonconvex area model");
    return combine((g[1]*h[0][1]-g[0]*h[1][1])/d,t[0],(g[0]*h[1][0]-g[1]*h[0][0])/d,t[1]);
  }
};

struct Element {
  Tensor m{};
  double area, s;
  V da, ds;
  V apply(V x) const {
    return {m.xx*x[0]+m.xy*x[1]+m.xz*x[2],m.xy*x[0]+m.yy*x[1]+m.yz*x[2],
            m.xz*x[0]+m.yz*x[1]+m.zz*x[2]};
  }
  Element(const PointRow& a,const PointRow& b,const PointRow& c) {
    m=a.tensor;
    for (const auto* row:{&b,&c}) {
      const auto& d=row->tensor;
      m.xx+=d.xx; m.xy+=d.xy; m.xz+=d.xz; m.yy+=d.yy; m.yz+=d.yz; m.zz+=d.zz;
    }
    m.xx/=3; m.xy/=3; m.xz/=3; m.yy/=3; m.yz/=3; m.zz/=3;
    const auto u=diff(b.node.p,a.node.p),v=diff(c.node.p,a.node.p);
    const auto mu=apply(u),mv=apply(v);
    const double uu=dot(u,mu),uv=dot(u,mv),vv=dot(v,mv);
    area=std::sqrt(uu*vv-uv*uv);
    if (!(area>0)) throw std::invalid_argument("Zero area in frozen metric");
    // Signed area in the plane of this element, linear in the moving corner.
    da=combine((uv-vv)/area,mu,(uv-uu)/area,mv);
    s=2*(uu+vv-uv)+1.5;
    ds=combine(-2,mu,-2,mv);
  }
  void add(System& sys,const Frame& t,V x={}) const {
    const double a=area+dot(x,da);
    if (!(a>0)) { sys.cost=std::numeric_limits<double>::infinity(); return; }
    const auto mx=apply(x);
    const double sum=s+dot(x,ds)+2*dot(x,mx);
    const double w=1/std::cbrt(a*a);
    const V d=combine(1,ds,4,mx);
    sys.cost+=sum*w;
    for (int i=0;i<2;++i) {
      const double u=dot(t[i],da)/a, f=dot(t[i],d);
      sys.g[i]+=w*(f-(2./3.)*u*sum);
      for (int j=0;j<2;++j) {
        const double v=dot(t[j],da)/a, g=dot(t[j],d);
        sys.h[i][j]+=w*(4*dot(t[i],apply(t[j]))-(2./3.)*(f*v+g*u)+(10./9.)*sum*u*v);
      }
    }
  }
};
static void check() {
  PointRow a{},b{},c{};
  a.tensor.xx=a.tensor.yy=a.tensor.zz=1;
  b.tensor=c.tensor=a.tensor;
  b.node.p={1.,0.,0.};
  c.node.p={.5,std::sqrt(.75),0.};
  auto t=frame({0.,0.,1.});
  System initial;
  Element(a,b,c).add(initial,t);
  const V step=initial.solve(t);
  if (!(dot(step,step)<1.e-28)) throw std::logic_error("Equilateral displacement");
  a.tensor.xy=.3;
  a.tensor.xx=2;
  t=frame({.2,.3,1});
  Element element(a,b,c);
  const V x{.1,-.2,.05};
  System center;
  element.add(center,t,x);
  const double eps=1.e-5;
  for (int j=0;j<2;++j) {
    System lo,hi;
    element.add(lo,t,combine(1,x,-eps,t[j]));
    element.add(hi,t,combine(1,x,eps,t[j]));
    const auto test=[&](double l,double h,double analytic) {
      if (!(std::abs((h-l)/(2*eps)-analytic)<1.e-7*(1+std::abs(analytic))))
        throw std::logic_error("Incorrect area derivative");
    };
    test(lo.cost,hi.cost,center.g[j]);
    for (int i=0;i<2;++i) test(lo.g[i],hi.g[i],center.h[i][j]);
  }
  System inverted;
  element.add(inverted,t,{2.,0.,0.});
  if (!std::isinf(inverted.cost)) throw std::logic_error("Missed signed reversal");
}
}  // namespace balance
