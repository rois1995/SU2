/*!
 * \brief Joint CAD surface and volume repair without moving vertices.
 * Included by CNativeLocalCore3DCADPatch.inc inside namespace SU2NativeLocal3D.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
Ids DiskKey(Ids face) {
  std::sort(face.begin(), face.end());
  return face;
}

// Only simple disks without interior vertices admit the polygon recurrence below.
struct CADWallDisk {
  static constexpr size_t MaxCorners = 16;
  std::map<Ids, Id> old;
  std::map<Id, Slot> slots;
  std::map<SurfaceEdge, Id> rim;
  std::set<SurfaceEdge> diagonals;
  std::vector<Id> loop;
  std::vector<int> supports;

  bool Include(int fid, const std::vector<int>& adjacent) {
    if (adjacent.empty()) return false;
    supports.push_back(fid);
    supports.insert(supports.end(), adjacent.begin(), adjacent.end());
    std::sort(supports.begin(), supports.end());
    supports.erase(std::unique(supports.begin(), supports.end()), supports.end());
    return supports.size() <= MaxCorners;
  }

  bool Add(const SurfaceFace& face) {
    if (old.size() == MaxCorners - 2) return false;
    old.emplace(DiskKey(face.v), face.facet);
    for (unsigned i = 0; i < 3; ++i) {
      const auto a = face.v[i], b = face.v[(i + 1) % 3];
      const auto e = EdgeOf(a, b);
      if (diagonals.count(e)) return false;
      const auto result = rim.emplace(e, a);
      if (!result.second) {
        if (result.first->second != b) return false;
        diagonals.insert(e);
        rim.erase(e);
      }
    }
    return true;
  }

  bool Close(bool remove_center = false) {
    if (old.size() < 2 || rim.size() != old.size() + (remove_center ? 0u : 2u) || rim.size() != slots.size()) return false;
    std::map<Id, Id> next;
    for (const auto& [e, a] : rim)
      if (!next.emplace(a, e[0] == a ? e[1] : e[0]).second) return false;
    Id current = next.begin()->first;
    while (!next.empty()) {
      const auto it = next.find(current);
      if (it == next.end()) return false;
      loop.push_back(current);
      current = it->second;
      next.erase(it);
    }
    return current == loop.front();
  }

  // Minimize the worst sampled defect or supplied cost while meeting the CAD tolerance.
  std::vector<SurfaceFace> Triangulate(const SurfaceGeometry& geometry, int fid, double tol,
                                       const std::map<Id, Point>& points, size_t* projections,
                                       const std::function<double(const Ids&)>& score = {}) const {
    const auto sign = geometry.CADFaceNormalSign(fid);
    if (sign == 0) return {};
    struct Interval {
      double error = std::numeric_limits<double>::infinity();
      size_t split = 0;
    };
    Interval best[MaxCorners][MaxCorners];
    const auto n = loop.size();
    for (size_t i = 0; i + 1 < n; ++i) best[i][i + 1].error = 0;
    for (size_t width = 2; width < n; ++width) {
      for (size_t i = 0; i + width < n; ++i) {
        const size_t j = i + width;
        for (size_t k = i + 1; k < j; ++k) {
          const double lower = std::max(best[i][k].error, best[k][j].error);
          if (lower >= best[i][j].error) continue;
          const double load = score ? score({loop[i], loop[k], loop[j]}) : 0.;
          if (load >= best[i][j].error) continue;
          const Point a = points.at(loop[i]), b = points.at(loop[k]), c = points.at(loop[j]);
          bool inside = false;
          Point normal{};
          if (supports.empty()) {
            if (!(CADTriSignedDot(geometry, fid, sign, a, b, c, inside, projections) > 0.05 && inside)) continue;
          } else if (!CADUnitNormal(a, b, c, normal)) {
            continue;
          }
          const Ids panel{loop[i], loop[k], loop[j]};
          const auto error = CADTriDefect(geometry, fid, a, b, c, inside, projections, tol,
                                          supports.empty() ? nullptr : &supports, &normal, &panel);
          const auto cost = std::max(score ? load : error, lower);
          if (inside && error <= tol && cost < best[i][j].error) best[i][j] = {cost, k};
        }
      }
    }
    if (!std::isfinite(best[0][n - 1].error)) return {};

    std::vector<SurfaceFace> result;
    const auto emit = [&](auto& recurse, size_t i, size_t j) -> void {
      if (i + 1 == j) return;
      const auto k = best[i][j].split;
      SurfaceFace face{{loop[i], loop[k], loop[j]}, 0};
      unsigned most = 0;
      for (const auto& [ids, facet] : old) {
        unsigned common = 0;
        for (Id id : face.v) common += std::binary_search(ids.begin(), ids.end(), id);
        if (common > most) {
          most = common;
          face.facet = facet;
        }
      }
      result.push_back(face);
      recurse(recurse, i, k);
      recurse(recurse, k, j);
    };
    emit(emit, 0, n - 1);
    return result;
  }
};
}  // namespace

bool PatchRepair::RecoverCADDisk(Slot u, Slot v, Id facet, double tol, std::set<SurfaceEdge>& visited,
                                 size_t* projections, size_t& max_in, size_t& max_out, size_t& attempts, const Ids* isolated) {
  const auto& points = mesh_.points_;
  const auto& cells = mesh_.cells_;
  if (u >= points.size() || v >= points.size() || points[u].removed || points[v].removed) return false;
  const auto protected_edge = [&](SurfaceEdge e) {
    return geometry_.Feature(e) || geometry_.FrozenSeamEdge(e) || geometry_.FindTrace(e);
  };
  CADWallDisk disk;
  bool witnessed = false;
  const int fid = geometry_.CADFaceForFacet(facet);
  const auto adjacent = geometry_.CADPatchFaces(facet);
  if (!adjacent.empty() && !disk.Include(fid, adjacent)) return false;
  std::vector<std::pair<Slot, Slot>> pending{{u, v}};
  std::set<Ids> checked;
  std::map<Id, Point> coordinates;
  std::map<Ids, std::pair<SurfaceFace, Face>> neighbors;
  while (!pending.empty()) {
    const auto [a, b] = pending.back();
    pending.pop_back();
    const auto edge = EdgeOf(points[a].node.id, points[b].node.id);
    if (!visited.insert(edge).second || protected_edge(edge)) continue;
    for (Slot slot : mesh_.Star(a)) {
      const auto& cell = cells[slot];
      if (!cell.live || std::find(cell.vertices.begin(), cell.vertices.end(), b) == cell.vertices.end()) continue;
      for (unsigned k = 0; k < 4; ++k) {
        if (cell.neighbors[k] != Physical || cell.vertices[k] == a || cell.vertices[k] == b) continue;
        const auto face = mesh_.SurfaceFaceAt({slot, k});
        if (!checked.insert(DiskKey(face.v)).second || geometry_.Tolerance(face.facet) != tol) continue;
        const int support = geometry_.CADFaceForFacet(face.facet);
        if (support != fid) {
          if (std::find(adjacent.begin(), adjacent.end(), support) == adjacent.end()) continue;
          const auto reverse = geometry_.CADPatchFaces(face.facet);
          if (std::find(reverse.begin(), reverse.end(), fid) == reverse.end()) continue;
          if (!disk.Include(support, reverse)) return false;
        }
        const auto s = OrientedFace(cell.vertices, k);
        bool trim = false;
        const double err = CADTriDefect(geometry_, fid, points[s[0]].node.p, points[s[1]].node.p,
                                       points[s[2]].node.p, trim, projections, tol,
                                       disk.supports.empty() ? nullptr : &disk.supports, nullptr, &face.v);
        if (!trim || !std::isfinite(err)) continue;
        if (!isolated && err <= tol) {
          if (targets_ && support == fid) neighbors.emplace(DiskKey(face.v), std::make_pair(face, s));
          continue;
        }
        if (isolated && DiskKey(face.v) == *isolated && err > tol) witnessed = true;
        if (!disk.Add(face)) return false;
        for (unsigned j = 0; j < 3; ++j) {
          const auto& p = points[s[j]];
          if (p.border) return false;
          disk.slots.emplace(p.node.id, s[j]);
          coordinates.emplace(p.node.id, p.node.p);
          if (!isolated) pending.emplace_back(s[j], s[(j + 1) % 3]);
        }
      }
    }
  }
  if (isolated && (!witnessed || disk.old.size() != 2)) return false;
  const auto solve = [&](CADWallDisk& candidate) {
    if (!candidate.Close()) return false;

    const auto wall = candidate.Triangulate(geometry_, fid, tol, coordinates, projections);
    if (wall.empty()) return false;
    if (targets_) {
      for (const auto& [key, samples] : targets_->panels) {
        for (const auto& sample : samples) {
          const auto covered = [&](const Ids& v) {
            return SU2NativeCAD::PointToTriangleDistSq(sample.p, coordinates.at(v[0]), coordinates.at(v[1]),
                                                       coordinates.at(v[2])) <= sample.tol * sample.tol;
          };
          if (std::any_of(wall.begin(), wall.end(), [&](const SurfaceFace& f) { return covered(f.v); })) continue;
          if (candidate.old.count(key) ||
              std::any_of(candidate.old.begin(), candidate.old.end(), [&](const auto& f) { return covered(f.first); }))
            return false;
        }
      }
    }
    // An incoming wall diagonal can already be an interior volume edge. A partial star pinches the new skin.
    for (const auto& face : wall)
      for (unsigned i = 0; i < 3; ++i) {
        const auto e = EdgeOf(face.v[i], face.v[(i + 1) % 3]);
        if (!candidate.rim.count(e)) candidate.diagonals.insert(e);
      }

    std::set<Slot> core;
    for (const auto& e : candidate.diagonals) {
      if (protected_edge(e)) return false;
      const Slot opposite = candidate.slots.at(e[1]);
      for (Slot sc : mesh_.Star(candidate.slots.at(e[0]))) {
        const auto& row = cells[sc];
        if (!row.live || std::find(row.vertices.begin(), row.vertices.end(), opposite) == row.vertices.end()) continue;
        core.insert(sc);
        if (core.size() > SU2Native3D::MaximumCavityCells) return false;
      }
    }
    return FillCADWall(core, candidate.old, wall, max_in, max_out);
  };

  if (neighbors.empty()) return solve(disk);
  auto original = disk;
  if (solve(original)) return true;
  // A fixed rim can prescribe a sliver for every available apex. Release one unconstrained side of the disk.
  const auto* state = dynamic_cast<const StateSurfaceGeometry*>(&geometry_);
  if (!state) return false;
  const auto& reference = state->State().Geometry().Reference();
  for (const auto& entry : neighbors) {
    if (attempts == PatchAttemptsPerPass) break;
    const auto& [face, vertices] = entry.second;
    if (reference.Get(face.facet).marker != reference.Get(facet).marker) continue;
    if (std::any_of(vertices.begin(), vertices.end(), [&](Slot p) { return points[p].border; })) continue;
    auto expanded = disk;
    if (!expanded.Add(face)) continue;
    for (Slot slot : vertices) {
      const auto& node = points[slot].node;
      expanded.slots.emplace(node.id, slot);
      coordinates.emplace(node.id, node.p);
    }
    ++attempts;
    if (solve(expanded)) return true;
  }
  return false;
}

template <class Accept>
bool PatchRepair::FillCADRegion(const Mesh& mesh, SurfaceGeometry& geometry, const std::set<Slot>& core,
                                const std::map<Ids, Id>& replaced, const std::vector<SurfaceFace>& wall,
                                const SurfaceEdge* remove, double minimum_ratio, const Node* inserted, Accept accept,
                                Slot drop, bool preserve_metric) {
  const auto& cells = mesh.cells_;
  const auto& points = mesh.points_;
  if (core.empty()) return false;
  const auto local = [&](Slot sc) {
    const auto& row = cells[sc];
    for (unsigned k = 0; k < 4; ++k)
      if (row.neighbors[k] == Border || points[row.vertices[k]].border) return false;
    return row.live;
  };
  std::map<Slot, unsigned> neighbors;
  for (const Slot sc : core) {
    if (!local(sc)) return false;
    for (const auto other : cells[sc].neighbors)
      if (other >= 0 && !core.count(other) && local(other)) ++neighbors[other];
  }
  // Fill re-entrant edges first. Some disks also need a neighbour sharing only one face.
  size_t previous = 0;
  for (const unsigned threshold : {2u, 1u}) {
    std::vector<Slot> region(core.begin(), core.end());
    for (const auto& [slot, shared] : neighbors)
      if (shared >= threshold) region.push_back(slot);
    if (region.size() > SU2Native3D::MaximumCavityCells || region.size() == previous) break;
    previous = region.size();
    std::vector<Cell> old;
    std::vector<SurfaceFace> surface = wall;
    std::vector<Ids> shell;
    double minimum = mesh.options_.min_euclidean_tet_ratio;
    for (Slot sc : region) {
      const auto& row = cells[sc];
      Cell cell;
      cell.id = old.size();
      for (unsigned k = 0; k < 4; ++k) {
        cell.v[k] = points[row.vertices[k]].node;
        if (row.neighbors[k] == Physical) {
          const auto face = mesh.SurfaceFaceAt({sc, k});
          if (!replaced.count(DiskKey(face.v))) surface.push_back(face);
        }
      }
      minimum = std::min(minimum, mesh.EuclideanTetRatio(row.vertices));
      old.push_back(cell);
    }
    for (const auto& face : SU2Native3D::Incidence(old).Boundary())
      if (!replaced.count(DiskKey(face))) shell.push_back(face);
    for (const auto& face : wall) shell.push_back(face.v);

    std::vector<Cell> fresh;
    // Enlarging the wall cavity must preserve the ratio required by the original edge star.
    const double ratio = std::max(minimum, minimum_ratio);
    if (drop == NoSlot && !preserve_metric) {
      if (!CADCavityFill().Solve(old, shell, ratio, fresh, remove, inserted)) continue;
    } else {
      std::map<Id, Slot> slots;
      std::set<Edge> inherited;
      size_t bad = 0;
      double floor = BadMargin;
      for (Slot sc : region) {
        const auto& v = cells[sc].vertices;
        const double margin = mesh.Margin(v);
        floor = std::min(floor, margin);
        bad += margin < BadMargin;
        for (size_t i = 0; i < 4; ++i) {
          slots.emplace(points[v[i]].node.id, v[i]);
          for (size_t j = 0; j < i; ++j) inherited.insert({std::min(v[i], v[j]), std::max(v[i], v[j])});
        }
      }
      const auto vertices = [&](const std::array<Id, 4>& ids) {
        return Vertices{slots.at(ids[0]), slots.at(ids[1]), slots.at(ids[2]), slots.at(ids[3])};
      };
      const auto allowed = [&](const std::array<Id, 4>& ids) {
        const auto v = vertices(ids);
        if (!(mesh.Margin(v) >= floor)) return false;
        for (size_t i = 1; i < 4; ++i) {
          for (size_t j = 0; j < i; ++j) {
            const Edge edge{std::min(v[i], v[j]), std::max(v[i], v[j])};
            if (inherited.count(edge)) continue;
            const auto length = mesh.Length(edge);
            if (!(length >= HandoverMetricEdge && length <= LongEdge)) return false;
          }
        }
        return true;
      };
      const Id* skip = drop == NoSlot ? nullptr : &points[drop].node.id;
      if (!CADCavityFill().Solve(old, shell, ratio, fresh, remove, inserted, skip, allowed)) continue;
      size_t remaining = 0;
      for (const auto& cell : fresh) {
        const auto& v = cell.v;
        remaining += mesh.Margin(vertices({v[0].id, v[1].id, v[2].id, v[3].id})) < BadMargin;
      }
      if (remaining > bad) continue;
    }

    // Expansion may swallow an interior chord between boundary vertices unrelated to either diagonal.
    std::set<SurfaceEdge> lost;
    for (Slot sc : region) {
      const auto& v = cells[sc].vertices;
      for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = i + 1; j < 4; ++j)
          if (points[v[i]].surface && points[v[j]].surface)
            lost.insert(EdgeOf(points[v[i]].node.id, points[v[j]].node.id));
    }
    for (const auto& cell : fresh)
      for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = i + 1; j < 4; ++j)
          lost.erase(EdgeOf(cell.v[i].id, cell.v[j].id));
    if (std::any_of(lost.begin(), lost.end(), [&](const SurfaceEdge& e) {
          return geometry.Feature(e) || geometry.FrozenSeamEdge(e) || geometry.FindTrace(e);
        })) continue;
    for (size_t i = 0; i < fresh.size(); ++i) {
      fresh[i].id = old.size() + i;
      for (size_t j = 0; j < i; ++j)
        if (!SU2Native3D::ConformingDisjoint(fresh[i], fresh[j])) return false;
    }
    if (accept(region, std::move(fresh), std::move(surface))) return true;
  }
  return false;
}

bool PatchRepair::FillCADWall(const std::set<Slot>& core, const std::map<Ids, Id>& replaced,
                              const std::vector<SurfaceFace>& wall, size_t& max_in, size_t& max_out,
                              const SurfaceEdge* remove, double minimum_ratio, Slot drop, bool preserve_metric) {
  const auto commit = [&](const std::vector<Slot>& region, std::vector<Cell> fresh, std::vector<SurfaceFace> surface) {
    const size_t nnew = fresh.size();
    const auto refusal = CommitCADReconnection(region, std::move(fresh), std::move(surface), drop);
    if (refusal == PatchRefusal::None) {
      max_in = std::max(max_in, region.size());
      max_out = std::max(max_out, nnew);
      return true;
    }
    if (report_) std::cout << "NATIVE3D_CAD_DISK cells=" << region.size() << " refusal=" << int(refusal) << std::endl;
    return false;
  };
  return FillCADRegion(mesh_, geometry_, core, replaced, wall, remove, minimum_ratio, nullptr, commit, drop, preserve_metric);
}

// Keep the four surface children and let the existing disk solver choose their volume apices.
// The point and both trace changes remain provisional until SplitSurface has checked the whole plan.
Mesh::Plan Mesh::CADSplitPlan(const Ring& ring, const std::vector<ReplacedFace>& edits, SurfaceGeometry& geometry,
                              size_t cell_limit) const {
  if (edits.size() != 2 || ring.cells.size() > SU2Native3D::MaximumCavityCells) return {};
  const auto& e = edits.front();
  const auto remove = EdgeOf(points_[e.a].node.id, points_[e.b].node.id);
  if (geometry.Feature(remove) || geometry.FrozenSeamEdge(remove) || geometry.FindTrace(remove)) return {};
  const Node& point = points_[e.m].node;
  std::map<Ids, Id> replaced;
  std::vector<SurfaceFace> wall;
  for (const auto& edit : edits) {
    const auto face = SurfaceFaceAt({edit.cell, edit.face});
    replaced.emplace(DiskKey(face.v), face.facet);
    for (Id end : remove) {
      auto child = face;
      std::replace(child.v.begin(), child.v.end(), end, point.id);
      wall.push_back(child);
    }
  }
  const std::set<Slot> core(ring.cells.begin(), ring.cells.end());
  double minimum = options_.min_euclidean_tet_ratio;
  for (auto sc : core) minimum = std::min(minimum, EuclideanTetRatio(cells_[sc].vertices));
  Plan plan;
  const auto try_fill = [&](const std::vector<Slot>& region, const std::vector<Cell>& cells,
                            const std::vector<SurfaceFace>&) {
    if (!Fits(region.size(), cells.size(), cell_limit)) return false;
    std::map<Id, Slot> slots{{point.id, e.m}};
    for (Slot sc : region)
      for (Slot v : cells_[sc].vertices) slots.emplace(points_[v].node.id, v);
    std::vector<Vertices> fresh(cells.size());
    for (size_t i = 0; i < cells.size(); ++i)
      for (unsigned k = 0; k < 4; ++k) fresh[i][k] = slots.at(cells[i].v[k].id);
    auto candidate = Prepare(region, fresh, edits);
    if (!candidate.Accepted() || !ExactlyPositive(candidate)) return false;
    plan = std::move(candidate);
    return true;
  };
  PatchRepair::FillCADRegion(*this, geometry, core, replaced, wall, &remove, minimum, &point, try_fill);
  return plan;
}
