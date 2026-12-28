#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeBoundaryParameters3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>

using namespace SU2Native3D;

static void measure(const std::string& path, const std::string& step, const std::string& surface) {
  const int rank = SU2_MPI::GetRank();
  auto output = [rank](const std::string& label) {
    FILE* f = std::fopen((label + "-" + std::to_string(rank) + ".csv").c_str(), "wx");
    if (!f) throw std::runtime_error("Cannot create " + label);
    return f;
  };
  auto finish = [](FILE* f) {
    if (std::ferror(f) || std::fclose(f)) throw std::runtime_error("Trace write failed");
  };
  auto resources = [rank](const char* stage) {
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("RSS unavailable");
    long sum = 0;
    MPI_Allreduce(&usage.ru_maxrss, &sum, 1, MPI_LONG, MPI_SUM, MPI_COMM_WORLD);
    std::cout << "stage=" << stage << " rank=" << rank << " KiB=" << usage.ru_maxrss
              << " sum_KiB=" << sum << std::endl;
    if (sum > 19073 * 1024) throw std::runtime_error("Memory limit");
  };
  ReferenceState state;
  bool loaded = false;
  size_t peak = 0;
  std::string reason;
  if (!LoadReference(path, state, loaded, reason, size_t(19073)<<20, 0, peak, true) || !loaded)
    throw std::runtime_error("Reference load failed " + reason);
  std::set<int> planes, excluded;
  const std::vector<std::string> markers{"Fuselage","WingLower","WingUpper","WingTEIB","WingTEOB","WingTip"};
  const std::vector<double> limits{0.05,0.02,0.02,0.005,0.005,0.01};
  for (size_t i = 0; i < state.marker_names.size(); ++i) {
    if (state.marker_names[i]=="Symmetry") planes.insert(i);
    if (state.marker_names[i]=="Farfield") excluded.insert(i);
  }
  if (planes.size()!=1 || excluded.size()!=1 || state.facets.size()!=85104) throw std::runtime_error("Unexpected authority");
  auto ref = SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,step,"IN",excluded);
  auto params = ref->Parameters();
  if (!params || !params->CADAttachment()) throw std::runtime_error("No attachment");
  const auto& att = *params->CADAttachment();
  std::set<int> active;
  std::map<int,double> face_tols;
  std::vector<std::array<Point,3>> tris;
  std::vector<double> tol;
  std::ofstream initial;
  if (rank == 0) {
    initial.exceptions(std::ios::badbit | std::ios::failbit);
    initial.open("initial.csv");
    initial << "tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd\n" << std::setprecision(17);
  }
  for (const auto& pair : params->Surface()) {
    const auto& f = pair.second;
    const auto m = ref->Get(f.facet).marker;
    if (planes.count(m) || excluded.count(m)) continue;
    const auto& tag = state.marker_names.at(m);
    const auto idx = std::find(markers.begin(),markers.end(),tag) - markers.begin();
    const double t = limits.at(idx);
    const int support = att.facet_to_cad_face.at(f.facet);
    if (support < 0) throw std::runtime_error("Unassigned facet");
    if (active.insert(support).second) face_tols[support] = t;
    else face_tols[support] = std::min(t, face_tols[support]);
    std::array<Point,3> tri;
    for (size_t j=0; j<3; ++j) tri[j] = params->Records().at(f.v[j]).point.node.p;
    if (rank == 0) {
      initial << tris.size() << ',' << f.v[0] << ',' << f.v[1] << ',' << f.v[2];
      for (const auto& p : tri) initial << ',' << p.x << ',' << p.y << ',' << p.z;
      initial << ',' << idx << ',' << t << '\n';
    }
    tris.push_back(tri);
    tol.push_back(t);
  }
  if (rank==0) initial.close();
  if (tris.size()!=77264 || active.size()!=27) throw std::runtime_error("Initial wall inventory");
  resources("reference");
  for (int pass=0; pass<2; ++pass) {
    coarse = pass==0;
    if (!coarse) {
      tris.clear();
      tol.clear();
      std::ifstream input(surface);
      std::string line;
      if (!std::getline(input,line) || line!="tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd")
        throw std::runtime_error("CSV header");
      while (std::getline(input,line)) {
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream row(line);
        size_t id, a, b, c, marker;
        double t;
        std::array<Point,3> tri;
        row >> id >> a >> b >> c;
        for (auto& p : tri) row >> p.x >> p.y >> p.z;
        if (!(row >> marker >> t) || id != tris.size() || t != limits.at(marker)) throw std::runtime_error("CSV row");
        tris.push_back(tri);
        tol.push_back(t);
      }
      if (!input.eof() || tris.empty()) throw std::runtime_error("Missing surface");
      inverse = output("inverse");
      coverage_file = output("coverage_file");
    }
    forward = output(coarse ? "coarse" : "witness");
    const double start = MPI_Wtime();
    const auto c = att.model->CertifyHausdorff(tris,tol,0.005,0.,&active,&face_tols,MPI_COMM_WORLD);
    finish(forward);
    if (!coarse) {
      finish(inverse);
      finish(coverage_file);
    }
    if (!rank) std::cout << std::setprecision(17) << "coarse=" << coarse << " triangles=" << tris.size()
        << " m2s=" << c.mesh_exceeding_tol << " max=" << c.mesh_to_cad_max << " s2m=" << c.cad_exceeding_tol
        << " max=" << c.cad_to_mesh_max << " missing=" << c.failed_projections
        << " open_m=" << c.unproven_mesh_triangles << " open_s=" << c.unproven_cad_cells
        << " exhausted=" << c.depth_exhausted_cells << " time=" << MPI_Wtime() - start << std::endl;
    resources(coarse ? "input" : "prebl");
  }
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    if (argc!=4 || SU2_MPI::GetSize()!=6) throw std::runtime_error("Expected reference, STEP and wall on six ranks");
    measure(argv[1],argv[2],argv[3]);
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
