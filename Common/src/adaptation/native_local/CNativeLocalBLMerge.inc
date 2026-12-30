/*!
 * \file CNativeLocalBLMerge.inc
 * \brief Contraction of a compressed end edge on the complete BL and exterior stars.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace front {
// Both last increments are retained when the new point lies in the
// intersection of the prescribed tangent planes.
bool CommonEnd(Point a, Vec3 n, Point b, Vec3 m, Point& p) {
  const auto dx = Scale(Sub(b, a), .5);
  const auto u = Normalize(n), v = Normalize(m);
  const auto cosine = Dot(u, v);
  const auto tangent = Sub(v, Scale(u, cosine));
  const auto sine2 = Dot(tangent, tangent);
  if (!(sine2 > std::numeric_limits<double>::epsilon() && cosine > 0.)) return false;
  const auto alpha = -Dot(dx, u);
  const auto beta = (Dot(dx, v) - cosine * alpha) / sine2;
  p = Add(Add(a, dx), Add(Scale(u, alpha), Scale(tangent, beta)));
  const double scale = Norm(Sub(a, Point{})) + Norm(Sub(b, Point{})) + Norm(dx);
  return std::max(std::abs(Dot(Sub(p, a), u)), std::abs(Dot(Sub(p, b), v))) <=
         128. * std::numeric_limits<double>::epsilon() * scale;
}

struct TerminalCell {
  Cell cell;
  std::array<Tensor, 4> sensor, measured, constrained;
  uint8_t physical = 0;
  bool layer = false, movable = true;
};

using Link = std::set<std::vector<Id>>;
using Star = std::vector<size_t>;
struct Fusion {
  Id keep, drop;
  Point p;
  Tensor common;
  Star star;
  unsigned saved = 0, shape = 0, removed = 0;
};

bool Compatible(const Link& a, const Link& b, const Link& edge) {
  Link intersection;
  std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::inserter(intersection, intersection.end()));
  return !edge.empty() && intersection == edge;
}

bool InteriorEdge(const Fusion& move, const std::vector<TerminalCell>& cells) {
  std::array<Link, 3> a, b, edge;
  for (auto k : move.star) {
    const auto& c = cells[k];
    if (!c.movable) return false;
    bool first = false, second = false;
    std::vector<Id> other;
    for (unsigned i = 0; i < 4; ++i) {
      const auto id = c.cell.v[i].id;
      if (id == move.keep || id == move.drop) {
        if (c.physical & ~(1u << i)) return false;
        first |= id == move.keep;
        second |= id == move.drop;
      } else {
        other.push_back(id);
      }
    }
    // Only simplices containing neither endpoint can belong to both links.
    std::sort(other.begin(), other.end());
    for (unsigned mask = 1; mask < (1u << other.size()); ++mask) {
      std::vector<Id> simplex;
      for (unsigned i = 0; i < other.size(); ++i)
        if (mask & (1u << i)) simplex.push_back(other[i]);
      for (unsigned side : {0u, c.layer ? 1u : 2u}) {
        if (first) a[side].insert(simplex);
        if (second) b[side].insert(simplex);
        if (first && second) edge[side].insert(simplex);
      }
    }
  }
  for (unsigned i = 0; i < 3; ++i)
    if (!Compatible(a[i], b[i], edge[i])) return false;
  return true;
}

Eigen::Matrix3d MatrixOf(const Tensor& t) {
  Eigen::Matrix3d m;
  m << t.xx, t.xy, t.xz, t.xy, t.yy, t.yz, t.xz, t.yz, t.zz;
  return m;
}

// The positive and negative spectral parts of A-B are positive semidefinite.
// The common metric dominates each input even for rotated principal axes.
bool Combined(const Tensor& a, const Tensor& b, Tensor& common) {
  const auto x = MatrixOf(a), y = MatrixOf(b);
  Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eig(x - y);
  if (eig.info() != Eigen::Success) return false;
  const auto& u = eig.eigenvectors();
  const Eigen::Matrix3d m = .5 * (x + y + u * eig.eigenvalues().cwiseAbs().asDiagonal() * u.transpose());
  if (!m.allFinite() || m.llt().info() != Eigen::Success) return false;
  common = {m(0, 0), m(0, 1), m(0, 2), m(1, 1), m(1, 2), m(2, 2)};
  return true;
}

bool Fit(Fusion& move, const std::vector<TerminalCell>& cells, double clearance) {
  const Tensor* support[2]{};
  for (auto k : move.star) {
    const auto& c = cells[k];
    if (c.layer) continue;
    for (int j = 0; j < 4; ++j) {
      const auto id = c.cell.v[j].id;
      if (id != move.keep && id != move.drop) continue;
      auto& t = support[id == move.drop];
      if (t && MatrixOf(*t) != MatrixOf(c.sensor[j])) return false;
      t = &c.sensor[j];
    }
  }
  if (!support[0] || !support[1] || !Combined(*support[0], *support[1], move.common)) return false;
  std::array<rows::Quality, 2> old, fresh;
  std::vector<Incidence> entries;
  const auto ratio = [](const Cell& t) { return TetHeightRatio(t.v[0].p, t.v[1].p, t.v[2].p, t.v[3].p); };
  for (auto k : move.star) {
    const auto& c = cells[k];
    OwnedCell row;
    row.cell = c.cell;
    row.sensor_present = true;
    row.sensor = c.measured;
    int j = -1;
    bool remove = false;
    for (int i = 0; i < 4; ++i) {
      const auto id = c.cell.v[i].id;
      if (id != move.keep && id != move.drop) continue;
      if (j >= 0) {
        if (!(NodalEdgeLength(row, i, j) < SU2Native3D::CoarseningMetricEdge)) return false;
        remove = true;
      }
      j = i;
    }
    old[c.layer].Count(row);
    Trace(entries, c.cell, -1);
    if (remove) {
      ++move.removed;
      continue;
    }
    auto& v = row.cell.v;
    if (j < 0) throw std::logic_error("Missing BL contraction endpoint");
    v[j] = {move.keep, move.p};
    if (!IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p)) return false;
    if (!c.layer && ratio(row.cell) < std::min(clearance, ratio(c.cell))) return false;
    row.sensor[j] = move.common;
    if (c.layer) {
      // Preserve the local normal correction, as in RowMetric::At.
      for (auto m : {&Tensor::xx, &Tensor::xy, &Tensor::xz, &Tensor::yy, &Tensor::yz, &Tensor::zz})
        row.sensor[j].*m = c.constrained[j].*m + (move.common.*m - c.sensor[j].*m);
    }
    fresh[c.layer].Count(row);
    Trace(entries, row.cell, 1);
  }
  if (!MatchingFaces(entries)) return false;
  for (unsigned s = 0; s < 2; ++s) {
    if (!fresh[s].Preserves(old[s])) return false;
    move.saved += old[s].any - fresh[s].any;
    move.shape += old[s].shape - fresh[s].shape;
  }
  return true;
}

void Compact(BLExtrusionResult& extrusion, const std::unordered_map<Id, const Fusion*>& selected,
             BLProtectionState& protection) {
  auto& skin = extrusion.outer_skin;
  WallSurfaceMesh next;
  std::vector<uint32_t> to(skin.coords.size(), UINT32_MAX), parent;
  std::vector<Vec3> normals;
  for (uint32_t i = 0; i < skin.coords.size(); ++i) {
    const auto id = skin.vertex_ids[i];
    const auto hit = selected.find(id);
    if (hit != selected.end() && id == hit->second->drop) continue;
    to[i] = uint32_t(next.coords.size());
    next.vertex_ids.push_back(id);
    next.coords.push_back(hit == selected.end() ? skin.coords[i] : hit->second->p);
    parent.push_back(extrusion.source.empty() ? i : extrusion.source.at(i));
    if (!extrusion.skin_normal.empty()) normals.push_back(extrusion.skin_normal.at(i));
  }
  for (uint32_t i = 0; i < to.size(); ++i)
    if (to[i] == UINT32_MAX) {
      const Id id = skin.vertex_ids[i];
      to[i] = to.at(skin.id_to_index.at(selected.at(id)->keep));
      protection.outer_skin_vertices.erase(id);
    }
  for (size_t i = 0; i < skin.triangles.size(); ++i) {
    auto t = skin.triangles[i];
    for (auto& v : t) v = to.at(v);
    if (t[0] == t[1] || t[0] == t[2] || t[1] == t[2]) continue;
    next.triangles.push_back(t);
    if (!skin.tri_spec.empty()) next.tri_spec.push_back(skin.tri_spec.at(i));
  }
  if (next.triangles.size() + selected.size() != skin.triangles.size())
    throw std::logic_error("Wrong number of triangles removed from BL skin");
  next.BuildIndex();
  skin = std::move(next);
  extrusion.primary.assign(to.begin(), to.begin() + extrusion.vertex_layers.size());
  extrusion.source = std::move(parent);
  extrusion.skin_normal = std::move(normals);
}
}  // namespace front
}  // namespace

BLMergers MergeBLEnds(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                      const std::vector<BLWallSpec>& specs, BLExtrusionResult& extrusion, double clearance,
                      Owned& layers, Owned& outer, BLProtectionState& protection) {
  using namespace front;
  BLMergers result;
  const auto& skin = extrusion.outer_skin;
  std::vector<Fusion> proposals;
  std::unordered_set<Id> focus;
  rows::Local(world, [&] {
    std::vector<uint8_t> boundary(wall.coords.size());
    for (auto v : frame.rim) boundary.at(v) = 1;
    const auto regular = [&](uint32_t v) {
      return !boundary[v] && !frame.crease_kind.at(v) && extrusion.vertex_layers.at(v) > 1 &&
             (v >= wall.plane_normal.size() || Norm(wall.plane_normal[v]) == 0.);
    };
    for (const auto& t : wall.triangles) {
      for (unsigned j = 0; j < 3; ++j) {
        const auto i = t[j], k = t[(j + 1) % 3];
        if (k <= i || !regular(i) || !regular(k) || frame.vertex_spec[i] != frame.vertex_spec[k] ||
            extrusion.vertex_layers[i] != extrusion.vertex_layers[k])
          continue;
        const auto a = skin.coords.at(i), b = skin.coords.at(k);
        const double side = Norm(Sub(wall.coords[i], wall.coords[k]));
        Point p;
        if (!(Norm(Sub(a, b)) < side) || !CommonEnd(a, frame.growth_dir[i], b, frame.growth_dir[k], p)) continue;
        if (!(std::max(Norm(Sub(p, a)), Norm(Sub(p, b))) < .5 * side)) continue;
        const auto u = skin.vertex_ids.at(i), v = skin.vertex_ids.at(k);
        focus.insert(u);
        focus.insert(v);
        proposals.push_back({u, v, p, {}, {}});
      }
    }
  });
  if (!world.reduce<unsigned>(!proposals.empty(), CPassiveComm::Op::MAX)) return result;

  // One observation per owned incident, including corner-only remote copies.
  std::vector<TerminalCell> local;
  rows::Local(world, [&] {
    std::unordered_map<Id, size_t> active;
    const auto observe = [&](const Owned& mesh, bool layer) {
      for (const auto& [id, row] : mesh) {
        const auto& v = row.cell.v;
        if (std::none_of(v.begin(), v.end(), [&](const auto& a) { return focus.count(a.id); })) continue;
        if (!row.sensor_present) throw std::logic_error("Missing BL star sensor");
        if (layer) active.emplace(id, local.size());
        local.push_back({row.cell, row.sensor, row.sensor, {}, 0, layer, !layer});
        for (unsigned i = 0; i < 4; ++i)
          if (row.physical[i].present) local.back().physical |= uint8_t(1u << i);
      }
    };
    observe(outer, false);
    observe(layers, true);
    for (const auto& source : extrusion.local_rows) {
      const auto pos = active.find(source.id);
      if (pos == active.end() || source.level < 2) continue;
      auto& c = local[pos->second];
      const rows::RowMetric field(wall, frame, specs, extrusion, source);
      c.movable = true;
      for (unsigned i = 0; i < 4; ++i) {
        const auto corner = rows::Column(source.corners, i);
        c.measured[i] = field.At(corner, c.sensor[i]);
        if (corner == 3) {
          if (focus.count(c.cell.v[i].id)) c.movable = false;
          continue;
        }
        c.constrained[i] = field.constrained[corner];
        c.sensor[i] = field.original[corner];
      }
    }
  });
  static_assert(std::is_trivially_copyable_v<TerminalCell>);
  const auto cells = world.size == 1 ? std::move(local) : CPassiveComm::Allgatherv(local, nullptr, world.comm);
  struct Decision {
    Id keep, drop;
    Point point;
    Tensor metric;
  };
  static_assert(sizeof(Decision) == 2 * sizeof(Id) + 9 * sizeof(double));
  static_assert(std::is_trivially_copyable_v<Decision>);
  std::vector<Decision> decisions;
  std::unordered_map<Id, const Fusion*> selected;
  std::vector<Incidence> entries;
  rows::Local(world, [&] {
    std::unordered_map<Id, Star> stars;
    for (size_t i = 0; i < cells.size(); ++i)
      for (const auto& v : cells[i].cell.v)
        if (focus.count(v.id)) stars[v.id].push_back(i);
    std::vector<Fusion> eligible;
    for (auto& f : proposals) {
      const auto& a = stars.at(f.keep);
      const auto& b = stars.at(f.drop);
      std::set_union(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(f.star));
      if (InteriorEdge(f, cells) && Fit(f, cells, clearance)) eligible.push_back(std::move(f));
    }
    proposals.swap(eligible);
    const auto key = [](const Fusion& f) { return std::make_tuple(~f.saved, ~f.shape, ~f.removed, f.keep, f.drop); };
    std::sort(proposals.begin(), proposals.end(), [&](const auto& a, const auto& b) { return key(a) < key(b); });
    std::vector<uint8_t> locked(cells.size());
    for (const auto& f : proposals) {
      if (std::any_of(f.star.begin(), f.star.end(), [&](size_t k) { return locked[k]; })) continue;
      selected.emplace(f.keep, &f);
      selected.emplace(f.drop, &f);
      for (size_t k : f.star) locked[k] = 1;
      decisions.push_back({f.keep, f.drop, f.p, f.common});
    }
  });
  result.points = decisions.size();
  if (world.size > 1) {
    const auto all = CPassiveComm::Allgatherv(decisions, nullptr, world.comm);
    bool different = all.size() != world.size * result.points;
    if (!different && result.points)
      for (int rank = 0; rank < world.size; ++rank)
        different |=
            std::memcmp(decisions.data(), all.data() + rank * result.points, result.points * sizeof(Decision)) != 0;
    if (world.reduce<unsigned>(different, CPassiveComm::Op::MAX))
      throw std::logic_error("Disagreement on BL contraction endpoints");
  }
  if (!result.points) return result;
  rows::Local(world, [&] {
    std::unordered_set<Id> retired;
    Compact(extrusion, selected, protection);
    const auto install = [&](Owned& mesh, bool layer) {
      for (const auto& record : cells) {
        if (record.layer != layer) continue;
        auto found = mesh.find(record.cell.id);
        if (found == mesh.end()) continue;
        auto& row = found->second;
        const Fusion* move = nullptr;
        bool remove = false;
        for (unsigned j = 0; j < 4; ++j) {
          auto& v = row.cell.v[j];
          const auto pos = selected.find(v.id);
          if (pos == selected.end()) continue;
          if (!move) {
            move = pos->second;
            Trace(entries, row.cell, -1);
          } else {
            if (move != pos->second) throw std::logic_error("Overlapping BL contractions");
            remove = true;
          }
          v = {move->keep, move->p};
          row.sensor[j] = move->common;
        }
        if (!move) continue;
        if (remove) {
          if (layer) {
            retired.insert(found->first);
            ++result.layer;
            protection.cell_layer.erase(found->first);
          } else {
            ++result.outer;
            protection.outer_skin_tets.erase(found->first);
          }
          mesh.erase(found);
        } else {
          ++row.version;
          Trace(entries, row.cell, 1);
        }
      }
    };
    install(layers, true);
    install(outer, false);
    if (retired.empty()) return;
    auto& sources = extrusion.local_rows;
    const auto before = sources.size();
    sources.erase(
        std::remove_if(sources.begin(), sources.end(), [&](const BLRowCell& r) { return retired.count(r.id) != 0; }),
        sources.end());
    if (sources.size() + retired.size() != before) throw std::logic_error("Incomplete BL row retirement");
  });
  if (!SameBoundary(world, entries)) throw std::logic_error("BL contraction changed cavity boundary");
  for (auto p : {&result.layer, &result.outer}) *p = world.reduce<uint64_t>(*p, CPassiveComm::Op::SUM);
  uint64_t expected = 0;
  for (const auto& pair : selected)
    if (pair.first == pair.second->keep) expected += pair.second->removed;
  if (result.layer + result.outer != expected) throw std::logic_error("Incomplete BL contraction ownership");
  return result;
}
