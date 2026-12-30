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

// The same diagonal must survive growth, elastic correction, emission and opening of the ridge.
struct AdvanceSchedule {
  const std::vector<unsigned>& first;
  std::vector<std::vector<unsigned>> revised{};

  std::pair<double, unsigned> Key(unsigned k, uint32_t v, double middle) const {
    if (k < revised.size() && !revised[k].empty()) return {0., revised[k][v]};
    return {k == 1 ? 0. : middle, first[v]};
  }

  // Free at most three sites. All other active neighbours retain their relative order.
  std::array<bool, 3> Recover(unsigned k, const std::array<uint32_t, 3>& seed, const WallSurfaceMesh& front,
                              const std::vector<std::vector<uint32_t>>& incidents, const std::vector<uint8_t>& active,
                              const std::vector<double>& depth, const std::vector<double>& step,
                              const std::vector<Point>& top) {
    std::array<bool, 3> keep{};
    if (k <= 1) return keep;
    const auto earlier = [&](uint32_t a, uint32_t b) {
      return Key(k, a, depth[a] + .5 * step[a]) < Key(k, b, depth[b] + .5 * step[b]);
    };
    std::set<uint32_t> faces, neighbours;
    for (auto v : seed)
      if (active[v]) faces.insert(incidents[v].begin(), incidents[v].end());
    for (auto f : faces)
      for (auto v : front.triangles[f])
        if (active[v] && std::find(seed.begin(), seed.end(), v) == seed.end()) neighbours.insert(v);
    std::vector<uint32_t> fixed(neighbours.begin(), neighbours.end());
    std::sort(fixed.begin(), fixed.end(), earlier);

    // Every prefix with the same mask and neighbour count exposes the same section.
    struct State {
      size_t changes = SIZE_MAX;
      unsigned last = 0;
    };
    std::vector<std::array<State, 8>> best(fixed.size() + 1);
    best[0][0].changes = 0;
    for (size_t i = 0; i <= fixed.size(); ++i) {
      for (unsigned mask = 0; mask < 8; ++mask) {
        const auto cost = best[i][mask].changes;
        if (cost == SIZE_MAX) continue;
        const auto done = [&](uint32_t v) {
          if (!active[v]) return false;
          for (unsigned j = 0; j < 3; ++j)
            if (seed[j] == v) return (mask & (1u << j)) != 0;
          return i && !earlier(fixed[i - 1], v);
        };
        const auto advance = [&](unsigned which, State& next) {
          const auto v = which == 3 ? fixed[i] : seed[which];
          size_t changes = cost;
          for (size_t j = 0; j < i; ++j) changes += earlier(v, fixed[j]);
          for (unsigned j = 0; j < 3; ++j) changes += (mask & (1u << j)) && earlier(v, seed[j]);
          if (changes >= next.changes) return;
          const auto site = [&](uint32_t u) { return done(u) ? top[u] : front.coords[u]; };
          for (auto f : faces) {
            const auto& t = front.triangles[f];
            if (std::find(t.begin(), t.end(), v) == t.end()) continue;
            if (!IsPositiveTet(site(t[0]), site(t[1]), site(t[2]), top[v])) return;
          }
          next = {changes, which};
        };
        if (i < fixed.size()) advance(3, best[i + 1][mask]);
        for (unsigned j = 0; j < 3; ++j)
          if (active[seed[j]] && !(mask & (1u << j))) advance(j, best[i][mask | (1u << j)]);
      }
    }

    unsigned mask = 0, count = 0;
    for (unsigned m = 1; m < 8; ++m) {
      const auto cost = best.back()[m].changes;
      const unsigned n = (m & 1u) + ((m >> 1) & 1u) + (m >> 2);
      if (cost != SIZE_MAX && (n > count || (n == count && cost < best.back()[mask].changes))) {
        mask = m;
        count = n;
      }
    }
    if (!mask) return keep;
    for (unsigned j = 0; j < 3; ++j) keep[j] = (mask & (1u << j)) != 0;
    if (!best.back()[mask].changes) return keep;

    std::vector<uint32_t> path;
    for (size_t i = fixed.size(); i || mask;) {
      const auto j = best[i][mask].last;
      if (j == 3) {
        path.push_back(fixed[--i]);
      } else {
        path.push_back(seed[j]);
        mask ^= 1u << j;
      }
    }
    std::reverse(path.begin(), path.end());

    // Splice the recovered sites into the complete order without permuting any unrelated edge.
    if (revised.size() <= k) revised.resize(k + 1);
    auto& rank = revised[k];
    std::vector<uint32_t> sequence(first.size());
    if (rank.empty()) {
      std::iota(sequence.begin(), sequence.end(), 0u);
      std::sort(sequence.begin(), sequence.end(), earlier);
      rank.resize(sequence.size());
    } else {
      for (uint32_t v = 0; v < sequence.size(); ++v) sequence[rank[v]] = v;
    }
    unsigned position = 0;
    size_t cursor = 0;
    for (auto v : sequence) {
      const auto position_in_seed = std::find(seed.begin(), seed.end(), v);
      if (position_in_seed != seed.end() && keep[position_in_seed - seed.begin()]) continue;
      if (neighbours.count(v)) {
        while (path.at(cursor) != v) rank[path[cursor++]] = position++;
        ++cursor;
      }
      rank[v] = position++;
    }
    while (cursor < path.size()) rank[path[cursor++]] = position++;
    if (position != rank.size()) throw std::logic_error("Invalid BL section permutation.");
    return keep;
  }
};

static bool AdvanceTriangle(const std::array<uint32_t, 3>& t, unsigned layer, const AdvanceSchedule& schedule,
                            const std::vector<double>& height, const std::vector<double>& step,
                            std::array<Node, 3> face, const std::array<Node, 3>& top, const std::array<bool, 3>& active,
                            std::array<std::array<Node, 4>, 3>& cells, int& count) {
  std::array<unsigned, 3> slots{0, 1, 2};
  const auto key = [&](uint32_t v) { return schedule.Key(layer, v, height[v] + .5 * step[v]); };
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
