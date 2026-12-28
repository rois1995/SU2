// Check both directions with independently known misses and a complete control.
#include "CNativeCADReference3D.hpp"
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <Geom_BSplineSurface.hxx>
#include <STEPControl_Writer.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Pln.hxx>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace SU2NativeCAD;
using Mesh = std::vector<std::array<Point,3>>;

static void Square(Mesh& mesh, double x, double width) {
  Point a{x,0,0}, b{x+width,0,0}, c{x+width,width,0}, d{x,width,0};
  mesh.push_back({a,b,c});
  mesh.push_back({a,c,d});
}

static bool Check(bool hole) {
  const char* path = hole ? "hole.stp" : "active.stp";
  BRepBuilderAPI_MakeFace square(gp_Pln(gp::XOY()), 0., 64., 0., 64.);
  const gp_Pnt a{1.,2.,0.}, b{1.,2.4,0.}, c{1.4,2.4,0.}, d{1.4,2.,0.};
  if (hole) square.Add(BRepBuilderAPI_MakePolygon(a,b,c,d,true).Wire());
  STEPControl_Writer writer;
  if (!square.IsDone() || writer.Transfer(square.Face(), STEPControl_AsIs) != IFSelect_RetDone)
    throw std::runtime_error("Invalid square");
  if (!hole) {
    BRepBuilderAPI_MakeFace other(gp_Pln(gp::XOY()), 67., 71., 0., 4.);
    if (!other.IsDone() || writer.Transfer(other.Face(), STEPControl_AsIs) != IFSelect_RetDone)
      throw std::runtime_error("Invalid second face");
  }
  if (writer.Write(path) != IFSelect_RetDone) throw std::runtime_error("Cannot write STEP");
  const auto model = CADModel3D::Load(path, "MM");
  const auto f = model->ProjectToFace({10.,10.,0.}, -1, nullptr, .05, true);
  if (!f.valid || !f.in_trim || model->NumFaces() != (hole ? 1u : 2u)) throw std::runtime_error("Missing face");
  const std::set<int> active{f.face_id};
  Mesh mesh;
  Square(mesh, 0., 64.);
  if (hole) {
    const Point missing{1.2,2.2,0.};
    Point ep{};
    double dist = 0;
    const auto q = model->ProjectOnSpecificFace(missing, f.face_id);
    if (!q.valid || q.in_trim || model->ProjectToAnyEdge(missing,1.,ep,dist)<0 || std::abs(dist-.2)>1e-8)
      throw std::runtime_error("Hole witness does not match the STEP file");
  } else {
    const auto q = model->ProjectToFace({71.,2.,0.}, -1, nullptr, 1., true);
    if (!q.valid || !q.in_trim || active.count(q.face_id)) throw std::runtime_error("Invalid active set");
    Square(mesh, 67., 4.);
  }
  const auto r = model->CertifyHausdorff(mesh, {}, .05, 0., &active);
  std::cout << "domain " << path << " witness_mm=" << (hole?.2:7.)
            << " forward=" << r.mesh_to_cad_max << " inverse=" << r.cad_to_mesh_sampled_max
            << " failed_proj=" << r.failed_projections << " exhausted=" << r.depth_exhausted_cells
            << " passed=" << r.within_tolerance << std::endl;
  if (hole) return r.verdict == CADHausdorffCertificate::Verdict::Incomplete && !r.failed_projections;
  const auto both = model->CertifyHausdorff(mesh, {}, .05);
  std::cout << "domain both passed=" << both.within_tolerance << std::endl;
  return both.within_tolerance && r.verdict == CADHausdorffCertificate::Verdict::Violated &&
         !r.worst_m2s.empty() && std::abs(r.worst_m2s.front().p.x - 71.) < 1e-8 &&
         r.worst_m2s.front().face_id == f.face_id &&
         r.mesh_exceeding_tol == 2 && std::abs(r.mesh_to_cad_max - 7.) < 1e-8;
}

static bool CheckBump() {
  TColgp_Array2OfPnt poles(1,5,1,5);
  TColStd_Array1OfReal u(1,5), v(1,5);
  TColStd_Array1OfInteger m(1,5);
  for (int i=1; i<=5; ++i) {
    u(i) = std::array<double,5>{0.,1.,1.2,1.4,64.}[i-1];
    v(i) = std::array<double,5>{0.,2.,2.2,2.4,64.}[i-1];
    m(i) = (i == 1 || i == 5) ? 2 : 1;
  }
  for (int i=1; i<=5; ++i)
    for (int j=1; j<=5; ++j)
      poles(i,j) = gp_Pnt(u(i), v(j), (i==3 && j==3) ? .2 : 0.);
  Handle(Geom_BSplineSurface) bump = new Geom_BSplineSurface(poles,u,v,m,m,1,1);
  BRepBuilderAPI_MakeFace face(bump,1e-7);
  STEPControl_Writer writer;
  if (!face.IsDone() || writer.Transfer(face.Face(), STEPControl_AsIs) != IFSelect_RetDone ||
      writer.Write("bump.stp") != IFSelect_RetDone) throw std::runtime_error("Invalid STEP bump");
  const auto model = CADModel3D::Load("bump.stp", "MM");
  const auto witness = model->EvaluateFace(0, 1.2, 2.2, false, false);
  if (!witness.valid || !witness.in_trim || std::abs(witness.point.z-.2)>1e-8)
    throw std::runtime_error("STEP bump does not match the analytic witness");
  Mesh mesh;
  Square(mesh,0.,64.);
  const auto r = model->CertifyHausdorff(mesh, {}, .05);
  std::cout << "domain bump.stp witness_mm=" << witness.point.z << " forward=" << r.mesh_to_cad_max
            << " inverse=" << r.cad_to_mesh_sampled_max << " exhausted=" << r.depth_exhausted_cells
            << " passed=" << r.within_tolerance << std::endl;
  return !r.within_tolerance && !r.failed_projections;
}

int main(int argc, char** argv) {
  MPI_Init(&argc,&argv);
  const bool hole = Check(true);
  const bool active = Check(false);
  const bool bump = CheckBump();
  MPI_Finalize();
  return hole && active && bump ? 0 : 1;
}
