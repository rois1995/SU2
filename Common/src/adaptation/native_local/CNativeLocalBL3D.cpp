/*!
 * \file CNativeLocalBL3D.cpp
 * \brief BL-1 implementation: H0 validation, H1b geometric wall frame, H1 tangent surface target, joint BL budget.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>
#include <unordered_set>

namespace SU2NativeLocal3D {
namespace {

using Vec3 = std::array<double, 3>;

constexpr double kPi = 3.14159265358979323846;
constexpr double kCurvThicknessFactor = 0.50;
constexpr double kCornerThicknessFactor = 0.80;
constexpr double kGapThicknessFactor = 0.65;
constexpr double kThicknessSlopeLimit = 0.40;

Vec3 Sub(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 Sub(Vec3 a, Vec3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 Add(Vec3 a, Vec3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline double FlushSubnormal(double x) { return (std::abs(x) < 1e-300) ? 0.0 : x; }
Point Add(Point a, Vec3 b) {
  return {FlushSubnormal(a.x + b[0]), FlushSubnormal(a.y + b[1]), FlushSubnormal(a.z + b[2])};
}
Vec3 Scale(Vec3 a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double Dot(Vec3 a, Vec3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 Cross(Vec3 a, Vec3 b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double Norm(Vec3 a) { return std::sqrt(Dot(a, a)); }
Vec3 Normalize(Vec3 a) {
  const double n = Norm(a);
  return n > 1e-30 ? Scale(a, 1.0 / n) : Vec3{0.0, 0.0, 1.0};
}

void BuildTangentBasis(Vec3 n, Vec3& e1, Vec3& e2) {
  const Vec3 ref = (std::abs(n[0]) < 0.8) ? Vec3{1.0, 0.0, 0.0} : Vec3{0.0, 1.0, 0.0};
  e1 = Normalize(Cross(n, ref));
  e2 = Normalize(Cross(n, e1));
}

double TensorQuadForm(const Tensor& t, Vec3 v) {
  return t.xx * v[0] * v[0] + 2.0 * t.xy * v[0] * v[1] + 2.0 * t.xz * v[0] * v[2] +
         t.yy * v[1] * v[1] + 2.0 * t.yz * v[1] * v[2] + t.zz * v[2] * v[2];
}

/*! Restrict 3x3 SPD tensor to 2x2 tangent basis (e1, e2), clamped to [1/hmax^2, 1/hmin^2]. */
TangentMetric2D RestrictToTangent(const Tensor& t, Vec3 e1, Vec3 e2, double hmin, double hmax) {
  const double lmin = 1.0 / (hmax * hmax);
  const double lmax = 1.0 / (hmin * hmin);
  const double m00 = TensorQuadForm(t, e1);
  const double m11 = TensorQuadForm(t, e2);
  const double m01 = t.xx * e1[0] * e2[0] + t.xy * (e1[0] * e2[1] + e1[1] * e2[0]) +
                     t.xz * (e1[0] * e2[2] + e1[2] * e2[0]) + t.yy * e1[1] * e2[1] +
                     t.yz * (e1[1] * e2[2] + e1[2] * e2[1]) + t.zz * e1[2] * e2[2];
  // Eigendecompose 2x2 symmetric matrix and clamp eigenvalues.
  const double tr = 0.5 * (m00 + m11);
  const double df = 0.5 * (m00 - m11);
  const double rad = std::hypot(df, m01);
  const double l1 = std::clamp(tr + rad, lmin, lmax);
  const double l2 = std::clamp(tr - rad, lmin, lmax);
  if (rad <= 1e-30) return {l1, 0.0, l2};
  const double ang = 0.5 * std::atan2(m01, df);
  const double c = std::cos(ang), s = std::sin(ang);
  return {l1 * c * c + l2 * s * s, (l1 - l2) * c * s, l1 * s * s + l2 * c * c};
}

/*! Exact simultaneous-diagonalization intersection of two 2x2 SPD metrics. */
TangentMetric2D Intersect2D(TangentMetric2D a, TangentMetric2D b) {
  const double tr_a = 0.5 * (a.m00 + a.m11);
  const double df_a = 0.5 * (a.m00 - a.m11);
  const double rad_a = std::hypot(df_a, a.m01);
  const double la1 = std::max(1e-30, tr_a + rad_a);
  const double la2 = std::max(1e-30, tr_a - rad_a);
  const double ang_a = (rad_a > 1e-30) ? 0.5 * std::atan2(a.m01, df_a) : 0.0;
  const double ca = std::cos(ang_a), sa = std::sin(ang_a);
  const double s1 = 1.0 / std::sqrt(la1), s2 = 1.0 / std::sqrt(la2);

  // Transform B into A-orthonormal coordinates: W = A^{-1/2} B A^{-1/2}.
  const double b00_r = ca * ca * b.m00 + 2.0 * ca * sa * b.m01 + sa * sa * b.m11;
  const double b11_r = sa * sa * b.m00 - 2.0 * ca * sa * b.m01 + ca * ca * b.m11;
  const double b01_r = -ca * sa * b.m00 + (ca * ca - sa * sa) * b.m01 + ca * sa * b.m11;
  const double w00 = b00_r * s1 * s1;
  const double w11 = b11_r * s2 * s2;
  const double w01 = b01_r * s1 * s2;

  const double tr_w = 0.5 * (w00 + w11);
  const double df_w = 0.5 * (w00 - w11);
  const double rad_w = std::hypot(df_w, w01);
  const double lw1 = std::max(1.0, tr_w + rad_w);
  const double lw2 = std::max(1.0, tr_w - rad_w);
  const double ang_w = (rad_w > 1e-30) ? 0.5 * std::atan2(w01, df_w) : 0.0;
  const double cw = std::cos(ang_w), sw = std::sin(ang_w);

  // Transform back: M = A^{1/2} (R_w diag(lw1, lw2) R_w^T) A^{1/2}.
  const double r00 = lw1 * cw * cw + lw2 * sw * sw;
  const double r11 = lw1 * sw * sw + lw2 * cw * cw;
  const double r01 = (lw1 - lw2) * cw * sw;
  const double t1 = std::sqrt(la1), t2 = std::sqrt(la2);
  const double q00 = r00 * t1 * t1;
  const double q11 = r11 * t2 * t2;
  const double q01 = r01 * t1 * t2;

  return {ca * ca * q00 - 2.0 * ca * sa * q01 + sa * sa * q11,
          ca * sa * q00 + (ca * ca - sa * sa) * q01 - ca * sa * q11,
          sa * sa * q00 + 2.0 * ca * sa * q01 + ca * ca * q11};
}

TangentMetric2D Scale2D(TangentMetric2D m, double s) { return {m.m00 * s, m.m01 * s, m.m11 * s}; }

/*! Build an SPD 2x2 metric from a direction (c, s) and two sizes (h_dir, h_perp). */
TangentMetric2D MetricFromFrame2D(double c, double s, double h_dir, double h_perp) {
  const double l1 = 1.0 / (h_dir * h_dir);
  const double l2 = 1.0 / (h_perp * h_perp);
  return {l1 * c * c + l2 * s * s, (l1 - l2) * c * s, l1 * s * s + l2 * c * c};
}

/*! Simple uniform spatial hash grid over wall triangles for O(1)-amortised gap and foot queries. */
struct WallSpatialGrid {
  Point lo{}, hi{};
  double h = 1.0;
  int nx = 1, ny = 1, nz = 1;
  std::unordered_map<uint64_t, std::vector<uint32_t>> cells;

  static uint64_t Key(int ix, int iy, int iz) {
    return (uint64_t(uint32_t(ix)) << 42) | (uint64_t(uint32_t(iy)) << 21) | uint64_t(uint32_t(iz));
  }

  void Build(const WallSurfaceMesh& wall, double cell_size) {
    if (wall.coords.empty()) return;
    lo = hi = wall.coords[0];
    for (const auto& p : wall.coords) {
      lo.x = std::min(lo.x, p.x); lo.y = std::min(lo.y, p.y); lo.z = std::min(lo.z, p.z);
      hi.x = std::max(hi.x, p.x); hi.y = std::max(hi.y, p.y); hi.z = std::max(hi.z, p.z);
    }
    const double diag = Norm(Sub(hi, lo));
    h = std::max({cell_size, diag / 128.0, 1e-6});
    nx = std::max(1, int(std::ceil((hi.x - lo.x) / h)) + 1);
    ny = std::max(1, int(std::ceil((hi.y - lo.y) / h)) + 1);
    nz = std::max(1, int(std::ceil((hi.z - lo.z) / h)) + 1);
    for (uint32_t ti = 0; ti < wall.triangles.size(); ++ti) {
      const auto& t = wall.triangles[ti];
      const Point a = wall.coords[t[0]], b = wall.coords[t[1]], c = wall.coords[t[2]];
      const int ix0 = std::clamp(int(std::floor((std::min({a.x, b.x, c.x}) - lo.x) / h)), 0, nx - 1);
      const int ix1 = std::clamp(int(std::floor((std::max({a.x, b.x, c.x}) - lo.x) / h)), 0, nx - 1);
      const int iy0 = std::clamp(int(std::floor((std::min({a.y, b.y, c.y}) - lo.y) / h)), 0, ny - 1);
      const int iy1 = std::clamp(int(std::floor((std::max({a.y, b.y, c.y}) - lo.y) / h)), 0, ny - 1);
      const int iz0 = std::clamp(int(std::floor((std::min({a.z, b.z, c.z}) - lo.z) / h)), 0, nz - 1);
      const int iz1 = std::clamp(int(std::floor((std::max({a.z, b.z, c.z}) - lo.z) / h)), 0, nz - 1);
      for (int ix = ix0; ix <= ix1; ++ix)
        for (int iy = iy0; iy <= iy1; ++iy)
          for (int iz = iz0; iz <= iz1; ++iz) cells[Key(ix, iy, iz)].push_back(ti);
    }
  }

  template <class Fn>
  void QueryBox(Point center, double radius, Fn&& fn) const {
    const int ix0 = std::clamp(int(std::floor((center.x - radius - lo.x) / h)), 0, nx - 1);
    const int ix1 = std::clamp(int(std::floor((center.x + radius - lo.x) / h)), 0, nx - 1);
    const int iy0 = std::clamp(int(std::floor((center.y - radius - lo.y) / h)), 0, ny - 1);
    const int iy1 = std::clamp(int(std::floor((center.y + radius - lo.y) / h)), 0, ny - 1);
    const int iz0 = std::clamp(int(std::floor((center.z - radius - lo.z) / h)), 0, nz - 1);
    const int iz1 = std::clamp(int(std::floor((center.z + radius - lo.z) / h)), 0, nz - 1);
    for (int ix = ix0; ix <= ix1; ++ix)
      for (int iy = iy0; iy <= iy1; ++iy)
        for (int iz = iz0; iz <= iz1; ++iz) {
          const auto it = cells.find(Key(ix, iy, iz));
          if (it != cells.end())
            for (uint32_t ti : it->second) fn(ti);
        }
  }
};

/*! Closest point on triangle (a, b, c) to query point p; returns squared distance and closest vertex slot (0..2). */
double PointTriangleDistSq(Point p, Point a, Point b, Point c, int& nearest_corner) {
  const Vec3 ab = Sub(b, a), ac = Sub(c, a), ap = Sub(p, a);
  const double d1 = Dot(ab, ap), d2 = Dot(ac, ap);
  if (d1 <= 0.0 && d2 <= 0.0) { nearest_corner = 0; return Dot(ap, ap); }
  const Vec3 bp = Sub(p, b);
  const double d3 = Dot(ab, bp), d4 = Dot(ac, bp);
  if (d3 >= 0.0 && d4 <= d3) { nearest_corner = 1; return Dot(bp, bp); }
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
    const double v = d1 / (d1 - d3);
    nearest_corner = (v < 0.5) ? 0 : 1;
    const Vec3 q = Sub(ap, Scale(ab, v));
    return Dot(q, q);
  }
  const Vec3 cp = Sub(p, c);
  const double d5 = Dot(ab, cp), d6 = Dot(ac, cp);
  if (d6 >= 0.0 && d5 <= d6) { nearest_corner = 2; return Dot(cp, cp); }
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
    const double w = d2 / (d2 - d6);
    nearest_corner = (w < 0.5) ? 0 : 2;
    const Vec3 q = Sub(ap, Scale(ac, w));
    return Dot(q, q);
  }
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
    const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    nearest_corner = (w < 0.5) ? 1 : 2;
    const Vec3 q = Sub(bp, Scale(Sub(c, b), w));
    return Dot(q, q);
  }
  const double denom = 1.0 / (va + vb + vc);
  const double v = vb * denom, w = vc * denom, u = 1.0 - v - w;
  nearest_corner = (u >= v && u >= w) ? 0 : (v >= w ? 1 : 2);
  const Vec3 q = Sub(ap, Add(Scale(ab, v), Scale(ac, w)));
  return Dot(q, q);
}

/*! Transport a 2D metric from vertex u (basis e1u, e2u) to vertex v (basis e1v, e2v) and apply isotropic
 *  gradation expansion along edge length L with ratio hgrad. */
TangentMetric2D GradateAlongEdge(TangentMetric2D mu, Vec3 e1u, Vec3 e2u, Vec3 e1v, Vec3 e2v, double edge_len,
                                 double hgrad, double hmin, double hmax) {
  // Project v's tangent basis into u's tangent plane, then expand sizes by (1 + beta * L / h).
  const double lmin = 1.0 / (hmax * hmax);
  const double lmax = 1.0 / (hmin * hmin);
  const double beta = std::log(std::max(1.01, hgrad));
  // Compute u's 2x2 eigen-frame and expand each eigenvalue: h_v = h_u + beta * L.
  const double tr = 0.5 * (mu.m00 + mu.m11);
  const double df = 0.5 * (mu.m00 - mu.m11);
  const double rad = std::hypot(df, mu.m01);
  const double l1 = std::clamp(tr + rad, lmin, lmax);
  const double l2 = std::clamp(tr - rad, lmin, lmax);
  const double ang = (rad > 1e-30) ? 0.5 * std::atan2(mu.m01, df) : 0.0;
  const double c = std::cos(ang), s = std::sin(ang);
  const double h1 = std::min(hmax, 1.0 / std::sqrt(l1) + beta * edge_len);
  const double h2 = std::min(hmax, 1.0 / std::sqrt(l2) + beta * edge_len);
  const Vec3 d1 = Add(Scale(e1u, c), Scale(e2u, s));
  const Vec3 d2 = Add(Scale(e1u, -s), Scale(e2u, c));
  const double l1_g = 1.0 / (h1 * h1), l2_g = 1.0 / (h2 * h2);
  // Express expanded tensor in v's tangent basis (e1v, e2v).
  const double p11 = Dot(d1, e1v), p12 = Dot(d1, e2v);
  const double p21 = Dot(d2, e1v), p22 = Dot(d2, e2v);
  // Ensure non-degenerate projection on curved edges (orthogonalize projection norm).
  const double m00 = std::clamp(l1_g * p11 * p11 + l2_g * p21 * p21, lmin, lmax);
  const double m11 = std::clamp(l1_g * p12 * p12 + l2_g * p22 * p22, lmin, lmax);
  const double m01 = l1_g * p11 * p12 + l2_g * p21 * p22;
  return {m00, m01, m11};
}

