// Compare persistent CAD supports from the two actual continuations, including the next unlayered base.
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

static auto read_pair(const std::string& path, const std::string& step) {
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

  return std::make_pair(state.original, base.reference);
}

static bool compare(const std::string& tag, const BoundaryParameterState& a, const BoundaryParameterState& b) {
  std::map<Id,Id> left, right;
  size_t diff = 0, mobility = 0, changed = 0, direct = 0, curves = 0;
  if (a.Records().size() != b.Records().size()) throw std::runtime_error(tag + " unequal point counts");
  for (const auto& row : a.Records()) {
    const auto& p = row.second.point;
    const auto* q = b.Find(p.node.p);
    if (!q || !right.emplace(q->node.id, row.first).second) throw std::runtime_error(tag + " no coordinate bijection");
    left.emplace(row.first,row.first);
    if (row.first != q->node.id) ++changed;
    const auto& u = p.binding;
    const auto& v = q->binding;
    if (u.dimension != v.dimension || u.feature != v.feature || u.version != v.version || u.u != v.u || u.v != v.v)
      ++diff;
    if (a.FrozenSeamPoint(row.first) != b.FrozenSeamPoint(q->node.id)) ++mobility;
    if (SU2NativeGeometry::IsCADBinding(u)) {
      ++direct;
      if (u.dimension == 1) ++curves;
    }
  }
  const auto l = a.Rebind(left), r = b.Rebind(right);
  const auto lp = l->Payload(), rp = r->Payload();
  const bool same = lp == rp;
  const auto& x = l->CADAttachment()->vertex_associations;
  const auto& y = r->CADAttachment()->vertex_associations;
  size_t association_diffs = 0, on_edge = 0;
  if (x.empty() || x.size() != y.size()) throw std::runtime_error("incorrect CAD map sizes");
  for (const auto& entry : x) {
    const auto& u = entry.second;
    const auto& v = y.at(entry.first);
    if (u.dim == 1) ++on_edge;
    if (u.dim != v.dim || u.entity_id != v.entity_id || u.in_trim != v.in_trim || u.u != v.u || u.v != v.v)
      ++association_diffs;
  }
  size_t facets = 0, entity_changes = 0, cad_faces = 0, order_changes = 0;
  for (const auto& item : l->Surface()) {
    const auto& face = item.second;
    const auto& other = r->Surface().at(item.first);
    if (face.v != other.v) ++order_changes;
    if (face.facet == other.facet) continue;
    if (!facets)
      std::cout << tag << " first_face=" << face.facet << "/" << other.facet
                << " marker=" << l->Geometry().Reference().Get(face.facet).marker << std::endl;
    ++facets;
    if (l->Entity(face.facet) != r->Entity(other.facet)) ++entity_changes;
    if (l->CADAttachment()->facet_to_cad_face.count(face.facet) ||
        r->CADAttachment()->facet_to_cad_face.count(other.facet)) ++cad_faces;
  }
  std::cout << tag << " rank=" << SU2_MPI::GetRank() << " facet_diffs=" << facets
            << " entity_diffs=" << entity_changes << " with_cad=" << cad_faces
            << " order_diffs=" << order_changes << std::endl;
  size_t byte_changes = 0, first = 0;
  for (size_t i = 0; i < std::min(lp.size(),rp.size()); ++i)
    if (lp[i] != rp[i]) {
      if (!byte_changes) first = i;
      ++byte_changes;
    }
  std::cout << tag << " rank=" << SU2_MPI::GetRank() << " live=" << x.size() << " curves=" << on_edge
            << " different_cad=" << association_diffs << " revision=" << l->Revision() << "/" << r->Revision()
            << " sizes=" << lp.size() << "/" << rp.size() << " bytes_differ=" << byte_changes
            << " first=" << first << std::endl;
  std::cout << tag << " rank=" << SU2_MPI::GetRank() << " points=" << left.size() << " renumbered=" << changed
            << " direct=" << direct << " curve=" << curves << " different_bindings=" << diff
            << " different_frozen=" << mobility << " same_rebound_payload=" << same << std::endl;
  return !diff && !mobility && same && !association_diffs;
}

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  int result = 0;
  try {
    if (argc != 4) throw std::runtime_error("expected STEP and two mesh paths");
    const auto a = read_pair(argv[2], argv[1]);
    const auto b = read_pair(argv[3], argv[1]);
    if (!compare("skin", *a.first->Parameters(), *b.first->Parameters())) result = 2;
    if (!compare("base", *a.second->Parameters(), *b.second->Parameters())) result = 2;
  } catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    result = 1;
  }
  SU2_MPI::Finalize();
  return result;
}
