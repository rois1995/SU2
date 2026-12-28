// Read the M6 import with the same OCCT unit conversion and face order as CADModel3D::Load.
// Preserve every knot, pole and trim p-curve. Report unsupported representations instead of fitting.
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <Geom2d_Line.hxx>
#include <Geom2d_TrimmedCurve.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_Plane.hxx>
#include <IGESControl_Reader.hxx>
#include <Interface_Static.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Wire.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Edge.hxx>
#include <iomanip>
#include <fstream>
#include <iostream>

template <class P> void vec(std::ostream& out, const P& p) {
  out << ' ' << p.X() << ' ' << p.Y() << ' ' << p.Z();
}

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  IGESControl_Reader reader;
  Interface_Static::SetCVal("xstep.cascade.unit","MM");
  if (reader.ReadFile(argv[1]) != IFSelect_RetDone) return 3;
  reader.TransferRoots();
  gp_Trsf transform;
  transform.SetScale(gp_Pnt(0,0,0),1./1000.);
  auto shape = BRepBuilderAPI_Transform(reader.OneShape(), transform, Standard_True).Shape();
  TopTools_IndexedMapOfShape faces, edges;
  TopExp::MapShapes(shape, TopAbs_FACE, faces);
  TopExp::MapShapes(shape, TopAbs_EDGE, edges);
  if (faces.Extent()!=8 || edges.Extent()!=30) return 4;
  std::ofstream out(argv[2]);
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17);
  for (int i=1;i<=faces.Extent();++i) {
    auto f = TopoDS::Face(faces(i));
    double u0,u1,v0,v1;
    BRepTools::UVBounds(f,u0,u1,v0,v1);
    auto geom = BRep_Tool::Surface(f);
    out << "face " << i-1 << ' ' << f.Orientation() << ' ' << u0 << ' ' << u1 << ' ' << v0 << ' ' << v1 << '\n';
    if (auto s=Handle(Geom_BSplineSurface)::DownCast(geom)) {
      if (s->IsURational() || s->IsVRational() || s->IsUPeriodic() || s->IsVPeriodic()) return 5;
      out << "spline " << s->UDegree() << ' ' << s->VDegree() << ' ' << s->NbUPoles() << ' ' << s->NbVPoles() << '\n';
      out << "u";
      for (int k=1;k<=s->NbUKnots();++k) for (int n=0;n<s->UMultiplicity(k);++n) out << ' ' << s->UKnot(k);
      out << "\nv";
      for (int k=1;k<=s->NbVKnots();++k) for (int n=0;n<s->VMultiplicity(k);++n) out << ' ' << s->VKnot(k);
      out << "\np";
      for (int k=1;k<=s->NbUPoles();++k) for (int n=1;n<=s->NbVPoles();++n) vec(out,s->Pole(k,n));
      out << '\n';
    } else if (auto p=Handle(Geom_Plane)::DownCast(geom)) {
      out << "plane";
      vec(out,p->Location());
      vec(out,p->Position().XDirection());
      vec(out,p->Position().YDirection());
      out << '\n';
    } else {
      std::cerr << geom->DynamicType()->Name() << '\n';
      return 6;
    }
    int wires=0;
    for (TopExp_Explorer w(f, TopAbs_WIRE);w.More();w.Next()) {
      ++wires;
      auto wire = TopoDS::Wire(w.Current());
      if (!wire.IsSame(BRepTools::OuterWire(f))) return 7;
      out << "wire\n";
      for (BRepTools_WireExplorer it(wire,f);it.More();it.Next()) {
        auto edge=it.Current();
        double a,b;
        auto curve=BRep_Tool::CurveOnSurface(edge,f,a,b);
        if (auto t=Handle(Geom2d_TrimmedCurve)::DownCast(curve)) curve=t->BasisCurve();
        out << "edge " << edges.FindIndex(edge)-1 << ' ' << edge.Orientation() << ' ' << a << ' ' << b << ' ' << BRep_Tool::Tolerance(edge) << '\n';
        if (auto l=Handle(Geom2d_Line)::DownCast(curve)) {
          out << "line " << l->Location().X() << ' ' << l->Location().Y() << ' ' << l->Direction().X() << ' ' << l->Direction().Y() << '\n';
        } else if (auto s=Handle(Geom2d_BSplineCurve)::DownCast(curve)) {
          if (s->IsRational() || s->IsPeriodic()) return 8;
          out << "curve " << s->Degree() << ' ' << s->NbPoles() << "\nt";
          for (int k=1;k<=s->NbKnots();++k) for (int n=0;n<s->Multiplicity(k);++n) out << ' ' << s->Knot(k);
          out << "\nc";
          for (int k=1;k<=s->NbPoles();++k) out << ' ' << s->Pole(k).X() << ' ' << s->Pole(k).Y();
          out << '\n';
        } else {
          std::cerr << curve->DynamicType()->Name() << '\n';
          return 9;
        }
      }
    }
    if (wires!=1) return 10;
  }
  out.close();
}