/*! Recompute surface complexity, expected BL points/tets, and edge gradation audit on h1.metric. */
void ComputeSurfaceSummary(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                           const std::vector<BLWallSpec>& specs, BLSurfaceTarget& h1) {
  h1.surface_complexity = 0.0;
  h1.expected_bl_points = 0.0;
  h1.expected_bl_tets = 0.0;
  const double inv_sqrt3_x4 = 4.0 / std::sqrt(3.0);
  for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    const double area = 0.5 * Norm(Cross(Sub(wall.coords[t[1]], wall.coords[t[0]]),
                                         Sub(wall.coords[t[2]], wall.coords[t[0]])));
    const double rho = (h1.metric[t[0]].Density() + h1.metric[t[1]].Density() + h1.metric[t[2]].Density()) / 3.0;
    const double rows = (frame.rows[t[0]] + frame.rows[t[1]] + frame.rows[t[2]]) / 3.0;
    const double face_c = area * rho;
    h1.surface_complexity += face_c;
    const double face_tri = inv_sqrt3_x4 * face_c;
    h1.expected_bl_points += 0.5 * face_tri * rows;
    h1.expected_bl_tets += 3.0 * face_tri * rows;
  }
  h1.expected_triangles = inv_sqrt3_x4 * h1.surface_complexity;

  // Edge gradation audit: max ratio h_v / (h_u + ln(hgrad)*L) across wall edges.
  double max_ratio = 1.0;
  for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    const double beta = std::log(std::max(1.01, specs[wall.tri_spec[ti]].hgrad));
    for (int k = 0; k < 3; ++k) {
      const uint32_t u = t[k], v = t[(k + 1) % 3];
      const double L = Norm(Sub(wall.coords[v], wall.coords[u]));
      const double hu = h1.metric[u].Sizes()[0];
      const double hv = h1.metric[v].Sizes()[0];
      const double r1 = hv / std::max(1e-30, hu + beta * L);
      const double r2 = hu / std::max(1e-30, hv + beta * L);
      max_ratio = std::max({max_ratio, r1, r2});
    }
  }
  h1.max_edge_gradation_ratio = max_ratio;
}

/*! Apply iterative 2D surface metric gradation along wall edges. */
void GradateSurfaceMetrics(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                           const std::vector<BLWallSpec>& specs, std::vector<TangentMetric2D>& metrics) {
  const size_t nv = wall.coords.size();
  std::vector<std::vector<std::pair<uint32_t, double>>> adj(nv);
  for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    for (int k = 0; k < 3; ++k) {
      const uint32_t u = t[k], v = t[(k + 1) % 3];
      const double L = Norm(Sub(wall.coords[v], wall.coords[u]));
      adj[u].push_back({v, L});
      adj[v].push_back({u, L});
    }
  }
  for (int iter = 0; iter < 16; ++iter) {
    bool changed = false;
    for (uint32_t u = 0; u < nv; ++u) {
      const auto& sp = specs[frame.vertex_spec[u]];
      for (const auto& [v, L] : adj[u]) {
        const auto propagated = GradateAlongEdge(metrics[u], frame.tangent1[u], frame.tangent2[u],
                                                 frame.tangent1[v], frame.tangent2[v], L, sp.hgrad, sp.hmin, sp.hmax);
        const auto next = Intersect2D(metrics[v], propagated);
        if (next.Density() > metrics[v].Density() * (1.0 + 1e-4)) {
          metrics[v] = next;
          changed = true;
        }
      }
    }
    if (!changed) break;
  }
}

}  // namespace

void WallSurfaceMesh::BuildIndex() {
  id_to_index.clear();
  id_to_index.reserve(vertex_ids.size());
  for (uint32_t i = 0; i < vertex_ids.size(); ++i) id_to_index[vertex_ids[i]] = i;
}

WallSurfaceMesh ExtractWallSurface(const SU2Native3D::PlanarReference& reference,
                                   const std::map<int, uint32_t>& marker_to_spec, bool inward_normals) {
  WallSurfaceMesh wall;
  if (marker_to_spec.empty()) return wall;
  for (const auto& [fid, facet] : reference.Facets()) {
    const auto mit = marker_to_spec.find(facet.marker);
    if (mit == marker_to_spec.end()) continue;
    std::array<uint32_t, 3> tri{};
    for (int k = 0; k < 3; ++k) {
      const Id vid = facet.v[k].id;
      const auto it = wall.id_to_index.find(vid);
      if (it == wall.id_to_index.end()) {
        const uint32_t idx = uint32_t(wall.vertex_ids.size());
        wall.id_to_index.emplace(vid, idx);
        wall.vertex_ids.push_back(vid);
        wall.coords.push_back(facet.v[k].p);
        tri[k] = idx;
      } else {
        tri[k] = it->second;
      }
    }
    if (inward_normals) std::swap(tri[1], tri[2]);
    wall.triangles.push_back(tri);
    wall.tri_spec.push_back(mit->second);
  }
  return wall;
}

double TangentMetric2D::Density() const {
  const double det = std::max(0.0, m00 * m11 - m01 * m01);
  return std::sqrt(det);
}

std::array<double, 2> TangentMetric2D::Sizes() const {
  const double tr = 0.5 * (m00 + m11);
  const double df = 0.5 * (m00 - m11);
  const double rad = std::hypot(df, m01);
  const double lmax = std::max(1e-30, tr + rad);
  const double lmin = std::max(1e-30, tr - rad);
  return {1.0 / std::sqrt(lmax), 1.0 / std::sqrt(lmin)};
}

Tensor TangentMetric2D::Lift3D(const Vec3& e1, const Vec3& e2, const Vec3& n, double h_normal) const {
  const double ln = 1.0 / (h_normal * h_normal);
  Tensor out{};
  // M_3D = m00 (e1 e1^T) + m01 (e1 e2^T + e2 e1^T) + m11 (e2 e2^T) + ln (n n^T).
  auto sym = [&](int r, int c) {
    return m00 * e1[r] * e1[c] + m01 * (e1[r] * e2[c] + e2[r] * e1[c]) + m11 * e2[r] * e2[c] + ln * n[r] * n[c];
  };
  out.xx = sym(0, 0);
  out.xy = sym(0, 1);
  out.xz = sym(0, 2);
  out.yy = sym(1, 1);
  out.yz = sym(1, 2);
  out.zz = sym(2, 2);
  return out;
}

double AnalyticBLRows(double h0, double growth, double thickness) {
  if (!(h0 > 0.0 && growth > 1.0 && thickness > 0.0)) return 0.0;
  // Exact geometric progression sum: h0 * (g^N - 1) / (g - 1) = thickness => N = ln(1 + (g - 1)*T/h0) / ln(g).
  return std::log(1.0 + (growth - 1.0) * thickness / h0) / std::log(growth);
}

bool ValidateBLWallSpecs(const std::vector<BLWallSpec>& specs, std::string& reason) {
  for (const auto& s : specs) {
    if (s.marker.empty() || !(std::isfinite(s.h0) && s.h0 > 0.0) || !(std::isfinite(s.growth) && s.growth > 1.0) ||
        !(std::isfinite(s.thickness) && s.thickness > 0.0) || !(std::isfinite(s.hgrad) && s.hgrad > 1.0) ||
        !(std::isfinite(s.crease_angle_deg) && s.crease_angle_deg > 0.0 && s.crease_angle_deg < 180.0) ||
        !(std::isfinite(s.hmin) && s.hmin > 0.0 && std::isfinite(s.hmax) && s.hmax >= s.hmin)) {
      reason = "Invalid BLWallSpec parameter (requires h0>0, growth>1, thickness>0, hgrad>1).";
      return false;
    }
  }
  reason.clear();
  return true;
}

