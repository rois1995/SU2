#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>
#include <unordered_set>

using namespace SU2Native3D;
namespace bl = SU2NativeLocal3D;

std::vector<bl::WallH0Sample> Samples(const std::string& path, int ranks) {
  std::vector<bl::WallH0Sample> result;
  for (int r = 0; r < ranks; ++r) {
    std::ifstream in(path + "/height-" + std::to_string(r) + ".csv");
    std::string line;
    if (!std::getline(in, line) || line != "x,y,z,h0") throw std::runtime_error("Height header");
    while (std::getline(in, line)) {
      std::replace(line.begin(), line.end(), ',', ' ');
      std::istringstream row(line);
      bl::WallH0Sample s;
      if (!(row >> s.p.x >> s.p.y >> s.p.z >> s.h0) || !(s.h0 > 0)) throw std::runtime_error("Height sample");
      result.push_back(s);
    }
    if (!in.eof()) throw std::runtime_error("Height input");
  }
  if (result.size() != 41594) throw std::runtime_error("Height count");
  return result;
}

void Chords(const std::shared_ptr<const PlanarReference>& ref, const std::string& name, bool before, size_t ceiling) {
  SU2NativeGeometry::AtlasBudget budget;
  budget.maximum_bytes = ceiling;
  budget.maximum_integer_bits = bl::SurfaceAtlasIntegerBits();
  budget.maximum_work = 65ull * 1224216 * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
  bl::StateSurfaceGeometry geometry(ref, std::move(budget));
  const auto& state = geometry.State();
  if (before && name == "goal_pair2") {
    const auto& att = *state.CADAttachment();
    std::map<int, std::map<decltype(state.Entity(0)), Id>> owners;
    for (const auto& entry : att.facet_to_cad_face) {
      if (geometry.CADFaceForFacet(entry.first) >= 0)
        owners[entry.second].emplace(state.Entity(entry.first), entry.first);
    }
    std::ofstream pairs("charts.csv");
    pairs.exceptions(std::ios::failbit | std::ios::badbit);
    pairs << "a,b,owners_a,owners_b,same,smooth,paired,sign_a,sign_b\n";
    for (const auto& a : owners) for (const auto& b : owners) {
      if (a.first == b.first) continue;
      unsigned common = 0, paired = 0;
      for (const auto& row : a.second) if (b.second.count(row.first)) {
        ++common;
        const auto adjacent = geometry.CADPatchFaces(row.second);
        paired += std::count(adjacent.begin(), adjacent.end(), b.first);
      }
      pairs << a.first << ',' << b.first << ',' << a.second.size() << ',' << b.second.size() << ','
            << common << ',' << att.model->FacesSmoothAdjacent(a.first, b.first) << ',' << paired << ','
            << geometry.CADFaceNormalSign(a.first) << ',' << geometry.CADFaceNormalSign(b.first) << '\n';
    }
    pairs.close();
  }
  std::ifstream in("residual-" + name + ".txt");
  std::ofstream out((before ? "initial-" : "final-") + name + ".csv");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17)
      << "a,b,facet,support,tol,sample,projected,trim,trace,frozen,chord,refusal,px,py,pz\n";
  Edge e;
  while (in >> e[0] >> e[1]) {
    const auto faces = state.IncidentFaces(e);
    if (before && !faces[0] && !faces[1]) continue;
    if (!faces[0] || !faces[1] || !state.Find(e[0]) || !state.Find(e[1])) throw std::runtime_error("Missing chord");
    const std::array<Node, 2> ends{state.Find(e[0])->node, state.Find(e[1])->node};
    const auto a = ends[0].p, b = ends[1].p;
    const Point mid{.5*(a.x+b.x), .5*(a.y+b.y), .5*(a.z+b.z)};
    const auto chord = geometry.Chord(ends);
    const auto placed = geometry.Place(ends, {*faces[0], *faces[1]}, state.Records().rbegin()->first + 1);
    for (const auto* f : faces) {
      const auto cf = geometry.CADFaceForFacet(f->facet);
      if (cf < 0) continue;
      const auto samples = geometry.Samples(*f);
      for (unsigned j = 0; j < 3; ++j) {
        const auto sorted = std::minmax(f->v[j], f->v[(j+1)%3]);
        if (e[0] != sorted.first || e[1] != sorted.second) continue;
        Point foot{};
        bool inside = false;
        double u, v, d;
        if (!geometry.CADProjectOnFace(mid, cf, foot, u, v, d, nullptr, inside)) d = -1.;
        const auto p = placed.point.node.p;
        out << e[0] << ',' << e[1] << ',' << f->facet << ',' << cf << ',' << geometry.Tolerance(f->facet)
            << ',' << samples.distances[j+1] << ',' << d << ',' << inside << ',' << geometry.Feature(e)
            << ',' << geometry.FrozenSeamEdge(e) << ',' << chord.value_or(-1.) << ',' << int(placed.refusal)
            << ',' << p.x << ',' << p.y << ',' << p.z << '\n';
      }
    }
  }
  if (!in.eof()) throw std::runtime_error("Chord input");
  out.close();
}

