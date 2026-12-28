// A narrow extension of a single planar STEP face lies between UV samples.
#include "CNativeCADReference3D.hpp"
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <STEPControl_Writer.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Pln.hxx>
#include <iostream>
#include <stdexcept>

using namespace SU2NativeCAD;
bool Check(const std::string& path, bool extension) {
  BRepBuilderAPI_MakePolygon p;
  const double end = extension ? 32. : 64.;
  p.Add({0.,0.,0.});
  p.Add({end,0.,0.});
  if (extension) {
    p.Add({32.,.07,0.});
    p.Add({64.,.07,0.});
    p.Add({64.,.08,0.});
    p.Add({32.,.08,0.});
  }
  p.Add({end,64.,0.});
  p.Add({0.,64.,0.});
  p.Close();
  BRepBuilderAPI_MakeFace face(gp_Pln(gp::XOY()), p.Wire());
  STEPControl_Writer writer;
  if (!face.IsDone() || writer.Transfer(face.Face(), STEPControl_AsIs) != IFSelect_RetDone ||
      writer.Write(path.c_str()) != IFSelect_RetDone) throw std::runtime_error("Invalid STEP fixture");
  auto cad = CADModel3D::Load(path, "MM");
  const auto witness = cad->ProjectOnSpecificFace({63.,.075,0.},0);
  if (cad->NumFaces()!=1 || !witness.valid || !witness.in_trim || witness.distance>1e-10)
    throw std::runtime_error("Witness is not on the trimmed STEP face");
  std::vector<std::array<Point,3>> mesh;
  for (double x = 0.; x < end; x+=32.) for (double y = 0.; y < 64.; y+=32.) {
    Point a{x,y,0}, b{x+32,y,0}, c{x+32,y+32,0}, d{x,y+32,0};
    mesh.push_back({a,b,c});
    mesh.push_back({a,c,d});
  }
  const auto r = cad->CertifyHausdorff(mesh, {}, .05);
  std::cout << "trimmed extension=" << extension << " actual_witness_distance=" << std::max(0.,63.-end)
            << " checked=" << r.cad_ref_samples_checked << " fail=" << r.cad_exceeding_tol
            << " depth_exhausted=" << r.depth_exhausted_cells << " max=" << r.cad_to_mesh_max
            << " passed=" << r.within_tolerance << std::endl;
  if (!extension) return r.within_tolerance;
  if (r.verdict != CADHausdorffCertificate::Verdict::Violated || r.cad_to_mesh_sampled_max < 31.0) return false;
  // The same domain with the strip restored must never count exterior centers as violations.
  Point a{32,.07,0}, b{64,.07,0}, c{64,.08,0}, d{32,.08,0};
  mesh.push_back({a,b,c});
  mesh.push_back({a,c,d});
  const auto full = cad->CertifyHausdorff(mesh, {}, .05);
  std::cout << "trimmed restored fail=" << full.cad_exceeding_tol << " depth_exhausted="
            << full.depth_exhausted_cells << " max=" << full.cad_to_mesh_sampled_max
            << " passed=" << full.within_tolerance << std::endl;
  return full.cad_exceeding_tol == 0 && full.mesh_exceeding_tol == 0 &&
         full.cad_to_mesh_sampled_max < 1e-8 && full.occt_exceptions == 0 &&
         (full.within_tolerance || full.depth_exhausted_cells > 0);
}

int main(int argc, char** argv) {
  MPI_Init(&argc,&argv);
  const bool rect = Check("rect.stp",false);
  const bool finger = Check("finger.stp",true);
  MPI_Finalize();
  return rect && finger ? 0 : 1;
}
