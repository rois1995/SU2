/*!
 * \file CNativeLocalBLQuality.inc
 * \brief Joint tangential improvement of anisotropic layers, their interface and the exterior.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace rows {
// Each incident has its own prescribed four tensors, including on shared edges.
namespace equilibrium {
using Vector = Eigen::Vector3d;
using Matrix = Eigen::Matrix3d;
using SU2Native3D::Tetrahedron;

struct Direction {
  Vector gradient = Vector::Zero();
  Matrix hessian = Matrix::Zero();

  void Add(double residual, const Vector& derivative) {
    gradient += residual * derivative;
    hessian.noalias() += derivative * derivative.transpose();
  }

  void Accumulate(const OwnedCell& row, unsigned pivot, double q, double j, double length) {
    const auto& v = row.cell.v;
    if (q > 0. || j > 0.) {
      Tetrahedron tet;
      Matrix m = Matrix::Zero();
      for (unsigned i = 0; i < 4; ++i) {
        tet[i] = v[i].p;
        m += .25 * front::MatrixOf(row.sensor[i]);
      }
      const Tensor mean{m(0, 0), m(0, 1), m(0, 2), m(1, 1), m(1, 2), m(2, 2)};
      const auto shape = SU2Native3D::LinearizeMetricShape(tet, mean);
      for (unsigned i = 0; i < 2; ++i) {
        const double gap = i ? j : q;
        if (gap <= 0.) continue;
        const double scale = 1. - shape.residual[i];
        if (scale > 0.) Add(gap, Eigen::Map<const Vector>(shape.derivative[i][pivot].data()) / scale);
      }
    }
    if (length <= 0.) return;
    double longest = 0.;
    unsigned a = 0, b = 0;
    for (unsigned i = 1; i < 4; ++i)
      for (unsigned k = 0; k < i; ++k) {
        const double size = NodalEdgeLength(row, i, k);
        if (size > longest) {
          longest = size;
          a = i;
          b = k;
        }
      }
    if (pivot != a && pivot != b) return;
    const auto dx = Sub(v[a].p, v[b].p);
    const Eigen::Map<const Vector> e(dx.data());
    const Vector u = front::MatrixOf(row.sensor[a]) * e, w = front::MatrixOf(row.sensor[b]) * e;
    const double s = std::sqrt(e.dot(u)), t = std::sqrt(e.dot(w));
    if (!(s > 0. && t > 0.)) return;
    // L = 2/3 (s+t-st/(s+t)). Differentiate the same varying-endpoint length as the gate.
    const double h = (s + t) * (s + t);
    Add(length, ((a == pivot ? 2. : -2.) / (3. * longest)) * ((1. - t * t / h) * u / s + (1. - s * s / h) * w / t));
  }
};

struct Score {
  Quality strict;
  double cost = 0.;
  unsigned severe = 0, over4 = 0;

  void Count(const OwnedCell& row, unsigned pivot, Direction* direction) {
    Quality one;
    one.Count(row);
    if (!one.any) return;
    if (!(one.qmin > 0. && one.jmin > 0. && std::isfinite(one.lmax)))
      throw std::runtime_error("Undefined BL quality in a positive cell.");
    strict.q += one.q;
    strict.jac += one.jac;
    strict.shape += one.shape;
    strict.large += one.large;
    strict.any += one.any;
    strict.qmin = std::min(strict.qmin, one.qmin);
    strict.jmin = std::min(strict.jmin, one.jmin);
    strict.lmax = std::max(strict.lmax, one.lmax);
    severe += one.qmin < .25 * MinimumMeanRatio || one.jmin < .25 * MinimumScaledJacobian;
    over4 += one.lmax > 4.;
    const double q = std::log(MinimumMeanRatio / one.qmin);
    const double j = std::log(MinimumScaledJacobian / one.jmin);
    const double l = std::log(one.lmax / MaximumMetricEdge);
    cost += .5 * (q * q + j * j + l * l);
    if (direction) direction->Accumulate(row, pivot, q, j, l);
  }

  bool Preserves(const Score& old) const {
    return strict.Preserves(old.strict) && severe <= old.severe && over4 <= old.over4;
  }
};

struct Incident {
  SU2Native3D::Cell cell;
  std::array<Tensor, 4> sensor;
  Vec3 normal;
  double trust, clearance;
  uint32_t slot;
  uint8_t pivot, group;
  template <class Stream>
  void Fields(Stream& s) {
    s(cell, sensor, normal, trust, clearance, slot, pivot, group);
  }
};

struct Slot {
  Point current{};
  uint32_t color = 0;
  bool moved = false;
};

struct Stars {
  std::unordered_set<Id> needed;
  std::unordered_map<Id, uint32_t> index;
  std::vector<std::vector<Incident>> send;
  std::vector<Slot> slots;
  std::vector<Incident> incident;
  std::vector<size_t> first;
  double outer_floor = 0.;

  void Prepare(World& world, double floor) {
    outer_floor = floor;
    std::vector<Id> local(needed.begin(), needed.end());
    auto all = CPassiveComm::Allgatherv(local, nullptr, world.comm);
    std::unordered_set<Id>().swap(needed);
    Local(world, [&] {
      std::sort(all.begin(), all.end());
      all.erase(std::unique(all.begin(), all.end()), all.end());
      if (all.size() >= UINT32_MAX) throw std::length_error("BL motion support too large");
      index.reserve(all.size());
      for (auto id : all) index.emplace(id, index.size());
      slots.resize(all.size());
      send.resize(world.size);
    });
  }

  void Route(const OwnedCell& row, uint8_t group, double step, const std::array<Vec3, 4>& axes, unsigned fixed) {
    const auto& nodes = row.cell.v;
    Tetrahedron p;
    for (unsigned i = 0; i < 4; ++i) p[i] = nodes[i].p;
    const auto ratio = TetHeightRatio(p[0], p[1], p[2], p[3]);
    const double floor = group < 4 ? front::LayerFloor(p, step, outer_floor) : std::min(outer_floor, ratio);
    for (uint8_t i = 0; i < 4; ++i) {
      auto pos = index.find(nodes[i].id);
      if (pos == index.end()) continue;
      const auto slot = pos->second;
      double trust = step;
      for (unsigned j = 0; j < 4; ++j) {
        if (i == j) continue;
        if (row.physical[j].present) fixed |= Bit(i);
        trust = std::min(trust, Norm(Sub(p[i], p[j])));
      }
      send[slot % send.size()].push_back(
          {row.cell, row.sensor, axes[i], fixed & Bit(i) ? 0. : trust, floor, slot, i, group});
    }
  }

  // Orient the conflict graph by global ID. No two vertices of a color share a tetrahedron.
  using Edge = std::array<uint32_t, 2>;
  unsigned Color(World& world) {
    incident = world.exchange_bounded(send);
    std::vector<std::vector<Incident>>().swap(send);
    std::vector<Edge> local;
    Local(world, [&] {
      std::sort(incident.begin(), incident.end(), [](const Incident& a, const Incident& b) {
        return std::tie(a.slot, a.cell.id) < std::tie(b.slot, b.cell.id);
      });
      for (size_t i = 0; i < incident.size(); ++i) {
        const auto& t = incident[i];
        if (!i || incident[i - 1].slot != t.slot)
          first.push_back(i);
        else if (incident[i - 1].cell.id == t.cell.id)
          throw std::logic_error("Duplicate BL star cell");
        for (const auto& v : t.cell.v) {
          const auto it = index.find(v.id);
          if (it != index.end() && it->second < t.slot) local.push_back({t.slot, it->second});
        }
      }
      first.push_back(incident.size());
      std::sort(local.begin(), local.end());
      local.erase(std::unique(local.begin(), local.end()), local.end());
    });
    if (world.reduce<uint64_t>(first.size() - 1, CPassiveComm::Op::SUM) != slots.size())
      throw std::logic_error("Incomplete BL star routing");
    auto edges = CPassiveComm::Allgatherv(local, nullptr, world.comm);
    unsigned colors = 0;
    Local(world, [&] {
      std::sort(edges.begin(), edges.end());
      std::vector<uint32_t> forbidden;
      size_t edge = 0;
      for (uint32_t i = 0; i < slots.size(); ++i) {
        while (edge < edges.size() && edges[edge][0] == i) {
          const auto j = edges[edge++][1];
          forbidden.at(slots[j].color) = i;
        }
        auto& c = slots[i].color;
        while (c < forbidden.size() && forbidden[c] == i) ++c;
        if (c == forbidden.size()) forbidden.push_back(UINT32_MAX);
      }
      if (edge != edges.size()) throw std::logic_error("Invalid BL motion coloring");
      colors = forbidden.size();
    });
    return colors;
  }

  Point Current(const Node& node) const {
    auto hit = index.find(node.id);
    if (hit == index.end()) return node.p;
    const auto& s = slots[hit->second];
    return s.moved ? s.current : node.p;
  }

  using Costs = std::array<Score, 6>;
  bool Evaluate(size_t star, Point x, Costs& scores, Direction* direction = nullptr) const {
    for (size_t i = first[star]; i < first[star + 1]; ++i) {
      const auto& t = incident[i];
      OwnedCell row;
      row.cell = t.cell;
      row.sensor_present = true;
      row.sensor = t.sensor;
      auto& v = row.cell.v;
      for (unsigned j = 0; j < 4; ++j) {
        if (j == t.pivot) {
          v[j].p = x;
          continue;
        }
        v[j].p = Current(v[j]);
        const auto chord = Sub(t.cell.v[t.pivot].p, t.cell.v[j].p);
        if (Dot(Sub(x, v[j].p), chord) < .5 * Dot(chord, chord)) return false;
      }
      if (!IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p) ||
          TetHeightRatio(v[0].p, v[1].p, v[2].p, v[3].p) < t.clearance)
        return false;
      scores[t.group].Count(row, t.pivot, direction);
    }
    return true;
  }

  bool Move(size_t star, Node& output) const {
    const auto& base = incident[first[star]];
    const auto& seed = base.cell.v[base.pivot];
    double scale = base.trust;
    Vec3 axis{};
    for (size_t i = first[star]; i < first[star + 1]; ++i) {
      const auto& t = incident[i];
      const auto& v = t.cell.v[t.pivot];
      if (v.id != seed.id || Sub(v.p, seed.p) != Vec3{}) throw std::logic_error("Conflicting BL star coordinates");
      scale = std::min(scale, t.trust);
      if (t.group >= 4) continue;
      if (t.normal == Vec3{} || (axis != Vec3{} && axis != t.normal)) return false;
      axis = t.normal;
    }
    if (!(scale > 0.)) return false;
    Costs old;
    Direction dir;
    const auto x = Current(seed);
    if (!Evaluate(star, x, old, &dir)) throw std::logic_error("Inconsistent BL displacement constraints");
    if (dir.gradient.squaredNorm() == 0.) return false;
    Matrix basis = Matrix::Identity();
    const Eigen::Map<const Vector> n(axis.data());
    if (n.squaredNorm() > 0.) basis.noalias() -= n * n.transpose() / n.squaredNorm();
    Matrix system = basis * dir.hessian * basis;
    system.diagonal().array() += 1. / (scale * scale);
    const Eigen::LLT<Matrix> factor(system);
    if (factor.info() != Eigen::Success) return false;
    Vector delta = -basis * factor.solve(basis * dir.gradient);
    if (!delta.allFinite()) return false;
    if (delta.norm() > scale) delta *= scale / delta.norm();
    const double slope = dir.gradient.dot(delta);
    if (!(slope < 0.)) return false;
    const Vec3 step{delta[0], delta[1], delta[2]};
    for (double alpha = 1.; alpha > std::numeric_limits<double>::epsilon(); alpha *= .5) {
      const auto trial = Add(x, Scale(step, alpha));
      if (Sub(trial, x) == Vec3{}) break;
      const auto motion = Sub(trial, seed.p);
      if (Norm(motion) > scale) continue;
      if (std::abs(Dot(motion, axis)) >
          64. * std::numeric_limits<double>::epsilon() * (Norm(Sub(seed.p, Point{})) + scale))
        continue;
      Costs next;
      if (!Evaluate(star, trial, next)) continue;
      double diff = 0.;
      bool accepted = true;
      for (size_t i = 0; i < old.size(); ++i) {
        accepted &= next[i].Preserves(old[i]);
        diff += next[i].cost - old[i].cost;
      }
      if (accepted && diff < 0. && diff <= 1.e-4 * alpha * slope) {
        output = {seed.id, trial};
        return true;
      }
    }
    return false;
  }

  uint64_t Solve(World& world, bool timings) {
    const auto colors = Color(world);
    std::vector<std::vector<size_t>> bucket(colors);
    for (size_t j = 0; j + 1 < first.size(); ++j) bucket[slots[incident[first[j]].slot].color].push_back(j);
    const double start = timings ? world.seconds() : 0.;
    for (unsigned sweep = 0; sweep < 4; ++sweep) {
      size_t count = 0;
      for (unsigned i = 0; i < colors; ++i) {
        const auto color = sweep % 2 ? colors - 1 - i : i;
        std::vector<Node> local;
        Local(world, [&] {
          for (size_t j : bucket[color]) {
            Node update;
            if (Move(j, update)) local.push_back(update);
          }
        });
        const auto updates = CPassiveComm::Allgatherv(local, nullptr, world.comm);
        count += updates.size();
        for (const auto& v : updates) {
          auto& s = slots.at(index.at(v.id));
          if (s.color != color) throw std::logic_error("Unexpected BL motion color");
          s.current = v.p;
          s.moved = true;
        }
      }
      if (timings && !world.rank)
        std::cout << "NATIVE3D_BL_SWEEP index=" << sweep << " candidates=" << slots.size() << " colors=" << colors
                  << " moved=" << count << " elapsed=" << world.seconds() - start << std::endl;
      if (!count) break;
    }
    double residual = 0., ratio = 0.;
    Local(world, [&] {
      for (size_t j = 0; j + 1 < first.size(); ++j) {
        const auto& t = incident[first[j]];
        const auto& v = t.cell.v[t.pivot];
        const auto now = Current(v);
        if (Sub(now, v.p) == Vec3{}) continue;
        Costs costs;
        if (!Evaluate(j, now, costs)) throw std::logic_error("Invalid final BL star");
        for (size_t i = first[j]; i < first[j + 1]; ++i) {
          const auto& r = incident[i];
          if (!r.trust) throw std::logic_error("BL motion reached a fixed point");
          if (!timings) continue;
          residual = std::max(residual, std::abs(Dot(Sub(now, v.p), r.normal)));
          ratio = std::max(ratio, Norm(Sub(now, v.p)) / r.trust);
        }
      }
    });
    if (timings)
      std::cout << "NATIVE3D_BL_RELAX rank=" << world.rank << " cells=" << incident.size()
                << " stars=" << first.size() - 1 << " residual=" << residual << " ratio=" << ratio << std::endl;
    std::vector<Incident>().swap(incident);
    return std::count_if(slots.begin(), slots.end(), [](const Slot& s) { return s.moved; });
  }

  void Install(Owned& mesh) const {
    for (auto& entry : mesh) {
      auto& row = entry.second;
      bool changed = false;
      for (auto& v : row.cell.v) {
        const auto p = Current(v);
        changed |= Sub(p, v.p) != Vec3{};
        v.p = p;
      }
      if (changed) ++row.version;
    }
  }
};
}  // namespace equilibrium

// Use the same row metric for the initial census, the distributed move and the final check.
// Only the recombined tetrahedra need saved tensors. The others reuse the growth record.
struct Survey {
  const WallSurfaceMesh& wall;
  const BLWallFrame& frame;
  const std::vector<BLWallSpec>& specs;
  const BLExtrusionResult& extrusion;
  const BLRowChanges& changes;
  const BLProtectionState& protection;
  const Owned& mesh;

  template <class Visitor>
  void Visit(Visitor visit) const {
    size_t layers = 0;
    const auto layer = [&](const OwnedCell& row, const BLRowCell& source, const Corners& corner, const RowMetric& field,
                           bool strip, unsigned middle, const Quality* cap) {
      if (protection.cell_layer.at(row.cell.id) != source.level) throw std::logic_error("Incorrect BL layer mark.");
      ++layers;
      std::array<double, 4> step;
      for (unsigned j = 0; j < 4; ++j) {
        const auto c = corner[j];
        const auto& h = field.step;
        if (c < 3)
          step[j] = h[c];
        else if (c == 3)
          step[j] = (h[0] + h[1] + h[2]) / 3.;
        else
          step[j] = .5 * (h[c % 3] + h[Next(c % 3)]);
      }
      visit(row, source.level, source.panel, corner, field.axis, step, middle, strip, cap);
    };
    const auto retained = [&](const BLRowCell& source, const Vec3* strip) {
      const auto it = mesh.find(source.id);
      if (it == mesh.end()) {
        if (strip) throw std::logic_error("Missing BL strip.");
        return;
      }
      const RowMetric field(wall, frame, specs, extrusion, source, strip);
      auto row = it->second;
      Corners corner;
      for (unsigned j = 0; j < 4; ++j) {
        corner[j] = Column(source.corners, j);
        row.sensor[j] = field.At(corner[j], row.sensor[j]);
      }
      layer(row, source, corner, field, strip != nullptr, 0, nullptr);
    };
    for (const auto& source : extrusion.local_rows) retained(source, nullptr);
    for (const auto& strip : extrusion.strips) retained(strip.cell, &strip.normal);
    for (const auto& added : changes.replacements) {
      auto row = mesh.at(added.id);
      row.sensor = added.metric;
      const BLRowCell source{added.id, added.panel, added.level, 0};
      const RowMetric field(wall, frame, specs, extrusion, source);
      Corners corner;
      std::copy(added.corners.begin(), added.corners.end(), corner.begin());
      layer(row, source, corner, field, false, (added.level - 1u) / 2 * 2 + 1, nullptr);
    }
    // A pinched cell can protect multiple physical faces. Count it once at the worst
    // of their first-row measurements. All four vertices remain fixed.
    for (const auto& cap : extrusion.caps) {
      if (cap.second.empty()) throw std::logic_error("Missing BL cap face.");
      Quality worst;
      for (const auto panel : cap.second) {
        const BLRowCell source{cap.first, panel, 1, 0};
        auto row = mesh.at(cap.first);
        const RowMetric field(wall, frame, specs, extrusion, source);
        Corners corner;
        const auto& t = wall.triangles.at(panel);
        unsigned matched = 0;
        for (unsigned j = 0; j < 4; ++j) {
          unsigned c = 0;
          while (c < 3 && wall.vertex_ids.at(t[c]) != row.cell.v[j].id) ++c;
          matched += c < 3;
          corner[j] = c;
          row.sensor[j] = field.At(c, row.sensor[j]);
        }
        if (matched != 3) throw std::logic_error("Incorrect wall face in BL cap.");
        worst.Count(row);
        if (panel == cap.second.back()) {
          layer(row, source, corner, field, false, 0, &worst);
        }
      }
    }
    if (layers != protection.cell_layer.size()) throw std::logic_error("Incomplete BL cell census.");
    for (const auto& entry : mesh)
      if (!protection.IsProtectedCell(entry.first))
        visit(entry.second, 0, UINT32_MAX, Corners{}, Vec3{}, std::array<double, 4>{}, 0, false, nullptr);
  }

  BLQualityReport Measure(World& world, equilibrium::Stars* seed) const {
    BLQualityReport result;
    Local(world, [&] {
      Visit([&](const OwnedCell& row, uint8_t level, uint32_t, const Corners&, const Vec3&,
                const std::array<double, 4>&, unsigned, bool, const Quality* cap) {
        if (!row.sensor_present) throw std::logic_error("Missing sensor in BL quality pass.");
        ++result.cells;
        result.layers += level != 0;
        Quality q;
        if (cap)
          q = *cap;
        else
          q.Count(row);
        if (!q.any) return;
        ++result.rejected;
        result.layer_rejected += level != 0;
        result.shape += q.shape != 0;
        result.large += q.large != 0;
        result.severe += q.qmin < .25 * MinimumMeanRatio || q.jmin < .25 * MinimumScaledJacobian;
        result.over4 += q.lmax > 4.;
        if (seed)
          for (const auto& v : row.cell.v) seed->needed.insert(v.id);
      });
      if (result.cells != mesh.size()) throw std::logic_error("Incomplete BL quality pass.");
    });
    for (auto count : {&result.cells, &result.layers, &result.layer_rejected, &result.shape, &result.large,
                       &result.rejected, &result.severe, &result.over4})
      *count = world.reduce(*count, CPassiveComm::Op::SUM);
    return result;
  }

  void Route(equilibrium::Stars& stars) const {
    Visit([&](const OwnedCell& row, uint8_t k, uint32_t panel, const Corners& corner, const Vec3&,
              const std::array<double, 4>& step, unsigned, bool strip, const Quality*) {
      const auto& nodes = row.cell.v;
      if (std::none_of(nodes.begin(), nodes.end(), [&](const Node& v) { return stars.index.count(v.id); })) return;
      unsigned fixed = k == 1 ? 15 : 0;
      bool terminal = false, partial = false;
      std::array<Vec3, 4> axes{};
      for (unsigned j = 0; j < 4; ++j) {
        const auto id = nodes[j].id;
        terminal |= extrusion.outer_skin.id_to_index.count(id) != 0;
        if (!k) continue;
        const auto& t = wall.triangles.at(panel);
        const auto col = corner[j];
        if (col == 3) {
          fixed |= Bit(j);
          continue;
        }
        const uint32_t v = t.at(col % 3);
        partial |= extrusion.vertex_layers.at(v) < k;
        if (col >= 6) {
          const auto w = t.at(Next(col % 3));
          if (!extrusion.released.empty() && (extrusion.released[v] || extrusion.released[w])) fixed |= Bit(j);
          axes[j] = Normalize(Add(frame.growth_dir.at(v), frame.growth_dir.at(w)));
        } else {
          const auto ray = extrusion.fan_axis.find(id);
          axes[j] = ray == extrusion.fan_axis.end() ? frame.growth_dir.at(v) : ray->second;
        }
      }
      const auto group = !k ? (terminal ? 4 : 5) : strip ? 1 : partial ? 2 : terminal ? 3 : 0;
      stars.Route(row, group, k ? *std::min_element(step.begin(), step.end()) : std::numeric_limits<double>::infinity(),
                  axes, fixed);
    });
  }
};
}  // namespace rows
}  // namespace

BLQualityReport ImproveBLQuality(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                 const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion,
                                 const BLRowChanges& changes, const BLProtectionState& protection, Owned& mesh,
                                 double clearance, bool timings) {
  const rows::Survey survey{wall, frame, specs, extrusion, changes, protection, mesh};
  rows::equilibrium::Stars stars;
  const auto initial = survey.Measure(world, &stars);
  if (timings && !world.rank)
    std::cout << "NATIVE3D_BL_BOUND cells=" << initial.cells << " layers=" << initial.layers
              << " rejected=" << initial.rejected << " layer_rejected=" << initial.layer_rejected
              << " shape=" << initial.shape << " large=" << initial.large << " severe=" << initial.severe
              << " over4=" << initial.over4 << std::endl;
  if (!initial.rejected) return initial;
  stars.Prepare(world, clearance);
  rows::Local(world, [&] { survey.Route(stars); });
  const auto moved = stars.Solve(world, timings);
  stars.Install(mesh);
  auto final = survey.Measure(world, nullptr);
  if (final.cells != initial.cells || final.layers != initial.layers || final.rejected > initial.rejected ||
      final.layer_rejected > initial.layer_rejected ||
      final.rejected - final.layer_rejected > initial.rejected - initial.layer_rejected ||
      final.shape > initial.shape || final.large > initial.large || final.severe > initial.severe ||
      final.over4 > initial.over4)
    throw std::logic_error("Inconsistent BL quality after distributed motion.");
  final.moved = moved;
  return final;
}
