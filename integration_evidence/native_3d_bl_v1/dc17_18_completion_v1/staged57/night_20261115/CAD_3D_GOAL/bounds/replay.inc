#include "../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <sys/resource.h>

int main(int argc, char** argv) {
  int rc = 0;
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2NativeCAD;
    const int rank = SU2_MPI::GetRank();
    if (argc != 2 || SU2_MPI::GetSize() != 6) throw std::runtime_error("Need STEP file and six ranks");
    if (!rank) checkBox();
    const auto model = CADModel3D::Load(argv[1], "IN");
    std::ifstream supports("supports.txt");
    std::set<int> active;
    std::map<int,double> limits;
    int id;
    double tol;
    while (supports >> id >> tol) {
      if (!(tol > 0) || !active.insert(id).second) throw std::runtime_error("Support inventory");
      limits[id] = tol;
    }
    if (!supports.eof() || active.size() != 27) throw std::runtime_error("Missing active face");
    for (int event : {2,1}) {
      std::vector<std::array<SU2Native3D::Point,3>> tris;
      std::vector<double> tolerances;
      std::ifstream input("wall-" + std::to_string(event) + ".bin",std::ios::binary);
      double w[10];
      while (input.read(reinterpret_cast<char*>(w),sizeof(w))) {
        tris.push_back({{{w[1],w[2],w[3]},{w[4],w[5],w[6]},{w[7],w[8],w[9]}}});
        tolerances.push_back(w[0]);
      }
      if (!input.eof() || input.gcount() || tris.size() != (event == 2 ? 255987u : 168653u))
        throw std::runtime_error("Incomplete wall");
      cost = {};
      by_face.clear();
      MPI_Barrier(MPI_COMM_WORLD);
      const double start = MPI_Wtime();
      const auto cert = model->CertifyHausdorff(tris,tolerances,.005,0.,&active,&limits,MPI_COMM_WORLD);
      const double elapsed = MPI_Wtime() - start;
      struct rusage usage{};
      if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("RSS unavailable");
      std::ofstream out("cost-" + std::to_string(event) + "-" + std::to_string(rank) + ".txt");
      out.exceptions(std::ios::failbit | std::ios::badbit);
      out << std::setprecision(17) << "event rank queries old_fallback new_fallback recovered introduced"
          << " over_microinch worst_difference skipped time_old time_fallback forward reverse proof_rest elapsed KiB\n"
          << event << ' ' << rank << ' ' << cost.count << ' ' << cost.legacy << ' ' << cost.fallback << ' '
          << cost.recovered << ' ' << cost.new_fail << ' ' << cost.changed << ' ' << cost.maximum << ' '
          << cost.skipped << ' ' << cost.clipped << ' ' << cost.value << ' ' << cost.forward << ' ' << cost.reverse
          << ' ' << elapsed - cost.forward - cost.reverse << ' ' << elapsed << ' ' << usage.ru_maxrss << '\n';
      out.close();
      out.open("face-" + std::to_string(event) + "-" + std::to_string(rank) + ".txt");
      out << "event rank face queries old_fallback new_fallback recovered introduced time_value nprobe time_probe"
          << " x y z d_clipped d_value d_boxed\n";
      for (const auto& pair : by_face) {
        const auto& c=pair.second;
        out << event << ' ' << rank << ' ' << pair.first << ' ' << c.count << ' ' << c.legacy << ' ' << c.fallback
            << ' ' << c.recovered << ' ' << c.introduced << ' ' << c.value << ' ' << c.observed << ' ' << c.probe
            << ' ' << c.example.x << ' ' << c.example.y << ' ' << c.example.z << ' ' << c.guess_distance
            << ' ' << c.old_distance << ' ' << c.new_distance << '\n';
      }
      out.close();
      if (!rank) std::cout << std::setprecision(17) << "event=" << event << " passed=" << cert.within_tolerance
          << " m2s=" << cert.mesh_to_cad_max << " s2m=" << cert.cad_to_mesh_sampled_max
          << " m2s_failed=" << cert.mesh_exceeding_tol << " s2m_failed=" << cert.cad_exceeding_tol
          << " unproved_forward=" << cert.unproven_mesh_triangles << " unproved_reverse=" << cert.unproven_cad_cells
          << " projection_failed=" << cert.failed_projections << " covered=" << cert.covered_cad_faces
          << " samples=" << cert.cad_ref_samples_checked << " tiles=" << cert.continuous_tiles
          << " seconds=" << elapsed << std::endl;
      if (cost.recovered + cost.fallback != cost.legacy + cost.new_fail || !cert.within_tolerance ||
          cert.mesh_triangles_checked != tris.size() || cert.covered_cad_faces != active.size() ||
          !cert.continuous_tiles || cert.failed_projections || cert.mesh_exceeding_tol || cert.cad_exceeding_tol ||
          cert.unproven_mesh_triangles || cert.unproven_cad_cells)
        rc = 2;
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return rc;
}