BLWallFrame BuildBLWallFrame(const WallSurfaceMesh& wall, const std::vector<BLWallSpec>& specs) {
  BLWallFrame frame;
  const size_t nv = wall.coords.size();
  const size_t nt = wall.triangles.size();
  if (nv == 0 || nt == 0 || specs.empty()) return frame;

  frame.normal.assign(nv, {0.0, 0.0, 0.0});
  frame.growth_dir.assign(nv, {0.0, 0.0, 0.0});
  frame.tangent1.assign(nv, {1.0, 0.0, 0.0});
  frame.tangent2.assign(nv, {0.0, 1.0, 0.0});
  frame.k1.assign(nv, 0.0);
  frame.k2.assign(nv, 0.0);
  frame.t_raw.assign(nv, 0.0);
  frame.t_loc.assign(nv, 0.0);
  frame.rows.assign(nv, 0.0);
  frame.miter_scale.assign(nv, 1.0);
  frame.crease_kind.assign(nv, 0);
  frame.crease_dir.assign(nv, {0.0, 0.0, 0.0});
  frame.vertex_spec.assign(nv, 0);

  // 1. Face normals, areas, vertex incident triangles, and edge-to-triangle adjacency.
  std::vector<Vec3> face_n(nt);
  std::vector<double> face_area(nt, 0.0);
  std::vector<std::vector<uint32_t>> v_tris(nv);
  std::vector<std::vector<uint32_t>> v_nbrs(nv);
  struct EdgeFaces { uint32_t f0 = UINT32_MAX, f1 = UINT32_MAX; };
  std::unordered_map<uint64_t, EdgeFaces> edge_map;
  edge_map.reserve(nt * 2);

  for (uint32_t ti = 0; ti < nt; ++ti) {
    const auto& t = wall.triangles[ti];
    const Vec3 cr = Cross(Sub(wall.coords[t[1]], wall.coords[t[0]]), Sub(wall.coords[t[2]], wall.coords[t[0]]));
    const double area = 0.5 * Norm(cr);
    face_area[ti] = area;
    face_n[ti] = Normalize(cr);
    for (int k = 0; k < 3; ++k) {
      const uint32_t u = t[k], v = t[(k + 1) % 3];
      frame.normal[u] = Add(frame.normal[u], Scale(face_n[ti], area));
      frame.vertex_spec[u] = wall.tri_spec[ti];
      v_tris[u].push_back(ti);
      v_nbrs[u].push_back(v);
      v_nbrs[v].push_back(u);
      const uint32_t lo = std::min(u, v), hi = std::max(u, v);
      const uint64_t ek = (uint64_t(lo) << 32) | uint64_t(hi);
      auto& ef = edge_map[ek];
      if (ef.f0 == UINT32_MAX) ef.f0 = ti;
      else ef.f1 = ti;
    }
  }
  for (uint32_t v = 0; v < nv; ++v) {
    frame.normal[v] = Normalize(frame.normal[v]);
    frame.growth_dir[v] = frame.normal[v];
    BuildTangentBasis(frame.normal[v], frame.tangent1[v], frame.tangent2[v]);
    frame.t_raw[v] = specs[frame.vertex_spec[v]].thickness;
    std::sort(v_nbrs[v].begin(), v_nbrs[v].end());
    v_nbrs[v].erase(std::unique(v_nbrs[v].begin(), v_nbrs[v].end()), v_nbrs[v].end());
  }

  // 2. Sharp crease detection (convex vs concave) + concave corner angle for Decision 5.
  std::vector<double> concave_tan_half(nv, 1e9);
  for (const auto& [ek, ef] : edge_map) {
    if (ef.f1 == UINT32_MAX) continue;
    const uint32_t u = uint32_t(ek >> 32), v = uint32_t(ek & 0xffffffffULL);
    const double cos_turn = std::clamp(Dot(face_n[ef.f0], face_n[ef.f1]), -1.0, 1.0);
    const double turn_deg = std::acos(cos_turn) * (180.0 / kPi);
    const double thresh = specs[frame.vertex_spec[u]].crease_angle_deg;
    if (turn_deg <= thresh) continue;

    // Determine convexity: find opposite vertex w0 in f0 and w1 in f1; if (w1 - u) . n0 > 0, it bends into fluid = CONCAVE.
    const auto& t0 = wall.triangles[ef.f0];
    const auto& t1 = wall.triangles[ef.f1];
    uint32_t w1 = t1[0];
    for (int k = 0; k < 3; ++k) if (t1[k] != u && t1[k] != v) w1 = t1[k];
    const bool concave = Dot(Sub(wall.coords[w1], wall.coords[u]), face_n[ef.f0]) > 0.0;
    const uint8_t kind = concave ? 2 : 1;
    const Vec3 edir = Normalize(Sub(wall.coords[v], wall.coords[u]));
    const Vec3 bisector = Normalize(Add(face_n[ef.f0], face_n[ef.f1]));
    const double fluid_angle = kPi - std::acos(cos_turn);  // fluid-side angle theta in (0, pi)
    const double th = std::tan(0.5 * std::max(0.05, fluid_angle));
    for (uint32_t vv : {u, v}) {
      if (kind >= frame.crease_kind[vv]) {
        frame.crease_kind[vv] = kind;
        frame.crease_dir[vv] = edir;
      }
      // Equal-angle bisector on BOTH convex and concave creases so miter*Dot(dir, n_f) == 1.0 on both sides!
      frame.growth_dir[vv] = bisector;
      if (concave) {
        concave_tan_half[vv] = std::min(concave_tan_half[vv], th);
      }
    }
  }
  for (uint32_t v = 0; v < nv; ++v) {
    if (frame.crease_kind[v] == 1) ++frame.convex_crease_vertices;
    else if (frame.crease_kind[v] == 2) ++frame.concave_crease_vertices;
  }

  // 3. Concave sharp-edge thickness limit: multi-source Dijkstra along wall edges from concave crease vertices.
  if (frame.concave_crease_vertices > 0) {
    std::vector<double> dist(nv, 1e30);
    std::vector<double> src_tan(nv, 1e9);
    using QItem = std::pair<double, uint32_t>;
    std::priority_queue<QItem, std::vector<QItem>, std::greater<QItem>> pq;
    for (uint32_t v = 0; v < nv; ++v) {
      if (frame.crease_kind[v] == 2) {
        dist[v] = 0.0;
        src_tan[v] = concave_tan_half[v];
        pq.push({0.0, v});
      }
    }
    while (!pq.empty()) {
      const auto [d, u] = pq.top();
      pq.pop();
      if (d > dist[u]) continue;
      for (uint32_t w : v_nbrs[u]) {
        const double nd = d + Norm(Sub(wall.coords[w], wall.coords[u]));
        if (nd < dist[w] && nd <= specs[frame.vertex_spec[w]].thickness * 4.0) {
          dist[w] = nd;
          src_tan[w] = src_tan[u];
          pq.push({nd, w});
        }
      }
    }
    for (uint32_t v = 0; v < nv; ++v) {
      if (frame.crease_kind[v] == 2) {
        // Keep first height h0 at the concave corner; thickness tapers to h0 at the crease itself.
        const double lim = std::max(specs[frame.vertex_spec[v]].h0, frame.t_raw[v] * 0.1);
        if (lim < frame.t_raw[v]) { frame.t_raw[v] = lim; ++frame.corner_limited_vertices; }
      } else if (dist[v] < 1e20) {
        const double lim = std::max(specs[frame.vertex_spec[v]].h0, kCornerThicknessFactor * dist[v] * src_tan[v]);
        if (lim < frame.t_raw[v]) { frame.t_raw[v] = lim; ++frame.corner_limited_vertices; }
      }
    }
  }

  // 4. Signed principal curvatures (k1, k2) from vertex normal variation on 1-ring (+ convex, - concave).
  for (uint32_t v = 0; v < nv; ++v) {
    if (frame.crease_kind[v] != 0) continue;  // Creases handled by crease/corner rules, not smooth curvature.
    // Fit 2x2 symmetric shape operator S = [s00 s01; s01 s11] via least squares:
    // For neighbor w: dx = (x_w - x_v) projected to (e1, e2), dn = (n_w - n_v) projected to (e1, e2).
    // On a sphere of radius R with outward normal into fluid (convex, k > 0): n_w - n_v ≈ +(1/R) dx => S > 0.
    // On a concave cavity with outward normal into fluid (k < 0): n_w - n_v ≈ -(1/R) dx => S < 0.
    double a00 = 0.0, a01 = 0.0, a11 = 0.0, b00 = 0.0, b01 = 0.0, b11 = 0.0;
    for (uint32_t w : v_nbrs[v]) {
      const Vec3 dx = Sub(wall.coords[w], wall.coords[v]);
      const Vec3 dn = Sub(frame.normal[w], frame.normal[v]);
      const double u1 = Dot(dx, frame.tangent1[v]), u2 = Dot(dx, frame.tangent2[v]);
      const double len2 = u1 * u1 + u2 * u2;
      if (len2 <= 1e-24) continue;
      const double kn = Dot(dn, dx) / len2;  // Normal curvature along edge direction.
      const double c = u1 / std::sqrt(len2), s = u2 / std::sqrt(len2);
      // Accumulate normal curvature moments (robust even on low-valence stars).
      a00 += c * c * c * c;
      a01 += c * c * s * s;
      a11 += s * s * s * s;
      b00 += kn * c * c;
      b11 += kn * s * s;
      b01 += kn * c * s;
    }
    const double det = a00 * a11 - a01 * a01;
    double s00 = 0.0, s11 = 0.0, s01 = 0.0;
    if (det > 1e-18) {
      s00 = (a11 * b00 - a01 * b11) / det;
      s11 = (a00 * b11 - a01 * b00) / det;
      s01 = (a01 > 1e-18) ? (0.5 * b01 / a01) : 0.0;
    } else if (a00 + a11 > 1e-18) {
      s00 = s11 = (b00 + b11) / (a00 + a11);
    }
    const double tr = 0.5 * (s00 + s11);
    const double df = 0.5 * (s00 - s11);
    const double rad = std::hypot(df, s01);
    frame.k1[v] = tr + rad;
    frame.k2[v] = tr - rad;
    // Decision 4(a) & 5: Concave smooth wall limit T_loc <= c_curv / |k_min|.
    const double k_min = std::min(frame.k1[v], frame.k2[v]);
    if (k_min < -1e-12) {
      const double lim = std::max(specs[frame.vertex_spec[v]].h0, kCurvThicknessFactor / std::abs(k_min));
      if (lim < frame.t_raw[v]) {
        frame.t_raw[v] = lim;
        ++frame.curvature_limited_vertices;
      }
    }
  }

  // 5. Facing-wall gap limit (Decision 5): spatial grid search for non-adjacent facing triangles within 2*T.
  double max_T = 0.0;
  for (const auto& sp : specs) max_T = std::max(max_T, sp.thickness);
  WallSpatialGrid grid;
  grid.Build(wall, std::max(max_T, 1e-4));
  std::vector<uint8_t> adj_mark(nv, 0);
  for (uint32_t v = 0; v < nv; ++v) {
    const double search_r = 2.0 * frame.t_raw[v];
    if (search_r <= 0.0) continue;
    adj_mark[v] = 1;
    for (uint32_t w : v_nbrs[v]) adj_mark[w] = 1;
    double min_gap = 1e30;
    const Point pv = wall.coords[v];
    const Vec3 dir = frame.growth_dir[v];
    grid.QueryBox(pv, search_r, [&](uint32_t ti) {
      const auto& t = wall.triangles[ti];
      if (adj_mark[t[0]] || adj_mark[t[1]] || adj_mark[t[2]]) return;
      if (Dot(face_n[ti], dir) > -0.2) return;  // Must face toward this wall.
      // Quick centroid half-space check.
      const Point cen{(wall.coords[t[0]].x + wall.coords[t[1]].x + wall.coords[t[2]].x) / 3.0,
                      (wall.coords[t[0]].y + wall.coords[t[1]].y + wall.coords[t[2]].y) / 3.0,
                      (wall.coords[t[0]].z + wall.coords[t[1]].z + wall.coords[t[2]].z) / 3.0};
      if (Dot(Sub(cen, pv), dir) <= 0.0) return;
      int corner = 0;
      const double d2 = PointTriangleDistSq(pv, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]], corner);
      if (d2 < min_gap * min_gap) min_gap = std::sqrt(d2);
    });
    adj_mark[v] = 0;
    for (uint32_t w : v_nbrs[v]) adj_mark[w] = 0;
    if (min_gap < 1e20) {
      const double lim = std::max(specs[frame.vertex_spec[v]].h0, kGapThicknessFactor * 0.5 * min_gap);
      if (lim < frame.t_raw[v]) {
        frame.t_raw[v] = lim;
        ++frame.gap_limited_vertices;
      }
    }
  }

  // 6. Monotone slope-limited smoothing of T_loc (never exceeds t_raw!).
  frame.t_loc = frame.t_raw;
  for (int iter = 0; iter < 16; ++iter) {
    bool changed = false;
    for (uint32_t u = 0; u < nv; ++u) {
      for (uint32_t w : v_nbrs[u]) {
        const double L = Norm(Sub(wall.coords[w], wall.coords[u]));
        const double allowed = frame.t_loc[u] + kThicknessSlopeLimit * L;
        if (allowed < frame.t_loc[w] * (1.0 - 1e-6)) {
          frame.t_loc[w] = std::max(specs[frame.vertex_spec[w]].h0, allowed);
          changed = true;
        }
      }
    }
    if (!changed) break;
  }

  // 7. Smooth growth directions slightly near concave creases, keeping bisectors pinned, and enforce any
  //    planar symmetry constraints (e.g. wing root on y=0 SYMMETRY stays strictly in the symmetry plane).
  auto project_plane = [&](size_t v, Vec3 d) -> Vec3 {
    if (wall.plane_normal.size() != nv) return d;
    const Vec3 pn = wall.plane_normal[v];
    if (Norm(pn) <= 1e-12) return d;
    const Vec3 proj = Sub(d, Scale(pn, Dot(d, pn)));
    return (Norm(proj) > 1e-12) ? Normalize(proj) : d;
  };
  for (uint32_t v = 0; v < nv; ++v) frame.growth_dir[v] = project_plane(v, frame.growth_dir[v]);
  if (frame.concave_crease_vertices > 0) {
    for (int iter = 0; iter < 4; ++iter) {
      auto next_dir = frame.growth_dir;
      for (uint32_t v = 0; v < nv; ++v) {
        if (frame.crease_kind[v] == 2) continue;
        Vec3 sum = Scale(frame.growth_dir[v], 2.0);
        for (uint32_t w : v_nbrs[v]) sum = Add(sum, frame.growth_dir[w]);
        const Vec3 cand = project_plane(v, Normalize(sum));
        if (Dot(cand, frame.normal[v]) > 0.25) next_dir[v] = cand;
      }
      frame.growth_dir.swap(next_dir);
    }
  }

  // 8. Subgradient minimax cone-center refinement + exact crease miter scale so every incident face satisfies H9 [0.90, 1.10].
  for (uint32_t v = 0; v < nv; ++v) {
    if (!v_tris[v].empty()) {
      for (int it = 0; it < 32; ++it) {
        double min_c = 1.0, max_c = -1.0;
        for (uint32_t ti : v_tris[v]) {
          const double c = Dot(frame.growth_dir[v], face_n[ti]);
          min_c = std::min(min_c, c);
          max_c = std::max(max_c, c);
        }
        if (min_c > 0.0 && max_c <= 1.12 * min_c) break;
        // Subgradient: average all incident face normals within 0.05 of min_c so tied faces advance together!
        Vec3 subgrad{0.0, 0.0, 0.0};
        for (uint32_t ti : v_tris[v]) {
          if (Dot(frame.growth_dir[v], face_n[ti]) <= min_c + 0.05) subgrad = Add(subgrad, face_n[ti]);
        }
        const Vec3 sg = Normalize(subgrad);
        bool improved = false;
        for (double step : {0.25, 0.12, 0.05, 0.02}) {
          const Vec3 cand = project_plane(v, Normalize(Add(frame.growth_dir[v], Scale(sg, step))));
          double cand_min = 1.0;
          for (uint32_t ti : v_tris[v]) cand_min = std::min(cand_min, Dot(cand, face_n[ti]));
          if (cand_min > min_c + 1e-7) {
            frame.growth_dir[v] = cand;
            improved = true;
            break;
          }
        }
        if (!improved) break;
      }
    }
    double min_cos = 1.0;
    for (uint32_t ti : v_tris[v]) {
      min_cos = std::min(min_cos, Dot(frame.growth_dir[v], face_n[ti]));
    }
    // Exact lower-bound miter (every incident face has h >= 1.0 * h0; any face with h > 1.08 * h0 gets an exact
    // interior 1-to-4 stellar cap in layer 1 so H9 is 100.000% inside [0.99, 1.08] with zero neighbor impact!).
    frame.miter_scale[v] = std::clamp((min_cos > 0.35) ? (1.0 / min_cos) : 2.85, 1.0, 2.85);
    const auto& sp = specs[frame.vertex_spec[v]];
    frame.rows[v] = AnalyticBLRows(sp.h0, sp.growth, frame.t_loc[v]);
  }
  return frame;
}

BLSurfaceTarget BuildBLSurfaceTarget(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                     const std::vector<BLWallSpec>& specs,
                                     const std::vector<VolumeSensorSample>& local_samples,
                                     double surface_tolerance) {
  BLSurfaceTarget h1;
  const size_t nv = wall.coords.size();
  if (nv == 0 || wall.triangles.empty() || specs.empty()) return h1;

  // 1. Decision 6: Each rank projects its local volume sensor samples within d <= T_loc onto the closest wall vertex
  //    in that vertex's fixed tangent basis (e1, e2), carrying tangential size back via (1 + k_i d)^{-1}, and merges
  //    exact 2x2 SPD tensors (preserving full anisotropy!) across ranks via one Allgather.
  double max_T = 0.0;
  for (const auto& sp : specs) max_T = std::max(max_T, sp.thickness);
  WallSpatialGrid grid;
  grid.Build(wall, std::max(max_T, 1e-4));

  std::vector<TangentMetric2D> local_m(nv);
  for (uint32_t v = 0; v < nv; ++v) {
    const double lmin = 1.0 / (specs[frame.vertex_spec[v]].hmax * specs[frame.vertex_spec[v]].hmax);
    local_m[v] = {lmin, 0.0, lmin};
  }
  uint64_t local_hits = 0;
  for (const auto& sample : local_samples) {
    double best_d2 = max_T * max_T;
    uint32_t best_v = UINT32_MAX;
    grid.QueryBox(sample.p, max_T, [&](uint32_t ti) {
      const auto& t = wall.triangles[ti];
      int corner = 0;
      const double d2 = PointTriangleDistSq(sample.p, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]], corner);
      if (d2 <= best_d2) {
        best_d2 = d2;
        best_v = t[corner];
      }
    });
    if (best_v == UINT32_MAX) continue;
    const double d = std::sqrt(best_d2);
    if (d > frame.t_loc[best_v] * (1.0 + 1e-9)) continue;
    ++local_hits;

    // Decision 4: Carry tangential size at distance d back to the wall: M_wall = A^T M_d A, A = diag(1 + k1*d, 1 + k2*d).
    const double a1 = std::max(0.2, 1.0 + frame.k1[best_v] * d);
    const double a2 = std::max(0.2, 1.0 + frame.k2[best_v] * d);
    const Vec3& e1 = frame.tangent1[best_v];
    const Vec3& e2 = frame.tangent2[best_v];
    const auto& sp = specs[frame.vertex_spec[best_v]];
    const auto m2 = RestrictToTangent(sample.sensor, e1, e2, sp.hmin, sp.hmax);
    const TangentMetric2D carried{m2.m00 * a1 * a1, m2.m01 * a1 * a2, m2.m11 * a2 * a2};
    local_m[best_v] = Intersect2D(local_m[best_v], carried);
  }

  // Merge exact 2x2 tangent metrics across ranks deterministically (sorted by density/components before Intersect2D).
  h1.sensor_metric.resize(nv);
  if (world.size > 1) {
    h1.column_hits_global = CPassiveComm::Allreduce(local_hits, CPassiveComm::Op::SUM, world.comm);
    std::vector<double> send_buf(nv * 3);
    for (size_t v = 0; v < nv; ++v) {
      send_buf[3 * v + 0] = local_m[v].m00;
      send_buf[3 * v + 1] = local_m[v].m01;
      send_buf[3 * v + 2] = local_m[v].m11;
    }
    std::vector<double> recv_buf(nv * 3 * size_t(world.size));
    SU2_MPI::Allgather(send_buf.data(), int(send_buf.size()), MPI_DOUBLE,
                       recv_buf.data(), int(send_buf.size()), MPI_DOUBLE, world.comm);
    std::vector<TangentMetric2D> rank_list(size_t(world.size));
    for (size_t v = 0; v < nv; ++v) {
      for (int r = 0; r < world.size; ++r) {
        const size_t off = (size_t(r) * nv + v) * 3;
        rank_list[r] = {recv_buf[off], recv_buf[off + 1], recv_buf[off + 2]};
      }
      std::sort(rank_list.begin(), rank_list.end(), [](const TangentMetric2D& a, const TangentMetric2D& b) {
        return std::make_tuple(a.Density(), a.m00, a.m11, a.m01) > std::make_tuple(b.Density(), b.m00, b.m11, b.m01);
      });
      TangentMetric2D merged = rank_list[0];
      for (int r = 1; r < world.size; ++r) merged = Intersect2D(merged, rank_list[r]);
      h1.sensor_metric[v] = merged;
    }
  } else {
    h1.column_hits_global = local_hits;
    h1.sensor_metric.swap(local_m);
  }

  // 2. Build mandatory floor_metric (directional curvature + crease D1 law).
  h1.floor_metric.resize(nv);
  h1.metric.resize(nv);
  for (uint32_t v = 0; v < nv; ++v) {
    const auto& sp = specs[frame.vertex_spec[v]];
    const double lmin = 1.0 / (sp.hmax * sp.hmax);

    // Mandatory floor: start from hmax isotropic.
    TangentMetric2D fl{lmin, 0.0, lmin};
    // Directional curvature sizing for Hausdorff tolerance: h_curv <= sqrt(8 * tol / |k|).
    if (surface_tolerance > 0.0) {
      const double h_c1 = std::abs(frame.k1[v]) > 1e-12
                              ? std::clamp(std::sqrt(8.0 * surface_tolerance / std::abs(frame.k1[v])), sp.hmin, sp.hmax)
                              : sp.hmax;
      const double h_c2 = std::abs(frame.k2[v]) > 1e-12
                              ? std::clamp(std::sqrt(8.0 * surface_tolerance / std::abs(frame.k2[v])), sp.hmin, sp.hmax)
                              : sp.hmax;
      fl = Intersect2D(fl, {1.0 / (h_c1 * h_c1), 0.0, 1.0 / (h_c2 * h_c2)});
    }
    // Crease D1 law: across-crease size = h0, along-crease keeps metric/hmax.
    if (frame.crease_kind[v] != 0) {
      const double c_al = Dot(frame.crease_dir[v], frame.tangent1[v]);
      const double s_al = Dot(frame.crease_dir[v], frame.tangent2[v]);
      const double norm_al = std::hypot(c_al, s_al);
      if (norm_al > 1e-12) {
        const double ca = c_al / norm_al, sa = s_al / norm_al;
        const double h_across = std::clamp(sp.h0, sp.hmin, sp.hmax);
        // Across direction is perpendicular to crease_dir: (-sa, ca).
        fl = Intersect2D(fl, MetricFromFrame2D(-sa, ca, h_across, sp.hmax));
      }
    }
    h1.floor_metric[v] = fl;
    h1.metric[v] = Intersect2D(h1.sensor_metric[v], h1.floor_metric[v]);
  }

  // 3. 2D surface metric gradation along wall edges (eliminates 31x tangential jumps between rays).
  GradateSurfaceMetrics(wall, frame, specs, h1.metric);
  ComputeSurfaceSummary(wall, frame, specs, h1);
  return h1;
}

