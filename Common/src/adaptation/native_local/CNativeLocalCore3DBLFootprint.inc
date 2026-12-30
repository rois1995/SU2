/*!
 * \brief Tangential compatibility of a CAD wall triangulation with a normal layer.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
// Use orthonormal coordinates on the panel. Pulling back to the unit triangle squares
// the condition of a nearly collinear trial. A normal step of the requested height is one.
double PrismCost(const PointRow& a, const PointRow& b, const PointRow& c, double* diagonal = nullptr) {
  const auto inf = std::numeric_limits<double>::infinity();
  Point normal{};
  if (!CADUnitNormal(a.node.p, b.node.p, c.node.p, normal)) return inf;
  const auto delta = [&](Point p) { return Point{p.x - a.node.p.x, p.y - a.node.p.y, p.z - a.node.p.z}; };
  const auto u = delta(b.node.p), v = delta(c.node.p);
  const double width = std::hypot(u.x, u.y, u.z);
  const Point e{u.x / width, u.y / width, u.z / width};
  const Point f{normal.y * e.z - normal.z * e.y, normal.z * e.x - normal.x * e.z,
                normal.x * e.y - normal.y * e.x};
  const Point third{v.x * e.x + v.y * e.y + v.z * e.z,
                    2. * CADTriArea(a.node.p, b.node.p, c.node.p) / width, 0.};
  OwnedCell row{};
  unsigned k = 0;
  for (const auto* point : {&a, &b, &c}) {
    const auto& m = point->tensor;
    const auto dot = [&](Point r, Point w) {
      return r.x * (m.xx * w.x + m.xy * w.y + m.xz * w.z) +
             r.y * (m.xy * w.x + m.yy * w.y + m.yz * w.z) +
             r.z * (m.xz * w.x + m.yz * w.y + m.zz * w.z);
    };
    const double xx = dot(e, e), xy = dot(e, f), yy = dot(f, f);
    if (!(xx * yy > xy * xy)) return inf;
    row.sensor[k++] = {xx, xy, 0., yy, 0., 1.};
  }
  const auto longest = std::max({Mesh::TrialLength(a, b), Mesh::TrialLength(a, c), Mesh::TrialLength(b, c)});
  if (diagonal) {
    // All six orders put one diagonal of the same metric length on each side.
    row.cell.v[0].p = {0., 0., 0.};
    row.cell.v[1].p = {width, 0., 0.};
    row.cell.v[2].p = third;
    *diagonal = 0.;
    for (unsigned j = 0; j < 3; ++j) {
      row.cell.v[j].p.z = 1.;
      *diagonal = std::max(*diagonal, NodalEdgeLength(row, j, (j + 1) % 3) / SU2Native3D::MaximumMetricEdge);
      row.cell.v[j].p.z = 0.;
    }
  }
  double best = 0.;
  std::array<unsigned, 3> order{0, 1, 2};
  do {
    row.cell.v[0].p = {0., 0., 0.};
    row.cell.v[1].p = {width, 0., 0.};
    row.cell.v[2].p = third;
    double margin = SU2Native3D::MaximumMetricEdge / longest;
    for (unsigned j : order) {
      row.cell.v[3].p = row.cell.v[j].p;
      row.cell.v[3].p.z = 1.;
      row.sensor[3] = row.sensor[j];
      margin = std::min(margin, NodalMargin(row));
      if (margin <= best) break;
      row.cell.v[j].p.z = 1.;
    }
    best = std::max(best, margin);
  } while (std::next_permutation(order.begin(), order.end()));
  return best > 0. ? 1. / best : inf;
}
}  // namespace

bool PatchRepair::ImproveWallFan(Slot center, const std::function<bool(Id)>& wall_marker) {
  const auto& points = mesh_.points_;
  const auto& cells = mesh_.cells_;
  const auto& p = points[center];
  const Id id = p.node.id;
  std::vector<Slot> star;
  if (p.removed || !p.surface || p.border || p.unresolved ||
      !CollectStars({center}, PatchMaximumCells, star) || star.empty()) return false;
  const auto protected_side = [&](SurfaceEdge e) {
    return geometry_.Feature(e) || geometry_.FrozenSeamEdge(e) || geometry_.FindTrace(e);
  };
  const auto* local = dynamic_cast<const StateSurfaceGeometry*>(&geometry_);
  struct Panel {
    Face tri;
    Id facet;
    double prism, diagonal;
  };
  std::map<Id, Panel> link;
  std::map<Id, Point> coordinates;
  size_t total = 0;
  bool needed = false;
  for (Slot sc : star) {
    const auto& row = cells[sc];
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical || row.vertices[k] == center) continue;
      ++total;
      const auto face = mesh_.SurfaceFaceAt({sc, k});
      if (!wall_marker(face.facet) || geometry_.CADFaceForFacet(face.facet) < 0) continue;
      auto t = OrientedFace(row.vertices, k);
      std::rotate(t.begin(), std::find(t.begin(), t.end(), center), t.end());
      if (points[t[1]].border || points[t[2]].border) continue;
      for (Slot s : t) coordinates.emplace(points[s].node.id, points[s].node.p);
      double diagonal = 0.;
      const auto prism = PrismCost(p, points[t[1]], points[t[2]], &diagonal);
      needed |= prism > 1.;
      if (!link.emplace(points[t[1]].node.id, Panel{t, face.facet, prism, diagonal}).second) return false;
    }
  }
  if (!needed) return false;

  // A fan retaining its center decomposes into sectors between consecutive retained spokes.
  // Removing the center is the closed-ring case of the same volume reconstruction.
  struct Plan {
    CADWallDisk disk;
    std::vector<SurfaceFace> wall;
    double gain;
    Slot drop;
  };
  std::vector<Plan> plans;
  for (const auto& [first, start] : link) {
    CADWallDisk disk;
    std::vector<Face> old;
    const auto support = geometry_.CADFaceForFacet(start.facet);
    const auto adjacent = geometry_.CADPatchFaces(start.facet);
    const double limit = geometry_.Limit({{}, start.facet});
    unsigned bad = 0, long_sides = 0;
    double worst = 0., debt = 0., longest = 0.;
    Id a = first;
    while (link.count(a)) {
      if (a != first && protected_side(EdgeOf(id, a))) break;
      const auto& panel = link.at(a);
      const auto& t = panel.tri;
      const Id b = points[t[2]].node.id;
      const SurfaceFace face{{id, a, b}, panel.facet};
      const bool closed = b == first;
      if (closed && (first != link.begin()->first || old.size() + 1 != total || protected_side(EdgeOf(id, b)) ||
                     geometry_.FrozenSeamPoint(id) || geometry_.Dimension(id) != 2)) break;
      if (geometry_.Limit(face) != limit || (local && local->State().Entity(start.facet) !=
                                                      local->State().Entity(panel.facet))) break;
      const auto fid = geometry_.CADFaceForFacet(panel.facet);
      if (fid != support) {
        const auto reverse = geometry_.CADPatchFaces(panel.facet);
        if (std::find(adjacent.begin(), adjacent.end(), fid) == adjacent.end() ||
            std::find(reverse.begin(), reverse.end(), support) == reverse.end() ||
            !disk.Include(support, adjacent) || !disk.Include(fid, reverse)) break;
      }
      if (!disk.Add(face)) break;
      old.push_back(t);
      disk.slots.emplace(a, t[1]);
      disk.slots.emplace(b, t[2]);
      bad += panel.prism > 1.;
      debt += std::max(0., panel.prism - 1.);
      worst = std::max(worst, panel.prism);
      longest = std::max(longest, panel.diagonal);
      long_sides += panel.diagonal > 1.;
      a = b;
      if (old.size() < 2 || !bad || (!closed && old.size() + 1 == total)) {
        if (closed) break;
        continue;
      }
      CADWallDisk candidate = disk;
      if (!closed) candidate.slots.emplace(id, center);
      if (!candidate.Close(closed)) break;
      const double inf = std::numeric_limits<double>::infinity();
      const auto corners = [&](const Ids& v) {
        return Face{candidate.slots.at(v[0]), candidate.slots.at(v[1]), candidate.slots.at(v[2])};
      };
      const auto score = [&](const Ids& v) {
        for (unsigned j = 0; j < 3; ++j) {
          const auto e = EdgeOf(v[j], v[(j + 1) % 3]);
          if (candidate.rim.count(e)) continue;
          if (e[0] == id || e[1] == id || protected_side(e) ||
              (geometry_.Dimension(e[0]) < 2 && geometry_.Dimension(e[1]) < 2)) return inf;
          const auto length = mesh_.Length({candidate.slots.at(e[0]), candidate.slots.at(e[1])});
          if (!(length >= HandoverMetricEdge && length <= LongEdge)) return inf;
        }
        const auto f = corners(v);
        const auto& x = points[f[0]];
        const auto& y = points[f[1]];
        const auto& z = points[f[2]];
        if (mesh_.SmallestAltitude(x.node.p, y.node.p, z.node.p) < limit) return inf;
        double diagonal = 0.;
        const double cost = PrismCost(x, y, z, &diagonal);
        if (!(cost < worst && diagonal <= std::max(1., longest))) return inf;
        return std::max(cost, diagonal);
      };
      auto wall = candidate.Triangulate(geometry_, support, limit, coordinates, nullptr, score);
      if (!wall.empty()) {
        std::vector<Face> children;
        unsigned remaining = 0, over = 0;
        double gain = debt;
        for (const auto& child : wall) {
          const auto f = corners(child.v);
          double diagonal = 0.;
          const auto cost = PrismCost(points[f[0]], points[f[1]], points[f[2]], &diagonal);
          remaining += cost > 1.;
          over += diagonal > 1.;
          gain -= std::max(0., cost - 1.);
          children.push_back(f);
        }
        if (remaining <= bad && over <= long_sides && gain > 0. && mesh_.WallFanWithin(center, old, children, limit))
          plans.push_back({std::move(candidate), std::move(wall), gain, closed ? center : NoSlot});
      }
      if (closed) break;
    }
  }
  std::stable_sort(plans.begin(), plans.end(), [](const Plan& a, const Plan& b) { return a.gain > b.gain; });
  for (const auto& plan : plans) {
    const auto& disk = plan.disk;
    std::set<Slot> core;
    const auto add_star = [&](SurfaceEdge e) {
      const auto u = disk.slots.at(e[0]), v = disk.slots.at(e[1]);
      for (Slot sc : mesh_.Star(u)) {
        const auto& t = cells[sc].vertices;
        if (std::find(t.begin(), t.end(), v) != t.end()) core.insert(sc);
      }
    };
    if (plan.drop != NoSlot)
      core.insert(star.begin(), star.end());
    else
      for (auto e : disk.diagonals) add_star(e);
    for (const auto& face : plan.wall) {
      for (unsigned j = 0; j < 3; ++j) {
        const auto a = face.v[j], b = face.v[(j + 1) % 3];
        if (a < b && !disk.rim.count(EdgeOf(a, b))) add_star(EdgeOf(a, b));
      }
    }
    if (core.size() > SU2Native3D::MaximumCavityCells) continue;
    size_t in = 0, out = 0;
    if (FillCADWall(core, disk.old, plan.wall, in, out, nullptr, 0., plan.drop, true)) return true;
  }
  return false;
}

size_t PatchRepair::ImproveBLWall(const std::function<bool(Id)>& wall_marker) {
  const auto start = CADClock(report_);
  std::map<Id, Slot> candidates;
  size_t bad = 0;
  for (auto face : mesh_.PhysicalFaces()) {
    const auto facet = mesh_.SurfaceFaceAt(face).facet;
    if (geometry_.CADFaceForFacet(facet) < 0 || !wall_marker(facet)) continue;
    const auto t = OrientedFace(mesh_.cells_[face.cell].vertices, face.face);
    const auto& p = mesh_.points_;
    if (PrismCost(p[t[0]], p[t[1]], p[t[2]]) <= 1.) continue;
    ++bad;
    for (auto s : t) candidates.emplace(p[s].node.id, s);
  }
  size_t changed = 0, removed = 0;
  if (!candidates.empty()) {
    ++mesh_.sweep_;
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
    for (const auto& [id, slot] : candidates)
      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker)) {
        ++changed;
        removed += mesh_.points_[slot].removed;
      }
  }
  if (report_)
    std::cout << "NATIVE3D_BL_WALL panels=" << bad << " candidates=" << candidates.size()
              << " removed=" << removed << " reconnected=" << changed - removed << " seconds=" << CADClock(true) - start << std::endl;
  return changed;
}

void Mesh::ImproveBLWall(SurfaceGeometry& geometry, IdSequence& ids, size_t limit, PassStats& stats,
                         RemoteSurface* remote, const std::function<bool(Id)>& wall_marker) {
  if (options_.cad_wall != CADWallStage::Close || !options_.surface_collapses ||
      !options_.outward_collapses || !geometry.HasCAD()) return;
  if (allow_border_ && !remote) throw std::invalid_argument("CAD wall improvement requires remote contacts.");
  const AllocationGuard guard;
  try {
    PatchRepair(*this, geometry, ids, limit, stats, remote).ImproveBLWall(wall_marker);
  } catch (const std::bad_alloc&) {
    PatchAllocationFailure();
  }
}
