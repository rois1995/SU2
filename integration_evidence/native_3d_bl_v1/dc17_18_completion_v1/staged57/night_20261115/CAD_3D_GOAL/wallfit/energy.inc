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
    // At a single active constraint only one component of motion can be determined.
    const double a=h[0][0], b=h[1][1], c=h[0][1], trace=a+b;
    if (!(trace>0)) return {};
    const double d=a*b-c*c;
    if (d<=std::numeric_limits<double>::epsilon()*trace*trace)
      return combine(-g[0]/trace,t[0],-g[1]/trace,t[1]);
    return combine((g[1]*c-g[0]*b)/d,t[0],(g[0]*c-g[1]*a)/d,t[1]);
  }
};
struct Element {
  Tensor m{};
  double area, s;
  V da, u, v;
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
    u=diff(b.node.p,a.node.p); v=diff(c.node.p,a.node.p);
    const auto mu=apply(u),mv=apply(v);
    const double uu=dot(u,mu),uv=dot(u,mv),vv=dot(v,mv);
    area=std::sqrt(uu*vv-uv*uv);
    if (!(area>0)) throw std::invalid_argument("Zero area in frozen metric");
    // Signed area in the plane of this element, linear in the moving corner.
    da=combine((uv-vv)/area,mu,(uv-uu)/area,mv);
    s=uu+vv-2*uv;
  }
  void add(System& sys,const Frame& t,V x={}) const {
    const double a=area+dot(x,da);
    if (!(a>0)) { sys.cost=std::numeric_limits<double>::infinity(); return; }
    const auto du=combine(1.,x,-1.,u), dv=combine(1.,x,-1.,v);
    const auto mu=apply(du), mv=apply(dv);
    const double uu=dot(du,mu), vv=dot(dv,mv);
    const double weight=1./std::cbrt(a*a);
    const auto penalty=[&](double value,V gradient,double curvature,double scale,bool by_area) {
      const double w=scale*(by_area?weight:1.);
      const double excess=w*value-1.;
      if (!(excess>0.)) return;
      double r[2], f[2], d[2];
      sys.cost+=.5*excess*excess;
      for (int i=0;i<2;++i) {
        r[i]=by_area?dot(t[i],da)/a:0.;
        f[i]=dot(t[i],gradient);
        d[i]=w*(f[i]-(2./3.)*value*r[i]);
        sys.g[i]+=excess*d[i];
      }
      for (int i=0;i<2;++i)
        for (int j=0;j<2;++j) {
          const double h=curvature*dot(t[i],apply(t[j]))-(2./3.)*(r[i]*f[j]+r[j]*f[i])
                         +(10./9.)*value*r[i]*r[j];
          sys.h[i][j]+=d[i]*d[j]+excess*w*h;
        }
    };
    // Right prism with unit metric advance, accounting for all orders of the three diagonals.
    const double q=SU2Native3D::MinimumMeanRatio, j=SU2Native3D::MinimumScaledJacobian;
    const double limit=SU2Native3D::MaximumMetricEdge;
    penalty(2*(uu+vv+s)+4,combine(4,mu,4,mv),8.,q*std::cbrt(4.)/12.,true);
    const auto side=[&](double l,V m,bool moving) {
      const auto grad=combine(2.,m,0.,{});
      penalty(l+1.,grad,moving?2.:0.,std::cbrt(j*j/2.),true);
      penalty(l+1.,grad,moving?2.:0.,1./(limit*limit),false);
    };
    side(uu,mu,true);
    side(vv,mv,true);
    side(s,{},false);
  }
};

static V optimize(const std::vector<Element>& model,const Frame& t,System current,size_t& work) {
  V x{};
  while (work<PatchOptimizerWork && current.cost>0.) {
    const auto step=current.solve(t);
    if (!(dot(step,step)>0.)) break;
    bool accepted=false;
    for (double alpha=1.;work<PatchOptimizerWork;alpha*=.5) {
      const auto trial=combine(1.,x,alpha,step);
      if (trial==x) break;
      ++work;
      System next;
      for (const auto& e:model) e.add(next,t,trial);
      if (next.cost<current.cost) {
        x=trial;
        current=next;
        accepted=true;
        break;
      }
    }
    if (!accepted) break;
  }
  return x;
}

static void check() {
  PointRow a{},b{},c{};
  a.tensor.xx=a.tensor.yy=a.tensor.zz=1;
  b.tensor=c.tensor=a.tensor;
  b.node.p={1.,0.,0.};
  c.node.p={.5,std::sqrt(.75),0.};
  auto t=frame({0.,0.,1.});
  System initial;
  Element(a,b,c).add(initial,t);
  if (initial.cost!=0.) throw std::logic_error("Equilateral pressure");
  a.node.p={.5,.84,0.};
  a.tensor.xy=.3;
  a.tensor.xx=2;
  t=frame({.2,.3,1});
  Element element(a,b,c);
  System center;
  element.add(center,t);
  if (!(center.cost>0.)) throw std::logic_error("Undetected compression");
  size_t work=1;
  const auto solution=optimize({element},t,center,work);
  System resolved;
  element.add(resolved,t,solution);
  if (!(resolved.cost<center.cost && work<=PatchOptimizerWork)) throw std::logic_error("Unresolved compression");
  const double eps=1.e-7;
  for (int j=0;j<2;++j) {
    System lo,hi;
    element.add(lo,t,combine(0.,{},-eps,t[j]));
    element.add(hi,t,combine(0.,{},eps,t[j]));
    const auto test=[&](double l,double h,double analytic) {
      if (!(std::abs((h-l)/(2*eps)-analytic)<1.e-6*(1+std::abs(analytic))))
        throw std::logic_error("Incorrect pressure derivative");
    };
    test(lo.cost,hi.cost,center.g[j]);
    for (int i=0;i<2;++i) test(lo.g[i],hi.g[i],center.h[i][j]);
  }
  System inverted;
  element.add(inverted,t,{2.,0.,0.});
  if (!std::isinf(inverted.cost)) throw std::logic_error("Missed signed reversal");
}
}  // namespace balance
