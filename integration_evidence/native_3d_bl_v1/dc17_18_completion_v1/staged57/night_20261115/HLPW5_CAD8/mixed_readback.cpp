// Check the actual solver outputs in a fresh MPI process, without a mesh adaptation.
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
  if (!LoadReference(path, state, loaded, reason, ReferenceStorageLimit3D, 0, peak, true) || !loaded)
    throw std::runtime_error(path + " load failed " + reason);
  std::set<int> planes, excluded;
  for (size_t i = 0; i < state.marker_names.size(); ++i) {
    const auto& tag = state.marker_names[i];
    if (tag == "side0") planes.insert(i);
    else if (tag != "upper" && tag != "lower") excluded.insert(i);
  }
  if (planes.size() != 1 || excluded.size() != 4) throw std::runtime_error("unexpected marker table");
  state.original = SU2NativeCAD::AttachCADToExistingReference(state.original, state.facets, planes, step, "MM", excluded);
  const auto* params = state.original->Parameters();
  const auto& cad = params->CADAttachment();
  size_t direct = 0, endpoints = 0;
  for (const auto& item : params->Records()) {
    const auto& b = item.second.point.binding;
    if (!SU2NativeGeometry::IsCADBinding(b)) continue;
    const auto& a = cad->vertex_associations.at(item.first);
    if (!a.Valid() || a.dim != b.dimension || a.entity_id != int(b.feature) || a.u != b.u || a.v != b.v)
      throw std::runtime_error("binding changed at point " + std::to_string(item.first));
    ++direct;
  }
  for (const auto& row : params->Coverage().traces)
    for (auto id : row.first) {
      const auto& b = params->Find(id)->binding;
      if (SU2NativeGeometry::IsCADBinding(b) && b.dimension == 1) ++endpoints;
    }
  std::ifstream file(path, std::ios::binary);
  const std::string input(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>{});
  if (input.empty() || EncodeReference(state) != input) throw std::runtime_error(path + " bytes differ");
  std::cout << path << " rank=" << SU2_MPI::GetRank() << " direct=" << direct << " traces="
            << params->Coverage().traces.size() << " direct_curve_endpoints=" << endpoints
            << " bytes=" << input.size() << " identical=1" << std::endl;
  return endpoints;
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int result = 0;
  try {
    size_t ends = 0;
    for (int i = 2; i < argc; ++i) ends += check(argv[i], argv[1]);
    if (ends == 0) throw std::runtime_error("no direct trace endpoint exercised");
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    result = 1;
  }
  SU2_MPI::Finalize();
  return result;
}