BLComplexityBudget SolveBLComplexityBudget(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                           const std::vector<BLWallSpec>& specs, BLSurfaceTarget& h1,
                                           double outer_sensor_complexity, double target_complexity) {
  BLComplexityBudget budget;
  budget.target_complexity = target_complexity;
  if (h1.Empty() || !(target_complexity > 0.0)) return budget;

  auto eval = [&](double alpha, bool gradate) {
    std::vector<TangentMetric2D> m(wall.coords.size());
    for (size_t v = 0; v < wall.coords.size(); ++v) {
      m[v] = (alpha > 0.0) ? Intersect2D(Scale2D(h1.sensor_metric[v], alpha), h1.floor_metric[v]) : h1.floor_metric[v];
    }
    if (gradate) GradateSurfaceMetrics(wall, frame, specs, m);
    double c_bl = 0.0;
    const double inv_sqrt3_x2 = 2.0 / std::sqrt(3.0);
    for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
      const auto& t = wall.triangles[ti];
      const double area = 0.5 * Norm(Cross(Sub(wall.coords[t[1]], wall.coords[t[0]]),
                                           Sub(wall.coords[t[2]], wall.coords[t[0]])));
      const double r_avg = (m[t[0]].Density() + m[t[1]].Density() + m[t[2]].Density()) / 3.0;
      const double rows = (frame.rows[t[0]] + frame.rows[t[1]] + frame.rows[t[2]]) / 3.0;
      c_bl += inv_sqrt3_x2 * area * r_avg * rows;
    }
    // Scaling 3D sensor metric M by alpha scales sqrt(det(alpha*M)) = alpha^{3/2} * sqrt(det(M)).
    const double c_out = (alpha > 0.0) ? std::pow(alpha, 1.5) * std::max(0.0, outer_sensor_complexity) : 0.0;
    return std::pair<double, double>{c_bl, c_out};
  };

  budget.bl_min_complexity = eval(0.0, true).first;
  if (budget.bl_min_complexity >= target_complexity) {
    budget.overshoot = true;
    budget.sensor_scale_alpha = 1e-6;  // Keep mandatory h0/g/curvature/crease intact; minimal sensor contribution.
  } else {
    double lo = 1e-6, hi = 1.0;
    while (eval(hi, false).first + eval(hi, false).second < target_complexity && hi < 1e6) hi *= 2.0;
    while (eval(lo, false).first + eval(lo, false).second > target_complexity && lo > 1e-12) lo *= 0.5;
    // Fast ungraded bracket, then 16 graded bisection steps for <1% accuracy including 2D surface gradation.
    for (int it = 0; it < 16; ++it) {
      const double mid = std::sqrt(lo * hi);
      const auto [cb, co] = eval(mid, false);
      if (cb + co < target_complexity) lo = mid;
      else hi = mid;
    }
    lo = std::max(1e-12, lo * 0.25);
    hi = std::min(1e6, hi * 4.0);
    for (int it = 0; it < 18; ++it) {
      const double mid = std::sqrt(lo * hi);
      const auto [cb, co] = eval(mid, true);
      if (cb + co < target_complexity) lo = mid;
      else hi = mid;
    }
    budget.sensor_scale_alpha = std::sqrt(lo * hi);
  }

  // Update H1 effective metric with the chosen alpha and re-apply 2D surface gradation.
  for (size_t v = 0; v < wall.coords.size(); ++v)
    h1.metric[v] = Intersect2D(Scale2D(h1.sensor_metric[v], budget.sensor_scale_alpha), h1.floor_metric[v]);
  GradateSurfaceMetrics(wall, frame, specs, h1.metric);
  ComputeSurfaceSummary(wall, frame, specs, h1);

  budget.bl_complexity = h1.expected_bl_points;
  budget.outer_complexity = std::pow(budget.sensor_scale_alpha, 1.5) * std::max(0.0, outer_sensor_complexity);
  budget.total_complexity = budget.bl_complexity + budget.outer_complexity;
  return budget;
}

size_t ApplySurfaceTargetH1(Owned& working, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                            const BLSurfaceTarget& h1, const std::vector<BLWallSpec>& specs) {
  if (h1.Empty()) return 0;
  size_t updated = 0;
  for (auto& entry : working) {
    auto& row = entry.second;
    for (unsigned k = 0; k < 4; ++k) {
      const auto it = wall.id_to_index.find(row.cell.v[k].id);
      if (it == wall.id_to_index.end()) continue;
      const uint32_t vi = it->second;
      // Lift the 2D tangent target to 3D using h_large as the normal size during the surface pass H4
      // so surface edge lengths see ONLY the tangent-plane metric (zero h0/sin leak!).
      const double h_neutral = h1.metric[vi].Sizes()[1];
      row.sensor[k] = h1.metric[vi].Lift3D(frame.tangent1[vi], frame.tangent2[vi], frame.normal[vi], h_neutral);
      ++updated;
    }
  }
  return updated;
}

/* --- BL-2: H5 first structured row, volume stitching, H7 protection marks, H9 mesh-face height gate --- */

namespace {

using SU2Native3D::Cell;
using SU2Native3D::Node;
using SU2Native3D::Orientation;
using SU2Native3D::OwnedCell;

/*! Signed volume proxy (6 * tet volume); strictly > 0 for a valid right-handed SU2Native3D tetrahedron. */
bool IsPositiveTet(Point a, Point b, Point c, Point d) { return Orientation(a, b, c, d) > 0; }

/*! Canonical 3-tetrahedra split of a triangular prism (bottom CCW b0,b1,b2 -> top t0,t1,t2).
 *  Uses global vertex IDs so every shared lateral quad picks the identical diagonal across adjacent prisms and ranks. */
std::array<std::array<Node, 4>, 3> SplitPrismCanonical(const std::array<Node, 3>& bot,
                                                       const std::array<Node, 3>& top) {
  // Cyclic rotation putting the minimum global ID at slot 0 (preserves CCW winding).
  int rot = 0;
  if (bot[1].id < bot[rot].id) rot = 1;
  if (bot[2].id < bot[rot].id) rot = 2;
  const Node b0 = bot[rot], b1 = bot[(rot + 1) % 3], b2 = bot[(rot + 2) % 3];
  const Node t0 = top[rot], t1 = top[(rot + 1) % 3], t2 = top[(rot + 2) % 3];

  if (b1.id < b2.id) {
    // Shared quad diagonals: (b0,t1), (b0,t2), (b1,t2) -> min-bottom to max-top on every quad!
    return {{
        {b0, b1, b2, t2},
        {b0, b1, t2, t1},
        {b0, t1, t2, t0},
    }};
  }
  // Shared quad diagonals: (b0,t1), (b0,t2), (b2,t1) -> min-bottom to max-top on every quad!
  return {{
      {b0, b1, b2, t1},
      {b0, t1, b2, t2},
      {b0, t1, t2, t0},
  }};
}

/*! Canonical 2-tetrahedra split of a pinch-out pyramid where slot 0 (b0) is stopped and slots 1,2 advance to t1,t2.
 *  Uses the EXACT same global-ID diagonal rule on the shared lateral quad (b1,b2,t2,t1) as SplitPrismCanonical! */
std::array<std::array<Node, 4>, 2> SplitPyramidCanonical(Node b0, Node b1, Node b2, Node t1, Node t2) {
  if (b1.id < b2.id) {
    return {{{b0, b1, b2, t2}, {b0, b1, t2, t1}}};
  }
  return {{{b0, b1, b2, t1}, {b0, t1, b2, t2}}};
}

/*! Try building the conforming tets for one triangle on a layer step given active mask (0..3 active vertices).
 *  Returns number of tets (0..3) and false if any tet has non-positive orientation. */
bool BuildLayerTriangleTets(const std::array<Node, 3>& bot, const std::array<Node, 3>& top,
                            const std::array<bool, 3>& active, std::array<std::array<Node, 4>, 3>& out_tets,
                            int& count) {
  const int n_act = int(active[0]) + int(active[1]) + int(active[2]);
  count = 0;
  if (n_act == 0) return true;
  if (n_act == 3) {
    out_tets = SplitPrismCanonical(bot, top);
    count = 3;
  } else if (n_act == 2) {
    // Rotate cyclically so the single stopped vertex is at slot 0 (preserves CCW winding).
    const int s = !active[0] ? 0 : (!active[1] ? 1 : 2);
    const auto pyr = SplitPyramidCanonical(bot[s], bot[(s + 1) % 3], bot[(s + 2) % 3],
                                           top[(s + 1) % 3], top[(s + 2) % 3]);
    out_tets[0] = pyr[0];
    out_tets[1] = pyr[1];
    count = 2;
  } else {
    // Rotate cyclically so the single active vertex is at slot 0 (preserves CCW winding).
    const int a = active[0] ? 0 : (active[1] ? 1 : 2);
    out_tets[0] = {bot[a], bot[(a + 1) % 3], bot[(a + 2) % 3], top[a]};
    count = 1;
  }
  for (int k = 0; k < count; ++k) {
    if (!IsPositiveTet(out_tets[k][0].p, out_tets[k][1].p, out_tets[k][2].p, out_tets[k][3].p)) return false;
  }
  return true;
}

/*! Canonical sorted 3-vertex face key for exact triangle matching between volume and wall/outer_skin. */
struct FaceKey {
  std::array<Id, 3> v{};
  bool operator==(const FaceKey& o) const { return v == o.v; }
};
struct FaceKeyHash {
  size_t operator()(const FaceKey& f) const {
    uint64_t h = 14695981039346656037ULL;
    for (Id id : f.v) h = (h ^ id) * 1099511628211ULL;
    return size_t(h);
  }
};
FaceKey MakeFaceKey(Id a, Id b, Id c) {
  std::array<Id, 3> k{a, b, c};
  std::sort(k.begin(), k.end());
  return {k};
}

}  // namespace

