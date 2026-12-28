/*!
 * \brief Continuous two-sided coverage of polynomial CAD faces by a triangle wall.
 * Included by CNativeCADReference3D.cpp for OCCT builds with wide integer arithmetic.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace coverage {
using I = std::int64_t;
using Wide = __int128;
constexpr I Q = I{1} << 40, W = I{1} << 21;
constexpr size_t MaxTargets = 1u << 20;
constexpr size_t MaxVisits = 1u << 28;
// Degree five, 54 net halvings and 55 triangle bisections cost < 1024 units in L1 on both sides.
constexpr I Reserve = 2048;

struct Incomplete {};
void Check(bool ok) {
  if (!ok) throw Incomplete{};
}
using P = std::array<I, 3>;
using Tri = std::array<P, 3>;
struct Target {
  Tri t;
  I error;
};
using Targets = std::vector<Target>;

P operator-(P a, P b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
P mid(P a, P b) { return {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}; }
I l1(P p) { return std::abs(p[0]) + std::abs(p[1]) + std::abs(p[2]); }
double dot(P a, P b) { return double(a[0]) * b[0] + double(a[1]) * b[1] + double(a[2]) * b[2]; }
double sq(P a) { return dot(a, a); }

// Approximate nearest point for choosing a witness. Any nonnegative barycentric combination works.
struct Weights {
  double b, c;
};

Weights project(P x, const Tri& t) {
  const P ab = t[1] - t[0], ac = t[2] - t[0], ap = x - t[0];
  const double u = dot(ab, ap), v = dot(ac, ap);
  if (u <= 0 && v <= 0) return {0, 0};
  const double s = dot(ab, x - t[1]), r = dot(ac, x - t[1]);
  if (s >= 0 && r <= s) return {1, 0};
  const double z = u * r - v * s;
  if (z <= 0 && u >= 0 && s <= 0 && u > s) return {u / (u - s), 0};
  const double g = dot(ab, x - t[2]), h = dot(ac, x - t[2]);
  if (h >= 0 && g <= h) return {0, 1};
  const double y = g * v - u * h;
  if (y <= 0 && v >= 0 && h <= 0 && v > h) return {0, v / (v - h)};
  const double a = s * h - g * r;
  if (a <= 0 && r >= s && g >= h && r - s + g - h > 0) return {(g - h) / (r - s + g - h), (r - s) / (r - s + g - h)};
  if (a + y + z <= 0) return {0, 0};
  return {y / (a + y + z), z / (a + y + z)};
}

bool witnesses(P x, const Target& target, I radius, double* score = nullptr) {
  const I rem = radius - target.error;
  if (rem < 0) return false;
  const auto& t = target.t;
  auto w = project(x, t);
  if (!(w.b >= 0 && w.b <= 1 && w.c >= 0 && w.c <= 1)) return false;
  const I b = std::llround(w.b * W), c = std::min(W - b, I(std::llround(w.c * W)));
  const I a = W - b - c;
  const I limit = rem * W;
  Wide d = 0;
  for (int j = 0; j < 3; ++j) {
    // |coordinate| <= 1.5Q and a+b+c=W, so |difference| <= 3QW < 2^63.
    I e = x[j] * W - t[0][j] * a - t[1][j] * b - t[2][j] * c;
    if (e < -limit || e > limit) return false;
    d += Wide(e) * e;
  }
  if (d > Wide(limit) * limit) return false;
  if (score) *score = std::sqrt(double(d)) / W + target.error;
  return true;
}

struct Box {
  P lo{2 * Q, 2 * Q, 2 * Q}, hi{-2 * Q, -2 * Q, -2 * Q};
  void add(P x) {
    for (int j = 0; j < 3; ++j) {
      lo[j] = std::min(lo[j], x[j]);
      hi[j] = std::max(hi[j], x[j]);
    }
  }
  double dist2(P x) const {
    P d;
    for (int j = 0; j < 3; ++j) d[j] = std::max<I>({lo[j] - x[j], x[j] - hi[j], 0});
    return sq(d);
  }
  int longest() const {
    P d = hi - lo;
    return int(std::max_element(d.begin(), d.end()) - d.begin());
  }
};

struct BVH {
  struct Node {
    Box box;
    size_t left = 0, right = 0;
    size_t begin = 0, end = 0;
  };
  Targets t;
  std::vector<Node> nodes;
  size_t build(size_t a, size_t b) {
    Node n;
    for (size_t i = a; i < b; ++i)
      for (auto x : t[i].t) n.box.add(x);
    if (b - a <= 6) {
      n.begin = a;
      n.end = b;
    } else {
      const auto axis = n.box.longest();
      const auto key = [axis](const Target& p) { return p.t[0][axis] + p.t[1][axis] + p.t[2][axis]; };
      const size_t m = (a + b) / 2;
      std::nth_element(t.begin() + a, t.begin() + m, t.begin() + b, [&](const Target& p, const Target& q) {
        if (key(p) != key(q)) return key(p) < key(q);
        return p.t < q.t;
      });
      n.left = build(a, m);
      n.right = build(m, b);
    }
    nodes.push_back(n);
    return nodes.size() - 1;
  }
  explicit BVH(Targets v) : t(std::move(v)) {
    Check(!t.empty() && t.size() <= MaxTargets);
    build(0, t.size());
  }
  void search(P x, I radius, size_t index, size_t& found, double& best2) const {
    const auto& n = nodes[index];
    if (n.end) {
      for (size_t i = n.begin; i < n.end; ++i) {
        double cost;
        if (witnesses(x, t[i], radius, &cost) && cost * cost <= best2) {
          found = i;
          best2 = cost * cost;
        }
      }
      return;
    }
    size_t a = n.left, b = n.right;
    double d = nodes[a].box.dist2(x), e = nodes[b].box.dist2(x);
    if (e < d) {
      std::swap(d, e);
      std::swap(a, b);
    }
    if (d <= best2) search(x, radius, a, found, best2);
    if (e <= best2) search(x, radius, b, found, best2);
  }
  size_t find(P x, I r) const {
    size_t hit = t.size();
    double cost = double(r) * r;
    search(x, r, nodes.size() - 1, hit, cost);
    return hit;
  }
};

struct Cover {
  const BVH& dst;
  size_t visits = 0;

  // A single convex offset of a target triangle contains the full source triangle.
  bool cover(const Tri& t, std::array<size_t, 3> hit, I r, int depth = 0) {
    Check(++visits <= MaxVisits);
    for (auto index : hit)
      if (index == dst.t.size()) return false;
    for (int i = 0; i < 3; ++i) {
      if ((i && hit[i] == hit[0]) || (i == 2 && hit[2] == hit[1])) continue;
      const int j = (i + 1) % 3, k = (i + 2) % 3;
      const auto& a = dst.t[hit[i]];
      if ((hit[i] == hit[j] || witnesses(t[j], a, r)) && (hit[i] == hit[k] || witnesses(t[k], a, r))) {
        return true;
      }
    }
    int i = 0;
    for (int n = 1; n < 3; ++n)
      if (sq(t[n] - t[(n + 1) % 3]) > sq(t[i] - t[(i + 1) % 3])) i = n;
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    const P p = mid(t[i], t[j]);
    if (depth >= 55 || p == t[i] || p == t[j]) {
      return false;
    }
    const size_t id = dst.find(p, r);
    return cover({t[i], p, t[k]}, {hit[i], id, hit[k]}, r, depth + 1) &&
           cover({p, t[j], t[k]}, {id, hit[j], hit[k]}, r, depth + 1);
  }

  bool prove(const Target& source, I tol) {
    const I r = tol - Reserve - source.error;
    if (r <= 0) return false;
    const auto& t = source.t;
    return cover(t, {dst.find(t[0], r), dst.find(t[1], r), dst.find(t[2], r)}, r);
  }
};

struct UV {
  I x, y;
};
struct Param {
  I u0, u1, v0, v1;
};
Wide side(UV a, UV b, UV p) { return Wide(b.x - a.x) * (p.y - a.y) - Wide(b.y - a.y) * (p.x - a.x); }

struct Trim {
  std::vector<UV> ring;
  I band = 0;
  // 0 is an uncertain tile. It participates as a CAD source, never as a CAD target.
  int classify(const Param& t) const {
    if (ring.empty()) return 1;
    const I g = band + 128;
    const I u = t.u0 - g, U = t.u1 + g, v = t.v0 - g, V = t.v1 + g;
    int winding = 0;
    UV a = ring.back();
    for (UV b : ring) {
      if (std::min(a.y, b.y) <= V && std::max(a.y, b.y) >= v && std::max(a.x, b.x) >= u) {
        const auto d = side(a, b, {u, v});
        if (std::min(a.x, b.x) <= U) {
          const auto e = side(a, b, {U, v}), f = side(a, b, {U, V}), h = side(a, b, {u, V});
          if (std::min({d, e, f, h}) <= 0 && std::max({d, e, f, h}) >= 0) return 0;
        }
        if (a.y <= v && b.y > v && d > 0) ++winding;
        if (a.y > v && b.y <= v && d < 0) --winding;
      }
      a = b;
    }
    return winding ? 1 : -1;
  }
};

using Row = std::array<P, 6>;
struct Net {
  Param box;
  std::array<Row, 6> c;

  void halve(bool alongU, Net& left, Net& right) const {
    left.box = right.box = box;
    if (alongU)
      left.box.u1 = right.box.u0 = (box.u0 + box.u1) / 2;
    else
      left.box.v1 = right.box.v0 = (box.v0 + box.v1) / 2;
    for (int j = 0; j <= 5; ++j) {
      Row a;
      for (int i = 0; i <= 5; ++i) a[i] = alongU ? c[i][j] : c[j][i];
      for (int k = 0; k <= 5; ++k) {
        if (alongU) {
          left.c[k][j] = a[0];
          right.c[5 - k][j] = a[5 - k];
        } else {
          left.c[j][k] = a[0];
          right.c[j][5 - k] = a[5 - k];
        }
        for (int i = 0; i < 5 - k; ++i) a[i] = mid(a[i], a[i + 1]);
      }
    }
  }

  I error(bool uncertain, bool& alongU) const {
    I du = 0, dv = 0, su = 0, sv = 0;
    for (int i = 0; i <= 5; ++i) {
      su = std::max(su, l1(c[5][i] - c[0][i]));
      sv = std::max(sv, l1(c[i][5] - c[i][0]));
      for (int j = 1; j <= 4; ++j) {
        P u, v;
        for (int k = 0; k < 3; ++k) {
          u[k] = 5 * c[j][i][k] - (5 - j) * c[0][i][k] - j * c[5][i][k];
          v[k] = 5 * c[i][j][k] - (5 - j) * c[i][0][k] - j * c[i][5][k];
        }
        du = std::max(du, l1(u));
        dv = std::max(dv, l1(v));
      }
    }
    du = (du + 4) / 5;
    dv = (dv + 4) / 5;
    const I cross = (l1((c[5][5] - c[5][0]) - (c[0][5] - c[0][0])) + 3) / 4;
    alongU = (uncertain || std::max(du, dv) <= cross) ? su > sv : du > dv;
    return du + dv + cross;
  }
  std::array<Target, 2> pair(I err) const {
    return {Target{{c[0][0], c[5][0], c[5][5]}, err}, Target{{c[0][0], c[5][5], c[0][5]}, err}};
  }
};

// Map the current length units to a power-of-two grid. A tolerance is always rounded down.
struct Grid {
  double scale;
  explicit Grid(double extent) {
    Check(std::isfinite(extent) && extent > 0);
    scale = std::ldexp(1., 40 - std::ilogb(extent));
    if (extent * scale > 1.5 * Q) scale *= 0.5;
    Check(std::isnormal(scale));
  }
  I Coord(double x) const {
    const double v = x * scale;
    Check(std::abs(v) <= 1.5 * Q);
    return std::llround(v);
  }
  P Position(Point p) const { return {Coord(p.x), Coord(p.y), Coord(p.z)}; }
  I Radius(double tol) const {
    Check(std::isfinite(tol) && tol * scale > Reserve * 8);
    return I(std::min(double(Q), tol * scale));
  }
};

struct Atlas {
  const Grid& grid;
  Cover inverse;
  Targets inside;
  Trim trim;
  size_t tiles = 0, splits = 0;
  I radius = 0, goal = 0, extra = 0;
  explicit Atlas(const Grid& grid, const BVH& mesh, I goal) : grid(grid), inverse{mesh}, goal(goal) {}

  void Tile(const Net& n, bool full, int depth = 0) {
    Check(depth <= 54 && ++splits <= MaxVisits / 8);
    const int kind = full ? 1 : trim.classify(n.box);
    if (kind < 0) return;
    bool alongU;
    const I error = n.error(!kind, alongU) + extra;
    bool split = error > goal / 5;
    if (!kind && !split) {
      Box bounds;
      for (const auto& row : n.c)
        for (auto x : row) bounds.add(x);
      split = l1(bounds.hi - bounds.lo) > goal / 25;
    }
    if (!split) {
      const auto pair = n.pair(error);
      if (inverse.prove(pair[0], radius) && inverse.prove(pair[1], radius)) {
        if (kind) {
          Check(inside.size() + 2 <= MaxTargets);
          inside.insert(inside.end(), pair.begin(), pair.end());
        }
        ++tiles;
        return;
      }
      Check(error > extra + goal / 2500 && depth < 48);
    }
    Net a, b;
    n.halve(alongU, a, b);
    Tile(a, kind == 1, depth + 1);
    Tile(b, kind == 1, depth + 1);
  }
};

#include "CNativeCADCoverageCharts3D.inc"

// This is an independent sufficient condition. A resource limit or an unsupported chart
// leaves the original inconclusive verdict intact.
size_t Prove(const std::vector<FaceRecord>& faces, const std::vector<uint8_t>& active,
             const std::vector<std::array<Point, 3>>& triangles, const std::vector<double>& tolerances, double global,
             const std::map<int, double>* face_tolerances) {
  Check(!triangles.empty() && triangles.size() <= MaxTargets && std::isfinite(global) && global > 0);
  Check(tolerances.empty() || tolerances.size() == triangles.size());
  double extent = global;
  for (const auto& tri : triangles)
    for (const auto p : tri) extent = std::max({extent, std::abs(p.x), std::abs(p.y), std::abs(p.z)});
  const Grid grid(extent);
  auto tri_tol = [&](size_t i) { return grid.Radius(tolerances.empty() ? global : tolerances[i]); };
  auto face_tol = [&](int i) {
    if (face_tolerances) {
      const auto it = face_tolerances->find(i);
      if (it != face_tolerances->end()) return grid.Radius(it->second);
    }
    return grid.Radius(global);
  };
  auto wall = [&](size_t i) {
    const auto& t = triangles[i];
    return Target{{grid.Position(t[0]), grid.Position(t[1]), grid.Position(t[2])}, 0};
  };
  Targets mesh;
  mesh.reserve(triangles.size());
  I goal = Q;
  for (size_t i = 0; i < triangles.size(); ++i) {
    mesh.push_back(wall(i));
    goal = std::min(goal, tri_tol(i));
  }
  for (size_t i = 0; i < faces.size(); ++i)
    if (active[i]) goal = std::min(goal, face_tol(int(i)));
  const BVH tree(std::move(mesh));
  Atlas atlas(grid, tree, goal);
  for (size_t i = 0; i < faces.size(); ++i) {
    if (!active[i]) continue;
    const auto& face = faces[i];
    atlas.radius = face_tol(int(i));
    atlas.trim.ring.clear();
    atlas.extra = 0;
    const auto before = atlas.inside.size();
    if (auto bs = Handle(Geom_BSplineSurface)::DownCast(face.surface))
      Spline(atlas, face, bs);
    else if (auto plane = Handle(Geom_Plane)::DownCast(face.surface))
      Plane(atlas, face, plane);
    else
      throw Incomplete{};
    Check(atlas.inside.size() > before);
  }
  const BVH proxy(std::move(atlas.inside));
  Cover forward{proxy};
  for (size_t i = 0; i < triangles.size(); ++i) Check(forward.prove(wall(i), tri_tol(i)));
  return atlas.tiles;
}
}  // namespace coverage
}  // namespace
