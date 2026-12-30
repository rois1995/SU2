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