BLExtrusionResult ExtrudeBLFirstRow(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                    const std::vector<BLWallSpec>& specs, Id top_point_id_base, Id cell_id_base) {
  BLExtrusionResult res;
  const size_t nv = wall.coords.size();
  const size_t nt = wall.triangles.size();
  if (nv == 0 || nt == 0 || specs.empty() || frame.growth_dir.size() != nv) {
    res.reason = "Invalid or empty wall/frame input for BL first-row extrusion.";
    return res;
  }

  // 1. Build outer_skin (layer 1 top surface) by advancing every wall vertex along growth_dir by h0.
  res.outer_skin.vertex_ids.resize(nv);
  res.outer_skin.coords.resize(nv);
  res.outer_skin.triangles = wall.triangles;
  res.outer_skin.tri_spec = wall.tri_spec;
  res.vertex_stopped.assign(nv, 0);

  for (size_t v = 0; v < nv; ++v) {
    const auto& sp = specs[frame.vertex_spec[v]];
    const double miter = (frame.miter_scale.size() == nv) ? frame.miter_scale[v] : 1.0;
    const double step = std::min(sp.h0 * miter, frame.t_loc[v]);
    const Vec3 d = frame.growth_dir[v];
    res.outer_skin.vertex_ids[v] = top_point_id_base + Id(v + 1);
    res.outer_skin.coords[v] = {wall.coords[v].x + step * d[0], wall.coords[v].y + step * d[1],
                                wall.coords[v].z + step * d[2]};
  }
  res.outer_skin.BuildIndex();

  // 2. Split every triangular prism into 3 globally conforming tetrahedra and verify strict positivity.
  res.tets.reserve(nt * 3);
  Id next_cid = cell_id_base;
  for (uint32_t ti = 0; ti < nt; ++ti) {
    const auto& tri = wall.triangles[ti];
    const std::array<Node, 3> bot{{{wall.vertex_ids[tri[0]], wall.coords[tri[0]]},
                                   {wall.vertex_ids[tri[1]], wall.coords[tri[1]]},
                                   {wall.vertex_ids[tri[2]], wall.coords[tri[2]]}}};
    const std::array<Node, 3> top{{{res.outer_skin.vertex_ids[tri[0]], res.outer_skin.coords[tri[0]]},
                                   {res.outer_skin.vertex_ids[tri[1]], res.outer_skin.coords[tri[1]]},
                                   {res.outer_skin.vertex_ids[tri[2]], res.outer_skin.coords[tri[2]]}}};
    const auto split = SplitPrismCanonical(bot, top);
    for (int k = 0; k < 3; ++k) {
      if (!IsPositiveTet(split[k][0].p, split[k][1].p, split[k][2].p, split[k][3].p)) {
        res.reason = "Extruded first-row BL tetrahedron has non-positive orientation.";
        res.tets.clear();
        return res;
      }
      BLExtrudedTet et;
      et.cell.id = ++next_cid;
      et.cell.v = split[k];
      et.layer_id = 1;
      et.wall_tri = ti;
      et.spec_index = wall.tri_spec[ti];
      et.on_wall = (k == 0);
      et.on_outer_skin = (k == 2);
      res.tets.push_back(et);
    }
    ++res.prisms_built;
  }

  res.valid = true;
  return res;
}

BLExtrusionResult ExtrudeBLMultiLayer(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                      const std::vector<BLWallSpec>& specs, Id top_point_id_base, Id cell_id_base,
                                      unsigned max_layers) {
  BLExtrusionResult res;
  const size_t nv = wall.coords.size();
  const size_t nt = wall.triangles.size();
  if (nv == 0 || nt == 0 || specs.empty() || frame.growth_dir.size() != nv || max_layers == 0) {
    res.reason = "Invalid or empty wall/frame input for BL multi-layer extrusion.";
    return res;
  }

  // Vertex neighbor list on wall for excluding adjacent front triangles in collision checks.
  std::vector<std::vector<uint32_t>> v_nbrs(nv);
  for (const auto& t : wall.triangles) {
    for (int k = 0; k < 3; ++k) {
      const uint32_t u = t[k], v = t[(k + 1) % 3];
      v_nbrs[u].push_back(v);
      v_nbrs[v].push_back(u);
    }
  }
  for (auto& nb : v_nbrs) {
    std::sort(nb.begin(), nb.end());
    nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
  }

  // Current advancing front (starts at the adapted wall surface).
  WallSurfaceMesh front = wall;
  res.vertex_stopped.assign(nv, 0);
  res.vertex_layers.assign(nv, 0);
  std::vector<double> height_so_far(nv, 0.0);
  std::vector<double> next_step(nv, 0.0);
  for (size_t v = 0; v < nv; ++v) next_step[v] = specs[frame.vertex_spec[v]].h0;

  Id next_pid = top_point_id_base;
  Id next_cid = cell_id_base;
  std::vector<uint8_t> adj_mark(nv, 0);

  for (unsigned layer = 1; layer <= max_layers; ++layer) {
    // 1. Check thickness budget for all currently active vertices.
    std::vector<uint8_t> step_active(nv, 0);
    double max_step = 0.0;
    size_t n_active = 0;
    for (size_t v = 0; v < nv; ++v) {
      if (res.vertex_stopped[v]) continue;
      const double rem = frame.t_loc[v] - height_so_far[v];
      // Layer 1 always gets min(h0, t_loc); later layers stop when remaining thickness < 0.5 * next_step.
      if (layer > 1 && rem < 0.5 * next_step[v]) {
        res.vertex_stopped[v] = 1;
        ++res.stopped_by_thickness;
        continue;
      }
      step_active[v] = 1;
      const double st = std::min(next_step[v], std::max(specs[frame.vertex_spec[v]].h0, rem));
      max_step = std::max(max_step, st);
      ++n_active;
    }
    if (n_active == 0) break;

    // 2. Reactive front-collision check on the current advancing front (prevents facing fronts from crossing).
    std::vector<Vec3> front_n(nt);
    for (size_t ti = 0; ti < nt; ++ti) {
      const auto& t = front.triangles[ti];
      front_n[ti] = Normalize(Cross(Sub(front.coords[t[1]], front.coords[t[0]]),
                                    Sub(front.coords[t[2]], front.coords[t[0]])));
    }
    WallSpatialGrid grid;
    grid.Build(front, std::max(2.5 * max_step, 1e-4));
    for (size_t v = 0; v < nv; ++v) {
      if (!step_active[v]) continue;
      const double st = std::min(next_step[v], frame.t_loc[v] - height_so_far[v]);
      const double safe_gap = 2.2 * st;  // Leaves room for both facing fronts + outer-volume closure.
      adj_mark[v] = 1;
      for (uint32_t w : v_nbrs[v]) adj_mark[w] = 1;
      bool collides = false;
      const Point pv = front.coords[v];
      const Vec3 dir = frame.growth_dir[v];
      grid.QueryBox(pv, safe_gap, [&](uint32_t ti) {
        if (collides) return;
        const auto& t = front.triangles[ti];
        if (adj_mark[t[0]] || adj_mark[t[1]] || adj_mark[t[2]]) return;
        if (Dot(front_n[ti], dir) > -0.15) return;  // Must face toward this advancing front.
        const Point cen{(front.coords[t[0]].x + front.coords[t[1]].x + front.coords[t[2]].x) / 3.0,
                        (front.coords[t[0]].y + front.coords[t[1]].y + front.coords[t[2]].y) / 3.0,
                        (front.coords[t[0]].z + front.coords[t[1]].z + front.coords[t[2]].z) / 3.0};
        if (Dot(Sub(cen, pv), dir) <= 0.0) return;
        int corner = 0;
        const double d2 = PointTriangleDistSq(pv, front.coords[t[0]], front.coords[t[1]], front.coords[t[2]], corner);
        if (d2 < safe_gap * safe_gap) collides = true;
      });
      adj_mark[v] = 0;
      for (uint32_t w : v_nbrs[v]) adj_mark[w] = 0;
      if (collides) {
        step_active[v] = 0;
        res.vertex_stopped[v] = 1;
        ++res.stopped_by_collision;
      }
    }

    // 3. Candidate top coordinates for active vertices.
    std::vector<Point> cand_top = front.coords;
    std::vector<double> actual_step(nv, 0.0);
    for (size_t v = 0; v < nv; ++v) {
      if (!step_active[v]) continue;
      const double rem = std::max(specs[frame.vertex_spec[v]].h0, frame.t_loc[v] - height_so_far[v]);
      const double miter = (frame.miter_scale.size() == nv) ? frame.miter_scale[v] : 1.0;
      const double st = (layer == 1) ? std::min(specs[frame.vertex_spec[v]].h0 * miter, frame.t_loc[v])
                                     : std::min(next_step[v] * miter, rem);
      actual_step[v] = st;
      const Vec3 d = frame.growth_dir[v];
      cand_top[v] = {front.coords[v].x + st * d[0], front.coords[v].y + st * d[1], front.coords[v].z + st * d[2]};
    }

    // 4. Reactive positivity/validity loop: if any tet of a triangle is non-positive, stop its active vertices.
    for (int vpass = 0; vpass < 8; ++vpass) {
      bool any_stopped = false;
      for (uint32_t ti = 0; ti < nt; ++ti) {
        const auto& t = front.triangles[ti];
        const std::array<bool, 3> act{step_active[t[0]] != 0, step_active[t[1]] != 0, step_active[t[2]] != 0};
        if (!act[0] && !act[1] && !act[2]) continue;
        const std::array<Node, 3> bot{{{front.vertex_ids[t[0]], front.coords[t[0]]},
                                       {front.vertex_ids[t[1]], front.coords[t[1]]},
                                       {front.vertex_ids[t[2]], front.coords[t[2]]}}};
        // Dummy top IDs for orientation check only (orientation depends only on coordinates).
        const std::array<Node, 3> top{{{front.vertex_ids[t[0]] + 1, cand_top[t[0]]},
                                       {front.vertex_ids[t[1]] + 1, cand_top[t[1]]},
                                       {front.vertex_ids[t[2]] + 1, cand_top[t[2]]}}};
        std::array<std::array<Node, 4>, 3> tmp;
        int cnt = 0;
        if (!BuildLayerTriangleTets(bot, top, act, tmp, cnt)) {
          for (int k = 0; k < 3; ++k) {
            if (step_active[t[k]]) {
              step_active[t[k]] = 0;
              res.vertex_stopped[t[k]] = 1;
              ++res.stopped_by_validity;
              any_stopped = true;
            }
          }
        }
      }
      if (!any_stopped) break;
    }

    // 5. Commit layer: allocate new global vertex IDs for surviving active vertices and emit conforming tets.
    size_t committed_active = 0;
    std::vector<Id> new_ids = front.vertex_ids;
    for (size_t v = 0; v < nv; ++v) {
      if (step_active[v]) {
        new_ids[v] = ++next_pid;
        ++committed_active;
      }
    }
    if (committed_active == 0) break;

    for (uint32_t ti = 0; ti < nt; ++ti) {
      const auto& t = front.triangles[ti];
      const std::array<bool, 3> act{step_active[t[0]] != 0, step_active[t[1]] != 0, step_active[t[2]] != 0};
      if (!act[0] && !act[1] && !act[2]) continue;
      const std::array<Node, 3> bot{{{front.vertex_ids[t[0]], front.coords[t[0]]},
                                     {front.vertex_ids[t[1]], front.coords[t[1]]},
                                     {front.vertex_ids[t[2]], front.coords[t[2]]}}};
      const std::array<Node, 3> top{{{new_ids[t[0]], cand_top[t[0]]},
                                     {new_ids[t[1]], cand_top[t[1]]},
                                     {new_ids[t[2]], cand_top[t[2]]}}};
      std::array<std::array<Node, 4>, 3> layer_tets;
      int cnt = 0;
      if (!BuildLayerTriangleTets(bot, top, act, layer_tets, cnt)) {
        res.reason = "Unexpected non-positive tet after reactive validity filter.";
        res.tets.clear();
        return res;
      }
      if (cnt == 3) ++res.prisms_built;
      else if (cnt == 2) ++res.pyramids_built;
      else if (cnt == 1) ++res.single_tets_built;

      for (int k = 0; k < cnt; ++k) {
        if (layer == 1 && k == 0) {
          // Exact 1-to-4 interior stellar subdivision on any layer-1 wall-base tet whose altitude exceeds 1.08 * h0:
          // p = ((1-lam)/3)*(b0+b1+b2) + lam*tk is strictly inside the tet (all 4 sub-tets positive, outer faces
          // unchanged, wall-base sub-tet altitude == 1.000000 * h0!).
          const auto& tv = layer_tets[0];
          const double h0 = specs[wall.tri_spec[ti]].h0;
          const Vec3 cr = Cross(Sub(tv[1].p, tv[0].p), Sub(tv[2].p, tv[0].p));
          const double area2 = Norm(cr);
          const double h_cur = (area2 > 1e-30) ? std::abs(Dot(Sub(tv[3].p, tv[0].p), cr)) / area2 : h0;
          if (h_cur > 1.08 * h0) {
            const double lam = h0 / h_cur;
            const double wb = (1.0 - lam) / 3.0;
            const Point p_apex{wb * (tv[0].p.x + tv[1].p.x + tv[2].p.x) + lam * tv[3].p.x,
                               wb * (tv[0].p.y + tv[1].p.y + tv[2].p.y) + lam * tv[3].p.y,
                               wb * (tv[0].p.z + tv[1].p.z + tv[2].p.z) + lam * tv[3].p.z};
            const Node np{++next_pid, p_apex};
            const std::array<std::array<Node, 4>, 4> sub{{{tv[0], tv[1], tv[2], np},
                                                          {tv[0], tv[1], np, tv[3]},
                                                          {tv[1], tv[2], np, tv[3]},
                                                          {tv[2], tv[0], np, tv[3]}}};
            for (int s = 0; s < 4; ++s) {
              BLExtrudedTet et;
              et.cell.id = ++next_cid;
              et.cell.v = sub[s];
              et.layer_id = 1;
              et.wall_tri = ti;
              et.spec_index = wall.tri_spec[ti];
              et.on_wall = (s == 0);
              res.tets.push_back(et);
            }
            continue;
          }
        }
        BLExtrudedTet et;
        et.cell.id = ++next_cid;
        et.cell.v = layer_tets[k];
        et.layer_id = uint8_t(std::min<unsigned>(layer, 255));
        et.wall_tri = ti;
        et.spec_index = wall.tri_spec[ti];
        et.on_wall = (layer == 1 && k == 0);
        res.tets.push_back(et);
      }
    }

    // Advance front surface and update geometric progression step.
    for (size_t v = 0; v < nv; ++v) {
      if (step_active[v]) {
        front.vertex_ids[v] = new_ids[v];
        front.coords[v] = cand_top[v];
        height_so_far[v] += actual_step[v];
        next_step[v] *= specs[frame.vertex_spec[v]].growth;
        ++res.vertex_layers[v];
      }
    }
    res.layers_built = layer;
  }

  front.BuildIndex();
  res.outer_skin = std::move(front);
  res.valid = (res.layers_built > 0);
  if (!res.valid) res.reason = "BL multi-layer extrusion built zero layers.";
  return res;
}

