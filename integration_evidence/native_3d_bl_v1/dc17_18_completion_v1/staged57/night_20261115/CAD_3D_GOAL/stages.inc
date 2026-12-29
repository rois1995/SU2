#include "../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    if (argc != 2 || SU2_MPI::GetSize() != 6) throw std::runtime_error("Need STEP file and six ranks");
    auto model = SU2NativeCAD::CADModel3D::Load(argv[1], "IN");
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
    const int rank = SU2_MPI::GetRank();
    for (const std::string level : {"16", "4"}) {
      std::vector<std::array<SU2Native3D::Point,3>> tris;
      std::vector<double> tolerances;
      std::ifstream in("stage-" + level + ".txt");
      std::array<SU2Native3D::Point,3> tri;
      while (in >> id >> tol) {
        if (!active.count(id) || !(tol >= limits.at(id))) throw std::runtime_error("Stage tolerance");
        for (auto& p : tri)
          if (!(in >> p.x >> p.y >> p.z)) throw std::runtime_error("Stage coordinates");
        tris.push_back(tri);
        tolerances.push_back(tol);
      }
      if (!in.eof() || tris.empty()) throw std::runtime_error("Stage triangles");
      const auto filename = "sample-" + level + "-" + std::to_string(rank) + ".csv";
      forward = std::fopen(filename.c_str(), "wx");
      if (!forward) throw std::runtime_error("Cannot record stage");
      coarse = true;
      const double start = MPI_Wtime();
      const auto cert = model->CertifyHausdorff(tris,tolerances,.005,0.,&active,&limits,MPI_COMM_WORLD);
      if (std::ferror(forward) || std::fclose(forward)) throw std::runtime_error("Stage output");
      struct rusage usage{};
      if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Stage RSS");
      long sum = 0;
      MPI_Allreduce(&usage.ru_maxrss,&sum,1,MPI_LONG,MPI_SUM,MPI_COMM_WORLD);
      if (!rank) std::cout << std::setprecision(17) << "level=" << level << " tris=" << tris.size()
          << " violations=" << cert.mesh_exceeding_tol << " max=" << cert.mesh_to_cad_max
          << " missing=" << cert.failed_projections << " sum_KiB=" << sum << " seconds=" << MPI_Wtime()-start << std::endl;
      if (sum > 19073*1024 || cert.failed_projections) throw std::runtime_error("RSS or projection");
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
