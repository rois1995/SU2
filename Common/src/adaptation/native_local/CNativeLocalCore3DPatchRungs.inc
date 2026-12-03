/*!
 * \file CNativeLocalCore3DPatchRungs.inc
 * \brief Surface rungs of the core patch step (design QC1 rev 4, section 2.5): before the optimizer, a patch seed tries
 *        cheap single edits of the surface mesh, each through the patch transaction (interface, staging, screen,
 *        geometry trial, decision with the far-face bound, install):
 *        - a surface edge flip: the shell of a surface edge a-b is refilled from its ring polygon c = r0 .. rn = d with a
 *          fan triangulation joined to a and to b, so the new surface faces are a-c-d and b-c-d;
 *        - a surface-vertex move: one vertex moves toward the centroid of its surface neighbours and is projected onto
 *          its surface entity by the engine's MoveVertex inside the patch's private geometry scope.
 *        Included by CNativeLocalCore3DPatch.cpp inside namespace SU2NativeLocal3D.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

// ---- Shared pipeline -----------------------------------------------------------------------------------------------

PatchRefusal PatchRepair::RepairRung(Attempt& patch, const std::function<PatchRefusal(Attempt&)>& propose) {
  // As Repair after the region step, without the memo: a rung is retried after the mesh changed around it.
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  auto refusal = Copy(patch);
  if (refusal == PatchRefusal::None) refusal = propose(patch);
  if (refusal == PatchRefusal::None) refusal = Relabel(patch);
  if (refusal == PatchRefusal::None) refusal = Interface(patch);
  if (refusal == PatchRefusal::None) {
    transaction.OpenPoints();
    StageSurfaceCells(patch, transaction);
    refusal = Screen(patch);
  }
  if (refusal == PatchRefusal::None) refusal = Trial(patch, transaction);
  if (refusal == PatchRefusal::None) Install(patch, transaction);
  transaction.Undo();  // a refused rung leaves the mesh and the geometry as they were; a no-op after Install
  return refusal;
}

void PatchRepair::StageSurfaceCells(Attempt& patch, Transaction& transaction) {
  // As StageCells, with the physical bindings taken from the proposal's surface faces (a rung has no optimizer rows).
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
}

// ---- Surface edge flip ---------------------------------------------------------------------------------------------

Mesh::FlipNewEdge Mesh::FlipEdgeRefusal(Slot c, Slot d, size_t bound) const {
  // A non-border point lies on no rank-interface face, so every cell that contains it is on this rank (a point in cells
  // of two ranks lies on an interface face of its manifold star), and its star is face-connected (the link of a vertex
  // of a valid tetrahedral mesh is a sphere or a disk): searching it is complete. With both ends on the rank border the
  // edge could exist on another rank only.
  if (points_[c].border && points_[d].border) return FlipNewEdge::Border;
  const Slot from = points_[c].border ? d : c, to = points_[c].border ? c : d;
  const auto start = points_[from].incident;
  if (start == NoSlot) return FlipNewEdge::Exists;
  std::vector<Slot> star{start};
  for (size_t i = 0; i < star.size(); ++i) {
    if (star.size() > bound) return FlipNewEdge::Exists;  // too large to search within the patch bound
    const auto& cell = cells_[star[i]];
    if (std::find(cell.vertices.begin(), cell.vertices.end(), to) != cell.vertices.end()) return FlipNewEdge::Exists;
    for (unsigned k = 0; k < 4; ++k) {
      const auto n = cell.neighbors[k];
      if (cell.vertices[k] == from || n < 0) continue;
      if (std::find(star.begin(), star.end(), static_cast<Slot>(n)) == star.end()) star.push_back(static_cast<Slot>(n));
    }
  }
  return FlipNewEdge::Free;
}

bool PatchRepair::FlipRung(Slot seed) {
  // Only a seed cell with exactly one physical face: its surface edges, metric length descending (the long edge of a
  // badly shaped surface triangle first). Both ends must be free surface points (not border, not unresolved) and the
  // edge must not be a feature or frozen seam edge.
  const auto& row = mesh_.cells_[seed];
  int physical = -1, count = 0;
  for (unsigned k = 0; k < 4; ++k)
    if (row.neighbors[k] == Physical) physical = k, ++count;
  if (count != 1) return false;
  const auto face = OrientedFace(row.vertices, physical);
  std::vector<std::pair<double, std::pair<Slot, Slot>>> edges;
  for (unsigned k = 0; k < 3; ++k) {
    const Slot a = face[k], b = face[(k + 1) % 3];
    const auto& pa = mesh_.points_[a];
    const auto& pb = mesh_.points_[b];
    if (!pa.surface || !pb.surface || pa.border || pb.border || pa.unresolved || pb.unresolved) continue;
    const auto edge = EdgeOf(pa.node.id, pb.node.id);
    if (geometry_.Feature(edge) || geometry_.FrozenSeamEdge(edge)) continue;
    edges.push_back({-Mesh::Length(pa, pb), {a, b}});
  }
  std::sort(edges.begin(), edges.end());
  for (const auto& entry : edges) {
    const Slot a = entry.second.first, b = entry.second.second;
    if (mesh_.points_[a].removed || mesh_.points_[b].removed) continue;
    // The shell of a-b and the two surface faces at a-b, whose third points c and d span the new edge.
    std::vector<Slot> star, shell;
    if (!CollectStars({a}, PatchMaximumCells, star)) continue;
    for (auto cell : star) {
      const auto& v = mesh_.cells_[cell].vertices;
      if (std::find(v.begin(), v.end(), b) != v.end()) shell.push_back(cell);
    }
    std::sort(shell.begin(), shell.end());  // slot order: c is the end met first, as the region order elsewhere
    std::vector<Slot> ends;
    for (auto cell : shell)
      for (unsigned k = 0; k < 4; ++k) {
        if (mesh_.cells_[cell].neighbors[k] != Physical) continue;
        const auto f = OrientedFace(mesh_.cells_[cell].vertices, k);
        if (std::count(f.begin(), f.end(), a) && std::count(f.begin(), f.end(), b))
          for (auto p : f)
            if (p != a && p != b) ends.push_back(p);
      }
    if (shell.empty() || ends.size() != 2 || ends[0] == ends[1]) continue;
    // The fan of an n-cell shell has 2 (n - 1) cells; it must fit the replacement bound before anything is built.
    if (2 * (shell.size() - 1) > PatchMaximumCells) continue;
    // The new edge c-d must not exist yet (Mesh::FlipEdgeRefusal).
    const auto guard = mesh_.FlipEdgeRefusal(ends[0], ends[1], PatchMaximumCells);
    if (guard != Mesh::FlipNewEdge::Free) {
      if (report_) ++(guard == Mesh::FlipNewEdge::Border ? counts_.flips_border : counts_.flips_existing);
      continue;
    }
    std::vector<Slot>().swap(star);
    const Id ia = mesh_.points_[a].node.id, ib = mesh_.points_[b].node.id;
    const Id ic = mesh_.points_[ends[0]].node.id, id = mesh_.points_[ends[1]].node.id;
    for (unsigned fan = 0; fan < SurfaceFlipFans; ++fan) {
      Attempt patch;
      patch.kind = Attempt::Kind::Flip;
      patch.region = shell;
      if (report_) ++counts_.flips_tried;
      const auto refusal = RepairRung(patch, [&](Attempt& p) { return ProposeFlip(p, ia, ib, ic, id, fan); });
      if (refusal == PatchRefusal::None) {
        if (report_) ++counts_.flips_accepted;
        return true;
      }
      if (refusal == PatchRefusal::NoChange) break;  // the ring has fewer apexes than this fan index
    }
  }
  return false;
}

PatchRefusal PatchRepair::ProposeFlip(Attempt& patch, Id a, Id b, Id c, Id d, unsigned fan) {
  // The ring of a-b from c to d: every shell cell is (a, b, x, y), so its two other points are ring neighbours.
  std::map<Id, Node> nodes;
  std::map<Id, std::vector<Id>> ring_neighbours;
  for (const auto& cell : patch.input.cells) {
    std::vector<Id> others;
    for (const auto& n : cell.v) {
      nodes[n.id] = n;
      if (n.id != a && n.id != b) others.push_back(n.id);
    }
    if (others.size() != 2) return PatchRefusal::Prepare;
    ring_neighbours[others[0]].push_back(others[1]);
    ring_neighbours[others[1]].push_back(others[0]);
  }
  std::vector<Id> ring{c};
  while (ring.back() != d && ring.size() <= patch.input.cells.size()) {
    const auto& next = ring_neighbours[ring.back()];
    const auto step = std::find_if(next.begin(), next.end(),
                                   [&](Id n) { return ring.size() < 2 || n != ring[ring.size() - 2]; });
    if (step == next.end()) return PatchRefusal::Prepare;
    ring.push_back(*step);
  }
  // A shell of one cell is a shelling (not a flip); the walk must use every shell cell once.
  if (ring.back() != d || ring.size() != patch.input.cells.size() + 1 || ring.size() < 3) return PatchRefusal::Prepare;
  const size_t m = ring.size();
  if (fan >= m) return PatchRefusal::NoChange;

  // Facets: a-c-d takes the facet of a-b-c, b-c-d that of a-b-d; every other physical face of the shell keeps its own.
  std::map<std::array<Id, 3>, Id> kept;
  Id facet_c = 0, facet_d = 0;
  for (const auto& face : patch.input.surface) {
    std::array<Id, 3> key{face.v[0], face.v[1], face.v[2]};
    std::sort(key.begin(), key.end());
    const bool on_ab = std::count(key.begin(), key.end(), a) && std::count(key.begin(), key.end(), b);
    if (on_ab && std::count(key.begin(), key.end(), c))
      facet_c = face.facet;
    else if (on_ab && std::count(key.begin(), key.end(), d))
      facet_d = face.facet;
    else
      kept.emplace(key, face.facet);
  }
  const auto has = [](const std::array<Id, 3>& key, Id x) { return std::count(key.begin(), key.end(), x) > 0; };

  // The fan from ring[fan]: triangles (ring[fan], ring[fan+i], ring[fan+i+1]), each joined to a and to b.
  auto& proposal = patch.proposal;
  Id next_cell = patch.region.size();
  for (size_t i = 1; i + 1 < m; ++i) {
    const std::array<Id, 3> triangle{ring[fan], ring[(fan + i) % m], ring[(fan + i + 1) % m]};
    for (const Id apex : {a, b}) {
      Cell cell;
      cell.id = next_cell++;
      cell.v = {nodes.at(apex), nodes.at(triangle[0]), nodes.at(triangle[1]), nodes.at(triangle[2])};
      const auto orientation = SU2Native3D::Orientation(cell.v[0].p, cell.v[1].p, cell.v[2].p, cell.v[3].p);
      if (orientation == 0) return PatchRefusal::Exact;
      if (orientation < 0) std::swap(cell.v[2], cell.v[3]);
      proposal.cells.push_back(cell);
      for (unsigned k = 0; k < 4; ++k) {
        const auto f = OrientedFace({0, 1, 2, 3}, k);
        const std::array<Id, 3> ids{cell.v[f[0]].id, cell.v[f[1]].id, cell.v[f[2]].id};
        auto key = ids;
        std::sort(key.begin(), key.end());
        const bool on_cd = has(key, c) && has(key, d);
        if (on_cd && has(key, a))
          proposal.surface.push_back({ids, facet_c});
        else if (on_cd && has(key, b))
          proposal.surface.push_back({ids, facet_d});
        else if (const auto found = kept.find(key); found != kept.end())
          proposal.surface.push_back({ids, found->second});
      }
    }
  }
  proposal.parameters = patch.input.parameters;  // a flip makes no point
  proposal.coverage = patch.input.coverage;
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  return FinishProposal(patch, *context);
}

// ---- Surface-vertex move -------------------------------------------------------------------------------------------

bool PatchRepair::MoveRung(Slot seed) {
  // The seed's movable surface vertices (surface, not border, not unresolved, on a sheet, not a frozen seam point) in
  // ascending id order, each with the steps of SurfaceMoveSteps; the first accepted move ends the rung.
  std::vector<std::pair<Id, Slot>> movable;
  for (auto slot : mesh_.cells_[seed].vertices) {
    const auto& point = mesh_.points_[slot];
    const Id id = point.node.id;
    if (!point.surface || point.border || point.unresolved || geometry_.Dimension(id) != 2 ||
        geometry_.FrozenSeamPoint(id))
      continue;
    movable.emplace_back(id, slot);
  }
  std::sort(movable.begin(), movable.end());
  for (const auto& [id, slot] : movable)
    for (const long double step : SurfaceMoveSteps) {
      if (mesh_.points_[slot].removed || mesh_.points_[slot].node.id != id) break;
      Attempt patch;
      patch.kind = Attempt::Kind::Move;
      if (!CollectStars({slot}, PatchMaximumCells, patch.region) || patch.region.empty()) break;
      std::sort(patch.region.begin(), patch.region.end());
      if (report_) ++counts_.moves_tried;
      if (RepairRung(patch, [&](Attempt& p) { return ProposeMove(p, id, step); }) == PatchRefusal::None) {
        if (report_) ++counts_.moves_accepted;
        return true;
      }
    }
  return false;
}

PatchRefusal PatchRepair::ProposeMove(Attempt& patch, Id vertex, long double step) {
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  // The centroid of the vertex's surface neighbours (as the engine's move rung).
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
  const long double count = neighbours.size();
  const Node moved{PatchTemporaryIds, {double(p.x + step * (x / count - p.x)), double(p.y + step * (y / count - p.y)),
                                       double(p.z + step * (z / count - p.z))}};
  SU2Native3D::Patch fresh;
  std::string reason;
  bool ok = false;
  if (!CandidateCall([&] {
        ok = SU2Native3D::MoveVertex(patch.input, vertex, moved, patch.region.size(), *context, fresh, reason);
      }))
    return PatchRefusal::SubError;
  CheckReservation(*context);
  if (!ok) return PatchRefusal::Prepare;
  patch.report.relabel[vertex] = PatchTemporaryIds;  // the moved vertex leaves with a new identity
  patch.proposal = std::move(fresh);
  return FinishProposal(patch, *context);
}