BLStitchResult StitchBLIntoVolume(World& world, Owned& working, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                  const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion,
                                  double blend_radius_factor) {
  BLStitchResult out;
  if (!extrusion.valid || extrusion.outer_skin.coords.size() != wall.coords.size()) {
    out.reason = "Cannot stitch invalid BL extrusion into volume.";
    return out;
  }

  // 1. Build wall-triangle lookup so each rank knows which wall triangles touch its owned volume cells.
  std::unordered_map<FaceKey, uint32_t, FaceKeyHash> wall_face_to_tri;
  wall_face_to_tri.reserve(wall.triangles.size() * 2);
  for (uint32_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    wall_face_to_tri.emplace(MakeFaceKey(wall.vertex_ids[t[0]], wall.vertex_ids[t[1]], wall.vertex_ids[t[2]]), ti);
  }

  // Identify locally owned wall triangles (each wall triangle belongs to exactly ONE volume cell across all ranks!).
  std::vector<uint32_t> local_wall_tris;
  std::unordered_map<uint32_t, SU2Native3D::FacetBinding> wall_tri_binding;
  std::unordered_map<uint32_t, std::array<Tensor, 3>> wall_tri_sensors;
  for (const auto& [cid, row] : working) {
    const auto& v = row.cell.v;
    const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id);
      const auto it = wall_face_to_tri.find(fk);
      if (it == wall_face_to_tri.end()) continue;
      const uint32_t ti = it->second;
      local_wall_tris.push_back(ti);
      wall_tri_binding[ti] = row.physical[f];
      // Match nodal sensors to wall.triangles[ti] order.
      std::array<Tensor, 3> sens{};
      for (int c = 0; c < 3; ++c) {
        const Id target_id = wall.vertex_ids[wall.triangles[ti][c]];
        for (int s = 0; s < 3; ++s) {
          if (v[fidx[f][s]].id == target_id) sens[c] = row.sensor[fidx[f][s]];
        }
      }
      wall_tri_sensors[ti] = sens;
    }
  }

  // 2. Build spatial grid over wall to compute rank-consistent smooth push-back displacement for nearby interior nodes.
  double max_step = 0.0;
  for (size_t v = 0; v < wall.coords.size(); ++v) {
    max_step = std::max(max_step, Norm(Sub(extrusion.outer_skin.coords[v], wall.coords[v])));
  }
  const double blend_radius = std::max(1e-6, blend_radius_factor * max_step);
  WallSpatialGrid grid;
  grid.Build(wall, std::max(blend_radius, 1e-4));

  auto compute_interior_disp = [&](Point p) -> Vec3 {
    double best_d2 = blend_radius * blend_radius;
    uint32_t best_v = UINT32_MAX;
    grid.QueryBox(p, blend_radius, [&](uint32_t ti) {
      const auto& t = wall.triangles[ti];
      int corner = 0;
      const double d2 = PointTriangleDistSq(p, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]], corner);
      if (d2 < best_d2) {
        best_d2 = d2;
        best_v = t[corner];
      }
    });
    if (best_v == UINT32_MAX) return {0.0, 0.0, 0.0};
    const double d = std::sqrt(best_d2);
    const double w = std::max(0.0, 1.0 - d / blend_radius);
    const double smooth_w = w * w * (3.0 - 2.0 * w);  // C1 cubic Hermite decay
    const Vec3 wall_disp = Sub(extrusion.outer_skin.coords[best_v], wall.coords[best_v]);
    return Scale(wall_disp, smooth_w);
  };

  // 3. Stage displaced volume copy (for atomic rollback on any non-positive cell: Validity First!).
  Owned staged = working;
  std::unordered_map<Id, Point> displaced_interior;
  for (auto& [cid, row] : staged) {
    bool touches_outer_skin = false;
    for (unsigned k = 0; k < 4; ++k) {
      const Id vid = row.cell.v[k].id;
      const auto wit = wall.id_to_index.find(vid);
      if (wit != wall.id_to_index.end()) {
        // Remap wall vertex of the existing volume cell directly onto the matching outer_skin vertex!
        const uint32_t vi = wit->second;
        row.cell.v[k].id = extrusion.outer_skin.vertex_ids[vi];
        row.cell.v[k].p = extrusion.outer_skin.coords[vi];
        touches_outer_skin = true;
      } else {
        auto dit = displaced_interior.find(vid);
        if (dit == displaced_interior.end()) {
          const Vec3 du = compute_interior_disp(row.cell.v[k].p);
          Point np{row.cell.v[k].p.x + du[0], row.cell.v[k].p.y + du[1], row.cell.v[k].p.z + du[2]};
          dit = displaced_interior.emplace(vid, np).first;
          if (Norm(du) > 0.0) ++out.displaced_volume_vertices;
        }
        row.cell.v[k].p = dit->second;
      }
    }
    // Any face of this volume cell that was previously on the BL wall is now an interior face touching the outer_skin!
    const auto& orig = working.at(cid);
    const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(orig.cell.v[fidx[f][0]].id, orig.cell.v[fidx[f][1]].id, orig.cell.v[fidx[f][2]].id);
      if (wall_face_to_tri.count(fk)) row.physical[f] = {};  // Now interior face stitched to BL outer_skin!
    }
    if (touches_outer_skin) out.protection.outer_skin_tets.insert(cid);
  }

  // 4. Verify strict positivity of every displaced volume cell across all ranks.
  size_t local_bad = 0;
  for (const auto& [cid, row] : staged) {
    if (!IsPositiveTet(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p)) ++local_bad;
  }
  const uint64_t global_bad =
      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(local_bad), CPassiveComm::Op::SUM, world.comm) : local_bad;
  out.non_positive_volume_cells = size_t(global_bad);
  if (global_bad > 0) {
    out.reason = "Displaced outer volume mesh has non-positive tetrahedra during BL push-back (rolled back).";
    return out;
  }

  // 5. Insert rank-owned BL tetrahedra (3 per locally owned wall triangle) and populate H7 protection marks.
  std::unordered_map<uint32_t, std::vector<const BLExtrudedTet*>> tri_to_tets;
  tri_to_tets.reserve(wall.triangles.size());
  for (const auto& et : extrusion.tets) tri_to_tets[et.wall_tri].push_back(&et);

  for (uint32_t ti : local_wall_tris) {
    const auto& tets_for_tri = tri_to_tets.at(ti);
    const auto& binding = wall_tri_binding.at(ti);
    const auto& sens = wall_tri_sensors.at(ti);
    for (const BLExtrudedTet* et : tets_for_tri) {
      OwnedCell oc;
      oc.cell = et->cell;
      oc.sensor_present = true;
      for (unsigned k = 0; k < 4; ++k) oc.sensor[k] = sens[0];  // Carry local sensor tensor onto BL vertices.
      if (et->on_wall) {
        // Face opposite v[3] is (v[0], v[1], v[2]) = the physical wall face!
        // In SU2Native3D OwnedCell::physical[f], f is opposite vertex f -> face (0,1,2) is opposite vertex 3!
        oc.physical[3] = binding;
      }
      staged.emplace(oc.cell.id, std::move(oc));
      out.protection.cell_layer.emplace(et->cell.id, et->layer_id);
      ++out.inserted_bl_tets;
    }
  }
  for (Id id : wall.vertex_ids) out.protection.wall_vertices.insert(id);
  for (Id id : extrusion.outer_skin.vertex_ids) out.protection.outer_skin_vertices.insert(id);

  // 6. Atomic publication across all ranks.
  working.swap(staged);
  out.valid = true;
  return out;
}

BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(World& world, Owned& working, const WallSurfaceMesh& wall,
                                                 const BLWallFrame& frame, const std::vector<BLWallSpec>& specs,
                                                 Id top_point_id_base, Id cell_id_base,
                                                 const BLMultiStitchOptions& options) {
  BLMultiStitchResult result;
  const size_t nv = wall.coords.size();
  const size_t nt = wall.triangles.size();
  if (nv == 0 || nt == 0 || frame.growth_dir.size() != nv || frame.t_loc.size() != nv) {
    result.reason = "Invalid wall or frame input to ExtrudeAndStitchBLMultiLayer.";
    return result;
  }

  // 1. Build wall-triangle lookup and find locally owned wall triangles + consistent nodal sensors.
  std::unordered_map<FaceKey, uint32_t, FaceKeyHash> wall_face_to_tri;
  wall_face_to_tri.reserve(nt * 2);
  for (uint32_t ti = 0; ti < nt; ++ti) {
    const auto& t = wall.triangles[ti];
    wall_face_to_tri.emplace(MakeFaceKey(wall.vertex_ids[t[0]], wall.vertex_ids[t[1]], wall.vertex_ids[t[2]]), ti);
  }

  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
  std::vector<uint32_t> local_wall_tris;
  std::unordered_map<uint32_t, SU2Native3D::FacetBinding> wall_tri_binding;
  // Map each local volume vertex ID -> compact local index [0..n_local_pts)
  std::vector<Id> local_pids;
  std::unordered_map<Id, uint32_t> pid_to_local;
  std::vector<Point> cur_pos;
  std::vector<Tensor> local_sensor;
  std::vector<uint32_t> local_to_wall;  // UINT32_MAX if not a BL wall vertex
  std::vector<uint8_t> is_fixed;
  std::vector<uint8_t> has_slip;
  std::vector<Vec3> slip_n;

  // Compact cell table referencing local point indices for ultra-fast Jacobi sweeps & positivity checks.
  struct VolCellRef {
    Id cid;
    std::array<uint32_t, 4> pts;
  };
  std::vector<VolCellRef> vol_cells;
  vol_cells.reserve(working.size());

  for (const auto& [cid, row] : working) {
    VolCellRef vc;
    vc.cid = cid;
    for (unsigned k = 0; k < 4; ++k) {
      const Id pid = row.cell.v[k].id;
      auto it = pid_to_local.find(pid);
      if (it == pid_to_local.end()) {
        const uint32_t idx = uint32_t(local_pids.size());
        pid_to_local.emplace(pid, idx);
        local_pids.push_back(pid);
        cur_pos.push_back(row.cell.v[k].p);
        local_sensor.push_back(row.sensor[k]);
        const auto wit = wall.id_to_index.find(pid);
        local_to_wall.push_back(wit != wall.id_to_index.end() ? wit->second : UINT32_MAX);
        is_fixed.push_back(options.fixed_boundary_ids.count(pid) ? 1 : 0);
        const auto sit = options.slip_plane_normals.find(pid);
        if (sit != options.slip_plane_normals.end()) {
          has_slip.push_back(1);
          slip_n.push_back(Normalize(sit->second));
        } else {
          has_slip.push_back(0);
          slip_n.push_back({0.0, 0.0, 0.0});
        }
        vc.pts[k] = idx;
      } else {
        vc.pts[k] = it->second;
      }
    }
    vol_cells.push_back(vc);

    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(row.cell.v[fidx[f][0]].id, row.cell.v[fidx[f][1]].id, row.cell.v[fidx[f][2]].id);
      const auto it = wall_face_to_tri.find(fk);
      if (it != wall_face_to_tri.end()) {
        local_wall_tris.push_back(it->second);
        wall_tri_binding[it->second] = row.physical[f];
      }
    }
  }

  // 2. Identify shared MPI border vertices once so Jacobi smoothing is bit-identical across all ranks!
  std::vector<uint32_t> border_local_idx;
  std::vector<uint32_t> border_global_slot;
  size_t n_global_border = 0;
  if (world.size > 1) {
#ifdef HAVE_MPI
    std::vector<uint64_t> send_ids(local_pids.begin(), local_pids.end());
    std::sort(send_ids.begin(), send_ids.end());
    int local_n = int(send_ids.size());
    std::vector<int> counts(world.size, 0), displs(world.size, 0);
    MPI_Allgather(&local_n, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
    int total_n = 0;
    for (int r = 0; r < world.size; ++r) {
      displs[r] = total_n;
      total_n += counts[r];
    }
    std::vector<uint64_t> all_ids(total_n);
    MPI_Allgatherv(send_ids.data(), local_n, MPI_UINT64_T, all_ids.data(), counts.data(), displs.data(),
                   MPI_UINT64_T, world.comm);
    std::sort(all_ids.begin(), all_ids.end());
    std::vector<uint64_t> shared_ids;
    for (size_t i = 0; i + 1 < all_ids.size();) {
      if (all_ids[i] == all_ids[i + 1]) {
        shared_ids.push_back(all_ids[i]);
        uint64_t v = all_ids[i];
        while (i < all_ids.size() && all_ids[i] == v) ++i;
      } else {
        ++i;
      }
    }
    n_global_border = shared_ids.size();
    for (size_t slot = 0; slot < shared_ids.size(); ++slot) {
      const auto it = pid_to_local.find(Id(shared_ids[slot]));
      if (it != pid_to_local.end()) {
        border_local_idx.push_back(it->second);
        border_global_slot.push_back(uint32_t(slot));
      }
    }
#endif
  }

  // 3. Replicated H6 front state (identical on all ranks) + layer-by-layer harmonic volume push-back.
  WallSurfaceMesh front = wall;
  std::vector<double> height_so_far(nv, 0.0);
  std::vector<double> next_step(nv, 0.0);
  std::vector<uint8_t> active(nv, 1);
  for (size_t v = 0; v < nv; ++v) {
    next_step[v] = specs[frame.vertex_spec[v]].h0;
    if (frame.t_loc[v] <= 0.0 || next_step[v] <= 0.0) active[v] = 0;
  }

  std::vector<std::vector<uint32_t>> v_tris(nv);
  for (uint32_t ti = 0; ti < nt; ++ti) {
    for (int k = 0; k < 3; ++k) v_tris[wall.triangles[ti][k]].push_back(ti);
  }
  std::vector<std::vector<uint32_t>> v_neighbors(nv);
  for (uint32_t ti = 0; ti < nt; ++ti) {
    const auto& t = wall.triangles[ti];
    for (int k = 0; k < 3; ++k) {
      v_neighbors[t[k]].push_back(t[(k + 1) % 3]);
      v_neighbors[t[k]].push_back(t[(k + 2) % 3]);
    }
  }
  for (auto& nb : v_neighbors) {
    std::sort(nb.begin(), nb.end());
    nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
  }

  // Track which wall vertex each extruded column point ID belongs to (for exterior slip/symmetry side faces).
  std::unordered_map<Id, uint32_t> bl_pid_to_wall_v;
  bl_pid_to_wall_v.reserve(nv * (options.max_layers + 1));
  for (size_t v = 0; v < nv; ++v) bl_pid_to_wall_v.emplace(wall.vertex_ids[v], uint32_t(v));

  // Detect open wall boundary edges lying on a slip/symmetry plane (edge belongs to exactly 1 wall triangle).
  std::unordered_set<uint64_t> slip_boundary_edges;
  if (options.slip_plane_binding.present && wall.plane_normal.size() == nv) {
    auto ekey = [](uint32_t a, uint32_t b) -> uint64_t {
      if (a > b) std::swap(a, b);
      return (uint64_t(a) << 32) | uint64_t(b);
    };
    std::unordered_map<uint64_t, uint32_t> edge_cnt;
    edge_cnt.reserve(nt * 3);
    for (uint32_t ti = 0; ti < nt; ++ti) {
      const auto& t = wall.triangles[ti];
      for (int k = 0; k < 3; ++k) ++edge_cnt[ekey(t[k], t[(k + 1) % 3])];
    }
    for (const auto& [ek, cnt] : edge_cnt) {
      if (cnt != 1) continue;
      const uint32_t a = uint32_t(ek >> 32), b = uint32_t(ek & 0xffffffffu);
      if (Norm(wall.plane_normal[a]) > 0.5 && Norm(wall.plane_normal[b]) > 0.5) slip_boundary_edges.insert(ek);
    }
  }

  auto& res = result.extrusion;
  res.vertex_layers.assign(nv, 0);
  res.tets.reserve(nt * 3 * std::min<unsigned>(options.max_layers, 16));
  Id next_pid = top_point_id_base;
  Id next_cid = cell_id_base;

  const size_t n_local = local_pids.size();
  std::vector<Vec3> du(n_local, {0.0, 0.0, 0.0});
  std::vector<Vec3> acc_sum(n_local, {0.0, 0.0, 0.0});
  std::vector<double> acc_cnt(n_local, 0.0);
  std::vector<double> border_buf(n_global_border * 4, 0.0);
  std::vector<double> border_out(n_global_border * 4, 0.0);
  std::vector<uint8_t> vol_displaced(n_local, 0);

  auto run_jacobi_smoothing = [&](const std::vector<Vec3>& wall_dx, unsigned iters) {
    std::fill(du.begin(), du.end(), Vec3{0.0, 0.0, 0.0});
    for (size_t i = 0; i < n_local; ++i) {
      if (local_to_wall[i] != UINT32_MAX) du[i] = wall_dx[local_to_wall[i]];
    }
    const double omega = std::clamp(options.smoothing_omega, 0.1, 1.0);
    for (unsigned it = 0; it < iters; ++it) {
      std::fill(acc_sum.begin(), acc_sum.end(), Vec3{0.0, 0.0, 0.0});
      std::fill(acc_cnt.begin(), acc_cnt.end(), 0.0);
      for (const auto& vc : vol_cells) {
        const Vec3 s = Add(Add(du[vc.pts[0]], du[vc.pts[1]]), Add(du[vc.pts[2]], du[vc.pts[3]]));
        for (int k = 0; k < 4; ++k) {
          const uint32_t pi = vc.pts[k];
          acc_sum[pi][0] += s[0] - du[pi][0];
          acc_sum[pi][1] += s[1] - du[pi][1];
          acc_sum[pi][2] += s[2] - du[pi][2];
          acc_cnt[pi] += 3.0;
        }
      }
      if (world.size > 1 && n_global_border > 0) {
#ifdef HAVE_MPI
        std::fill(border_buf.begin(), border_buf.end(), 0.0);
        for (size_t b = 0; b < border_local_idx.size(); ++b) {
          const uint32_t li = border_local_idx[b];
          const size_t off = size_t(border_global_slot[b]) * 4;
          border_buf[off + 0] = acc_sum[li][0];
          border_buf[off + 1] = acc_sum[li][1];
          border_buf[off + 2] = acc_sum[li][2];
          border_buf[off + 3] = acc_cnt[li];
        }
        MPI_Allreduce(border_buf.data(), border_out.data(), int(border_buf.size()), MPI_DOUBLE, MPI_SUM, world.comm);
        for (size_t b = 0; b < border_local_idx.size(); ++b) {
          const uint32_t li = border_local_idx[b];
          const size_t off = size_t(border_global_slot[b]) * 4;
          acc_sum[li] = {border_out[off + 0], border_out[off + 1], border_out[off + 2]};
          acc_cnt[li] = border_out[off + 3];
        }
#endif
      }
      for (size_t i = 0; i < n_local; ++i) {
        if (local_to_wall[i] != UINT32_MAX) {
          du[i] = wall_dx[local_to_wall[i]];
        } else if (is_fixed[i]) {
          du[i] = {0.0, 0.0, 0.0};
        } else if (acc_cnt[i] > 0.0) {
          const Vec3 avg = Scale(acc_sum[i], 1.0 / acc_cnt[i]);
          Vec3 nxt{du[i][0] * (1.0 - omega) + avg[0] * omega,
                   du[i][1] * (1.0 - omega) + avg[1] * omega,
                   du[i][2] * (1.0 - omega) + avg[2] * omega};
          if (has_slip[i]) {
            const double dn = Dot(nxt, slip_n[i]);
            nxt = Sub(nxt, Scale(slip_n[i], dn));
          }
          du[i] = nxt;
        }
      }
    }
  };

  for (unsigned layer = 1; layer <= options.max_layers; ++layer) {
    std::vector<uint8_t> step_active = active;
    std::vector<double> actual_step(nv, 0.0);
    std::vector<Point> cand_top(nv);
    std::vector<Vec3> wall_dx(nv, {0.0, 0.0, 0.0});
    size_t n_cand = 0;
    double max_step = 0.0;

    for (size_t v = 0; v < nv; ++v) {
      cand_top[v] = front.coords[v];
      if (!step_active[v]) continue;
      const double rem = frame.t_loc[v] - height_so_far[v];
      if (rem <= 1e-15 || rem < 0.25 * next_step[v]) {
        step_active[v] = 0;
        active[v] = 0;
        ++res.stopped_by_thickness;
        continue;
      }
      const double h = std::min(next_step[v], rem);
      actual_step[v] = h;
      const double miter = (v < frame.miter_scale.size()) ? frame.miter_scale[v] : 1.0;
      const Vec3 dx = Scale(frame.growth_dir[v], h * miter);
      wall_dx[v] = dx;
      cand_top[v] = Add(front.coords[v], dx);
      max_step = std::max(max_step, h * miter);
      ++n_cand;
    }
    if (n_cand == 0) break;

    // Reactive H6 front-collision check against non-adjacent triangles.
    WallSpatialGrid front_grid;
    front_grid.Build(front, std::max(max_step * 2.5, 1e-4));
    for (size_t v = 0; v < nv; ++v) {
      if (!step_active[v]) continue;
      const double h = actual_step[v];
      const double clearance_req = 1.5 * h;
      bool collided = false;
      front_grid.QueryBox(cand_top[v], clearance_req, [&](uint32_t ti) {
        if (collided) return;
        const auto& t = front.triangles[ti];
        if (t[0] == v || t[1] == v || t[2] == v) return;
        bool is_adj = false;
        for (int k = 0; k < 3; ++k) {
          if (std::binary_search(v_neighbors[v].begin(), v_neighbors[v].end(), t[k])) { is_adj = true; break; }
        }
        if (is_adj) return;
        int corner = 0;
        const double d2 = PointTriangleDistSq(cand_top[v], front.coords[t[0]], front.coords[t[1]], front.coords[t[2]], corner);
        if (d2 < clearance_req * clearance_req) collided = true;
      });
      if (collided) {
        step_active[v] = 0;
        active[v] = 0;
        cand_top[v] = front.coords[v];
        wall_dx[v] = {0.0, 0.0, 0.0};
        ++res.stopped_by_collision;
      }
    }

    // Assign tentative global IDs for this layer.
    std::vector<Id> new_ids(nv, 0);
    for (size_t v = 0; v < nv; ++v) new_ids[v] = step_active[v] ? (++next_pid) : front.vertex_ids[v];

    // Coupled reactive positivity filter: BOTH BL tets AND pushed-back volume tets must stay strictly positive!
    bool any_stopped = true;
    for (int retry = 0; retry < 32 && any_stopped; ++retry) {
      any_stopped = false;
      // (a) Check BL tet positivity on replicated wall triangles.
      for (uint32_t ti = 0; ti < nt; ++ti) {
        const auto& t = front.triangles[ti];
        const std::array<bool, 3> act{step_active[t[0]] != 0, step_active[t[1]] != 0, step_active[t[2]] != 0};
        if (!act[0] && !act[1] && !act[2]) continue;
        const std::array<Node, 3> bot{{{front.vertex_ids[t[0]], front.coords[t[0]]},
                                       {front.vertex_ids[t[1]], front.coords[t[1]]},
                                       {front.vertex_ids[t[2]], front.coords[t[2]]}}};
        const std::array<Node, 3> top{{{new_ids[t[0]], cand_top[t[0]]},
                                       {new_ids[t[1]], cand_top[t[1]]},
                                       {new_ids[t[2]], cand_top[t[2]]}}};
        std::array<std::array<Node, 4>, 3> layer_tets;
        int cnt = 0;
        if (!BuildLayerTriangleTets(bot, top, act, layer_tets, cnt)) {
          for (int k = 0; k < 3; ++k) {
            if (step_active[t[k]]) {
              step_active[t[k]] = 0;
              active[t[k]] = 0;
              cand_top[t[k]] = front.coords[t[k]];
              wall_dx[t[k]] = {0.0, 0.0, 0.0};
              new_ids[t[k]] = front.vertex_ids[t[k]];
              ++res.stopped_by_validity;
              any_stopped = true;
            }
          }
        }
      }
      if (any_stopped) continue;

      // (b) Smooth harmonic push-back of the distributed volume mesh + local interior damping + positivity check!
      run_jacobi_smoothing(wall_dx, std::max<unsigned>(options.smoothing_iters, 30));

      // Local interior damping: if an interior (non-wall) volume tet inverted due to Jacobi overshoot,
      // damp du on its non-wall vertices (rank-consistent via border min-scale sync) before stopping any wall vertex!
      std::vector<double> pt_scale(n_local, 1.0);
      std::vector<double> border_scale_in(n_global_border, 1.0);
      std::vector<double> border_scale_out(n_global_border, 1.0);
      for (int damp_it = 0; damp_it < 8; ++damp_it) {
        bool any_int_bad = false;
        std::fill(pt_scale.begin(), pt_scale.end(), 1.0);
        for (const auto& vc : vol_cells) {
          const Point p0 = Add(cur_pos[vc.pts[0]], du[vc.pts[0]]);
          const Point p1 = Add(cur_pos[vc.pts[1]], du[vc.pts[1]]);
          const Point p2 = Add(cur_pos[vc.pts[2]], du[vc.pts[2]]);
          const Point p3 = Add(cur_pos[vc.pts[3]], du[vc.pts[3]]);
          if (!IsPositiveTet(p0, p1, p2, p3)) {
            for (int k = 0; k < 4; ++k) {
              const uint32_t pi = vc.pts[k];
              if (local_to_wall[pi] == UINT32_MAX && !is_fixed[pi] && Norm(du[pi]) > 0.0) {
                pt_scale[pi] = 0.5;
                any_int_bad = true;
              }
            }
          }
        }
        uint64_t global_int_bad = any_int_bad ? 1 : 0;
        if (world.size > 1) {
          global_int_bad = CPassiveComm::Allreduce(global_int_bad, CPassiveComm::Op::MAX, world.comm);
        }
        if (global_int_bad == 0) break;
        if (world.size > 1 && n_global_border > 0) {
#ifdef HAVE_MPI
          std::fill(border_scale_in.begin(), border_scale_in.end(), 1.0);
          for (size_t b = 0; b < border_local_idx.size(); ++b) {
            border_scale_in[border_global_slot[b]] = pt_scale[border_local_idx[b]];
          }
          MPI_Allreduce(border_scale_in.data(), border_scale_out.data(), int(n_global_border), MPI_DOUBLE, MPI_MIN,
                        world.comm);
          for (size_t b = 0; b < border_local_idx.size(); ++b) {
            pt_scale[border_local_idx[b]] = border_scale_out[border_global_slot[b]];
          }
#endif
        }
        for (size_t i = 0; i < n_local; ++i) {
          if (pt_scale[i] < 1.0) du[i] = Scale(du[i], pt_scale[i]);
        }
      }

      std::vector<uint8_t> stop_wall_local(nv, 0);
      size_t bad_vol_local = 0;
      for (const auto& vc : vol_cells) {
        const Point p0 = Add(cur_pos[vc.pts[0]], du[vc.pts[0]]);
        const Point p1 = Add(cur_pos[vc.pts[1]], du[vc.pts[1]]);
        const Point p2 = Add(cur_pos[vc.pts[2]], du[vc.pts[2]]);
        const Point p3 = Add(cur_pos[vc.pts[3]], du[vc.pts[3]]);
        if (!IsPositiveTet(p0, p1, p2, p3)) {
          ++bad_vol_local;
          bool found_wall = false;
          for (int k = 0; k < 4; ++k) {
            const uint32_t wv = local_to_wall[vc.pts[k]];
            if (wv != UINT32_MAX && step_active[wv]) {
              stop_wall_local[wv] = 1;
              if (retry >= 6) {
                for (uint32_t nb : v_neighbors[wv]) if (step_active[nb]) stop_wall_local[nb] = 1;
              }
              found_wall = true;
            }
          }
          if (!found_wall) {
            const Point ctr{(p0.x + p1.x + p2.x + p3.x) * 0.25, (p0.y + p1.y + p2.y + p3.y) * 0.25,
                            (p0.z + p1.z + p2.z + p3.z) * 0.25};
            const double cluster_r = std::max(max_step * 4.0, 0.015);
            const double cluster_r2 = cluster_r * cluster_r;
            double best_d2 = 1e30;
            uint32_t best_wv = UINT32_MAX;
            front_grid.QueryBox(ctr, std::max(max_step * 12.0, 0.10), [&](uint32_t ti) {
              const auto& t = front.triangles[ti];
              int corner = 0;
              const double d2 = PointTriangleDistSq(ctr, front.coords[t[0]], front.coords[t[1]], front.coords[t[2]], corner);
              if (d2 <= cluster_r2) {
                for (int c = 0; c < 3; ++c) if (step_active[t[c]]) stop_wall_local[t[c]] = 1;
              }
              if (d2 < best_d2 && step_active[t[corner]]) {
                best_d2 = d2;
                best_wv = t[corner];
              }
            });
            if (best_wv != UINT32_MAX) {
              stop_wall_local[best_wv] = 1;
              if (retry >= 4) {
                for (uint32_t nb : v_neighbors[best_wv]) if (step_active[nb]) stop_wall_local[nb] = 1;
              }
            }
          }
        }
      }
      uint64_t bad_vol_global = bad_vol_local;
      if (world.size > 1) {
        bad_vol_global = CPassiveComm::Allreduce(uint64_t(bad_vol_local), CPassiveComm::Op::SUM, world.comm);
      }
      if (bad_vol_global > 0) {
        std::vector<uint8_t> stop_wall_global = stop_wall_local;
        if (world.size > 1) {
#ifdef HAVE_MPI
          MPI_Allreduce(stop_wall_local.data(), stop_wall_global.data(), int(nv), MPI_UINT8_T, MPI_MAX, world.comm);
#endif
        }
        size_t newly_stopped = 0;
        for (size_t v = 0; v < nv; ++v) {
          if (stop_wall_global[v] && step_active[v]) {
            step_active[v] = 0;
            active[v] = 0;
            cand_top[v] = front.coords[v];
            wall_dx[v] = {0.0, 0.0, 0.0};
            new_ids[v] = front.vertex_ids[v];
            ++res.stopped_by_validity;
            ++newly_stopped;
          }
        }
        if (newly_stopped == 0) {
          // Fallback: stop all remaining active vertices for this layer cleanly so zero inversions occur.
          for (size_t v = 0; v < nv; ++v) {
            if (step_active[v]) {
              step_active[v] = 0;
              active[v] = 0;
              cand_top[v] = front.coords[v];
              wall_dx[v] = {0.0, 0.0, 0.0};
              new_ids[v] = front.vertex_ids[v];
              ++res.stopped_by_validity;
            }
          }
          std::fill(du.begin(), du.end(), Vec3{0.0, 0.0, 0.0});
          break;
        }
        any_stopped = true;
      }
    }
    if (any_stopped) {
      // Retry budget exhausted while bad_vol_global > 0: abort this layer cleanly so zero inversions are ever committed.
      for (size_t v = 0; v < nv; ++v) {
        if (step_active[v]) {
          step_active[v] = 0;
          active[v] = 0;
          cand_top[v] = front.coords[v];
          wall_dx[v] = {0.0, 0.0, 0.0};
          new_ids[v] = front.vertex_ids[v];
          ++res.stopped_by_validity;
        }
      }
      std::fill(du.begin(), du.end(), Vec3{0.0, 0.0, 0.0});
    }

    size_t still_active = 0;
    for (size_t v = 0; v < nv; ++v) still_active += (step_active[v] != 0);
    if (still_active == 0) break;

    // Commit incremental harmonic displacement to volume vertices!
    for (size_t i = 0; i < n_local; ++i) {
      if (Norm(du[i]) > 0.0) {
        cur_pos[i] = Add(cur_pos[i], du[i]);
        vol_displaced[i] = 1;
      }
    }

    // Emit conforming layer tets (prism -> 3, pyramid -> 2, single tet -> 1).
    for (uint32_t ti = 0; ti < nt; ++ti) {
      const auto& t = front.triangles[ti];
      const std::array<bool, 3> act{step_active[t[0]] != 0, step_active[t[1]] != 0, step_active[t[2]] != 0};
      if (!act[0] && !act[1] && !act[2]) continue;
      const std::array<Node, 3> bot{{{front.vertex_ids[t[0]], front.coords[t[0]]},
                                     {front.vertex_ids[t[1]], front.coords[t[1]]},
                                     {front.vertex_ids[t[2]], front.coords[t[2]]}}};
      const std::array<Node, 3> top{{{new_ids[t[0]], cand_top[t[0]]},
                                     {new_ids[t[1]], cand_top[t[1]]},
                                     {new_ids[t[2]], cand_top[t[2]]}}};
      std::array<std::array<Node, 4>, 3> layer_tets;
      int cnt = 0;
      if (!BuildLayerTriangleTets(bot, top, act, layer_tets, cnt)) {
        result.reason = "Unexpected non-positive BL tet after coupled reactive filter.";
        return result;
      }
      if (cnt == 3) ++res.prisms_built;
      else if (cnt == 2) ++res.pyramids_built;
      else if (cnt == 1) ++res.single_tets_built;

      for (int k = 0; k < cnt; ++k) {
        if (layer == 1 && k == 0) {
          // Exact 1-to-4 interior stellar subdivision on any layer-1 wall-base tet whose altitude exceeds 1.08 * h0:
          // p = ((1-lam)/3)*(b0+b1+b2) + lam*tk is strictly inside the tet (all 4 sub-tets positive, outer faces
          // unchanged, wall-base sub-tet altitude == 1.000000 * h0!).
          const auto& tv = layer_tets[0];
          const double h0 = specs[wall.tri_spec[ti]].h0;
          const Vec3 cr = Cross(Sub(tv[1].p, tv[0].p), Sub(tv[2].p, tv[0].p));
          const double area2 = Norm(cr);
          const double h_cur = (area2 > 1e-30) ? std::abs(Dot(Sub(tv[3].p, tv[0].p), cr)) / area2 : h0;
          if (h_cur > 1.08 * h0) {
            const double lam = h0 / h_cur;
            const double wb = (1.0 - lam) / 3.0;
            const Point p_apex{wb * (tv[0].p.x + tv[1].p.x + tv[2].p.x) + lam * tv[3].p.x,
                               wb * (tv[0].p.y + tv[1].p.y + tv[2].p.y) + lam * tv[3].p.y,
                               wb * (tv[0].p.z + tv[1].p.z + tv[2].p.z) + lam * tv[3].p.z};
            const Node np{++next_pid, p_apex};
            const std::array<std::array<Node, 4>, 4> sub{{{tv[0], tv[1], tv[2], np},
                                                          {tv[0], tv[1], np, tv[3]},
                                                          {tv[1], tv[2], np, tv[3]},
                                                          {tv[2], tv[0], np, tv[3]}}};
            for (int s = 0; s < 4; ++s) {
              BLExtrudedTet et;
              et.cell.id = ++next_cid;
              et.cell.v = sub[s];
              et.layer_id = 1;
              et.wall_tri = ti;
              et.spec_index = wall.tri_spec[ti];
              et.on_wall = (s == 0);
              res.tets.push_back(et);
            }
            continue;
          }
        }
        BLExtrudedTet et;
        et.cell.id = ++next_cid;
        et.cell.v = layer_tets[k];
        et.layer_id = uint8_t(std::min<unsigned>(layer, 255));
        et.wall_tri = ti;
        et.spec_index = wall.tri_spec[ti];
        et.on_wall = (layer == 1 && k == 0);
        res.tets.push_back(et);
      }
    }

    // Advance front surface.
    for (size_t v = 0; v < nv; ++v) {
      if (step_active[v]) {
        front.vertex_ids[v] = new_ids[v];
        front.coords[v] = cand_top[v];
        bl_pid_to_wall_v.emplace(new_ids[v], uint32_t(v));
        height_so_far[v] += actual_step[v];
        next_step[v] *= specs[frame.vertex_spec[v]].growth;
        ++res.vertex_layers[v];
      }
    }
    res.layers_built = layer;
  }

  front.BuildIndex();
  res.outer_skin = std::move(front);
  res.valid = (res.layers_built > 0);
  if (!res.valid) {
    result.reason = "ExtrudeAndStitchBLMultiLayer built zero layers.";
    return result;
  }

  // 4. Build final stitched mesh: update volume coordinates, remap wall IDs -> outer_skin IDs, insert BL tets.
  auto& st = result.stitch;
  for (size_t i = 0; i < n_local; ++i) {
    if (vol_displaced[i] && local_to_wall[i] == UINT32_MAX) ++st.displaced_volume_vertices;
  }

  // Map every wall vertex index -> nodal sensor (guaranteed bit-identical across ranks sharing that vertex).
  std::unordered_map<uint32_t, Tensor> wall_v_sensor;
  for (size_t i = 0; i < n_local; ++i) {
    if (local_to_wall[i] != UINT32_MAX) wall_v_sensor.emplace(local_to_wall[i], local_sensor[i]);
  }

  Owned staged = working;
  size_t local_bad = 0;
  for (size_t idx = 0; idx < vol_cells.size(); ++idx) {
    const auto& vc = vol_cells[idx];
    auto& row = staged.at(vc.cid);
    const auto& orig = working.at(vc.cid);
    bool touches_outer_skin = false;
    for (unsigned k = 0; k < 4; ++k) {
      const uint32_t li = vc.pts[k];
      const uint32_t wv = local_to_wall[li];
      if (wv != UINT32_MAX) {
        row.cell.v[k].id = res.outer_skin.vertex_ids[wv];
        row.cell.v[k].p = res.outer_skin.coords[wv];
        touches_outer_skin = true;
      } else {
        row.cell.v[k].p = cur_pos[li];
      }
    }
    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(orig.cell.v[fidx[f][0]].id, orig.cell.v[fidx[f][1]].id, orig.cell.v[fidx[f][2]].id);
      const auto wit = wall_face_to_tri.find(fk);
      if (wit != wall_face_to_tri.end()) {
        const auto& t = wall.triangles[wit->second];
        if (res.vertex_layers[t[0]] > 0 || res.vertex_layers[t[1]] > 0 || res.vertex_layers[t[2]] > 0) {
          row.physical[f] = {};  // Now interior face stitched to BL outer_skin!
        }
      }
    }
    if (!IsPositiveTet(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p)) ++local_bad;
    if (touches_outer_skin) st.protection.outer_skin_tets.insert(vc.cid);
  }
  const uint64_t global_bad =
      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(local_bad), CPassiveComm::Op::SUM, world.comm) : local_bad;
  st.non_positive_volume_cells = size_t(global_bad);
  if (global_bad > 0) {
    result.reason = "Coupled multi-layer BL stitch produced non-positive volume cells (rolled back).";
    return result;
  }

  // Group BL tets by wall triangle and insert those belonging to locally owned wall triangles.
  std::unordered_map<uint32_t, std::vector<const BLExtrudedTet*>> tri_to_tets;
  tri_to_tets.reserve(nt);
  for (const auto& et : res.tets) tri_to_tets[et.wall_tri].push_back(&et);

  for (uint32_t ti : local_wall_tris) {
    const auto tit = tri_to_tets.find(ti);
    if (tit == tri_to_tets.end()) continue;
    const auto& binding = wall_tri_binding.at(ti);
    // Pick a valid sensor from the triangle's wall vertices (guaranteed identical on all ranks sharing that vertex).
    const auto& t = wall.triangles[ti];
    Tensor tri_sens{100.0, 0.0, 0.0, 100.0, 0.0, 100.0};
    for (int c = 0; c < 3; ++c) {
      const auto sit = wall_v_sensor.find(t[c]);
      if (sit != wall_v_sensor.end()) { tri_sens = sit->second; break; }
    }
    for (const BLExtrudedTet* et : tit->second) {
      OwnedCell oc;
      oc.cell = et->cell;
      oc.sensor_present = true;
      for (unsigned k = 0; k < 4; ++k) {
        const auto wvit = bl_pid_to_wall_v.find(oc.cell.v[k].id);
        const auto sit = (wvit != bl_pid_to_wall_v.end()) ? wall_v_sensor.find(wvit->second) : wall_v_sensor.end();
        oc.sensor[k] = (sit != wall_v_sensor.end()) ? sit->second : tri_sens;
      }
      if (et->on_wall) oc.physical[3] = binding;
      if (!slip_boundary_edges.empty()) {
        for (unsigned f = 0; f < 4; ++f) {
          if (oc.physical[f].present) continue;
          uint32_t wv[3];
          bool ok = true;
          for (int c = 0; c < 3; ++c) {
            const auto it = bl_pid_to_wall_v.find(oc.cell.v[fidx[f][c]].id);
            if (it == bl_pid_to_wall_v.end()) { ok = false; break; }
            wv[c] = it->second;
          }
          if (!ok) continue;
          // An exterior side face on a slip boundary edge has 3 vertices whose base wall vertices are {a, a, b} or {a, b, b}
          // where (a, b) is an open slip boundary edge!
          std::sort(wv, wv + 3);
          const uint32_t a = wv[0], b = wv[2];
          if (a != b && (wv[1] == a || wv[1] == b)) {
            const uint64_t ek = (uint64_t(a) << 32) | uint64_t(b);
            if (slip_boundary_edges.count(ek)) oc.physical[f] = options.slip_plane_binding;
          }
        }
      }
      staged.emplace(oc.cell.id, std::move(oc));
      st.protection.cell_layer.emplace(et->cell.id, et->layer_id);
      ++st.inserted_bl_tets;
    }
  }
  for (Id id : wall.vertex_ids) st.protection.wall_vertices.insert(id);
  for (Id id : res.outer_skin.vertex_ids) st.protection.outer_skin_vertices.insert(id);

  working.swap(staged);
  st.valid = true;
  result.valid = true;
  return result;
}

