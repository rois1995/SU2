// Compare the BL-free base's live CAD map with its own immutable bindings on actual event-one outputs.
#include "adaptation/CNativeLocalBL3D.hpp"
#include "adaptation/CNativeLocalSurface3D.hpp"
#include "adaptation/CNativeCADReference3D.hpp"
#include "adaptation/CNativeBoundaryParameters3D.hpp"
#include "adaptation/CNativeReferenceIO3D.hpp"
#include "parallelization/mpi_structure.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace SU2Native3D;

static size_t check(const std::string& path, const std::string& step) {
  ReferenceState state;
  bool loaded = false;
  size_t peak = 0;
  std::string reason;
  if (!LoadReference(path + ".native_ref", state, loaded, reason, ReferenceStorageLimit3D, 0, peak, true) || !loaded)
    throw std::runtime_error(path + " load failed " + reason);
  std::set<int> planes, excluded;
  for (size_t i = 0; i < state.marker_names.size(); ++i) {
    const auto& tag = state.marker_names[i];
    if (tag == "side0") planes.insert(i);
    else if (tag != "upper" && tag != "lower") excluded.insert(i);
  }
  if (planes.size() != 1 || excluded.size() != 4) throw std::runtime_error("unexpected marker table");
  state.original = SU2NativeCAD::AttachCADToExistingReference(state.original, state.facets, planes, step, "MM", excluded);

  SU2NativeLocal3D::BLFreeBase base;
  World world;
  if (!SU2NativeLocal3D::ReadBLFreeBase(world, path + ".native_bl_base", state.original, ReferenceStorageLimit3D,
                                        base, reason))
    throw std::runtime_error(reason);
  const auto* params = base.reference->Parameters();
  const auto& cad = params->CADAttachment();
  auto expected = std::make_shared<SU2NativeCAD::CADReferenceAttachment>(*cad);
  auto& rebuilt = expected->vertex_associations;
  rebuilt.clear();
  for (const auto& row : params->Records()) {
    const auto& b = row.second.point.binding;
    if (SU2NativeGeometry::IsCADBinding(b)) {
      rebuilt[row.first] = {uint8_t(b.dimension), int(b.feature), b.u, b.v, 0.0, true};
    } else if (b.dimension == 0) {
      auto ref = cad->ref_vertex_associations.find(b.feature);
      if (ref != cad->ref_vertex_associations.end()) rebuilt[row.first] = ref->second;
    }
  }
  size_t wrong = 0, missing = 0, extra = 0, different = 0, walls = 0, above_now = 0, above_expected = 0;
  for (const auto& row : rebuilt) {
    auto actual = cad->vertex_associations.find(row.first);
    if (actual == cad->vertex_associations.end()) { ++missing; continue; }
    const auto& a = actual->second;
    const auto& b = row.second;
    if (a.dim != b.dim || a.entity_id != b.entity_id || a.u != b.u || a.v != b.v || a.in_trim != b.in_trim) {
      if (!wrong) std::cout << "first_id=" << row.first << " loaded=" << int(a.dim) << "/" << a.entity_id
                           << " expected=" << int(b.dim) << "/" << b.entity_id << std::endl;
      ++wrong;
    }
  }
  for (const auto& row : cad->vertex_associations)
    if (!rebuilt.count(row.first)) ++extra;
  SU2NativeGeometry::AtlasBudget budget{size_t(1)<<22, size_t(1)<<28, 4096};
  auto correct = base.reference->WithParameterState(params->WithCADAttachment(expected));
  SU2NativeLocal3D::StateSurfaceGeometry current(base.reference, budget), control(correct, budget);
  for (const auto& row : params->Surface()) {
    if (!cad->facet_to_cad_face.count(row.second.facet)) continue;
    ++walls;
    const auto a = current.Samples(row.second);
    const auto b = control.Samples(row.second);
    if (a.distances != b.distances || a.unconverged != b.unconverged) ++different;
    if (*std::max_element(a.distances.begin(), a.distances.end()) > 0.005) ++above_now;
    if (*std::max_element(b.distances.begin(), b.distances.end()) > 0.005) ++above_expected;
  }
  if (!walls || rebuilt.empty()) throw std::runtime_error("empty control");
  std::cout << "path=" << path << " base=" << params->Records().size() << " live=" << cad->vertex_associations.size()
            << " expected=" << rebuilt.size() << " wrong=" << wrong << " missing=" << missing << " extra=" << extra
            << " walls=" << walls << " changed=" << different << " bad_loaded=" << above_now
            << " bad_expected=" << above_expected << std::endl;
  return wrong + missing + extra + different;
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int result = 0;
  try {
    size_t ends = 0;
    for (int i = 2; i < argc; ++i) ends += check(argv[i], argv[1]);
    if (argc < 3 || ends) result = 2;
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    result = 1;
  }
  SU2_MPI::Finalize();
  return result;
}
