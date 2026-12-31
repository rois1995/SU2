  // Mobility is defined only for a complete regular disk on a single CAD support.
  if (link.size() != total || link.size() < 3 || geometry_.Dimension(id) != 2 || geometry_.FrozenSeamPoint(id))
    return false;
  const auto facet = link.begin()->second.facet;
  const int fid = geometry_.CADFaceForFacet(facet);
  const double limit = geometry_.Tolerance(facet);
  double u, v;
  if (!geometry_.CADVertexUV(id, fid, u, v)) return false;
  std::vector<Face> fan;
  auto next = link.begin();
  do {
    const auto& panel = next->second;
    if (protected_side(EdgeOf(id, next->first)) || geometry_.CADFaceForFacet(panel.facet) != fid ||
        geometry_.Tolerance(panel.facet) != limit ||
        (local && local->State().Entity(facet) != local->State().Entity(panel.facet))) return false;
    fan.push_back(panel.tri);
    next = link.find(points[panel.tri[2]].node.id);
    if (next == link.end() || fan.size() > total) return false;
  } while (next != link.begin());
  if (fan.size() != total) return false;
  const auto direction = tangent::Direction(geometry_, fid, limit, mesh_, star, fan);
  if (!direction) return false;
  const auto origin = tangent::Position(points[center].node.p);
  for (const double step : SurfaceMoveSteps) {
    Point target{};
    double distance;
    bool inside = false;
    const auto query = tangent::Location(tangent::Axpy<3>(origin, step, *direction));
    if (!geometry_.CADProjectOnFace(query, fid, target, u, v, distance, nullptr, inside) || !inside) continue;
    const BoundaryPoint replacement{{PatchTemporaryIds, target}, {Id(fid), SU2NativeGeometry::kCADBindingVersion, 2, u, v}};
    Attempt patch;
    patch.kind = Attempt::Kind::Wall;
    patch.region = star;
    const auto propose = [&](Attempt& trial) {
      auto& output = trial.proposal;
      output = trial.input;
      output.parameters.erase(id);
      output.parameters.emplace(PatchTemporaryIds, replacement);
      trial.report.relabel[id] = PatchTemporaryIds;
      for (auto& cell : output.cells)
        for (auto& node : cell.v)
          if (node.id == id) node = replacement.node;
      for (auto& face : output.surface)
        for (auto& vertex : face.v)
          if (vertex == id) vertex = PatchTemporaryIds;
      return PatchRefusal::None;
    };
    if (RepairRung(patch, propose) != PatchRefusal::None) continue;
    for (const auto& cell : patch.fresh)
      for (Slot slot : cell) mesh_.cad_modified_verts_.insert(slot);
    return true;
  }
  return false;
}

PatchRefusal PatchRepair::WallGain(const Attempt& patch) const {
  if (patch.decision.tally.far_faces || patch.off_after > patch.off_before) return PatchRefusal::Geometry;
  if (patch.bad_after > patch.bad_before) return PatchRefusal::WorseBad;
  const auto& points = mesh_.points_;
  const auto& first = mesh_.cells_[patch.region.front()].vertices;
  Slot from = NoSlot, to = NoSlot;
  for (size_t i = 0; i < first.size(); ++i)
    if (first[i] != patch.fresh.front()[i]) {
      from = first[i];
      to = patch.fresh.front()[i];
    }
  if (from == NoSlot || to == NoSlot) return PatchRefusal::NoChange;
  double q = SU2Native3D::MinimumMeanRatio, j = SU2Native3D::MinimumScaledJacobian;
  for (const auto cell : patch.region) {
    const auto m = mesh_.Shape(mesh_.cells_[cell].vertices);
    q = std::min(q, m.mean_ratio);
    j = std::min(j, m.minimum_scaled_jacobian);
  }
  for (const auto& cell : patch.fresh) {
    const auto m = mesh_.Shape(cell);
    if (!(m.mean_ratio >= q && m.minimum_scaled_jacobian >= j)) return PatchRefusal::WorseBad;
    for (Slot v : cell)
      if (v != to && !(mesh_.Length(Edge{to, v}) >= HandoverMetricEdge)) return PatchRefusal::Long;
  }

  struct Cost {
    double worst = 0., excess = 0., longest = 1.;
    size_t bad = 0, over = 0;
    void Include(const PointRow& a, const PointRow& b, const PointRow& c) {
      double diagonal = 0.;
      const double prism = PrismCost(a, b, c, &diagonal);
      worst = std::max(worst, prism);
      excess += std::max(0., prism - 1.);
      bad += prism > 1.;
      longest = std::max(longest, diagonal);
      over += diagonal > 1.;
    }
  } before, after;
  std::vector<Face> old;
  double limit = 0.;
  for (const auto& [face, binding] : patch.physical) {
    const auto it = std::find(face.begin(), face.end(), to);
    if (it == face.end()) continue;
    const auto k = it - face.begin();
    const auto a = face[(k + 1) % 3], b = face[(k + 2) % 3];
    before.Include(points[from], points[a], points[b]);
    after.Include(points[to], points[a], points[b]);
    old.push_back({from, a, b});
    const Point p = points[to].node.p, x = points[a].node.p, y = points[b].node.p;
    const int fid = geometry_.CADFaceForFacet(binding.facet);
    limit = geometry_.Tolerance(binding.facet);
    const auto resolution = geometry_.Limit({{}, binding.facet});
    const auto base = mesh_.SmallestAltitude(points[from].node.p, x, y);
    const auto altitude = mesh_.SmallestAltitude(p, x, y);
    if (altitude < std::min(resolution, base) || (base < resolution && altitude == base)) return PatchRefusal::Geometry;
    const Ids panel{points[to].node.id, points[a].node.id, points[b].node.id};
    bool inside = false;
    const auto sign = geometry_.CADFaceNormalSign(fid);
    if (!(CADTriSignedDot(geometry_, fid, sign, p, x, y, inside, nullptr) > 0.05 && inside)) return PatchRefusal::Geometry;
    if (!(CADTriDefect(geometry_, fid, p, x, y, inside, nullptr, limit, nullptr, nullptr, &panel) <= limit && inside))
      return PatchRefusal::Geometry;
  }
  if (old.empty() || !(after.worst < before.worst && after.excess < before.excess) ||
      after.bad > before.bad || after.over > before.over || after.longest > before.longest)
    return PatchRefusal::NoGain;
  return WallPlacementWithin(points, old, to, limit, mesh_.options_.surface_collapse_min_cos)
             ? PatchRefusal::None : PatchRefusal::Geometry;
}
