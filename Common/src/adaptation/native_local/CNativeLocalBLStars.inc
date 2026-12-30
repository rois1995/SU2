/*!
 * \file CNativeLocalBLStars.inc
 * \brief Joint feasibility of front, connecting cells and the adjacent volume.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace front {

struct Incident {
  Cell cell;
  double ratio;
  uint8_t fixed;
  bool layer;
};

struct Variable {
  Id id;
  Point start;
  Vec3 axis;
  double scale;
  Vec3 Project(const Vec3& u) const { return Scale(Sub(u, Scale(axis, Dot(u, axis))), scale); }
};

// A layer can be thinner than the outer clearance. Scale by its normal
// increment and preserve the original allowance on already narrow cells.
double LayerFloor(const std::array<Point, 4>& p, double step, double floor) {
  double span = 0.;
  for (size_t j = 1; j < p.size(); ++j)
    for (size_t k = 0; k < j; ++k) span = std::max(span, Norm(Sub(p[j], p[k])));
  if (!(span > 0.)) return 0.;
  const double ratio = floor * std::min(1., step / span);
  const auto a = p[0], b = p[1], c = p[2], d = p[3];
  if (Dot(Sub(b, a), Cross(Sub(c, a), Sub(d, a))) > 0.) return std::min(ratio, .5 * TetHeightRatio(a, b, c, d));
  return ratio;
}

struct Bound {
  std::array<size_t, 4> site;
  double ratio, margin = 0., norm = 0.;
  unsigned count = 4;
  Vec3 direction{};

  MotionConstraint Evaluate(const std::vector<Point>& points) const {
    if (count == 4) return OuterClearance({points[site[0]], points[site[1]], points[site[2]], points[site[3]]}, ratio);
    const auto a = points[site[0]], b = points[site[1]];
    MotionConstraint c{};
    c.value = Dot(Sub(b, a), direction) - ratio;
    c.gradient[0] = Scale(direction, -1.);
    c.gradient[1] = direction;
    c.roundoff = 32. * std::numeric_limits<double>::epsilon() * (Norm(Sub(a, Point{})) + Norm(Sub(b, Point{})));
    return c;
  }

  void LayerClearance(const std::vector<Point>& points, const std::vector<Variable>& variables, double floor) {
    double step = std::numeric_limits<double>::infinity();
    std::array<Point, 4> p;
    for (unsigned j = 0; j < 4; ++j) {
      p[j] = points[site[j]];
      const auto length = variables[site[j]].scale;
      if (length > 0.) step = std::min(step, length);
    }
    if (std::isfinite(step)) ratio = LayerFloor(p, step, floor);
  }

  // Retain positive separation along the original chord of the sector.
  static Bound Chord(size_t u, size_t v, const std::vector<Point>& points) {
    const auto dx = Sub(points[v], points[u]);
    const double length = Norm(dx);
    if (!(length > 0.)) throw std::logic_error("Null BL sector chord");
    return {{u, v}, .5 * length, 0., 0., 2, Scale(dx, 1. / length)};
  }
};

using Field = std::vector<Vec3>;
struct Feasibility {
  std::vector<Variable> variables;
  std::vector<Bound> bounds;

  // Attribute each remaining constraint to the closest opening in its
  // incidence graph. The ordered global cells make equal distances deterministic.
  std::vector<uint32_t> Conflicts(const Sections& phase, const std::vector<Point>& x) const {
    std::vector<uint32_t> nearest(x.size(), UINT32_MAX);
    std::vector<size_t> queue;
    for (size_t i = 0; i < variables.size(); ++i) {
      const auto site = phase.sites.find(variables[i].id);
      if (site == phase.sites.end() || !phase.open[site->second.column]) continue;
      nearest[i] = site->second.column;
      queue.push_back(i);
    }
    std::vector<std::vector<size_t>> star(x.size());
    for (size_t t = 0; t < bounds.size(); ++t)
      for (unsigned j = 0; j < bounds[t].count; ++j) star[bounds[t].site[j]].push_back(t);
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto v = queue[i];
      for (const auto t : star[v])
        for (unsigned j = 0; j < bounds[t].count; ++j) {
          const auto w = bounds[t].site[j];
          if (nearest[w] != UINT32_MAX) continue;
          nearest[w] = nearest[v];
          queue.push_back(w);
        }
    }
    std::set<uint32_t> rejected;
    for (const auto& b : bounds) {
      const auto c = b.Evaluate(x);
      if (!std::isfinite(c.value)) throw std::runtime_error("Non-finite BL interface clearance.");
      if (c.value > 0.) continue;
      for (unsigned j = 0; j < b.count; ++j) {
        const auto v = nearest[b.site[j]];
        if (v == UINT32_MAX) throw std::logic_error("No opening incident to a BL interface conflict.");
        rejected.insert(v);
      }
    }
    return {rejected.begin(), rejected.end()};
  }

  // Minimize the negative parts of the signed clearance constraints. Rescale
  // once at the original position, so a change of scale cannot reduce the cost.
  bool Solve(std::vector<Point>& x) {
    using Matrix = Eigen::SparseMatrix<double>;
    using Vector = Eigen::VectorXd;
    const auto n = variables.size();
    std::vector<std::vector<size_t>> star(n);
    std::vector<size_t> active;
    for (size_t t = 0; t < bounds.size(); ++t) {
      auto& b = bounds[t];
      const auto c = b.Evaluate(x);
      b.margin = c.roundoff;
      double squared = 0.;
      for (unsigned j = 0; j < b.count; ++j) {
        const auto v = b.site[j];
        if (variables[v].scale == 0.) continue;
        star[v].push_back(t);
        const auto g = variables[v].Project(c.gradient[j]);
        squared += Dot(g, g);
      }
      b.norm = std::max(b.margin, std::sqrt(squared));
      if (!(b.norm > 0. && std::isfinite(c.value))) return false;
      if (c.value < b.margin) active.push_back(t);
    }

    // Only sites of active constraints have a nonzero step. The union of
    // their complete stars contains every inequality that can change.
    Field displacement(n);
    auto trial = x;
    std::vector<int> index(n, -1);
    std::vector<uint8_t> marked(bounds.size());
    std::vector<size_t> sites, affected, next;
    for (size_t it = 0; it < PatchOptimizerWork; ++it) {
      std::vector<Eigen::Triplet<double>> coefficients;
      Vector gap(active.size());
      size_t invalid = 0;
      for (size_t i = 0; i < active.size(); ++i) {
        const auto& b = bounds[active[i]];
        const auto c = b.Evaluate(x);
        invalid += c.value <= 0.;
        gap[i] = (b.margin - c.value) / b.norm;
        for (unsigned j = 0; j < b.count; ++j) {
          const auto v = b.site[j];
          if (variables[v].scale == 0.) continue;
          if (index[v] < 0) {
            index[v] = int(3 * sites.size());
            sites.push_back(v);
            for (auto k : star[v])
              if (!marked[k]) {
                affected.push_back(k);
                marked[k] = 1;
              }
          }
          const auto g = variables[v].Project(c.gradient[j]);
          for (int k = 0; k < 3; ++k)
            if (g[k] != 0.) coefficients.emplace_back(i, index[v] + k, g[k] / b.norm);
        }
      }
      if (!invalid) return true;
      if (sites.empty() || !gap.allFinite()) return false;
      // Solve the damped linearized least-squares problem in constraint
      // space. The regularizer tends to zero with the dimensionless gap.
      Matrix jacobian(active.size(), 3 * sites.size());
      jacobian.setFromTriplets(coefficients.begin(), coefficients.end());
      Matrix system = jacobian * jacobian.transpose();
      // Regularize the singular values on the scale of the normalized
      // residual. The Gram matrix contains their squares.
      const double scale = std::min(1., gap.maxCoeff());
      const double damping = std::max(std::numeric_limits<double>::epsilon(), scale * scale);
      for (int i = 0; i < system.rows(); ++i) system.coeffRef(i, i) += damping;
      Eigen::SimplicialLDLT<Matrix> factor(system);
      if (factor.info() != Eigen::Success || !(factor.vectorD().minCoeff() > 0.)) return false;
      const Vector step = jacobian.transpose() * factor.solve(gap);
      const double descent = gap.dot(jacobian * step);
      if (!(descent > 0. && step.allFinite())) return false;

      // Include even a stationary constraint in the next working set.
      for (auto i : active)
        if (!marked[i]) {
          affected.push_back(i);
          marked[i] = 1;
        }
      const auto position = [&](size_t v, double alpha) {
        const auto i = index[v];
        return Add(displacement[v], Scale({step[i], step[i + 1], step[i + 2]}, alpha));
      };
      double alpha = 1.;
      const double initial = gap.squaredNorm();
      for (;;) {
        bool moved = false;
        for (auto v : sites) {
          const auto& var = variables[v];
          trial[v] = Add(var.start, var.Project(position(v, alpha)));
          moved |= trial[v].x != x[v].x || trial[v].y != x[v].y || trial[v].z != x[v].z;
        }
        if (!moved) return false;
        next.clear();
        double cost = 0.;
        for (auto t : affected) {
          const auto& b = bounds[t];
          const auto c = b.Evaluate(trial);
          if (!std::isfinite(c.value)) return false;
          if (c.value >= b.margin) continue;
          next.push_back(t);
          const double deficit = (b.margin - c.value) / b.norm;
          cost += deficit * deficit;
        }
        if (cost < initial && cost <= initial - 2.e-4 * alpha * descent) break;
        alpha *= .5;
      }
      for (auto v : sites) {
        displacement[v] = position(v, alpha);
        x[v] = trial[v];
        index[v] = -1;
      }
      for (auto i : affected) marked[i] = 0;
      sites.clear();
      affected.clear();
      active.swap(next);
      std::sort(active.begin(), active.end());
    }
    return false;
  }
};

template <class Range, class Visit>
void VisitStar(Range& cells, const std::unordered_set<Id>& active, Visit visit) {
  for (auto& item : cells) {
    for (const auto& v : item.second.cell.v)
      if (active.count(v.id)) {
        visit(item.second);
        break;
      }
  }
}

bool Recover(World& world, Sections& phase, const std::unordered_map<Id, double>& reduced, double outer_floor,
             std::vector<uint32_t>& conflicts) {
  auto& skin = phase.result.outer_skin;
  const auto& protection = phase.stitched.protection;
  const auto ratio = [&](Id id) {
    if (protection.IsProtectedCell(id)) return 0.;
    const auto it = reduced.find(id);
    return it == reduced.end() ? outer_floor : it->second;
  };
  const auto valid = [&](const Cell& cell) {
    const auto& v = cell.v;
    const auto a = v[0].p, b = v[1].p, c = v[2].p, d = v[3].p;
    const auto r = ratio(cell.id);
    return IsPositiveTet(a, b, c, d) && (!r || TetHeightRatio(a, b, c, d) >= r);
  };
  std::unordered_set<Id> center, active;
  const auto share = [&](std::unordered_set<Id>& points) {
    if (world.size == 1) return;
    const std::vector<Id> local(points.begin(), points.end());
    for (const auto id : CPassiveComm::Allgatherv(local, nullptr, world.comm)) points.insert(id);
  };
  for (const auto& [id, row] : phase.cells) {
    if (valid(row.cell)) continue;
    for (const auto& v : row.cell.v) center.insert(v.id);
  }
  share(center);
  if (center.empty()) {
    rows::Local(world, [&] { phase.Retain(); });
    return true;
  }
  VisitStar(phase.cells, center, [&](const OwnedCell& row) {
    for (const auto& v : row.cell.v) active.insert(v.id);
  });
  share(active);

  // The actual stars can straddle ranks. Solve the same ordered system once
  // per participant, including constraints imposed by remote physical faces.
  std::vector<Incident> incident;
  VisitStar(phase.cells, active, [&](const OwnedCell& row) {
    const auto id = row.cell.id;
    uint8_t fixed = 0;
    for (unsigned j = 0; j < 4; ++j) {
      const auto v = row.cell.v[j].id;
      if (row.physical[j].present) fixed |= uint8_t(15 ^ (1u << j));
      const auto site = phase.sites.find(v);
      const bool mobile = site != phase.sites.end() && site->second.step > 0.;
      if (!mobile && (protection.IsProtectedCell(id) || skin.id_to_index.count(v) || phase.wall.id_to_index.count(v)))
        fixed |= uint8_t(1u << j);
    }
    incident.push_back({row.cell, ratio(id), fixed, protection.IsProtectedCell(id)});
  });
  if (world.size > 1) incident = CPassiveComm::Allgatherv(incident, nullptr, world.comm);
  std::sort(incident.begin(), incident.end(),
            [](const Incident& a, const Incident& b) { return a.cell.id < b.cell.id; });
  Feasibility solver;
  std::unordered_map<Id, size_t> index;
  std::vector<Point> x;
  for (const auto& item : incident) {
    const auto& v = item.cell.v;
    Bound b{{}, item.ratio};
    for (unsigned j = 0; j < 4; ++j) {
      const Id id = v[j].id;
      const auto inserted = index.emplace(id, x.size());
      const size_t i = inserted.first->second;
      if (inserted.second) {
        const auto site = phase.sites.find(id);
        const bool layer = site != phase.sites.end() && site->second.step > 0.;
        double scale = layer ? site->second.step : std::numeric_limits<double>::max();
        if (!active.count(id)) scale = 0.;
        solver.variables.push_back({id, v[j].p, layer ? site->second.normal : Vec3{}, scale});
        x.push_back(v[j].p);
      }
      if (x[i].x != v[j].p.x || x[i].y != v[j].p.y || x[i].z != v[j].p.z)
        throw std::logic_error("Conflicting coordinates in shared BL star.");
      auto& z = solver.variables[i];
      if (item.fixed & (1u << j)) z.scale = 0.;
      if (Dot(z.axis, z.axis) == 0.)
        for (unsigned k = 0; k < 4; ++k)
          if (j != k) z.scale = std::min(z.scale, Norm(Sub(v[j].p, v[k].p)));
      b.site[j] = i;
    }
    solver.bounds.push_back(b);
  }
  for (size_t t = 0; t < incident.size(); ++t)
    if (incident[t].layer) solver.bounds[t].LayerClearance(x, solver.variables, outer_floor);
  std::vector<Id> chords;
  for (const auto& pair : phase.replacement) {
    const auto& arc = pair.second;
    for (unsigned j = 0; j < arc.intervals; ++j) {
      const auto a = arc.PointId(j);
      const auto first = index.find(a), second = index.find(a + 1);
      const auto mobile = [&](auto it) { return it != index.end() && solver.variables[it->second].scale > 0.; };
      if (mobile(first) || mobile(second)) chords.push_back(a);
    }
  }
  std::sort(chords.begin(), chords.end());
  for (const auto a : chords) solver.bounds.push_back(Bound::Chord(index.at(a), index.at(a + 1), x));
  bool feasible = false;
  rows::Local(world, [&] {
    feasible = solver.Solve(x);
    if (!feasible) conflicts = solver.Conflicts(phase, x);
  });
  const auto votes = world.reduce<unsigned>(feasible, CPassiveComm::Op::SUM);
  if (!votes) return false;
  if (votes != unsigned(world.size)) throw std::logic_error("Inconsistent BL interface projection.");
  rows::Local(world, [&] { phase.Retain(); });
  const auto apply = [&](Cell& cell) {
    for (auto& v : cell.v) {
      const auto it = index.find(v.id);
      if (it != index.end()) v.p = x[it->second];
    }
  };
  for (auto& t : phase.result.tets) apply(t.cell);
  for (size_t i = 0; i < skin.coords.size(); ++i) {
    const auto it = index.find(skin.vertex_ids[i]);
    if (it != index.end()) skin.coords[i] = x[it->second];
  }
  unsigned failed = 0;
  VisitStar(phase.cells, active, [&](OwnedCell& row) {
    apply(row.cell);
    failed |= !valid(row.cell);
  });
  return !world.reduce<unsigned>(failed, CPassiveComm::Op::MAX);
}
}  // namespace front
}  // namespace
