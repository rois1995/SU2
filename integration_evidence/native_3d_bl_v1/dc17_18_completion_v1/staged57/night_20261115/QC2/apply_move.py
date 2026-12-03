"""QC2 prototype (scratch only; the chain restores the clean file): a cheap surface-vertex move rung in the core patch
step, before the optimizer. For each patch seed, each movable surface vertex of the seed cell (surface, not border, not
unresolved, on a sheet, not a frozen seam point; ascending id) is moved toward the centroid of its surface neighbours
(steps 1, 1/2, 1/4) with the engine's MoveVertex inside the patch's private geometry scope (the moved point is projected
onto its entity), and the result goes through the unchanged patch pipeline (relabel, interface, staging, screen,
geometry trial, decision, install). An accepted move ends the seed (no optimizer for it).
SU2_NATIVE_QC2_MOVE=1: standing decision; =2: also accept a lower shape debt with no more bad or off cells.
Run from the repository root."""
from pathlib import Path
p = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp'); t = p.read_text()
def rep(a, b):
    global t
    assert t.count(a) == 1, (a[:80], t.count(a)); t = t.replace(a, b)
rep("""    Mesh::Plan plan;
    bool skin_changed = false;
  };""", """    Mesh::Plan plan;
    bool skin_changed = false;
    bool move = false;  // QC2 prototype: a single surface-vertex move
  };""")
rep("""  PatchRefusal Optimize(Attempt& patch);""", """  PatchRefusal Optimize(Attempt& patch);
  // QC2 prototype
  bool MoveRung(Slot seed);
  PatchRefusal RepairMove(Slot vertex, long double step);
  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
  PatchRefusal FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context);
  void StageMoveCells(Attempt& patch, Transaction& transaction);
  size_t qc2_tries_ = 0, qc2_accepted_ = 0, qc2_seeds_ = 0, qc2_seeds_fixed_ = 0;
  double qc2_seconds_ = 0;
  std::array<size_t, PatchRefusalCount> qc2_refused_{};""")