void Measure(World& workers, const ReferenceState& state, const std::string& name, size_t ceiling) {
  const std::string path = "../" + name;
  std::vector<bl::BLWallSpec> specs;
  const std::unordered_set<int> sym_markers{1};
  std::unordered_map<int, uint32_t> marker_to_spec;
  const std::array<double, 6> thresholds{.05, .02, .02, .005, .005, .01};
  if (state.marker_names.size() != 8 || state.marker_names[1] != "Symmetry") throw std::runtime_error("Input markers");
  for (unsigned i = 0; i < thresholds.size(); ++i) {
    marker_to_spec.emplace(i + 2, i);
    specs.push_back({state.marker_names[i + 2], .0005, 1.2, 4., 1.6, 60., .0005, 15000., thresholds[i], .02});
  }
  std::string reason;
  bl::BLFreeBase base;
  if (!bl::ValidateBLWallSpecs(specs, reason) ||
      !bl::ReadBLFreeBase(workers, path + "/prebl.bin", state.original, ceiling, base, reason))
    throw std::runtime_error(reason);
  const auto& working = base.working;
  if (!workers.rank) {
    Chords(state.original, name, true, ceiling);
    Chords(base.reference, name, false, ceiling);
  }
  // solver wall
  if (wall.triangles.size() != base.wall_faces || wall.cad_has_diff.size() != wall.coords.size() ||
      std::count(wall.cad_has_diff.begin(), wall.cad_has_diff.end(), 1) == 0) throw std::runtime_error("Missing surface");
  const auto alt = bl::WallVertexAltitudes(workers, working, wall);
  const auto field = Samples(path, workers.size);
  auto constant = field;
  for (auto& s : constant) s.h0 = specs.front().h0;
  const auto fixed = bl::BuildBLWallFrame(wall, specs, nullptr, nullptr);
  const auto equal = bl::BuildBLWallFrame(wall, specs, &constant, &alt);
  if (fixed.h0_loc != equal.h0_loc || fixed.growth_dir != equal.growth_dir || fixed.normal != equal.normal ||
      fixed.t_loc != equal.t_loc || fixed.miter_scale != equal.miter_scale)
    throw std::runtime_error("Different wall plan for the same height");
  const auto variable = bl::BuildBLWallFrame(wall, specs, &field, &alt);
  if (workers.rank) return;
  std::ofstream out("plan-" + name + ".csv");
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17) << "id,x,y,z,alt,fixed_T,h0,T,miter,dx,dy,dz,diff\n";
  for (size_t i = 0; i < wall.coords.size(); ++i) {
    const auto& p = wall.coords[i];
    out << wall.vertex_ids[i] << ',' << p.x << ',' << p.y << ',' << p.z << ',' << alt[i] << ',' << fixed.t_loc[i]
        << ',' << variable.h0_loc[i] << ',' << variable.t_loc[i] << ',' << variable.miter_scale[i];
    for (double d : variable.growth_dir[i]) out << ',' << d;
    out << ',' << int(wall.cad_has_diff[i]) << '\n';
  }
  out.close();
  std::cout << name << " triangles=" << wall.triangles.size() << " points=" << wall.coords.size()
            << " samples=" << field.size() << " fixed_equals_constant=1" << std::endl;
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  try {
    World world(MPI_COMM_WORLD);
    if (world.size != 6) throw std::runtime_error("Need six workers");
    const double begin = MPI_Wtime();
    const size_t ceiling = size_t(196608) << 20;
    size_t peak = 0;
    bool loaded = false;
    ReferenceState state;
    std::string reason;
    if (!LoadReference("../goal_pair2/initial.native_ref", state, loaded, reason, ceiling, 0, peak, true) || !loaded)
      throw std::runtime_error(reason);
    if (argc != 2 || state.marker_names.at(0) != "Farfield" || state.marker_names.at(1) != "Symmetry")
      throw std::runtime_error("Need original STEP, far field and symmetry");
    state.original = SU2NativeCAD::AttachCADToExistingReference(state.original, state.facets, {1}, argv[1], "IN", {0});
    if (!state.original->Parameters()->CADAttachment()) throw std::runtime_error("Missing CAD attachment");
    double maximum = 0;
    for (const auto& f : state.facets) for (const auto& v : f.v)
      maximum = std::max({maximum, std::abs(v.p.x), std::abs(v.p.y), std::abs(v.p.z)});
    MarkerTolerance3D table({{"Fuselage", .05}, {"WingLower", .02}, {"WingUpper", .02}, {"WingTEIB", .005},
                             {"WingTEOB", .005}, {"WingTip", .01}, {"Farfield", 50.}, {"Symmetry", 1.}},
                            state.marker_names, maximum);
    active_marker_tolerance = &table;
    for (const std::string name : {"goal_pair2", "goal_direct1"}) {
      Measure(world, state, name, ceiling);
      struct rusage usage{};
      if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("Process peak");
      const auto peak_sum = world.reduce<uint64_t>(usage.ru_maxrss, CPassiveComm::Op::SUM);
      if (peak_sum > 19073 * 1024 || MPI_Wtime() - begin > 5400) throw std::runtime_error("Frame resources");
      if (!world.rank) std::cout << "sum_KiB=" << peak_sum << " elapsed=" << MPI_Wtime() - begin << std::endl;
    }
    active_marker_tolerance = nullptr;
  } catch (const std::exception& e) {
    std::cerr << "Frame check " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD, 1);
  }
  SU2_MPI::Finalize();
}
