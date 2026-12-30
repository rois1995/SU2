/*!
 * \file CNativeLocalBLFront.inc
 * \brief Oriented sections and conforming sweeps for the coupled layer builder.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace front {

// The first index is the site on the starting sheet. Reverse walks visit exactly
// the same sites. A stopped line keeps the identity of its last section.
struct Arc {
  Id first = 0;
  unsigned intervals = 0;
  bool reverse = false;
  uint64_t key = 0;

  Id PointId(unsigned j) const { return first + (reverse ? intervals - j : j); }

  bool Before(unsigned j, const Arc& other, unsigned k) const {
    const auto left = (2 * uint64_t(j) + 1) * other.intervals;
    const auto right = (2 * uint64_t(k) + 1) * intervals;
    if (left != right) return left < right;
    if (reverse != other.reverse) return reverse;
    return reverse ? key > other.key : key < other.key;
  }
};

// Sweeping a segment gives surface triangles. Sweeping a triangle gives volume
// cells. Restricting either ordering to a shared side commutes with the sweep.
template <size_t N, class Emit>
void Sweep(const std::array<Arc, N>& paths, Emit emit) {
  std::array<unsigned, N> next{};
  std::array<Id, N + 1> simplex;
  for (size_t j = 0; j < N; ++j) simplex[j] = paths[j].PointId(0);
  for (;;) {
    size_t i = N;
    for (size_t j = 0; j < N; ++j) {
      if (next[j] == paths[j].intervals) continue;
      if (i == N || paths[j].Before(next[j], paths[i], next[i])) i = j;
    }
    if (i == N) return;
    simplex[N] = paths[i].PointId(next[i] + 1);
    emit(simplex, i, next[i]);
    simplex[i] = simplex[N];
    ++next[i];
  }
}

struct Sector {
  Vec3 start, tangent;
  double angle, opening, density;

  Vec3 Direction(double fraction) const {
    const double phi = fraction * angle;
    return Add(Scale(start, std::cos(phi)), Scale(tangent, std::sin(phi)));
  }

  unsigned Count(double radius) const {
    const double count = std::ceil(radius * density);
    // Keep comparisons of half-interval positions exact in 64 bits.
    if (!(count >= 0. && count <= INT32_MAX)) throw std::overflow_error("BL arc exceeds local index range.");
    return unsigned(count);
  }
};

bool MakeSector(Vec3 a, Vec3 b, const Tensor& metric, Sector& result) {
  const double cosine = std::clamp(Dot(a, b), -1., 1.);
  const auto component = Sub(b, Scale(a, cosine));
  const double sine = Norm(component);
  if (!(sine > 0.)) return false;
  const auto t = Scale(component, 1. / sine);
  const double theta = std::atan2(sine, cosine);
  const double aa = TensorQuadForm(metric, a), bb = TensorQuadForm(metric, t);
  const double twice_ab = TensorQuadForm(metric, Add(a, t)) - aa - bb;
  const double rate = std::sqrt(.5 * (aa + bb + std::hypot(aa - bb, twice_ab)));
  const double speed = std::sqrt(TensorQuadForm(metric, Sub(a, b)));
  if (!(speed > 0.) || !std::isfinite(rate)) throw std::invalid_argument("Invalid BL sector metric.");
  result = {a, t, theta, speed, theta * rate};
  return true;
}

using Panel = std::array<uint32_t, 3>;
using Ridge = std::array<uint32_t, 4>;  // directed ends, adjacent panels

struct Layout {
  std::vector<std::array<uint8_t, 3>> side;
  std::vector<Sector> sector;
  std::vector<uint32_t> line;

  // A crease with a closed link and two convex cuts has exactly two sheets.
  // Traversing the link also catches symmetry boundaries, branches and pinches.
  void Build(const WallSurfaceMesh& wall, const std::vector<Ridge>& ridges, const std::vector<uint8_t>& kind,
             const std::vector<Tensor>& tensors) {
    const auto n = wall.coords.size();
    line.assign(n, UINT32_MAX);
    side.assign(wall.triangles.size(), {});
    sector.clear();
    struct Turn {
      uint32_t from, to, face, slot;
    };
    struct Link {
      std::vector<Turn> turns;
      std::vector<uint32_t> cuts;
    };
    std::map<uint32_t, Link> links;
    for (const auto& edge : ridges)
      for (unsigned j = 0; j < 2; ++j)
        if (kind[edge[j]] == 1) links[edge[j]].cuts.push_back(edge[1-j]);
    for (uint32_t f = 0; f < wall.triangles.size(); ++f) {
      const auto& t = wall.triangles[f];
      for (unsigned j = 0; j < 3; ++j)
        if (kind[t[j]] == 1) links.at(t[j]).turns.push_back({t[(j+1)%3], t[(j+2)%3], f, j});
    }
    for (auto& [v, link] : links) {
      if (link.cuts.size() != 2) continue;
      std::sort(link.cuts.begin(), link.cuts.end());
      const auto delta = [&](uint32_t w) { return Sub(wall.coords[w], wall.coords[v]); };
      std::array<Vec3,2> directions{};
      unsigned visited = 0;
      bool closed = true;
      for (unsigned j = 0; j < 2 && closed; ++j) {
        uint32_t u = link.cuts[j];
        while (u != link.cuts[1-j]) {
          const auto it = std::find_if(link.turns.begin(), link.turns.end(), [u](const Turn& r) {
            return r.from == u;
          });
          if (it == link.turns.end() || ++visited > link.turns.size()) {
            closed = false;
            break;
          }
          const auto x = delta(u), y = delta(it->to);
          const auto face = Cross(x, y);
          const auto angle = std::atan2(Norm(face), Dot(x, y));
          directions[j] = Add(directions[j], Scale(Normalize(face), angle));
          side[it->face][it->slot] = j;
          u = it->to;
        }
      }
      if (!closed || visited != link.turns.size() || !(Norm(directions[0]) > 0. && Norm(directions[1]) > 0.))
        continue;
      Sector arc;
      if (!MakeSector(Normalize(directions[0]), Normalize(directions[1]), tensors.at(v), arc)) continue;
      line[v] = uint32_t(sector.size());
      sector.push_back(arc);
    }
  }
};

// Transport only the relative motion imposed by each sheet of an opening
// crease. One tangential displacement is shared by the whole regular star.
class Extension {
  using Matrix = Eigen::SparseMatrix<double>;
  struct Load {
    uint32_t v;
    int row;
    double force;
  };
  std::vector<std::array<Vec3, 2>> basis;
  Eigen::SimplicialLDLT<Matrix> factor;
  std::vector<Load> loads;

 public:
  std::vector<uint32_t> free;

  Extension(const WallSurfaceMesh& wall, const Layout& layout, const std::vector<uint8_t>& fixed,
            const std::vector<Vec3>& ray, const std::vector<double>& reach, const std::vector<uint8_t>& open) {
    const auto n = wall.coords.size();
    struct Neighbor {
      uint32_t v;
      double cost;
      uint8_t side;
    };
    std::vector<std::vector<Neighbor>> graph(n);
    for (size_t f = 0; f < wall.triangles.size(); ++f) {
      const auto t = wall.triangles[f];
      for (unsigned j = 0; j < 3; ++j) {
        const auto v = t[j];
        if (fixed[v] || open[v] || !(reach[v] > 0.)) continue;
        for (unsigned k = 0; k < 3; ++k) {
          const auto w = t[k];
          if (j == k || !(reach[w] > 0.)) continue;
          const double cost = Norm(Sub(wall.coords[v], wall.coords[w])) / std::min(reach[v], reach[w]);
          if (!(cost > 0.)) throw std::invalid_argument("Invalid edge in BL extension.");
          graph[v].push_back({w, cost, layout.side[f][k]});
        }
      }
    }
    using Event = std::pair<double, uint32_t>;
    std::priority_queue<Event, std::vector<Event>, std::greater<Event>> queue;
    std::vector<double> distance(n, 1.);
    const auto relax = [&](uint32_t v, double d) {
      if (d < distance[v]) {
        distance[v] = d;
        queue.emplace(d, v);
      }
    };
    for (uint32_t v = 0; v < n; ++v)
      for (const auto& e : graph[v])
        if (open[e.v]) relax(v, e.cost);
    while (!queue.empty()) {
      const auto [d, v] = queue.top();
      queue.pop();
      if (d == distance[v])
        for (const auto& e : graph[v])
          if (!fixed[e.v] && !open[e.v]) relax(e.v, d + e.cost);
    }
    std::vector<int> row(n, -1);
    for (uint32_t v = 0; v < n; ++v) {
      if (distance[v] >= 1.) continue;
      if (free.size() >= INT32_MAX / 2) throw std::overflow_error("BL extension exceeds matrix index range.");
      row[v] = 2 * int(free.size());
      free.push_back(v);
      auto& axes = basis.emplace_back();
      BuildTangentBasis(Normalize(ray[v]), axes[0], axes[1]);
    }
    if (free.empty()) return;
    // The projected graph Laplacian plus identity is positive definite.
    // Factor once for all sections, including the prescribed half steps.
    std::vector<Eigen::Triplet<double>> entries;
    for (const auto v : free) {
      double diagonal = 1.;
      for (const auto& e : graph[v]) {
        const double weight = .5 / (e.cost * e.cost);
        diagonal += weight;
        const auto w = e.v;
        if (row[w] >= 0 && w < v) {
          for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
              entries.emplace_back(row[v] + i, row[w] + j, -weight * Dot(basis[row[v]/2][i], basis[row[w]/2][j]));
        } else if (open[w]) {
          const auto delta = Sub(layout.sector.at(layout.line[w]).Direction(e.side), ray[w]);
          for (int i = 0; i < 2; ++i)
            loads.push_back({w, row[v] + i, weight * Dot(basis[row[v]/2][i], delta)});
        }
      }
      for (int i = 0; i < 2; ++i) entries.emplace_back(row[v] + i, row[v] + i, diagonal);
    }
    Matrix stiffness(2 * free.size(), 2 * free.size());
    stiffness.setFromTriplets(entries.begin(), entries.end());
    factor.compute(stiffness);
    if (factor.info() != Eigen::Success || !(factor.vectorD().minCoeff() > 0.))
      throw std::runtime_error("BL extension factorization failed.");
  }

  std::vector<Vec3> Solve(const std::vector<double>& radius) const {
    if (free.empty()) return {};
    Eigen::VectorXd rhs = Eigen::VectorXd::Zero(2 * free.size());
    for (const auto& e : loads) rhs[e.row] += e.force * radius[e.v];
    const Eigen::VectorXd result = factor.solve(rhs);
    if (!result.allFinite()) throw std::runtime_error("Invalid BL section displacement.");
    std::vector<Vec3> motion(free.size());
    for (size_t i = 0; i < free.size(); ++i)
      motion[i] = Add(Scale(basis[i][0], result[2*i]), Scale(basis[i][1], result[2*i + 1]));
    return motion;
  }
};
struct Section {
  Arc arc;
  double depth = 0.;
  double step = 0.;
  double radius = 0.;
  unsigned level = 0;

  Arc Path(uint32_t column, bool reverse) const {
    return {arc.first, arc.intervals, reverse, (uint64_t(column) << 32) | level};
  }

  Section Advance(const Sector& sector, Id original, Id& last, double normal_step, double growth,
                  double requested) const {
    if (normal_step == 0.) return *this;
    const double prescribed = level ? step * growth : requested;
    if (!(normal_step > 0. && normal_step <= prescribed))
      throw std::invalid_argument("BL line exceeds its prescribed increment.");
    const double next = depth + normal_step;
    const bool release = level && (arc.intervals || next * sector.opening >= 1.);
    const double r = release ? radius + normal_step : 0.;
    const unsigned intervals = sector.Count(r);
    if (!intervals) return {{original, 0}, next, prescribed, 0., level + 1};
    if (last > std::numeric_limits<Id>::max() - intervals - 1)
      throw std::overflow_error("BL section point range exhausted.");
    const Id first = last + 1;
    last = first + intervals;
    return {{first, intervals}, next, prescribed, r, level + 1};
  }
};

// In a directed edge a->b of the first sheet, the side swept by either
// endpoint is oriented out of that sheet. The angular sweep fills the gap.
template <class Emit>
void Connect(const std::array<Arc, 2>& lower, const std::array<Arc, 2>& upper, unsigned earlier, Emit emit) {
  auto side = lower;
  for (unsigned j : {earlier, 1u - earlier}) {
    if (lower[j].first == upper[j].first) continue;
    Sweep(std::array<Arc, 3>{{side[0], side[1], upper[j]}}, emit);
    side[j] = upper[j];
  }
}

template <class Emit>
void Cover(const std::array<Arc, 2>& upper, Emit emit) {
  Sweep(std::array<Arc, 2>{{upper[1], upper[0]}}, emit);
}

// Collapse an entire arc at once, outside the last BL station. Each retired
// face contributes one cell. The surviving faces bound the coarse cavity.
template <class Emit>
bool Close(std::array<Id, 3>& f, const std::array<Id, 3>& target, const std::array<Id, 3>& order, Emit emit) {
  for (;;) {
    unsigned first = 3;
    for (unsigned i = 0; i < 3; ++i)
      if (f[i] != target[i] && (first == 3 || order[i] < order[first])) first = i;
    if (first == 3) return true;
    const Id apex = target[first];
    emit(std::array<Id, 4>{{f[0], f[1], f[2], apex}});
    for (unsigned j = 0; j < 3; ++j)
      if (target[j] == apex) f[j] = apex;
    if (f[0] == f[1] || f[0] == f[2] || f[1] == f[2]) return false;
  }
}
}  // namespace front
}  // namespace
