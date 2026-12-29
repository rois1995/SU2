/*!
 * @brief Conforming layer advancement and constrained elastic motion for the coupled BL extrusion.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
// A face takes its H9 apex from the first incident column that advances.
static std::vector<unsigned> FirstAdvanceOrder(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                               const std::vector<std::vector<uint32_t>>& incidents,
                                               const std::vector<double>& first, double tolerance) {
  const size_t nv = wall.coords.size(), nt = wall.triangles.size();
  std::vector<unsigned> bad(nv), order(nv, unsigned(nv));
  std::vector<uint8_t> live(nt, 1);
  std::vector<std::array<bool, 3>> eligible(nt);
  for (size_t i = 0; i < nt; ++i) {
    const auto t = wall.triangles[i];
    const Point a = wall.coords[t[0]];
    const auto n = Normalize(Cross(Sub(wall.coords[t[1]], a), Sub(wall.coords[t[2]], a)));
    const auto& h = first;
    const double mean = (h[t[0]] + h[t[1]] + h[t[2]]) / 3.;
    for (int j = 0; j < 3; ++j) {
      const auto v = t[j];
      const double step = std::min(h[v], frame.t_loc[v]) * (v < frame.miter_scale.size() ? frame.miter_scale[v] : 1.0);
      const double ratio = Dot(n, frame.growth_dir[v]) * step / mean;
      eligible[i][j] = std::abs(ratio - 1.) <= tolerance && ratio <= 1.08;
      bad[v] += !eligible[i][j];
    }
  }

  // The first advance claims that wall face. Remove its constraints from the other two stars.
  const auto key = [&](uint32_t v) { return std::make_tuple(bad[v], ~wall.vertex_ids[v], v); };
  std::set<decltype(key(0))> choices;
  for (uint32_t v = 0; v < nv; ++v) choices.insert(key(v));
  for (unsigned step = 0; step < nv; ++step) {
    const auto v = std::get<2>(*choices.begin());
    choices.erase(choices.begin());
    order[v] = step;
    for (auto i : incidents[v]) {
      if (!live[i]) continue;
      live[i] = 0;
      for (int j = 0; j < 3; ++j) {
        const auto w = wall.triangles[i][j];
        if (eligible[i][j] || order[w] < nv) continue;
        choices.erase(key(w));
        --bad[w];
        choices.insert(key(w));
      }
    }
  }
  return order;
}

static bool AdvanceTriangle(const std::array<uint32_t, 3>& t, unsigned layer, const std::vector<unsigned>& order,
                            const std::vector<double>& height, const std::vector<double>& step,
                            std::array<Node, 3> face, const std::array<Node, 3>& top, const std::array<bool, 3>& active,
                            std::array<std::array<Node, 4>, 3>& cells, int& count) {
  std::array<unsigned, 3> slots{0, 1, 2};
  const auto key = [&](uint32_t v) { return std::make_pair(layer == 1 ? 0. : height[v] + 0.5 * step[v], order[v]); };
  std::sort(slots.begin(), slots.end(), [&](unsigned a, unsigned b) { return key(t[a]) < key(t[b]); });
  count = 0;
  for (auto j : slots) {
    if (!active[j]) continue;
    if (!IsPositiveTet(face[0].p, face[1].p, face[2].p, top[j].p)) return false;
    cells[count++] = {face[0], face[1], face[2], top[j]};
    face[j] = top[j];
  }
  return true;
}
// Gradient of signed six-volume minus the height-ratio bound times area and length.
struct MotionConstraint {
  std::array<Vec3, 4> gradient;
  double value;
  double roundoff;
};

MotionConstraint OuterClearance(const std::array<Point, 4>& p, double ratio) {
  MotionConstraint row{};
  const auto a = Sub(p[1], p[0]), b = Sub(p[2], p[0]), c = Sub(p[3], p[0]);
  auto& g = row.gradient;
  g[1] = Cross(b, c);
  g[2] = Cross(c, a);
  g[3] = Cross(a, b);
  g[0] = Scale(Add(Add(g[1], g[2]), g[3]), -1.);
  row.value = Dot(a, g[1]);
  double area = 0., length = 0., magnitude = 0.;
  unsigned opposite = 0, start = 0, finish = 0;
  Vec3 normal{};
  for (unsigned i = 0; i < 4; ++i) {
    magnitude = std::max({magnitude, std::abs(p[i].x), std::abs(p[i].y), std::abs(p[i].z)});
    for (unsigned j = i + 1; j < 4; ++j) {
      const auto edge = Norm(Sub(p[i], p[j]));
      if (edge > length) {
        start = i;
        finish = j;
        length = edge;
      }
    }
    const auto face = Cross(Sub(p[(i + 2) % 4], p[(i + 1) % 4]), Sub(p[(i + 3) % 4], p[(i + 1) % 4]));
    const auto size = Norm(face);
    if (size > area) {
      opposite = i;
      normal = Scale(face, 1. / size);
      area = size;
    }
  }
  row.roundoff = 32. * std::numeric_limits<double>::epsilon() * (magnitude + length) * length * length;
  if (!(area > 0. && length > 0.) || ratio == 0.) return row;
  row.value -= ratio * area * length;
  const std::array<unsigned, 3> face{(opposite + 1) % 4, (opposite + 2) % 4, (opposite + 3) % 4};
  for (unsigned i = 0; i < 3; ++i) {
    const auto u = face[i], v = face[(i + 1) % 3], w = face[(i + 2) % 3];
    g[u] = Sub(g[u], Scale(Cross(Sub(p[v], p[w]), normal), ratio * length));
  }
  const auto along = Scale(Sub(p[start], p[finish]), ratio * area / length);
  g[start] = Sub(g[start], along);
  g[finish] = Add(g[finish], along);
  return row;
}

namespace clearance {
struct Plane {
  Id cell;
  std::array<Id, 4> id;
  std::array<Vec3, 4> gradient;
  double bound;
};

using Field = std::unordered_map<Id, Vec3>;

double DotRows(const Plane& a, const Plane& b) {
  double value = 0.;
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = 0; j < 4; ++j)
      if (a.id[i] == b.id[j]) value += Dot(a.gradient[i], b.gradient[j]);
  return value;
}

// Minimum displacement in diagonal elastic coordinates, subject to all planes of a free component.
bool Project(const std::vector<const Plane*>& planes, Field& correction) {
  size_t pivots = 0;
  struct Active {
    const Plane* plane;
    double multiplier;
  };
  std::vector<Active> basis;
  const auto deficit = [&](const Plane& p) {
    double gap = p.bound;
    for (const auto& a : basis) gap -= a.multiplier * DotRows(p, *a.plane);
    return gap;
  };

  for (;;) {
    double worst = 0.;
    const Plane* enter = nullptr;
    for (auto p : planes) {
      if (std::any_of(basis.begin(), basis.end(), [&](const Active& a) { return a.plane == p; })) continue;
      const double gap = deficit(*p);
      if (!std::isfinite(gap)) return false;
      if (gap > worst) {
        worst = gap;
        enter = p;
      }
    }
    if (!enter) break;

    // Increase the new multiplier until contact, or release a plane whose multiplier reaches zero.
    double amount = 0.;
    for (;;) {
      if (pivots == PatchOptimizerWork) return false;
      ++pivots;
      const size_t n = basis.size();
      Eigen::VectorXd rate(n);
      double slope = DotRows(*enter, *enter);
      if (n) {
        Eigen::MatrixXd gram(n, n);
        Eigen::VectorXd rhs(n);
        for (size_t i = 0; i < n; ++i) {
          rhs[i] = DotRows(*enter, *basis[i].plane);
          for (size_t j = 0; j <= i; ++j) gram(i, j) = DotRows(*basis[i].plane, *basis[j].plane);
        }
        Eigen::LLT<Eigen::MatrixXd> factor(gram);
        if (factor.info() != Eigen::Success) return false;
        rate = factor.solve(rhs);
        if (!rate.allFinite()) return false;
        slope -= rhs.dot(rate);
      }
      const double gap = deficit(*enter) - amount * DotRows(*enter, *enter);
      double step = slope > std::numeric_limits<double>::epsilon() * (n + 1) ? std::max(0., gap) / slope
                                                                             : std::numeric_limits<double>::infinity();
      size_t drop = n;
      for (size_t i = 0; i < n; ++i) {
        if (rate[i] > 0. && basis[i].multiplier / rate[i] < step) {
          step = basis[i].multiplier / rate[i];
          drop = i;
        }
      }
      amount += step;
      if (!std::isfinite(amount)) return false;
      for (size_t i = 0; i < n; ++i) {
        auto& m = basis[i].multiplier;
        m -= step * rate[i];
        if (!std::isfinite(m)) return false;
        m = std::max(0., m);
      }
      if (drop == n) {
        basis.push_back({enter, amount});
        break;
      }
      basis.erase(basis.begin() + drop);
    }
  }
  for (const auto& a : basis)
    for (unsigned j = 0; j < 4; ++j) {
      const auto& g = a.plane->gradient[j];
      if (Dot(g, g) == 0.) continue;
      auto& z = correction[a.plane->id[j]];
      z = Add(z, Scale(g, a.multiplier));
    }
  return true;
}

Field Solve(std::vector<Plane>& rows) {
  std::sort(rows.begin(), rows.end(), [](const Plane& a, const Plane& b) { return a.cell < b.cell; });
  std::unordered_map<Id, std::vector<size_t>> stars;
  for (size_t i = 0; i < rows.size(); ++i)
    for (unsigned j = 0; j < 4; ++j)
      if (Dot(rows[i].gradient[j], rows[i].gradient[j]) > 0.) stars[rows[i].id[j]].push_back(i);

  Field change;
  std::vector<uint8_t> seen(rows.size());
  for (size_t i = 0; i < rows.size(); ++i) {
    if (seen[i]) continue;
    std::vector<const Plane*> block{&rows[i]};
    seen[i] = 1;
    for (size_t p = 0; p < block.size(); ++p)
      for (unsigned j = 0; j < 4; ++j) {
        const auto& g = block[p]->gradient[j];
        if (Dot(g, g) == 0.) continue;
        const auto it = stars.find(block[p]->id[j]);
        if (it == stars.end()) continue;
        for (auto k : it->second) {
          if (!seen[k]) block.push_back(&rows[k]);
          seen[k] = 1;
        }
        stars.erase(it);
      }
    // Infeasible components remain for the existing collective stop/retry decision.
    Project(block, change);
  }
  return change;
}
}  // namespace clearance

}  // namespace
