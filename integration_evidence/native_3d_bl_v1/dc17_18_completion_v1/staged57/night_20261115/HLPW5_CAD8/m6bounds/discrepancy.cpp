// Read-only diagnostic of the imported CAD edges, with and without the solver unit conversion.
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepCheck_Result.hxx>
#include <BRepLib_CheckCurveOnSurface.hxx>
#include <BRep_Tool.hxx>
#include <Geom2d_Curve.hxx>
#include <Geom_Curve.hxx>
#include <Geom_Surface.hxx>
#include <IGESControl_Reader.hxx>
#include <STEPControl_Reader.hxx>
#include <string>
#include <vector>
#include <Interface_Static.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Edge.hxx>
#include <iomanip>
#include <iostream>

void errors(BRepCheck_Analyzer& check, const TopoDS_Face& f, int id) {
  for (const auto kind : {TopAbs_FACE, TopAbs_WIRE, TopAbs_EDGE, TopAbs_VERTEX}) {
    for (TopExp_Explorer ex(f,kind);ex.More();ex.Next()) {
      const auto& res = check.Result(ex.Current());
      if (res.IsNull()) continue;
      const auto report=[&](auto& list) {
        for (auto code:list) if (code!=BRepCheck_NoError) {
          std::cout<<"issue face="<<id<<" type="<<int(kind)<<" ";
          BRepCheck::Print(code,std::cout);
          std::cout<<'\n';
        }
      };
      report(res->Status());
      if (kind!=TopAbs_FACE && res->IsStatusOnShape(f)) report(res->StatusOnShape(f));
    }
  }
}

int main(int argc,char **argv) {
  if (argc!=3) return 2;
  const bool step=std::string(argv[2])=="IN";
  if (!step && std::string(argv[2])!="M") return 2;
  for (double unit:{1.,step ? 25.4 : 1000.}) {
    TopoDS_Shape s;
    if (step) {
      STEPControl_Reader reader;
      Interface_Static::SetCVal("xstep.cascade.unit","MM");
      reader.SetSystemLengthUnit(1.0);
      if (reader.ReadFile(argv[1])!=IFSelect_RetDone) return 3;
      reader.TransferRoots();
      s=reader.OneShape();
    } else {
      IGESControl_Reader reader;
      Interface_Static::SetCVal("xstep.cascade.unit","MM");
      if (reader.ReadFile(argv[1])!=IFSelect_RetDone) return 3;
      reader.TransferRoots();
      s=reader.OneShape();
    }
    if (unit!=1.) {
      gp_Trsf transform;
      transform.SetScale(gp_Pnt(0,0,0),1./unit);
      s=BRepBuilderAPI_Transform(s,transform,Standard_True).Shape();
    }
    TopTools_IndexedMapOfShape faces, edges;
    TopExp::MapShapes(s,TopAbs_FACE,faces);
    TopExp::MapShapes(s,TopAbs_EDGE,edges);
    std::vector<int> ids(edges.Extent()+1,-1);
    int usable=0;
    for (int i=1;i<=edges.Extent();++i) {
      auto edge=TopoDS::Edge(edges(i));
      double first,last;
      if (!BRep_Tool::Degenerated(edge) && !BRep_Tool::Curve(edge,first,last).IsNull() && last>first)
        ids[i]=usable++;
    }
    std::cout<<"faces="<<faces.Extent()<<" edges="<<edges.Extent()<<" usable="<<usable<<std::endl;
    if (faces.Extent()!=(step ? 33 : 8) || usable!=(step ? 144 : 30)) return 4;
    BRepCheck_Analyzer check(s,true,false,true), sampled(s,true,false,false);
    std::cout<<std::setprecision(15)<<"unit_mm="<<unit<<" sampled="<<sampled.IsValid()
             <<" exact_mode="<<check.IsValid()<<'\n';
    int count=0, above=0, skipped=0;
    for (int i=1;i<=faces.Extent();++i) {
      auto f=TopoDS::Face(faces(i));
      if (!check.IsValid(f)) errors(check,f,i-1);
      const auto surf=BRep_Tool::Surface(f);
      for (TopExp_Explorer ex(f,TopAbs_EDGE);ex.More();ex.Next()) {
        auto edge=TopoDS::Edge(ex.Current());
        if (ids.at(edges.FindIndex(edge))<0 || !BRep_Tool::SameParameter(edge) || !BRep_Tool::SameRange(edge)) {
          std::cout<<"skipped="<<edges.FindIndex(edge)-1<<" degenerate="<<BRep_Tool::Degenerated(edge)
                   <<" same_parameter="<<BRep_Tool::SameParameter(edge)<<" same_range="<<BRep_Tool::SameRange(edge)<<'\n';
          ++skipped;
          continue;
        }
        BRepLib_CheckCurveOnSurface probe(edge,f);
        probe.Perform();
        if (!probe.IsDone()) {
          std::cout<<"skipped="<<edges.FindIndex(edge)-1<<" probe_error="<<probe.ErrorStatus()<<'\n';
          ++skipped;
          continue;
        }
        double a,b,c,d;
        auto curve=BRep_Tool::Curve(edge,a,b);
        auto pcurve=BRep_Tool::CurveOnSurface(edge,f,c,d);
        double t=probe.MaxParameter();
        if (curve.IsNull() || pcurve.IsNull() || !(t>=a && t<=b && t>=c && t<=d)) return 7;
        auto uv=pcurve->Value(t);
        auto point=curve->Value(t);
        const auto dist=unit*point.Distance(surf->Value(uv.X(),uv.Y()));
        const auto tol=unit*BRep_Tool::Tolerance(edge);
        if (!(std::abs(dist-unit*probe.MaxDistance())<1.e-9)) {
          std::cerr<<"inconsistent trial="<<unit<<" face="<<i-1<<" edge="<<edges.FindIndex(edge)-1
                   <<" distance="<<dist<<" maximum="<<unit*probe.MaxDistance()<<std::endl;
          return 8;
        }
        ++count;
        if (dist>tol) ++above;
        std::cout<<"edge="<<ids.at(edges.FindIndex(edge))<<" face="<<i-1<<" t="<<t<<" delta_mm="<<dist
                 <<" edge_tol_mm="<<tol<<" ratio="<<dist/tol<<" outside="<<(dist>tol)<<'\n';
      }
    }
    if ((!step && (count!=30 || skipped)) || (step && count==0)) return 9;
    std::cout<<"checked="<<count<<" above="<<above<<" skipped="<<skipped<<std::endl;
  }
}
