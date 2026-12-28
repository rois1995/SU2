
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>

int main(int argc, char **argv) {
  MPI_Init(&argc, &argv);
  int rank = 0;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  try {
    if (argc != 3 && argc != 4) throw std::runtime_error("Need STEP file, pre-BL CSV and optional face list");
    auto cad = SU2NativeCAD::CADModel3D::Load(argv[1], "IN");
    std::set<int> active;
    if (argc == 4) {
      std::ifstream faces(argv[3]);
      int f;
      while (faces >> f)
        if (f < 0 || size_t(f) >= cad->NumFaces() || !active.insert(f).second)
          throw std::runtime_error("Invalid or duplicate active face");
      if (!faces.eof() || active.empty()) throw std::runtime_error("Invalid active face list");
    }
    std::ifstream input(argv[2]);
    std::string line;
    if (!std::getline(input, line) || line != "tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd")
      throw std::runtime_error("Unexpected header");
    std::vector<std::array<SU2Native3D::Point, 3>> tris;
    std::vector<double> tol;
    while (std::getline(input, line)) {
      std::replace(line.begin(), line.end(), ',', ' ');
      std::istringstream row(line);
      uint64_t id, v0, v1, v2;
      unsigned spec;
      double t;
      std::array<SU2Native3D::Point, 3> tri{};
      row >> id >> v0 >> v1 >> v2;
      for (auto& p : tri) row >> p.x >> p.y >> p.z;
      if (!(row >> spec >> t) || id != tris.size() || !(t > 0))
        throw std::runtime_error("Invalid row or non-sequential ID");
      tris.push_back(tri);
      tol.push_back(t);
    }
    const auto file = "witness-" + std::to_string(rank) + ".csv";
    probe_output = std::fopen(file.c_str(), "wx");
    if (!probe_output || tris.empty()) throw std::runtime_error("Output exists, is unwritable or CSV is empty");
    const auto result = cad->CertifyHausdorff(tris, tol, *std::min_element(tol.begin(), tol.end()),
                                              0., active.empty() ? nullptr : &active, nullptr, MPI_COMM_WORLD);
    if (std::ferror(probe_output) || std::fclose(probe_output)) throw std::runtime_error("Write failed");
    if (rank == 0)
      std::cout << std::setprecision(17) << "M2S_ONLY checked=" << result.mesh_triangles_checked
                << " violations=" << result.mesh_exceeding_tol << " max=" << result.mesh_to_cad_max
                << " failed_proj=" << result.failed_projections << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "rank=" << rank << " " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
    return 1;
  }
  MPI_Finalize();
  return 0;
}
