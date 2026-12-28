// Read-only interval test of curve correspondence. This never changes the imported model.
#include <BRep_Tool.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <Geom_BSplineCurve.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <IGESControl_Reader.hxx>
#include <IGESData_IGESModel.hxx>
#include <Interface_Static.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

struct Arc {
  Handle(Geom_BSplineCurve) curve;
  double a, b;
  gp_Pnt start() const { return curve->Value(a); }
  gp_Pnt end() const { return curve->Value(b); }
  double middle() const { return .5 * (a + b); }
  double near(const gp_Pnt& p) const {
    double u = middle();
    for (unsigned k = 0; k < 6; ++k) {
      gp_Pnt q;
      gp_Vec t;
      curve->D1(u, q, t);
      if (!(t.SquareMagnitude() > 0)) return middle();
      const double v = u + t.Dot(gp_Vec(q,p)) / t.SquareMagnitude();
      if (!(v > std::min(a,b) && v < std::max(a,b))) return middle();
      if (u == v) break;
      u = v;
    }
    return u;
  }
  // Elevate each polynomial span to degree five and bound its difference from its linear interpolant.
  double error() const {
    const gp_Pnt origin = start();
    const gp_Vec chord(origin, end());
    double bound = 0;
    for (int i = curve->FirstUKnotIndex(); i < curve->LastUKnotIndex(); ++i) {
      const auto lo = std::max(std::min(a,b),curve->Knot(i));
      const auto hi = std::min(std::max(a,b),curve->Knot(i+1));
      if (lo >= hi) continue;
      for (double t : {lo,hi}) {
        gp_Pnt p;
        gp_Vec derivative, second;
        curve->LocalD2(t,i,i+1,p,derivative,second);
        const auto d = gp_Vec(origin,p) - chord*((t-a)/(b-a));
        const auto v = derivative - chord/(b-a);
        const auto h = t == lo ? hi-lo : lo-hi;
        bound = std::max({bound, d.Magnitude(), (d+v*(h/5)).Magnitude(),
                          (d+v*(2*h/5)+second*(h*h/20)).Magnitude()});
      }
    }
    return bound;
  }
};

struct Match {
  unsigned calls = 0;
  double margin = 0, worst = 0;
  bool fits(Arc a, Arc b, double resolution, int depth=0) {
    if (++calls>32768 || depth>32) return false;
    const auto gap = std::max(a.start().Distance(b.start()),a.end().Distance(b.end()));
    worst = std::max(worst,gap);
    if (!(gap<resolution)) return false;
    const double upper = gap + a.error() + b.error();
    if (upper < resolution) {
      margin = std::max(margin, upper);
      return true;
    }
    const double u = a.middle(), v = b.near(a.curve->Value(u));
    if (u==a.a || u==a.b || v==b.a || v==b.b) return false;
    return fits({a.curve,a.a,u},{b.curve,b.a,v},resolution,depth+1) &&
           fits({a.curve,u,a.b},{b.curve,v,b.b},resolution,depth+1);
  }
};

int main(int argc,char** argv) {
  if (argc!=2) return 2;
  IGESControl_Reader reader;
  Interface_Static::SetCVal("xstep.cascade.unit","MM");
  if (reader.ReadFile(argv[1])!=IFSelect_RetDone) return 3;
  const auto& global=reader.IGESModel()->GlobalSection();
  const double res=global.Resolution()*global.UnitValue()/1000;
  std::cout << std::setprecision(10) << "resolution_m="<<res<<'\n';
  if (!(res>0 && std::abs(res-1e-6)<1e-14)) return 4;
  reader.TransferRoots();
  gp_Trsf transform;
  transform.SetScale(gp_Pnt(0,0,0),1./1000.);
  auto shape=BRepBuilderAPI_Transform(reader.OneShape(),transform,Standard_True).Shape();
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(shape,TopAbs_EDGE,edges);
  if (edges.Extent()!=30) return 5;
  std::vector<Arc> arcs;
  for (int i=1;i<=edges.Extent();++i) {
    auto edge=TopoDS::Edge(edges(i));
    Arc arc;
    auto c=BRep_Tool::Curve(edge,arc.a,arc.b);
    if (auto t=Handle(Geom_TrimmedCurve)::DownCast(c)) c=t->BasisCurve();
    arc.curve=Handle(Geom_BSplineCurve)::DownCast(c);
    std::cout << "edge " << i-1 << " " << c->DynamicType()->Name();
    if (arc.curve) {
      auto& s=arc.curve;
      std::cout << " degree="<<s->Degree()<<" rational="<<s->IsRational()<<" n="<<s->NbKnots();
      if (s->Degree()>5 || s->IsRational() || s->IsPeriodic() ||
          arc.a<s->FirstParameter() || arc.b>s->LastParameter()) s.Nullify();
    }
    std::cout << " supported="<<bool(arc.curve)<<'\n';
    arcs.push_back(arc);
  }
  int accepted = 0;
  for (int i=0;i<30;++i) for (int j=i+1;j<30;++j) {
    auto a=arcs[i], b=arcs[j];
    if (!a.curve || !b.curve) continue;
    if (a.start().Distance(b.end()) < res) std::swap(b.a,b.b);
    if (std::max(a.start().Distance(b.start()),a.end().Distance(b.end()))>=res) continue;
    Match f;
    const bool success=f.fits(a,b,res);
    accepted+=success;
    std::cout<<"match "<<i<<" "<<j<<" ok="<<success<<" calls="<<f.calls<<" max_um="<<1e6*f.worst
             <<" bound_um="<<1e6*f.margin<<'\n';
  }
  std::cout<<"accepted="<<accepted<<'\n';
}
