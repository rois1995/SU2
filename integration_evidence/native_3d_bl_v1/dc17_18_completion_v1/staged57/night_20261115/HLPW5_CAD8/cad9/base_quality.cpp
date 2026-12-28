// Read-only construction diagnostic. No inference about the extruded part of the mesh.
#include "adaptation/CNativeLocalBL3D.hpp"
#include "adaptation/CNativeCADReference3D.hpp"
#include "adaptation/CNativeBoundaryParameters3D.hpp"
#include "adaptation/CNativeLocalCore3D.hpp"
#include "adaptation/CNativeReferenceIO3D.hpp"
#include "parallelization/mpi_structure.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>

using namespace SU2Native3D;
namespace core = SU2NativeLocal3D;

static void inspect(const std::string& path, const std::string& model) {
  ReferenceState state;
  bool loaded = false;
  size_t peak = 0;
  std::string reason;
  const size_t budget = size_t(19073) << 20;
  const bool cad = model != "-";
  if (!LoadReference(path + ".native_ref", state, loaded, reason, budget, 0, peak, cad) || !loaded)
    throw std::runtime_error(path + " reference " + reason);
  if (cad) {
    std::set<int> planes, excluded;
    for (size_t i = 0; i < state.marker_names.size(); ++i) {
      if (state.marker_names[i] == "SYMMETRY") planes.insert(i);
      else if (state.marker_names[i] == "FARFIELD") excluded.insert(i);
      else if (state.marker_names[i] != "WING3D") throw std::runtime_error("unknown M6 marker");
    }
    if (planes.size() != 1 || excluded.size() != 1) throw std::runtime_error("incomplete M6 marker table");
    state.original = SU2NativeCAD::AttachCADToExistingReference(state.original, state.facets, planes, model, "M", excluded);
  }
  World world;
  core::BLFreeBase base;
  if (!core::ReadBLFreeBase(world, path + ".native_bl_base", state.original, budget, base, reason))
    throw std::runtime_error(path + " base " + reason);
  core::Mesh mesh(base.working, false);
  mesh.Check();
  size_t low_q = 0, low_j = 0, bad = 0, boundary = 0, touching = 0, too_long = 0, surf_long = 0;
  double qmin = 1, jmin = 1, longest = 0;
  std::cout << std::setprecision(17) << "input=" << path << " points=" << mesh.Points().size()
            << " cells=" << mesh.Cells().size() << std::endl;
  for (const auto& cell : mesh.Cells()) {
    const auto s = mesh.Shape(cell.vertices);
    const auto& row = base.working.at(cell.id);
    if (!row.sensor_present || !cell.live || !(s.mean_ratio > 0 && s.minimum_scaled_jacobian > 0) ||
        mesh.Margin(cell.vertices) != core::NodalMargin(row))
      throw std::runtime_error("invalid cell or inconsistent nodal tensors");
    qmin = std::min(qmin, s.mean_ratio);
    jmin = std::min(jmin, s.minimum_scaled_jacobian);
    low_q += s.mean_ratio < MinimumMeanRatio;
    low_j += s.minimum_scaled_jacobian < MinimumScaledJacobian;
    if (s.mean_ratio >= MinimumMeanRatio && s.minimum_scaled_jacobian >= MinimumScaledJacobian) continue;
    if (!bad++)
      std::cout << "first_cell=" << cell.id << " q=" << s.mean_ratio << " J=" << s.minimum_scaled_jacobian << '\n';
    boundary += cell.binding >= 0;
    touching += std::any_of(cell.vertices.begin(), cell.vertices.end(),
                            [&](auto v) { return mesh.Points()[v].surface; });
  }
  const auto edges = mesh.Edges();
  for (const auto& e : edges) {
    const double length = mesh.Length(e.edge);
    longest = std::max(longest, length);
    if (length <= MaximumMetricEdge) continue;
    ++too_long;
    surf_long += mesh.Points()[e.edge[0]].surface && mesh.Points()[e.edge[1]].surface;
  }
  if (edges.empty() || !(boundary <= touching && touching <= bad && bad <= low_q + low_j))
    throw std::runtime_error("inconsistent incidence");
  std::cout << "qmin=" << qmin << " Jmin=" << jmin << " low_q=" << low_q << " low_J=" << low_j
            << " either=" << bad << " physical_face=" << boundary << " any_surface_vertex=" << touching
            << " interior=" << bad - touching << " unique_edges=" << edges.size() << " max_length=" << longest
            << " over=" << too_long << " both_endpoints_surface=" << surf_long << std::endl;
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int rc = 0;
  try {
    if (argc < 3) throw std::runtime_error("usage: base_quality IGES-or-dash mesh...");
    for (int i = 2; i < argc; ++i) inspect(argv[i], argv[1]);
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    rc = 1;
  }
  SU2_MPI::Finalize();
  return rc;
}
