/*!
 * \file CNativeLocalCore3DCADWitness.inc
 * \brief Close residual CAD gaps on the current wall and its incident tetrahedra.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
void Mesh::RepairCADWall(const CADWallTargets& targets, StateSurfaceGeometry& geometry, IdSequence& ids,
                         size_t cell_limit, PassStats& stats, RemoteSurface* remote) {
  using Tri = std::array<Point, 3>;
  using Sample = CADWallTargets::Sample;
  std::vector<Sample> samples;
  std::set<Id> region;
  for (const auto parent : PhysicalFaces()) {
    const auto key = Sorted(SurfaceFaceAt(parent).v);
    auto it = targets.panels.find(key);
    if (it == targets.panels.end()) continue;
    region.insert(key.begin(), key.end());
    samples.insert(samples.end(), it->second.begin(), it->second.end());
  }
  if (region.empty()) return;
  std::optional<LocalContactIndex> index;
  index.emplace(*this, ContactFreshLimit, stats.report ? &stats.surface : nullptr);
  struct Row {
    SurfaceFace face;
    Face v;
    Slot cell;
    unsigned side;
    double tol;
  };
  struct Offer {
    SurfaceEdge key;
    Edge e;
    size_t a, b, first;
    double before, after, fraction;
    Point position;
  };
  const auto ratio = [](const Sample& s, const Tri& p) {
    return std::sqrt(SU2NativeCAD::PointToTriangleDistSq(s.p, p[0], p[1], p[2])) / s.tol;
  };

  // Rebuild incidence after each committed split. The nearest panel of a gap may have changed.
  for (unsigned round = 0; round < SurfaceDistanceLimit; ++round) {
    std::vector<Row> rows;
    std::vector<Tri> tris;
    std::vector<double> limits;
    std::map<SurfaceEdge, std::vector<size_t>> adjacent;
    auto edge = [](Id a, Id b) { return SurfaceEdge{std::min(a, b), std::max(a, b)}; };
    for (const auto parent : PhysicalFaces()) {
      const auto f = SurfaceFaceAt(parent);
      if (geometry.CADFaceForFacet(f.facet) < 0) continue;
      auto key = f.v;
      std::sort(key.begin(), key.end());
      if (std::none_of(key.begin(), key.end(), [&](Id p) { return region.count(p); })) continue;
      const auto v = OrientedFace(cells_[parent.cell].vertices, parent.face);
      for (unsigned j = 0; j < 3; ++j) adjacent[edge(f.v[j], f.v[(j + 1) % 3])].push_back(rows.size());
      rows.push_back({f, v, parent.cell, parent.face, geometry.Tolerance(f.facet)});
      limits.push_back(rows.back().tol);
      tris.push_back({points_[v[0]].node.p, points_[v[1]].node.p, points_[v[2]].node.p});
    }

    if (rows.empty()) return;
    const auto scan = [&] {
      auto result = targets.model->SampleWall(tris, limits, geometry.Tolerance(), targets.faces);
      if (result.forward.size() != tris.size()) throw std::runtime_error("Incomplete CAD wall samples.");
      return std::move(result.forward);
    };
    auto error = scan();
    std::vector<double> rev(rows.size());
    std::vector<Point> peak(rows.size());
    for (const auto& s : samples) {
      size_t closest = 0;
      double best = std::numeric_limits<double>::infinity();
      for (size_t i = 0; i < rows.size(); ++i) {
        const double d = ratio(s, tris[i]);
        if (d < best) {
          closest = i;
          best = d;
        }
      }
      if (best > rev[closest]) {
        rev[closest] = best;
        peak[closest] = s.p;
      }
    }
    std::set<SurfaceEdge> queue;
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto key = rows[i].face.v;
      error[i] = std::max(error[i] / rows[i].tol, rev[i]);
      if (error[i] > 1)
        for (int j = 0; j < 3; ++j) queue.insert(edge(key[j], key[(j + 1) % 3]));
    }
    if (queue.empty()) return;
    // Include both parents, all four children and the unchanged local surroundings in the comparison.
    std::vector<Offer> trial;
    for (const auto key : queue) {
      const auto& group = adjacent.at(key);
      if (group.size() != 2) continue;
      const size_t a = group[0], b = group[1];
      Edge e{};
      const auto& row = rows[a];
      for (int j = 0; j < 2; ++j)
        e[j] = row.v[std::find(row.face.v.begin(), row.face.v.end(), key[j]) - row.face.v.begin()];
      const auto p = points_[e[0]].node, q = points_[e[1]].node;
      const double before = std::max(error[a], error[b]);
      if (std::hypot(p.p.x - q.p.x, p.p.y - q.p.y, p.p.z - q.p.z) < 2 * geometry.Limit() ||
          DistanceMetricTooShort(e, stats)) {
        continue;
      }
      const auto ring = EdgeRing(e, row.cell);
      const auto parents = SurfaceParents(e, ring);
      if (ring.border || parents.size() != 2) {
        continue;
      }
      const std::array<SurfaceFace, 2> pair{SurfaceFaceAt(parents[0]), SurfaceFaceAt(parents[1])};
      if (ById(e) != e || std::set<SurfaceFaceKey>{Sorted(pair[0].v), Sorted(pair[1].v)} !=
                              std::set<SurfaceFaceKey>{Sorted(row.face.v), Sorted(rows[b].face.v)})
        throw std::runtime_error("Mismatched surface parents");
      std::set<double> positions{.5};
      if (!geometry.Feature(key) && !geometry.FrozenSeamEdge(key) && !geometry.FindTrace(key)) {
        const Point d{q.p.x - p.p.x, q.p.y - p.p.y, q.p.z - p.p.z};
        for (auto i : group)
          if (rev[i] > 1) {
            const Point z = peak[i];
            const double t =
                ((z.x - p.p.x) * d.x + (z.y - p.p.y) * d.y + (z.z - p.p.z) * d.z) / (d.x * d.x + d.y * d.y + d.z * d.z);
            if (t > 0 && t < 1) positions.insert(t);
          }
      }
      for (double t : positions) {
        const auto proposal = geometry.PlaceOnChord({p, q}, pair, ids.Peek(), t);
        if (!proposal.Accepted()) {
          continue;
        }
        trial.push_back({key, e, a, b, tris.size(), before, 0., t, proposal.point.node.p});
        for (auto i : group)
          for (auto id : key) {
            Tri child = tris[i];
            const auto& v = rows[i].face.v;
            child[std::find(v.begin(), v.end(), id) - v.begin()] = proposal.point.node.p;
            tris.push_back(child);
            limits.push_back(rows[i].tol);
          }
      }
    }
    const auto predicted = trial.empty() ? std::vector<double>{} : scan();
    for (auto& offer : trial) {
      for (size_t j = offer.first; j < offer.first + 4; ++j)
        offer.after = std::max(offer.after, predicted[j] / limits[j]);
      for (const auto& s : samples) {
        const double old = std::min(ratio(s, tris[offer.a]), ratio(s, tris[offer.b]));
        double best = std::numeric_limits<double>::infinity();
        for (size_t i = 0; i < rows.size(); ++i)
          if (i != offer.a && i != offer.b) best = std::min(best, ratio(s, tris[i]));
        if (best < old) continue;
        for (size_t j = offer.first; j < offer.first + 4; ++j) best = std::min(best, ratio(s, tris[j]));
        offer.after = std::max(offer.after, best);
      }
    }
    std::sort(trial.begin(), trial.end(), [](const auto& x, const auto& y) {
      return std::make_tuple(-x.before, x.after, x.key, std::abs(x.fraction - .5), x.fraction) <
             std::make_tuple(-y.before, y.after, y.key, std::abs(y.fraction - .5), y.fraction);
    });
    bool changed = false;

    for (const auto& offer : trial) {
      if (!(offer.after < offer.before - 1e-4)) continue;
      ContactContext contact{*index, remote};
      const auto next = ids.Peek();
      const auto n = points_.size();
      const auto result = SplitSurface(offer.e, rows[offer.a].cell, geometry, ids, ++sweep_, cell_limit, stats.surface,
                                       false, stats.report, nullptr, HandoverMetricEdge, &contact, offer.fraction);
      if (result == SurfaceRefusal::None) {
        const auto& node = points_.back().node;
        if (points_.size() != n + 1 || node.id != next || node.p.x != offer.position.x ||
            node.p.y != offer.position.y || node.p.z != offer.position.z)
          throw std::runtime_error("Committed split differs from its evaluated point");
        for (auto i : {offer.a, offer.b}) region.insert(rows[i].face.v.begin(), rows[i].face.v.end());
        stats.Increment(stats.surface.splits_distance);
        region.insert(next);
        changed = true;
        break;
      }
    }
    if (changed) continue;

    // Equal maxima may require one disk retriangulation across several obstructed chords.
    index.reset();
    cad_defect_candidates_.clear();
    cad_candidates_populated_ = true;
    cad_modified_verts_.clear();
    for (size_t i = 0; i < rows.size(); ++i) {
      if (!(error[i] > 1)) continue;
      const auto& row = rows[i];
      const auto& p = tris[i];
      const Point a{p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z};
      const Point b{p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z};
      const double area = .5 * std::hypot(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
      cad_defect_candidates_.push_back({row.cell, row.side, geometry.CADFaceForFacet(row.face.facet),
                                        error[i] * row.tol, row.tol, area, SurfaceRefusal::None});
    }

    if (!CADPatchWork(geometry, ids, cell_limit, stats, remote, &targets)) return;
    index.emplace(*this, ContactFreshLimit, stats.report ? &stats.surface : nullptr);
  }
}