rep("""    ++attempts;
    if (report_) ++counts_.attempts;
    Repair(seed->cell);
  }
}""", """    ++attempts;
    if (report_) ++counts_.attempts;
    if (QC2Move() && MoveRung(seed->cell)) continue;
    Repair(seed->cell);
  }
  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES seeds=%zu seeds_fixed=%zu tries=%zu accepted=%zu seconds=%.3f refused=",
                 qc2_seeds_, qc2_seeds_fixed_, qc2_tries_, qc2_accepted_, qc2_seconds_);
    for (auto n : qc2_refused_) std::fprintf(stderr, "%zu,", n);
    std::fprintf(stderr, "\\n");
  }
}

bool PatchRepair::MoveRung(Slot seed) {
  // QC2 prototype: movable surface vertices of the seed cell, ascending id, three steps each.
  std::vector<std::pair<Id, Slot>> movable;
  for (auto slot : mesh_.cells_[seed].vertices) {
    const auto& point = mesh_.points_[slot];
    const Id id = point.node.id;
    if (!point.surface || point.border || point.unresolved || geometry_.Dimension(id) != 2 ||
        geometry_.FrozenSeamPoint(id))
      continue;
    movable.emplace_back(id, slot);
  }
  if (movable.empty()) return false;
  std::sort(movable.begin(), movable.end());
  ++qc2_seeds_;
  const double start = SU2_MPI::Wtime();
  bool fixed = false;
  for (const auto& [id, slot] : movable) {
    for (const long double step : {1.0L, 0.5L, 0.25L}) {
      if (mesh_.points_[slot].removed || mesh_.points_[slot].node.id != id) break;
      ++qc2_tries_;
      const auto refusal = RepairMove(slot, step);
      ++qc2_refused_[static_cast<size_t>(refusal)];
      if (refusal == PatchRefusal::None) {
        ++qc2_accepted_;
        fixed = true;
        break;
      }
    }
    if (fixed) break;
  }
  qc2_seconds_ += SU2_MPI::Wtime() - start;
  qc2_seeds_fixed_ += fixed;
  return fixed;
}

PatchRefusal PatchRepair::RepairMove(Slot vertex, long double step) {
  Attempt patch;
  patch.move = true;
  if (!CollectStars({vertex}, PatchMaximumCells, patch.region) || patch.region.empty()) return PatchRefusal::TooBig;
  std::sort(patch.region.begin(), patch.region.end());
  const Id id = mesh_.points_[vertex].node.id;
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  auto refusal = Copy(patch);
  if (refusal == PatchRefusal::None) refusal = ProposeMove(patch, id, step);
  if (refusal == PatchRefusal::None) refusal = Relabel(patch);
  if (refusal == PatchRefusal::None) refusal = Interface(patch);
  if (refusal == PatchRefusal::None) {
    transaction.OpenPoints();
    StageMoveCells(patch, transaction);
    refusal = Screen(patch);
  }
  if (refusal == PatchRefusal::None) refusal = Trial(patch, transaction);
  if (refusal == PatchRefusal::None) Install(patch, transaction);
  transaction.Undo();
  return refusal;
}

PatchRefusal PatchRepair::ProposeMove(Attempt& patch, Id vertex, long double step) {
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  std::set<Id> neighbours;
  for (const auto& face : patch.input.surface)
    if (std::find(face.v.begin(), face.v.end(), vertex) != face.v.end()) neighbours.insert(face.v.begin(), face.v.end());
  neighbours.erase(vertex);
  std::map<Id, Point> nodes;
  for (const auto& cell : patch.input.cells)
    for (const auto& node : cell.v) nodes.emplace(node.id, node.p);
  if (neighbours.empty() || !nodes.count(vertex)) return PatchRefusal::NoChange;
  long double x = 0, y = 0, z = 0;
  for (auto n : neighbours) {
    const auto q = nodes.at(n);
    x += q.x, y += q.y, z += q.z;
  }
  const auto p = nodes.at(vertex);
  const long double k = neighbours.size();
  const Node moved{PatchTemporaryIds, {double(p.x + step * (x / k - p.x)), double(p.y + step * (y / k - p.y)),
                                       double(p.z + step * (z / k - p.z))}};
  SU2Native3D::Patch fresh;
  std::string reason;
  bool ok = false;
  if (!CandidateCall([&] {
        ok = SU2Native3D::MoveVertex(patch.input, vertex, moved, patch.region.size(), *context, fresh, reason);
      }))
    return PatchRefusal::SubError;
  CheckReservation(*context);
  if (!ok) return PatchRefusal::Prepare;
  patch.report.relabel[vertex] = PatchTemporaryIds;
  patch.proposal = std::move(fresh);
  return FinishProposal(patch, *context);
}

PatchRefusal PatchRepair::FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context) {
  // As the tail of Propose: retained coverage, export preflight, final export, unchanged traces.
  auto& proposal = patch.proposal;
  SU2Native3D::RetainPhysicalCoverage(proposal);
  if (!ExportFits(patch, context)) return PatchRefusal::TracesBig;
  std::unique_ptr<SU2Native3D::PlanarReference> final_context;
  if (!CandidateCall([&] {
        final_context = context.PrivateParameters(proposal);
        if (final_context) final_context->ExportParameters(proposal);
      }))
    return PatchRefusal::SubError;
  bool same = true;
  for (const auto& face : proposal.surface)
    for (unsigned k = 0; k < 3 && same; ++k) {
      const auto edge = EdgeOf(face.v[k], face.v[(k + 1) % 3]);
      const auto found = proposal.coverage.traces.find(edge);
      same = SameTrace(found == proposal.coverage.traces.end() ? nullptr : &found->second, geometry_.FindTrace(edge));
    }
  proposal.coverage.traces.clear();
  proposal.coverage.faces.clear();
  BoundaryCoverage().traces.swap(proposal.coverage.traces);
  return same ? PatchRefusal::None : PatchRefusal::Traces;
}

void PatchRepair::StageMoveCells(Attempt& patch, Transaction& transaction) {
  // As StageCells, with the physical bindings taken from the proposal's surface faces.
  std::map<Id, Slot> slot_of;
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices) slot_of.emplace(mesh_.points_[slot].node.id, slot);
  const auto slot = [&](const Node& node) {
    const auto found = slot_of.find(node.id);
    if (found != slot_of.end()) return found->second;
    PointRow row{node, patch.tensors.at(node.id)};
    row.surface = patch.live_skin.count(node.id) > 0;
    const auto staged = transaction.Stage(row);
    slot_of.emplace(node.id, staged);
    return staged;
  };
  std::map<std::array<Id, 3>, Id> facets;
  for (const auto& face : patch.proposal.surface) {
    std::array<Id, 3> key{face.v[0], face.v[1], face.v[2]};
    std::sort(key.begin(), key.end());
    facets.emplace(key, face.facet);
  }
  for (const auto& cell : patch.proposal.cells) {
    Vertices vertices;
    for (unsigned k = 0; k < 4; ++k) vertices[k] = slot(cell.v[k]);
    for (unsigned k = 0; k < 4; ++k) {
      const auto face = OrientedFace(vertices, k);
      std::array<Id, 3> key{mesh_.points_[face[0]].node.id, mesh_.points_[face[1]].node.id,
                            mesh_.points_[face[2]].node.id};
      std::sort(key.begin(), key.end());
      const auto found = facets.find(key);
      if (found != facets.end()) patch.physical.push_back({face, FacetBinding{true, found->second}});
    }
    patch.fresh.push_back(vertices);
  }
  FinalFaces(patch);
}""")
rep("""  const bool fewer_off = patch.off_after < patch.off_before && patch.bad_after <= patch.bad_before;
  const bool fewer_bad = patch.off_after <= patch.off_before && patch.bad_after < patch.bad_before;
  if (fewer_off || fewer_bad) return PatchRefusal::None;""", """  const bool fewer_off = patch.off_after < patch.off_before && patch.bad_after <= patch.bad_before;
  const bool fewer_bad = patch.off_after <= patch.off_before && patch.bad_after < patch.bad_before;
  if (fewer_off || fewer_bad) return PatchRefusal::None;
  if (patch.move && QC2Move() >= 2 && patch.off_after <= patch.off_before && patch.bad_after <= patch.bad_before) {
    double before = 0, after = 0;
    for (auto cell : patch.region) before += std::max(0.0, 1.0 - mesh_.Margin(mesh_.cells_[cell].vertices));
    for (const auto& vertices : patch.fresh) after += std::max(0.0, 1.0 - mesh_.Margin(vertices));
    if (after < before * (1 - 1e-6)) return PatchRefusal::None;
  }""")