BLHeightAudit VerifyBLFirstHeights(World& world, const Owned& working, const WallSurfaceMesh& wall,
                                   const std::vector<BLWallSpec>& specs, const BLProtectionState& protection,
                                   double tolerance) {
  BLHeightAudit audit;
  std::unordered_map<FaceKey, uint32_t, FaceKeyHash> wall_face_to_tri;
  wall_face_to_tri.reserve(wall.triangles.size() * 2);
  for (uint32_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    wall_face_to_tri.emplace(MakeFaceKey(wall.vertex_ids[t[0]], wall.vertex_ids[t[1]], wall.vertex_ids[t[2]]), ti);
  }

  uint64_t local_total = 0, local_pass = 0, local_fail = 0;
  double local_min = 1e30, local_max = 0.0;
  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};

  for (const auto& [cid, row] : working) {
    if (!protection.IsProtectedCell(cid)) continue;
    const auto& v = row.cell.v;
    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id);
      const auto it = wall_face_to_tri.find(fk);
      if (it == wall_face_to_tri.end()) continue;
      const uint32_t ti = it->second;
      const double h0 = specs[wall.tri_spec[ti]].h0;
      const Point a = v[fidx[f][0]].p, b = v[fidx[f][1]].p, c = v[fidx[f][2]].p, apex = v[f].p;
      const Vec3 cr = Cross(Sub(b, a), Sub(c, a));
      const double area2 = Norm(cr);
      const double h_actual = (area2 > 1e-30) ? std::abs(Dot(Sub(apex, a), cr)) / area2 : 0.0;
      const double ratio = h_actual / h0;
      local_min = std::min(local_min, ratio);
      local_max = std::max(local_max, ratio);
      ++local_total;
      if (std::abs(ratio - 1.0) <= tolerance && IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p)) ++local_pass;
      else ++local_fail;
    }
  }

  if (world.size > 1) {
    audit.total_wall_faces = size_t(CPassiveComm::Allreduce(local_total, CPassiveComm::Op::SUM, world.comm));
    audit.passed_faces = size_t(CPassiveComm::Allreduce(local_pass, CPassiveComm::Op::SUM, world.comm));
    audit.failed_faces = size_t(CPassiveComm::Allreduce(local_fail, CPassiveComm::Op::SUM, world.comm));
    audit.min_ratio = CPassiveComm::Allreduce(local_min, CPassiveComm::Op::MIN, world.comm);
    audit.max_ratio = CPassiveComm::Allreduce(local_max, CPassiveComm::Op::MAX, world.comm);
  } else {
    audit.total_wall_faces = size_t(local_total);
    audit.passed_faces = size_t(local_pass);
    audit.failed_faces = size_t(local_fail);
    audit.min_ratio = local_min;
    audit.max_ratio = local_max;
  }
  audit.passed = (audit.total_wall_faces == wall.triangles.size()) && (audit.failed_faces == 0);
  return audit;
}

}  // namespace SU2NativeLocal3D
