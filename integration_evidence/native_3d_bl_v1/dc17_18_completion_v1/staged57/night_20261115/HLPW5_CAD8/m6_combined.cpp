// Read-only bidirectional audit of a hypothetical M6 wall. Neither a binding nor an adaptation.
#include "CNativeCADReference3D.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sys/resource.h>

int main(int argc,char** argv) {
  if (argc!=3) return 2;
  MPI_Init(&argc,&argv);
  auto cad=SU2NativeCAD::CADModel3D::Load(argv[1],"M");
  if (cad->NumFaces()!=8 || cad->NumEdges()!=30) return 3;
  std::ifstream in(argv[2]);
  std::vector<std::array<SU2Native3D::Point,3>> wall(15833);
  for (auto& t:wall)
    for (auto& p:t)
      if (!(in >> p.x >> p.y >> p.z)) return 4;
  if (in >> std::ws && in.peek()!=EOF) return 5;
  std::set<int> active;
  std::map<int,double> tolerances;
  for (int f=0;f<8;++f) {
    active.insert(f);
    tolerances.emplace(f,1e-4);
  }
  auto start=MPI_Wtime();
  auto c=cad->CertifyHausdorff(wall,std::vector<double>(wall.size(),1.e-4),1.e-4,0.,&active,&tolerances,MPI_COMM_SELF);
  double seconds=MPI_Wtime()-start;
  struct rusage usage{};
  if (getrusage(RUSAGE_SELF,&usage)) return 6;
  std::cout << std::setprecision(17) << "faces=" << c.covered_cad_faces << " samples=" << c.cad_ref_samples_checked << " sampled_fail=" << c.mesh_exceeding_tol << "/" << c.cad_exceeding_tol
            << " max_m=" << c.mesh_to_cad_max << "/" << c.cad_to_mesh_sampled_max
            << " unproven=" << c.unproven_mesh_triangles << "/" << c.unproven_cad_cells
            << " exhausted=" << c.depth_exhausted_cells << " failed_proj=" << c.failed_projections
            << " verdict=" << int(c.verdict) << " seconds=" << seconds << " peak_kib=" << usage.ru_maxrss << '\n';
  for (const auto& w:c.worst_s2m)
    std::cout << "inverse face=" << w.face_id << " d=" << w.dist << " tol=" << w.tol
              << " p=" << w.p.x << ',' << w.p.y << ',' << w.p.z << '\n';
  MPI_Finalize();
  return c.expected_cad_faces==8 && c.covered_cad_faces==8 && c.mesh_triangles_checked==wall.size() &&
         !c.failed_projections && seconds<=5400 && usage.ru_maxrss<=19073L*1024?0:7;
}
