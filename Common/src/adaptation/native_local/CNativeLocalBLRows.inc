/*!
 * \file CNativeLocalBLRows.inc
 * \brief Conforming tetrahedralization of two consecutive extruded prisms.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace rows {
using SU2Native3D::MaximumMetricEdge;
using SU2Native3D::MinimumMeanRatio;
using SU2Native3D::MinimumScaledJacobian;
using Corners = std::array<unsigned, 4>;
constexpr unsigned Next(unsigned j) { return (j + 1) % 3; }
constexpr unsigned Bit(unsigned j) { return 1u << j; }
constexpr unsigned Column(uint8_t slots, unsigned j) { return (slots >> (2 * j)) & 3; }

Tensor Average(const Tensor& a, const Tensor& b) {
  return {.5 * (a.xx + b.xx), .5 * (a.xy + b.xy), .5 * (a.xz + b.xz),
          .5 * (a.yy + b.yy), .5 * (a.yz + b.yz), .5 * (a.zz + b.zz)};
}

// The normal belongs to the prescribed half step on this panel. The flow sensor and
// the directional increment applied at the skin are distinct from this row metric.
struct RowMetric {
  Vec3 axis;
  std::array<double, 3> step;
  std::array<Tensor, 3> original, constrained;
  RowMetric(const WallSurfaceMesh& wall, const BLWallFrame& frame, const std::vector<BLWallSpec>& specs,
            const BLExtrusionResult& extrusion, const BLRowCell& source, const Vec3* strip = nullptr) {
    std::array<Point, 3> mid;
    const auto& t = wall.triangles.at(source.panel);
    for (unsigned j = 0; j < 3; ++j) {
      const auto v = t[j];
      const auto& sp = specs.at(frame.vertex_spec.at(v));
      const double first = frame.h0_loc.at(v), m = frame.miter_scale.at(v);
      double h = first;
      for (unsigned k = 1; k < source.level; ++k) h *= sp.growth;
      step[j] = h;
      const double center = (h - first) / (sp.growth - 1.) + .5 * h;
      const double offset = std::min(first, center) * m + std::max(0., center - first) * std::min(m, 2.85);
      mid[j] = Add(wall.coords[v], Scale(frame.growth_dir[v], offset));
      original[j] = extrusion.wall_sensors.at(v);
    }
    const auto area = Cross(Sub(mid[1], mid[0]), Sub(mid[2], mid[0]));
    const auto key = (uint64_t(source.panel) << 8) | source.level;
    const auto plane = extrusion.panel_normal.find(key);
    if (!strip && plane == extrusion.panel_normal.end() && !(Norm(area) > 0.))
      throw std::runtime_error("Undefined BL row normal.");
    const auto normal = strip ? *strip : plane != extrusion.panel_normal.end() ? plane->second
                                                                              : Scale(area, 1. / Norm(area));
    axis = normal;
    constrained = original;
    for (unsigned j = 0; j < 3; ++j) ConstrainNormal(constrained[j], normal, step[j]);
  }

  Tensor At(unsigned j, const Tensor& current) const {
    const auto value = [&](double Tensor::*m) {
      if (j == 3) return (constrained[0].*m + constrained[1].*m + constrained[2].*m) / 3.;
      return constrained[j].*m + (current.*m - original[j].*m);
    };
    return {value(&Tensor::xx), value(&Tensor::xy), value(&Tensor::xz),
            value(&Tensor::yy), value(&Tensor::yz), value(&Tensor::zz)};
  }
};

struct Quality {
  unsigned q = 0, jac = 0, large = 0, shape = 0, any = 0;
  double qmin = MinimumMeanRatio, jmin = MinimumScaledJacobian, lmax = MaximumMetricEdge;
  void Count(const OwnedCell& measured) {
    const auto metric = NodalMeasures(measured);
    double length = 0.;
    for (unsigned i = 1; i < 4; ++i)
      for (unsigned j = 0; j < i; ++j) length = std::max(length, NodalEdgeLength(measured, i, j));
    const bool poor = metric.mean_ratio < MinimumMeanRatio,
               flat = metric.minimum_scaled_jacobian < MinimumScaledJacobian;
    q += poor;
    jac += flat;
    large += length > MaximumMetricEdge;
    shape += poor || flat;
    any += poor || flat || length > MaximumMetricEdge;
    qmin = std::min(qmin, metric.mean_ratio);
    jmin = std::min(jmin, metric.minimum_scaled_jacobian);
    lmax = std::max(lmax, length);
  }
  bool Preserves(const Quality& old) const {
    return q <= old.q && jac <= old.jac && large <= old.large && shape <= old.shape && any <= old.any &&
           qmin >= old.qmin && jmin >= old.jmin && lmax <= old.lmax;
  }
};

// Vertices 0..2 are the fixed section, 3..5 the common section and 6..8
// the optional bisectors of its edges. A bisected side is shared by both panels.
struct Vertex {
  Node node;
  Tensor sensor, metric;
};

struct Prism {
  uint32_t panel;
  std::array<Vertex, 9> v;
  std::array<Id, 3> old;
  Quality before;
  unsigned earlier = 0;

  void Read(const BLRowCell* cells, const RowMetric& field, const Owned& layers, bool upper) {
    panel = cells->panel;
    unsigned advanced = 0;
    for (unsigned index = 0; index < 3; ++index) {
      const auto& source = cells[index];
      old[index] = source.id;
      auto row = layers.at(source.id);
      const unsigned advancing = Column(source.corners, 3);
      if (advancing == 3 || (advanced & Bit(advancing))) throw std::logic_error("Invalid BL prism advance.");
      for (unsigned j = 0; j < 4; ++j) {
        const auto corner = Column(source.corners, j);
        if (j < 3 && (corner != j || (index && v[j + ((advanced & Bit(j)) ? 3 : 0)].node.id != row.cell.v[j].id)))
          throw std::logic_error("Disconnected BL prism.");
        const auto metric = field.At(corner, row.sensor[j]);
        if (!index || j == 3) v[corner + (j == 3 ? 3 : 0)] = {row.cell.v[j], row.sensor[j], metric};
        row.sensor[j] = metric;
      }
      before.Count(row);
      if (!(advanced & Bit(Next(advancing)))) earlier |= Bit(advancing);
      advanced |= Bit(advancing);
    }
    if (upper)
      for (unsigned j = 0; j < 3; ++j) std::swap(v[j], v[j + 3]);
    for (unsigned j = 0; j < 3; ++j) {
      const auto& a = v[j + 3];
      const auto& b = v[Next(j) + 3];
      const auto p = a.node.p, r = b.node.p;
      v[6 + j] = {{0, CanonicalBLPoint({.5 * (p.x + r.x), .5 * (p.y + r.y), .5 * (p.z + r.z)})},
                  Average(a.sensor, b.sensor),
                  Average(a.metric, b.metric)};
    }
  }

  unsigned LongSides(bool upper) const {
    OwnedCell edge;
    const auto over = [&](unsigned a, unsigned b) {
      edge.cell.v[0] = v[a].node;
      edge.cell.v[1] = v[b].node;
      edge.sensor[0] = v[a].metric;
      edge.sensor[1] = v[b].metric;
      return NodalEdgeLength(edge, 0, 1) > MaximumMetricEdge;
    };
    unsigned mask = 0;
    for (unsigned i = 0; i < 3; ++i) {
      const auto j = Next(i);
      if (over(3 + i, 3 + j) || (bool(earlier & Bit(i)) != upper ? over(3 + i, j) : over(i, 3 + j))) mask |= Bit(i);
    }
    return mask;
  }

  // Cone from a marked point. On an unmarked side keep the existing diagonal.
  template <class Put>
  void Fan(unsigned root, unsigned mask, bool upper, Put put) const {
    const auto cone = [&](unsigned a, unsigned b, unsigned c) {
      if (upper) std::swap(a, b);
      put(Corners{6 + root, a, b, c});
    };
    if (upper)
      cone(0, 2, 1);
    else
      put(Corners{0, 1, 2, 6 + root});
    for (unsigned i = 0; i < 3; ++i) {
      if (i == root) continue;
      const auto j = Next(i);
      if (mask & Bit(i)) {
        cone(i, j, 6 + i);
        cone(i, 6 + i, 3 + i);
        cone(j, 3 + j, 6 + i);
      } else if (bool(earlier & Bit(i)) != upper) {
        cone(i, j, 3 + i);
        cone(j, 3 + j, 3 + i);
      } else {
        cone(i, j, 3 + j);
        cone(i, 3 + j, 3 + i);
      }
    }
  }

  bool Evaluate(unsigned root, unsigned mask, bool upper, Quality& after) const {
    bool positive = true;
    Fan(root, mask, upper, [&](Corners tet) {
      OwnedCell row;
      for (unsigned j = 0; j < 4; ++j) {
        row.cell.v[j] = v[tet[j]].node;
        row.sensor[j] = v[tet[j]].metric;
      }
      const auto& x = row.cell.v;
      if (!(SU2Native3D::Orientation(x[0].p, x[1].p, x[2].p, x[3].p) > 0))
        positive = false;
      else
        after.Count(row);
    });
    return positive && after.Preserves(before);
  }
};

struct Choice {
  unsigned root = 3, losses = 0;
  double load = 0.;
};

struct Pair {
  std::array<Prism, 2> prism;
  std::array<unsigned, 3> side;
  unsigned mask = 0;
  Choice choice;
  double height = 0.;

  Choice Select(unsigned marks, double tolerance) const {
    Choice best;
    for (unsigned j = 0; j < 3; ++j) {
      if (!(marks & Bit(j))) continue;
      if (height > 0.) {
        const auto& v = prism[0].v;
        const Point a = v[0].node.p;
        const auto area = Cross(Sub(v[1].node.p, a), Sub(v[2].node.p, a));
        const double ratio = Dot(Sub(v[6 + j].node.p, a), area) / (Norm(area) * height);
        if (!(std::abs(ratio - 1.) <= tolerance && ratio <= 1.08)) continue;
      }
      Quality lo, hi;
      if (!prism[0].Evaluate(j, marks, false, lo) || !prism[1].Evaluate(j, marks, true, hi)) continue;
      Choice trial{
          j, lo.any + hi.any,
          std::max({lo.lmax / MaximumMetricEdge, hi.lmax / MaximumMetricEdge, MinimumMeanRatio / lo.qmin,
                    MinimumMeanRatio / hi.qmin, MinimumScaledJacobian / lo.jmin, MinimumScaledJacobian / hi.jmin})};
      if (best.root == 3 ||
          std::tie(trial.losses, trial.load, trial.root) < std::tie(best.losses, best.load, best.root))
        best = trial;
    }
    return best;
  }

  void Vote(const std::vector<unsigned>& active, std::vector<unsigned>& veto, double tolerance) {
    unsigned next = 0;
    for (unsigned j = 0; j < 3; ++j)
      if (active[side[j]]) next |= Bit(j);
    if (next == mask) return;
    mask = next;
    if (!mask) return;
    choice = Select(mask, tolerance);
    if (choice.root != 3) return;
    // Keep the compatible subset with fewest remaining failures and most shared sides.
    unsigned keep = 0;
    auto best = std::make_tuple(prism[0].before.any + prism[1].before.any, 3u, 0u);
    for (unsigned sub = (mask - 1) & mask; sub; sub = (sub - 1) & mask) {
      const auto attempt = Select(sub, tolerance);
      if (attempt.root == 3) continue;
      const unsigned missing = 3 - unsigned(bool(sub & 1)) - unsigned(bool(sub & 2)) - unsigned(bool(sub & 4));
      const auto score = std::make_tuple(attempt.losses, missing, sub);
      if (score < best) {
        best = score;
        keep = sub;
      }
    }
    for (unsigned j = 0; j < 3; ++j)
      if ((mask & ~keep) & Bit(j)) veto[side[j]] = 1;
  }
};

FaceKey Opposite(const OwnedCell& row, unsigned j) {
  const auto& v = row.cell.v;
  return MakeFaceKey(v[(j + 1) % 4].id, v[(j + 2) % 4].id, v[(j + 3) % 4].id);
}

void Replace(const Pair& pair, unsigned level, const std::vector<Id>& mids, IdSequence& ids, Owned& layers,
             BLProtectionState& protection, BLRowChanges& changes) {
  if (pair.choice.root == 3) throw std::logic_error("Unresolved BL side vote.");
  for (unsigned upper = 0; upper < 2; ++upper) {
    const auto& half = pair.prism[upper];
    std::unordered_map<FaceKey, FacetBinding, FaceKeyHash> bindings;
    for (auto id : half.old) {
      const auto& row = layers.at(id);
      for (unsigned j = 0; j < 4; ++j)
        if (row.physical[j].present && !bindings.emplace(Opposite(row, j), row.physical[j]).second)
          throw std::logic_error("Duplicate physical face in BL prism.");
    }
    const auto layer = uint8_t(level + upper);
    half.Fan(pair.choice.root, pair.mask, upper, [&](Corners tet) {
      OwnedCell row;
      row.cell.id = ids.Take();
      row.sensor_present = true;
      for (unsigned j = 0; j < 4; ++j) {
        const auto slot = tet[j];
        row.cell.v[j] = half.v[slot].node;
        if (slot >= 6) row.cell.v[j].id = mids[pair.side[slot - 6]];
        row.sensor[j] = half.v[slot].sensor;
      }
      for (unsigned j = 0; j < 4 && !bindings.empty(); ++j) {
        const auto face = bindings.find(Opposite(row, j));
        if (face != bindings.end()) {
          row.physical[j] = face->second;
          bindings.erase(face);
        }
      }
      const auto id = row.cell.id;
      if (!layers.emplace(id, std::move(row)).second || !protection.cell_layer.emplace(id, layer).second)
        throw std::logic_error("Duplicate recombined BL cell.");
      BLRowChanges::Replacement replacement{id, half.panel, layer, {}, {}};
      for (unsigned j = 0; j < 4; ++j) {
        const auto slot = tet[j];
        replacement.corners[j] = uint8_t(slot < 6 ? slot % 3 : slot);
        replacement.metric[j] = half.v[slot].metric;
      }
      changes.replacements.push_back(replacement);
      ++changes.inserted;
    });
    if (!bindings.empty()) throw std::logic_error("Lost a physical face in BL recombination.");
    for (auto id : half.old) {
      if (!layers.erase(id) || !protection.cell_layer.erase(id)) throw std::logic_error("Lost BL prism owner.");
      ++changes.removed;
    }
    changes.after -= half.before.any;
  }
  changes.after += pair.choice.losses;
}

using Sides = std::array<unsigned, 3>;
size_t NumberSides(const WallSurfaceMesh& wall, std::vector<Sides>& edges) {
  std::unordered_map<uint64_t, unsigned> index;
  std::vector<unsigned> orientation;
  edges.resize(wall.triangles.size());
  for (size_t f = 0; f < edges.size(); ++f) {
    const auto& t = wall.triangles[f];
    for (unsigned j = 0; j < 3; ++j) {
      const auto a = t[j], b = t[Next(j)];
      const auto key = (uint64_t(std::min(a, b)) << 32) | std::max(a, b);
      const auto it = index.emplace(key, index.size());
      if (it.second) orientation.push_back(0);
      const auto i = it.first->second;
      edges[f][j] = i;
      const unsigned dir = a < b ? 1u : 2u;
      if (a == b || (orientation[i] & dir)) throw std::logic_error("Nonmanifold oriented BL edge.");
      orientation[i] |= dir;
    }
  }
  return index.size();
}

// Walk each triangle's consecutive advances in the two rows. Pinched prisms,
// odd last rows and H9 caps are measured as emitted and keep their connectivity.
void Collect(const WallSurfaceMesh& wall, const BLWallFrame& frame, const std::vector<BLWallSpec>& specs,
             const BLExtrusionResult& extrusion, const Owned& layers, unsigned level, size_t& pos,
             const std::vector<Sides>& edges, std::vector<unsigned>& votes, std::vector<Pair>& pairs,
             BLRowChanges& changes) {
  const auto& cells = extrusion.local_rows;
  size_t first = pos;
  while (pos < cells.size() && cells[pos].level == level) ++pos;
  size_t second = pos;
  const auto split = pos;
  while (pos < cells.size() && cells[pos].level == level + 1) ++pos;
  pairs.reserve((pos - split) / 3);
  const auto group = [&](size_t& start, size_t end, uint32_t face) {
    const auto begin = start;
    while (start < end && cells[start].panel == face) ++start;
    return start - begin;
  };
  while (first < split || second < pos) {
    const auto f =
        std::min(first < split ? cells[first].panel : UINT32_MAX, second < pos ? cells[second].panel : UINT32_MAX);
    const auto lo = first, hi = second;
    const auto n = group(first, split, f), m = group(second, pos, f);
    if (n != 3 || m != 3) {
      for (unsigned upper = 0; upper < 2; ++upper) {
        const auto begin = upper ? hi : lo, end = upper ? second : first;
        if (begin == end) continue;
        RowMetric field(wall, frame, specs, extrusion, cells[begin]);
        Quality check;
        for (auto i = begin; i < end; ++i) {
          auto measured = layers.at(cells[i].id);
          for (unsigned j = 0; j < 4; ++j)
            measured.sensor[j] = field.At(Column(cells[i].corners, j), measured.sensor[j]);
          check.Count(measured);
        }
        changes.before += check.any;
        changes.after += check.any;
      }
      continue;
    }
    auto& pair = pairs.emplace_back();
    pair.side = edges.at(f);
    unsigned need = 0;
    for (unsigned upper = 0; upper < 2; ++upper) {
      const auto* source = &cells[upper ? hi : lo];
      const RowMetric field(wall, frame, specs, extrusion, *source);
      auto& prism = pair.prism[upper];
      prism.Read(source, field, layers, upper);
      need |= prism.LongSides(upper);
      changes.before += prism.before.any;
      changes.after += prism.before.any;
    }
    const auto& t = wall.triangles[f];
    if (level == 1) pair.height = (frame.h0_loc[t[0]] + frame.h0_loc[t[1]] + frame.h0_loc[t[2]]) / 3.;
    for (unsigned j = 0; j < 3; ++j) {
      if (pair.prism[0].v[3 + j].node.id != pair.prism[1].v[3 + j].node.id)
        throw std::logic_error("Mismatched middle section of BL prisms.");
      // Two complete incident pairs and at least one request are required.
      votes[pair.side[j]] += 1 + 4 * unsigned(bool(need & Bit(j)));
    }
  }
}
}  // namespace rows
}  // namespace

BLRowChanges RecombineBLRows(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                             const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion, double tolerance,
                             Id last_point, IdSequence& ids, Owned& layers, BLProtectionState& protection) {
  BLRowChanges changes;
  IdSequence points(last_point);
  std::vector<rows::Sides> edges;
  std::vector<unsigned> votes, active, veto;
  std::vector<Id> mids;
  size_t pos = 0;
  rows::Local(world, [&]() {
    const auto size = rows::NumberSides(wall, edges);
    votes.resize(size);
    active.resize(size);
    veto.resize(size);
    mids.resize(size);
    if (layers.size() != protection.cell_layer.size() || layers.size() < extrusion.local_rows.size() + extrusion.strips.size())
      throw std::logic_error("Missing BL cells.");
    changes.unmeasured = layers.size() - extrusion.local_rows.size() - extrusion.strips.size();
    for (const auto& strip : extrusion.strips) {
      const auto& source = strip.cell;
      const rows::RowMetric field(wall, frame, specs, extrusion, source, &strip.normal);
      auto measured = layers.at(source.id);
      for (unsigned j = 0; j < 4; ++j)
        measured.sensor[j] = field.At(rows::Column(source.corners, j), measured.sensor[j]);
      rows::Quality check;
      check.Count(measured);
      changes.before += check.any;
      changes.after += check.any;
    }
  });
  for (unsigned k = 1; k <= extrusion.layers_built; k += 2) {
    std::vector<rows::Pair> pairs;
    rows::Local(world, [&]() {
      std::fill(votes.begin(), votes.end(), 0);
      rows::Collect(wall, frame, specs, extrusion, layers, k, pos, edges, votes, pairs, changes);
    });
    CPassiveComm::Allreduce(votes.data(), active.data(), votes.size(), CPassiveComm::Op::SUM, world.comm);
    for (auto& vote : active) vote = (vote == 6 || vote == 10);
    // An opened crease bounds an angular strip. Its two sides no longer
    // refer to the same edge and must not share a prism bisector.
    if (!extrusion.released.empty()) {
      const auto split = [&](uint32_t v) { return extrusion.released[v] && extrusion.released[v] <= k + 1; };
      for (const auto& edge : frame.ridges) {
        if (!split(edge[0]) && !split(edge[1])) continue;
        const auto f = edge[2];
        for (unsigned j = 0; j < 3; ++j)
          if (wall.triangles[f][j] == edge[0]) active[edges[f][j]] = 0;
      }
    }
    if (std::none_of(active.begin(), active.end(), [](unsigned mark) { return mark != 0; })) continue;
    // Vetoes only erase marks. With an identical active set, every rank stops on the same sweep.
    for (;;) {
      rows::Local(world, [&]() {
        std::fill(votes.begin(), votes.end(), 0);
        for (auto& pair : pairs) pair.Vote(active, votes, tolerance);
      });
      CPassiveComm::Allreduce(votes.data(), veto.data(), votes.size(), CPassiveComm::Op::MAX, world.comm);
      bool done = true;
      for (size_t i = 0; i < active.size(); ++i)
        if (veto[i]) {
          active[i] = 0;
          done = false;
        }
      if (done) break;
    }
    rows::Local(world, [&]() {
      for (size_t i = 0; i < active.size(); ++i)
        if (active[i]) {
          mids[i] = points.Take();
          ++changes.points;
        }
      for (const auto& pair : pairs)
        if (pair.mask) rows::Replace(pair, k, mids, ids, layers, protection, changes);
    });
  }
  rows::Local(world, [&]() {
    if (pos != extrusion.local_rows.size()) throw std::logic_error("Unprocessed BL levels.");
  });
  for (auto p : {&changes.inserted, &changes.removed, &changes.before, &changes.after, &changes.unmeasured})
    *p = world.reduce(*p, CPassiveComm::Op::SUM);
  return changes;
}
