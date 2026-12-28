// Compare the original SU2 wing directly against both TMR geometries in the same SI coordinates.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

using SU2Native3D::Point;

int main(int argc, char** argv) {
  MPI_Init(&argc, &argv);
  int rank, size;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &size);
  try {
    if (argc != 4) throw std::invalid_argument("SU2 mesh, sharp STEP, thick IGES");
    std::ifstream input(argv[1]);
    std::string line;
    std::vector<Point> pts;
    std::set<size_t> wing;
    while (std::getline(input, line)) {
      if (line.find("NPOIN=") == 0) {
        pts.resize(std::stoul(line.substr(6)));
        for (size_t i = 0; i < pts.size(); ++i) {
          size_t id;
          auto& p = pts[i];
          if (!std::getline(input, line) || !(std::istringstream(line) >> p.x >> p.y >> p.z >> id) || id != i)
            throw std::runtime_error("M6 vertex order changed");
        }
      } else if (line.find("MARKER_TAG= WING3D") == 0) {
        if (!std::getline(input, line) || line.find("MARKER_ELEMS=") != 0 ||
            std::stoul(line.substr(line.find('=') + 1)) != 38800)
          throw std::runtime_error("M6 wing marker changed");
        for (size_t i = 0; i < 38800; ++i) {
          size_t kind, a, b, c;
          if (!std::getline(input, line) || !(std::istringstream(line) >> kind >> a >> b >> c) || kind != 5)
            throw std::runtime_error("M6 triangular wall expected");
          wing.insert({a, b, c});
        }
      }
    }
    if (pts.size() != 61330 || wing.size() != 19506 || *wing.rbegin() >= pts.size())
      throw std::runtime_error("Wrong SU2 mesh");
    const std::vector<size_t> ids(wing.begin(), wing.end());
    constexpr double tol = 1e-4;
    for (int model = 2; model <= 3; ++model) {
      auto cad = SU2NativeCAD::CADModel3D::Load(argv[model], "M");
      std::vector<double> dist(ids.size(), 0.);
      for (size_t i = rank; i < ids.size(); i += size) {
        const auto p = pts[ids[i]];
        const auto pr = cad->ProjectToFace(p, -1, nullptr, .01, true);
        double d = pr.valid && pr.in_trim ? pr.distance : 1.;
        double ed = 0.;
        Point nearest;
        if (cad->ProjectToAnyEdge(p, std::min(.01, d), nearest, ed) >= 0) d = std::min(d, ed);
        if (!std::isfinite(d) || d > .01) throw std::runtime_error("No trim-valid support within 1 cm");
        dist[i] = d;
      }
      MPI_Allreduce(MPI_IN_PLACE, dist.data(), int(dist.size()), MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
      if (rank != 0) continue;
      const auto worst = std::max_element(dist.begin(), dist.end()) - dist.begin();
      const auto& p = pts[ids[worst]];
      int root = 0, root_excess = 0;
      double te_x = 0., te_z = 0., te_dist = 0.;
      for (size_t i = 0; i < ids.size(); ++i) {
        const auto v = pts[ids[i]];
        if (std::abs(v.y) > 1e-8) continue;
        ++root;
        if (dist[i] > tol) ++root_excess;
        if (v.x > te_x) {
          te_x = v.x;
          te_z = std::abs(v.z);
          te_dist = dist[i];
        }
      }
      std::sort(dist.begin(), dist.end());
      std::cout << std::setprecision(16) << "M6 model=" << argv[model] << " faces=" << cad->NumFaces()
                << " vertices=" << ids.size() << " tol=" << tol
                << " fail=" << dist.end() - std::upper_bound(dist.begin(), dist.end(), tol)
                << " median=" << dist[ids.size()/2] << " p99=" << dist[ids.size()*99/100]
                << " max=" << dist.back() << " id=" << ids[worst] << " p=" << p.x << ',' << p.y << ',' << p.z
                << " root=" << root << " root_fail=" << root_excess << " root_TE=" << te_x << ",+/-" << te_z
                << " te_d=" << te_dist << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "worker " << rank << " " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 2);
    return 2;
  }
  MPI_Finalize();
  return 0;
}
