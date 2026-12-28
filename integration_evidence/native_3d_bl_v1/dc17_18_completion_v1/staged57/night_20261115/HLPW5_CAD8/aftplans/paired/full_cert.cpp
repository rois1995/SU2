// Exercise the unmodified bidirectional admission code on the frozen HLPW5 surface.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/resource.h>

int main(int argc, char** argv) {
  MPI_Init(&argc, &argv);
  int rank = 0;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  try {
    if (argc != 5) throw std::runtime_error("Expected STEP, triangles, original associations, config");
    const auto cad = SU2NativeCAD::CADModel3D::Load(argv[1], "IN");
    std::ifstream config(argv[4]);
    std::vector<std::string> names;
    std::map<std::string, double> limits;
    std::string text;
    while (std::getline(config, text)) {
      text = text.substr(0, text.find('%'));
      for (auto& ch : text)
        if (ch == '=' || ch == ',' || ch == '(' || ch == ')') ch = ' ';
      std::istringstream row(text);
      std::string key, name;
      row >> key;
      if (key == "ADAP_BL_MARKER")
        while (row >> name) names.push_back(name);
      if (key == "ADAP_HAUSD") {
        double tol;
        while (row >> name >> tol)
          if (!(tol > 0) || !limits.emplace(name, tol).second) throw std::runtime_error("Invalid tolerance");
      }
    }
    std::ifstream authority(argv[3]);
    std::set<int> active;
    std::map<int, double> face_tols;
    size_t mapped = 0;
    while (std::getline(authority, text)) {
      if (text.compare(0, 2, "F,") != 0) continue;
      std::replace(text.begin(), text.end(), ',', ' ');
      std::istringstream row(text);
      std::string kind, name;
      uint64_t id;
      int dim, face;
      if (!(row >> kind >> id >> name >> dim >> face) || dim != 2 || face < 0 ||
          size_t(face) >= cad->NumFaces() || std::find(names.begin(), names.end(), name) == names.end())
        throw std::runtime_error("Unexpected wall assignment");
      const double tol = limits.at(name);
      if (active.insert(face).second) face_tols.emplace(face, tol);
      else face_tols.at(face) = std::min(face_tols.at(face), tol);
      ++mapped;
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
      if (spec >= names.size() || t != limits.at(names[spec])) throw std::runtime_error("Mismatched marker or tolerance");
      tris.push_back(tri);
      tol.push_back(t);
    }
    if (mapped != 77264 || names.size() != 6 || active.size() != 27 || tris.size() != 394194)
      throw std::runtime_error("Unexpected fixture counts");
    if (rank == 0) {
      for (const auto& pair : face_tols) std::cout << "face " << pair.first << " tol " << pair.second << '\n';
      std::cout << "start triangles=" << tris.size() << " assignments=" << mapped << std::endl;
    }
    MPI_Barrier(MPI_COMM_WORLD);
    const auto start = MPI_Wtime();
    const auto c = cad->CertifyHausdorff(tris, tol, *std::min_element(tol.begin(), tol.end()),
                                         0., &active, &face_tols, MPI_COMM_WORLD);
    const double seconds = MPI_Wtime() - start;
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage");
    long sum = 0;
    MPI_Reduce(&usage.ru_maxrss, &sum, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    if (rank == 0) {
      std::cout << std::setprecision(17) << "CERT verdict=" << int(c.verdict) << " faces=" << c.covered_cad_faces
                << "/" << c.expected_cad_faces << " t=" << seconds << " peak_sum_KiB=" << sum
                << " failed_proj=" << c.failed_projections << " occt=" << c.occt_exceptions << '\n'
                << "M2S n=" << c.mesh_triangles_checked << " fail=" << c.mesh_exceeding_tol
                << " max=" << c.mesh_to_cad_max << " p99=" << c.mesh_to_cad_p99
                << " unproven=" << c.unproven_mesh_triangles << '\n'
                << "S2M n=" << c.cad_ref_samples_checked << " fail=" << c.cad_exceeding_tol
                << " sampled_max=" << c.cad_to_mesh_sampled_max << " p99=" << c.cad_to_mesh_p99
                << " unproven=" << c.unproven_cad_cells << " exhausted=" << c.depth_exhausted_cells << '\n';
      for (const auto& w : c.worst_s2m)
        std::cout << "inverse face=" << w.face_id << " d=" << w.dist << " tol=" << w.tol
                  << " p=" << w.p.x << ',' << w.p.y << ',' << w.p.z << '\n';
      std::cout.flush();
      if (sum > 19073L * 1024 || seconds > 5400 || c.mesh_triangles_checked != tris.size() ||
          c.expected_cad_faces != 27 || c.mesh_exceeding_tol + 24 != 405 ||
          c.verdict != SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated)
        throw std::runtime_error("Mismatch with independent forward control or diagnostic budget");
    }
  } catch (const std::exception& e) {
    std::cerr << "rank=" << rank << " " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
    return 1;
  }
  MPI_Finalize();
  return 0;
}
