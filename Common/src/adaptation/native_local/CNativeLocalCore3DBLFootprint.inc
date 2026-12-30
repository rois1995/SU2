/*!
 * \brief Tangential compatibility of a CAD wall triangulation with a normal layer.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
// Use orthonormal coordinates on the panel. Pulling back to the unit triangle squares
// the condition of a nearly collinear trial. A normal step of the requested height is one.
double PrismCost(const PointRow& a, const PointRow& b, const PointRow& c) {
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
  if (p.removed || !p.surface || p.border || p.unresolved || geometry_.FrozenSeamPoint(id) ||
      geometry_.Dimension(id) != 2 || !CollectStars({center}, PatchMaximumCells, star) || star.empty()) return false;
  const auto protected_side = [&](SurfaceEdge e) {
    return geometry_.Feature(e) || geometry_.FrozenSeamEdge(e) || geometry_.FindTrace(e);
  };
  std::sort(star.begin(), star.end());
  CADWallDisk disk;
  std::map<Id, Point> coordinates;
  std::vector<Face> old;
  int support = -1;
  double limit = 0., before = 0.;
  unsigned bad = 0;
  const auto* local = dynamic_cast<const StateSurfaceGeometry*>(&geometry_);
  for (Slot sc : star) {
    const auto& row = cells[sc];
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical || row.vertices[k] == center) continue;
      const auto face = mesh_.SurfaceFaceAt({sc, k});
      const int fid = geometry_.CADFaceForFacet(face.facet);
      if (fid < 0 || !wall_marker(face.facet) || (support >= 0 && (fid != support || geometry_.Limit(face) != limit))) return false;
      if (local && !disk.old.empty() &&
          local->State().Entity(face.facet) != local->State().Entity(disk.old.begin()->second)) return false;
      if (!disk.Add(face)) return false;
      support = fid;
      limit = geometry_.Limit(face);
      const auto tri = OrientedFace(row.vertices, k);
      old.push_back(tri);
      for (Slot v : tri) {
        if (v == center) continue;
        const auto& node = points[v].node;
        if (points[v].border || protected_side(EdgeOf(id, node.id))) return false;
        disk.slots.emplace(node.id, v);
        coordinates.emplace(node.id, node.p);
      }
      const double cost = PrismCost(points[tri[0]], points[tri[1]], points[tri[2]]);
      before = std::max(before, cost);
      bad += cost > 1.;
    }
  }
  if (!bad || !disk.Close(true)) return false;
  const auto corners = [&](const Ids& t) {
    return Face{disk.slots.at(t[0]), disk.slots.at(t[1]), disk.slots.at(t[2])};
  };
  const auto score = [&](const Ids& t) {
    const auto v = corners(t);
    return PrismCost(points[v[0]], points[v[1]], points[v[2]]);
  };
  auto wall = disk.Triangulate(geometry_, support, limit, coordinates, nullptr, score);
  if (wall.empty() || wall.size() + 2 != old.size()) return false;
  std::set<Slot> core(star.begin(), star.end());
  std::vector<Face> children;
  unsigned after = 0;
  for (const auto& face : wall) {
    const double cost = score(face.v);
    if (!(cost < before)) return false;
    after += cost > 1.;
    const auto tri = corners(face.v);
    children.push_back(tri);
    for (unsigned j = 0; j < 3; ++j) {
      const auto a = face.v[j], b = face.v[(j + 1) % 3];
      const auto edge = EdgeOf(a, b);
      if (disk.rim.count(edge) || a > b) continue;
      if (protected_side(edge) || (geometry_.Dimension(a) < 2 && geometry_.Dimension(b) < 2)) return false;
      const Slot u = disk.slots.at(a), v = disk.slots.at(b);
      for (Slot sc : mesh_.Star(u)) {
        const auto& t = cells[sc].vertices;
        if (std::find(t.begin(), t.end(), v) != t.end()) core.insert(sc);
      }
    }
  }
  if (after >= bad || core.size() > SU2Native3D::MaximumCavityCells ||
      !mesh_.WallFanWithin(center, old, children, limit)) return false;
  size_t in = 0, out = 0;
  return FillCADWall(core, disk.old, wall, in, out, nullptr, 0., center);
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
  size_t changed = 0;
  if (!candidates.empty()) {
    ++mesh_.sweep_;
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
    for (const auto& [id, slot] : candidates)
      if (mesh_.points_[slot].node.id == id && ImproveWallFan(slot, wall_marker)) ++changed;
  }
  if (report_)
    std::cout << "NATIVE3D_BL_WALL panels=" << bad << " candidates=" << candidates.size()
              << " removed=" << changed << " seconds=" << CADClock(true) - start << std::endl;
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