rep("""// ---- Seeds (ZR1 2.5)""", """int QC2Move() {
  static const int value = [] { const char* v = std::getenv("SU2_NATIVE_QC2_MOVE"); return v ? std::atoi(v) : 0; }();
  return value;
}

// ---- Seeds (ZR1 2.5)""")
if '#include <cstdio>' not in t:
    t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cstdio>\n#include <cstdlib>\n', 1)
p.write_text(t); print('QC2 move prototype applied')

# Variants 3 and 4 (QC2_MOVE=3: standing rule + far faces; =4: debt rule + far faces): for a move, a new face beyond the
# whole-face bound but on its entity counts as off, accepted only when the largest sampled excess of the new faces is
# at most the largest sampled excess of the removed old faces (QC1 rev 3 rule 2.3c).
t = p.read_text()
def rep(a, b):
    global t
    assert t.count(a) == 1, (a[:80], t.count(a)); t = t.replace(a, b)
rep("""bool OffSurface(SurfaceGeometry& geometry, const SurfaceFace& face) {
  const auto samples = geometry.Samples(face);
  const double allowed = geometry.Limit(face);
  return std::any_of(samples.distances.begin(), samples.distances.end(), [&](double d) { return !(d <= allowed); });
}""", """bool OffSurface(SurfaceGeometry& geometry, const SurfaceFace& face) {
  const auto samples = geometry.Samples(face);
  const double allowed = geometry.Limit(face);
  return std::any_of(samples.distances.begin(), samples.distances.end(), [&](double d) { return !(d <= allowed); });
}

double SampledExcess(SurfaceGeometry& geometry, const SurfaceFace& face) {
  const auto samples = geometry.Samples(face);
  const double allowed = geometry.Limit(face);
  double excess = 0;
  for (const double d : samples.distances)
    if (!(d <= allowed)) excess = std::max(excess, std::isfinite(d) ? d - allowed : HUGE_VAL);
  return excess;
}""")
rep("""    bool move = false;  // QC2 prototype: a single surface-vertex move""",
    """    bool move = false;  // QC2 prototype: a single surface-vertex move
    size_t far = 0;
    double new_excess = 0, removed_excess = 0;
    std::map<std::array<Id, 3>, double> old_excess;""")
rep("""      patch.old_faces.push_back({face.v, row.physical[k], OffSurface(geometry_, face)});""",
    """      patch.old_faces.push_back({face.v, row.physical[k], OffSurface(geometry_, face)});
      if (patch.move && QC2Move() >= 3) {
        std::array<Id, 3> key{face.v[0], face.v[1], face.v[2]};
        std::sort(key.begin(), key.end());
        patch.old_excess[key] = SampledExcess(geometry_, face);
      }""")
rep("""          if (!geometry_.WithinTolerance(query) || !geometry_.OnEntityFace(query)) {
            inside = false;
            return;
          }
          new_off += OffSurface(geometry_, query);""", """          const bool within = geometry_.WithinTolerance(query);
          const bool far_ok = patch.move && QC2Move() >= 3;
          if ((!within && !far_ok) || !geometry_.OnEntityFace(query)) {
            inside = false;
            return;
          }
          patch.far += !within;
          new_off += !within || OffSurface(geometry_, query);
          if (far_ok) patch.new_excess = std::max(patch.new_excess, SampledExcess(geometry_, query));""")
rep("""  for (const auto& face : patch.old_faces)
    if (face.off && std::any_of(patch.final_faces.begin(), patch.final_faces.end(),
                                [&](const SkinFace& other) { return face.Same(other); }))
      ++patch.off_after;""", """  for (const auto& face : patch.old_faces) {
    const bool kept = std::any_of(patch.final_faces.begin(), patch.final_faces.end(),
                                  [&](const SkinFace& other) { return face.Same(other); });
    if (kept && face.off) ++patch.off_after;
    if (!kept && patch.move && QC2Move() >= 3) {
      std::array<Id, 3> key{face.ids[0], face.ids[1], face.ids[2]};
      std::sort(key.begin(), key.end());
      patch.removed_excess = std::max(patch.removed_excess, patch.old_excess[key]);
    }
  }
  if (patch.far > 0 && patch.new_excess > patch.removed_excess) return PatchRefusal::Geometry;""")
rep("""  if (patch.move && QC2Move() >= 2 && patch.off_after""", """  if (patch.move && QC2Move() % 2 == 0 && patch.off_after""")
if '#include <cmath>' not in t:
    t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cmath>\n', 1)
p.write_text(t); print('QC2 variants 3/4 applied')
