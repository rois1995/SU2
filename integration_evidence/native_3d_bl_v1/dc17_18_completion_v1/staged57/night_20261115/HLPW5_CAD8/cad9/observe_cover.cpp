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

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <map>
#include <cstdint>
#include <stdexcept>
struct Point {double x,y,z;};
struct FaceRecord {
  TopoDS_Face face;
  Handle(Geom_Surface) surface;
  double umin,umax,vmin,vmax;
};
#include "CNativeCADCoverage3D.inc"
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
  std::vector<std::array<Point,3>> wall(15833);
  std::ifstream in(argv[2]);
  for(auto& t:wall) for(auto& p:t) in>>p.x>>p.y>>p.z;
  if(!in || !(in>>std::ws).eof()) return 8;
  std::vector<FaceRecord> records;
  for(int i=1;i<=faces.Extent();++i) {
    auto f = TopoDS::Face(faces(i));
    FaceRecord rec{f,BRep_Tool::Surface(f),0,0,0,0};
    BRepTools::UVBounds(f,rec.umin,rec.umax,rec.vmin,rec.vmax);
    records.push_back(rec);
  }
  std::cout << coverage::Prove(records,std::vector<uint8_t>(records.size(),1),wall,{},1e-4,nullptr) << std::endl;
}
