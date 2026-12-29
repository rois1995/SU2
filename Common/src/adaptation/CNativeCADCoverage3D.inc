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
struct UV {
  I x, y;
};
using Hull = std::array<UV, 3>;
struct Clip;
struct Target {
  Tri t;
  I error;
  const Clip* clip = nullptr;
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

bool witnesses(P x, const Target& target, I radius, double* score = nullptr, P* weights = nullptr) {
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
  if (weights) *weights = {a, b, c};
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
  bool overlaps(const Box& b) const {
    for (int j = 0; j < 3; ++j)
      if (hi[j] < b.lo[j] || b.hi[j] < lo[j]) return false;
    return true;
  }
};

struct Hit {
  const Target* t = nullptr;
  UV q{};
};

bool witness(P x, const Target& t, I r, UV& q, double& cost, bool direct = false);
bool inside(const Clip& cut, const Hull& h);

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
  void search(P x, I radius, size_t index, Hit& found, double& best2) const {
    const auto& n = nodes[index];
    if (n.end) {
      for (size_t i = n.begin; i < n.end; ++i) {
        double cost;
        UV q;
        if (witness(x, t[i], radius, q, cost) && cost * cost <= best2) {
          found = {&t[i], q};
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
  Hit find(P x, I r) const {
    Hit hit;
    double cost = double(r) * r;
    search(x, r, nodes.size() - 1, hit, cost);
    return hit;
  }
  bool overlaps(const Box& b, size_t index, size_t& work) const {
    Check(++work <= MaxVisits / 8);
    const auto& node = nodes[index];
    if (!node.box.overlaps(b)) return false;
    if (!node.end) return overlaps(b, node.left, work) || overlaps(b, node.right, work);
    for (size_t i = node.begin; i < node.end; ++i) {
      Box panel;
      for (auto v : t[i].t) panel.add(v);
      if (panel.overlaps(b)) return true;
    }
    return false;
  }
};

struct Cover {
  const BVH& dst;
  size_t visits = 0;

  // First point where the projected edge leaves the triangle. Only an integer witness proves a cut.
  static double exitFraction(const Tri& t, P p, P q) {
    double f = 1.;
    for (int i = 0; i < 3; ++i) {
      const auto a = t[i], u = t[(i + 1) % 3] - a, v = t[(i + 2) % 3] - a;
      const double uu = sq(u);
      if (!(uu > 0)) continue;
      const double s = dot(u, v) / uu;
      const double x = dot(v, p - a) - s * dot(u, p - a), y = dot(v, q - a) - s * dot(u, q - a);
      if (x >= 0 && y < 0) f = std::min(f, x / (x - y));
    }
    return f;
  }

  static P divide(P p, P q, const Target& a, const Target& b) {
    double f = exitFraction(a.t, p, q);
    if (!(f > 0 && f < 1)) f = 1. - exitFraction(b.t, q, p);
    if (!(f > 0 && f < 1)) return mid(p, q);
    const I w = std::llround(f * Q);
    for (int k = 0; k < 3; ++k) p[k] += I((Wide(q[k] - p[k]) * w) / Q);
    return p;
  }

  // Cut both edges from vertex i. Cover the corner by target a and the remaining
  // quadrilateral by b. A trim can cross a diagonal even if all vertices are in.
  bool pair(const Tri& t, const std::array<Hit, 3>& hit, I r, int i) {
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    const auto& a = *hit[i].t;
    const auto& b = *hit[j].t;
    Hull left{hit[i].q}, right{{{}, hit[j].q, hit[k].q}};
    UV other;
    double cost;
    if (hit[k].t != &b && !witness(t[k], b, r, right[2], cost, true)) return false;
    auto edge = [&](int v, UV& l, UV& h, UV known) {
      if (witness(t[v], a, r, l, cost, true)) {
        h = known;
        return true;
      }
      const P p = divide(t[i], t[v], a, b);
      return witness(p, a, r, l, cost, true) && witness(p, b, r, h, cost, true);
    };
    if (!edge(j, left[1], right[0], right[1]) || !edge(k, left[2], other, right[2])) return false;
    if (a.clip && !inside(*a.clip, left)) return false;
    if (b.clip && (!inside(*b.clip, right) || !inside(*b.clip, {right[0], right[2], other}))) return false;
    // Both convex pieces passed. Never recurse on the suggested cut.
    Check((visits += 2) <= MaxVisits);
    return true;
  }

  // Try one convex offset, then a pair, before bisecting the longest edge.
  bool cover(const Tri& t, std::array<Hit, 3> hit, I r, int depth = 0) {
    Check(++visits <= MaxVisits);
    for (auto index : hit)
      if (!index.t) return false;
    for (int i = 0; i < 3; ++i) {
      const auto* a = hit[i].t;
      if ((i && a == hit[0].t) || (i == 2 && a == hit[1].t)) continue;
      const int j = (i + 1) % 3, k = (i + 2) % 3;
      Hull h{hit[0].q, hit[1].q, hit[2].q};
      double cost;
      if ((a == hit[j].t || witness(t[j], *a, r, h[j], cost)) && (a == hit[k].t || witness(t[k], *a, r, h[k], cost)) &&
          (!a->clip || inside(*a->clip, h)))
        return true;
    }
    // A single interior witness covers the triangle if its remaining radius covers both other vertices.
    for (int i = 0; i < 3; ++i) {
      const auto& a = *hit[i].t;
      if (!a.clip) continue;
      const I span = std::max(l1(t[i] - t[(i + 1) % 3]), l1(t[i] - t[(i + 2) % 3]));
      UV uv;
      double cost;
      if (span < r && witness(t[i], a, r - span, uv, cost)) return true;
    }
    if (depth < 55) {
      for (int i = 0; i < 3; ++i) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        if (hit[i].t == hit[j].t || hit[i].t == hit[k].t) continue;
        if (pair(t, hit, r, i)) return true;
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
    const auto id = dst.find(p, r);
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

struct Param {
  I u0, u1, v0, v1;
};
Wide side(UV a, UV b, UV p) { return Wide(b.x - a.x) * (p.y - a.y) - Wide(b.y - a.y) * (p.x - a.x); }

struct Trim {
  std::vector<UV> ring;
  I band = 0;
  std::vector<Param> gaps;
  std::vector<Trim> holes;
  struct Chain {
    Param box;
    size_t i, j, left = 0, right = 0;
  };
  std::vector<Chain> chains;

  UV at(size_t i) const { return i ? ring[i - 1] : ring.back(); }

  // Each chain includes both endpoints. A ray crossing a complete chain to the
  // right only needs the signed difference of their heights relative to it.
  size_t index(size_t i, size_t j) {
    Chain c{{at(i).x, at(i).x, at(i).y, at(i).y}, i, j};
    for (size_t k = i + 1; k <= j; ++k) {
      const auto p = at(k);
      c.box.u0 = std::min(c.box.u0, p.x);
      c.box.u1 = std::max(c.box.u1, p.x);
      c.box.v0 = std::min(c.box.v0, p.y);
      c.box.v1 = std::max(c.box.v1, p.y);
    }
    if (j - i > 8) {
      c.left = index(i, (i + j) / 2);
      c.right = index((i + j) / 2, j);
    }
    chains.push_back(c);
    return chains.size() - 1;
  }

  bool crosses(const Chain& c, const Param& box, int& winding) const {
    const auto [u, U, v, V] = box;
    if (c.box.v1 < v || c.box.v0 > V || c.box.u1 < u) return false;
    if (c.box.u0 > U) {
      winding += int(at(c.j).y > v) - int(at(c.i).y > v);
      return false;
    }
    if (c.right) return crosses(chains[c.left], box, winding) || crosses(chains[c.right], box, winding);
    UV a = at(c.i);
    for (size_t k = c.i + 1; k <= c.j; ++k) {
      const auto b = at(k);
      if (std::min(a.y, b.y) <= V && std::max(a.y, b.y) >= v && std::max(a.x, b.x) >= u) {
        const auto d = side(a, b, {u, v});
        if (std::min(a.x, b.x) <= U) {
          const auto e = side(a, b, {U, v}), f = side(a, b, {U, V}), h = side(a, b, {u, V});
          if (std::min({d, e, f, h}) <= 0 && std::max({d, e, f, h}) >= 0) return true;
        }
        if (a.y <= v && b.y > v && d > 0) ++winding;
        if (a.y > v && b.y <= v && d < 0) --winding;
      }
      a = b;
    }
    return false;
  }
  // Zero requires covering the entire tile as a source and clipping witnesses as a target.
  int classify(const Param& t) const {
    if (ring.empty()) return 1;
    const I g = band + 128;
    const I u = t.u0 - g, U = t.u1 + g, v = t.v0 - g, V = t.v1 + g;
    int winding = 0;
    for (const auto& b : gaps)
      if (b.v0 <= V && b.v1 >= v && b.u0 <= U && b.u1 >= u) return 0;
    if (crosses(chains.back(), {u, U, v, V}, winding)) return 0;
    for (const auto& hole : holes) {
      const auto kind = hole.classify(t);
      if (kind >= 0) return -kind;
    }
    return winding ? 1 : -1;
  }
};

struct Clip {
  const Trim* trim;
  Hull uv;
  size_t* visits;
};

bool apart(const Hull& h, UV a, UV b, I g) {
  const auto margin = [g](UV p, UV q) -> Wide { return Wide(g) * (std::abs(p.x - q.x) + std::abs(p.y - q.y)); };
  const auto x = side(a, b, h[0]), y = side(a, b, h[1]), z = side(a, b, h[2]);
  if (std::min({x, y, z}) > margin(a, b) || std::max({x, y, z}) < -margin(a, b)) return true;
  for (int i = 0; i < 3; ++i) {
    const auto p = h[i], q = h[(i + 1) % 3];
    const auto u = side(p, q, a), v = side(p, q, b), w = side(p, q, h[(i + 2) % 3]);
    if (w <= 0 && std::min(u, v) > margin(p, q)) return true;
    if (w >= 0 && std::max(u, v) < -margin(p, q)) return true;
  }
  return false;
}

bool clear(const Trim& t, const Trim::Chain& c, const Hull& h, Param p, I g) {
  const auto& b = c.box;
  if (b.u1 < p.u0 || b.u0 > p.u1 || b.v1 < p.v0 || b.v0 > p.v1) return true;
  if (c.right) return clear(t, t.chains[c.left], h, p, g) && clear(t, t.chains[c.right], h, p, g);
  for (size_t i = c.i; i < c.j; ++i)
    if (!apart(h, t.at(i), t.at(i + 1), g)) return false;
  return true;
}

// Each witness has already passed winding. The whole convex hull is interior
// if it is separated from every segment, gap and hole, including their bands.
bool separated(const Trim& t, const Hull& h) {
  if (t.ring.empty()) return true;
  const auto& [a, b, c] = h;
  const I g = t.band + 128;
  const Param p{std::min({a.x, b.x, c.x}) - g, std::max({a.x, b.x, c.x}) + g, std::min({a.y, b.y, c.y}) - g,
                std::max({a.y, b.y, c.y}) + g};
  for (const auto& gap : t.gaps)
    if (gap.v0 <= p.v1 && gap.v1 >= p.v0 && gap.u0 <= p.u1 && gap.u1 >= p.u0) return false;
  if (!clear(t, t.chains.back(), h, p, g)) return false;
  for (const auto& hole : t.holes)
    if (!separated(hole, h)) return false;
  return true;
}

bool inside(const Clip& cut, const Hull& h) { return separated(*cut.trim, h); }

bool locate(const Clip& cut, P x, const Target& t, I r, UV& q, double& cost, int depth) {
  P w;
  if (!witnesses(x, t, r, &cost, &w)) return false;
  const auto& [a, b, c] = cut.uv;
  q = {(w[0] * a.x + w[1] * b.x + w[2] * c.x) / W, (w[0] * a.y + w[1] * b.y + w[2] * c.y) / W};
  if (cut.trim->classify({q.x, q.x, q.y, q.y}) == 1) return true;
  if (depth < 0) return false;
  Check(++*cut.visits <= MaxVisits / 8);
  if (depth >= 54 || cut.trim->classify({std::min({a.x, b.x, c.x}), std::max({a.x, b.x, c.x}),
                                         std::min({a.y, b.y, c.y}), std::max({a.y, b.y, c.y})}) < 0)
    return false;
  int i = 0;
  for (int j = 1; j < 3; ++j)
    if (sq(t.t[j] - t.t[(j + 1) % 3]) > sq(t.t[i] - t.t[(i + 1) % 3])) i = j;
  const int j = (i + 1) % 3;
  const P midpt = mid(t.t[i], t.t[j]);
  if (midpt == t.t[i] || midpt == t.t[j] || l1(t.t[i] - t.t[j]) <= r / 64) return false;
  const auto& u = cut.uv;
  const UV half{(u[i].x + u[j].x) / 2, (u[i].y + u[j].y) / 2};
  const bool first = w[i] >= w[j];
  for (int k : {first ? j : i, first ? i : j}) {
    Clip sub = cut;
    sub.uv[k] = half;
    Target child{t.t, t.error};
    child.t[k] = midpt;
    if (locate(sub, x, child, r, q, cost, depth + 1)) return true;
  }
  return false;
}

bool witness(P x, const Target& t, I r, UV& q, double& cost, bool direct) {
  if (!t.clip) {
    q = {};
    return witnesses(x, t, r, &cost);
  }
  return locate(*t.clip, x, t, r, q, cost, direct ? -1 : 0);
}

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

// Only construction requests probes. Keep one interior point per nearest wall panel.
struct WallGaps {
  struct Sample {
    P p;
    double tolerance, ratio;
  };
  size_t capacity;
  double tolerance = 0;
  std::map<Tri,Sample> peaks;

  void observe(const BVH& wall, const Net& n, const Trim* trim, I radius, I extra) {
    Net left,right;
    n.halve(true,left,right);
    for (const Net* side : {&left,&right}) {
      Net bottom,top;
      side->halve(false,bottom,top);
      for (int i : {0,5}) {
        if (side == &right && i==0) continue;
        for (int j=0;j<3;++j) {
          const auto& part = j==2 ? top : bottom;
          const auto& box = part.box;
          if (trim) {
            const I u=i ? box.u1 : box.u0, v=j ? box.v1 : box.v0;
            if (trim->classify({u,u,v,v}) != 1) continue;
          }
          const auto p=part.c[i][j ? 5 : 0];
          Hit hit;
          double best=double(Q)*Q;
          wall.search(p,Q,wall.nodes.size()-1,hit,best);
          Check(hit.t);
          const double distance=std::sqrt(best);
          if (distance <= radius + extra + Reserve) continue;
          auto& worst=peaks[hit.t->t];
          Check(peaks.size()<=capacity);
          if (distance>radius*worst.ratio) worst={p,tolerance,distance/radius};
        }
      }
    }
  }
};

struct Atlas {
  const Grid& grid;
  Cover inverse;
  WallGaps* gaps = nullptr;
  Targets inside;
  // Proxies refer to the clip and its face boundary until the forward proof finishes.
  std::deque<Trim> boundaries;
  std::deque<Clip> clipped;
  size_t edge_work = 0;
  size_t tiles = 0, splits = 0;
  I radius = 0, goal = 0, extra = 0;
  const BVH* pending = nullptr;
  I reach = 0;
  explicit Atlas(const Grid& grid, const BVH& mesh, I goal) : grid(grid), inverse{mesh}, goal(goal) {}

  void Proxy(const Net& n, I error, int kind) {
    auto pair = n.pair(error);
    Check(inside.size() + 2 <= MaxTargets);
    if (!kind) {
      const auto [u, U, v, V] = n.box;
      const UV a{u, v}, b{U, v}, c{U, V}, d{u, V};
      clipped.push_back({&boundaries.back(), {a, b, c}, &edge_work});
      pair[0].clip = &clipped.back();
      clipped.push_back({&boundaries.back(), {a, c, d}, &edge_work});
      pair[1].clip = &clipped.back();
    }
    inside.insert(inside.end(), pair.begin(), pair.end());
  }

  void Tile(const Net& n, bool full, int depth = 0, bool store = true) {
    Check(depth <= 54 && ++splits <= MaxVisits / 8);
    if (pending) {
      Box box;
      for (const auto& row : n.c)
        for (auto v : row) box.add(v);
      for (int j = 0; j < 3; ++j) {
        box.lo[j] -= reach + extra + Reserve;
        box.hi[j] += reach + extra + Reserve;
      }
      if (!pending->overlaps(box, pending->nodes.size() - 1, splits)) return;
    }
    const int kind = full ? 1 : boundaries.back().classify(n.box);
    if (kind < 0) return;
    bool along;
    const I error = n.error(false, along) + extra;
    if (pending) {
      // The inverse proof already succeeded. Reduce polynomial uncertainty alone,
      // retaining the full bound and the original trim on every new target.
      if (error <= extra + Reserve) {
        Proxy(n, error, kind);
        return;
      }
    } else if (error <= radius / 5) {
      const auto pair = n.pair(error);
      if (inverse.prove(pair[0], radius) && inverse.prove(pair[1], radius)) {
        if (store && !gaps) Proxy(n, error, kind);
        ++tiles;
        return;
      }
      bool stop = error <= extra + goal / 2500;
      if (!kind) {
        Box bounds;
        for (const auto& row : n.c)
          for (auto v : row) bounds.add(v);
        stop = stop && l1(bounds.hi - bounds.lo) <= goal / 25;
        n.error(true, along);
      }
      if (gaps && (stop || depth >= 48)) {
        gaps->observe(inverse.dst, n, kind ? nullptr : &boundaries.back(), radius, extra);
        return;
      }
      Check(!stop && depth < 48);
      // A trim can force deep subdivision on an affine chart. Keep its clipped parent, charged at its own error.
      if (store && !gaps && !kind && error <= Reserve && boundaries.back().holes.empty()) {
        Proxy(n, error, kind);
        store = false;
      }
    }
    Net a, b;
    n.halve(along, a, b);
    Tile(a, kind == 1, depth + 1, store);
    Tile(b, kind == 1, depth + 1, store);
  }

  template <class Wall, class Radius, class Load>
  void Forward(size_t count, Wall wall, Radius tolerance, Load load) {
    std::vector<size_t> open;
    size_t work = 0;
    {
      const BVH proxy(std::move(inside));
      Cover forward{proxy};
      for (size_t i = 0; i < count; ++i)
        if (!forward.prove(wall(i), tolerance(i))) open.push_back(i);
      work = forward.visits;
    }
    if (open.empty()) return;

    // A target adequate for CAD-to-wall may spend the entire margin on the way back.
    // Release that tree and regenerate only the neighborhoods of unresolved sources.
    clipped.clear();
    boundaries.clear();
    Targets region;
    region.reserve(open.size());
    for (auto i : open) {
      region.push_back(wall(i));
      reach = std::max(reach, tolerance(i));
    }
    const BVH selected(std::move(region));
    pending = &selected;
    load();
    pending = nullptr;
    const BVH proxy(std::move(inside));
    Cover forward{proxy, work};
    for (auto i : open) Check(forward.prove(wall(i), tolerance(i)));
  }
};

#include "CNativeCADCoverageCharts3D.inc"

// This is an independent sufficient condition. A resource limit or an unsupported chart
// leaves the original inconclusive verdict intact.
size_t Prove(const std::vector<FaceRecord>& faces, const std::vector<uint8_t>& active,
             const std::vector<std::array<Point, 3>>& triangles, const std::vector<double>& tolerances, double global,
             const std::map<int, double>* face_tolerances, CADWallSamples* samples = nullptr, size_t capacity = 0) {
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
  WallGaps gaps{capacity, 0., {}};
  if (samples) atlas.gaps = &gaps;
  auto load = [&] {
    for (size_t i = 0; i < faces.size(); ++i) {
      if (!active[i]) continue;
      const auto& face = faces[i];
      atlas.radius = face_tol(int(i));
      if (samples) gaps.tolerance = face_tolerances && face_tolerances->count(int(i))
                                        ? face_tolerances->at(int(i)) : global;
      atlas.boundaries.emplace_back();
      atlas.extra = 0;
      const auto before = atlas.inside.size();
      if (auto bs = Handle(Geom_BSplineSurface)::DownCast(face.surface))
        Spline(atlas, face, bs);
      else if (auto plane = Handle(Geom_Plane)::DownCast(face.surface))
        Plane(atlas, face, plane);
      else
        throw Incomplete{};
      if (!samples && !atlas.pending) Check(atlas.inside.size() > before);
    }
  };
  load();
  if (samples) {
    for (size_t i = 0; i < triangles.size() && !gaps.peaks.empty(); ++i) {
      auto hit = gaps.peaks.find(wall(i).t);
      if (hit == gaps.peaks.end()) continue;
      const auto& p = hit->second.p;
      samples->inverse.push_back({i, {p[0]/grid.scale,p[1]/grid.scale,p[2]/grid.scale},hit->second.tolerance});
      gaps.peaks.erase(hit);
    }
    Check(gaps.peaks.empty());
    return 0;
  }
  atlas.Forward(triangles.size(), wall, tri_tol, load);
  return atlas.tiles;
}
}  // namespace coverage
}  // namespace
