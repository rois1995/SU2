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
};

struct Variable {
  Id id;
  Point start;
  Vec3 axis;
  double scale;
  Vec3 Project(const Vec3& u) const { return Scale(Sub(u, Scale(axis, Dot(u, axis))), scale); }
};

struct Bound {
  std::array<size_t, 4> site;
  double ratio, margin = 0., norm = 0.;

  MotionConstraint Evaluate(const std::vector<Point>& points) const {
    return OuterClearance({points[site[0]], points[site[1]], points[site[2]], points[site[3]]}, ratio);
  }
};

using Field = std::vector<Vec3>;
struct Feasibility {
  std::vector<Variable> variables;
  std::vector<Bound> bounds;

  // Minimize the negative parts of the signed clearance constraints. Rescale
  // once at the original position, so a change of scale cannot reduce the cost.
  bool Solve(std::vector<Point>& x) {
    const auto n = variables.size();
    size_t moving = 0;
    for (const auto& v : variables) moving += v.scale > 0.;
    std::vector<Point> trial(n);
    for (auto& b : bounds) {
      const auto c = b.Evaluate(x);
      b.margin = c.roundoff;
      double squared = 0.;
      for (unsigned j = 0; j < 4; ++j) {
        const auto g = variables[b.site[j]].Project(c.gradient[j]);
        squared += Dot(g, g);
      }
      b.norm = std::max(b.margin, std::sqrt(squared));
      if (!(b.norm > 0.)) return false;
    }
    const auto cost = [&](const std::vector<Point>& p, Field* gradient, bool& ok) {
      if (gradient) gradient->assign(n, {});
      double value = 0.;
      ok = true;
      for (const auto& b : bounds) {
        const auto c = b.Evaluate(p);
        if (!std::isfinite(c.value)) return std::numeric_limits<double>::infinity();
        if (c.value >= b.margin) continue;
        ok &= c.value > 0.;
        const double r = (c.value - b.margin) / b.norm;
        value += r * r;
        if (gradient)
          for (unsigned j = 0; j < 4; ++j) {
            const auto v = b.site[j];
            auto& g = (*gradient)[v];
            g = Add(g, Scale(variables[v].Project(c.gradient[j]), r / b.norm));
          }
      }
      return .5 * value;
    };
    Field u(n), step(n), gradient, previous;
    double prev_norm = 0.;
    for (size_t it = 0; it <= 3 * moving; ++it) {
      bool ok;
      const double initial = cost(x, &gradient, ok);
      if (!std::isfinite(initial)) return false;
      if (ok) return true;
      double numerator = 0., norm = 0.;
      for (size_t i = 0; i < n; ++i) {
        norm += Dot(gradient[i], gradient[i]);
        if (it) numerator += Dot(gradient[i], Sub(gradient[i], previous[i]));
      }
      if (!(norm > 0.)) return false;
      const double beta = it ? std::max(0., numerator / prev_norm) : 0.;
      double slope = 0.;
      for (size_t i = 0; i < n; ++i) {
        step[i] = Sub(Scale(step[i], beta), gradient[i]);
        slope += Dot(gradient[i], step[i]);
      }
      if (!(slope < 0.)) {
        slope = -norm;
        for (size_t i = 0; i < n; ++i) step[i] = Scale(gradient[i], -1.);
      }
      double curvature = 0.;
      for (const auto& b : bounds) {
        const auto c = b.Evaluate(x);
        if (c.value >= b.margin) continue;
        double d = 0.;
        for (unsigned j = 0; j < 4; ++j) {
          const auto v = b.site[j];
          d += Dot(variables[v].Project(c.gradient[j]), step[v]);
        }
        curvature += (d / b.norm) * (d / b.norm);
      }
      if (!(curvature > 0.)) return false;
      double alpha = -slope / curvature;
      for (;;) {
        if (!(alpha > 0. && std::isfinite(alpha))) return false;
        bool moved = false;
        for (size_t i = 0; i < n; ++i) {
          const auto& v = variables[i];
          trial[i] = Add(v.start, v.Project(Add(u[i], Scale(step[i], alpha))));
          moved |= trial[i].x != x[i].x || trial[i].y != x[i].y || trial[i].z != x[i].z;
        }
        if (!moved) return false;
        const double next = cost(trial, nullptr, ok);
        if (next < initial && next <= initial + 1.e-4 * alpha * slope) break;
        alpha *= .5;
      }
      for (size_t i = 0; i < n; ++i) u[i] = Add(u[i], Scale(step[i], alpha));
      x.swap(trial);
      previous.swap(gradient);
      prev_norm = norm;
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

bool Recover(World& world, Sections& phase, const std::unordered_map<Id, double>& reduced, double outer_floor) {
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
  if (center.empty()) return true;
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
    incident.push_back({row.cell, ratio(id), fixed});
  });
  if (world.size > 1) incident = CPassiveComm::Allgatherv(incident, nullptr, world.comm);
  std::sort(incident.begin(), incident.end(), [](const Incident& a, const Incident& b) { return a.cell.id < b.cell.id; });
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
  if (!solver.Solve(x)) return false;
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
