/*!
 * \file CNativeLocalBL3D.cpp
 * \brief BL-1 implementation: H0 validation, H1b geometric wall frame, H1 tangent surface target, joint BL budget.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeMetric3D.hpp"
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "Eigen/Cholesky"
#include "Eigen/SparseCholesky"
#include "Eigen/Eigenvalues"
#include <type_traits>
#include <iterator>
#include <algorithm>
#include <set>
#include <tuple>
#include <cerrno>
#include <cstddef>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <mutex>
#include <numeric>
#include <optional>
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
Point Add(Point a, Vec3 b) {
  return CanonicalBLPoint({a.x + b[0], a.y + b[1], a.z + b[2]});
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

/*! Apply iterative 2D surface metric gradation using Alauzet metric-length expansion:
 *  l_M(e) = sqrt(e^T M_u e), M_{u->v} = M_u / (1 + beta * l_M(e))^2, transported to v's tangent plane. */
void GradateSurfaceMetricsMetricLength(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                       const std::vector<BLWallSpec>& specs, std::vector<TangentMetric2D>& metrics) {
  const size_t nv = wall.coords.size();
  std::vector<std::vector<std::pair<uint32_t, Vec3>>> adj_e(nv);
  for (size_t ti = 0; ti < wall.triangles.size(); ++ti) {
    const auto& t = wall.triangles[ti];
    for (int k = 0; k < 3; ++k) {
      const uint32_t u = t[k], v = t[(k + 1) % 3];
      adj_e[u].push_back({v, Sub(wall.coords[v], wall.coords[u])});
      adj_e[v].push_back({u, Sub(wall.coords[u], wall.coords[v])});
    }
  }
  for (int iter = 0; iter < 16; ++iter) {
    bool changed = false;
    for (uint32_t u = 0; u < nv; ++u) {
      const auto& sp = specs[frame.vertex_spec[u]];
      const double beta = std::log(std::max(1.01, sp.hgrad));
      const double lmin = 1.0 / (sp.hmax * sp.hmax);
      const double lmax = 1.0 / (sp.hmin * sp.hmin);
      const auto& mu = metrics[u];
      const double tr = 0.5 * (mu.m00 + mu.m11);
      const double df = 0.5 * (mu.m00 - mu.m11);
      const double rad = std::hypot(df, mu.m01);
      const double l1 = std::clamp(tr + rad, lmin, lmax);
      const double l2 = std::clamp(tr - rad, lmin, lmax);
      const double ang = (rad > 1e-30) ? 0.5 * std::atan2(mu.m01, df) : 0.0;
      const double c = std::cos(ang), s = std::sin(ang);
      const Vec3 d1 = Add(Scale(frame.tangent1[u], c), Scale(frame.tangent2[u], s));
      const Vec3 d2 = Add(Scale(frame.tangent1[u], -s), Scale(frame.tangent2[u], c));
      for (const auto& [v, evec] : adj_e[u]) {
        const double du1 = Dot(evec, frame.tangent1[u]);
        const double du2 = Dot(evec, frame.tangent2[u]);
        const double lm = std::sqrt(std::max(mu.m00 * du1 * du1 + 2.0 * mu.m01 * du1 * du2 + mu.m11 * du2 * du2, 0.0));
        const double inv_e2 = 1.0 / ((1.0 + beta * lm) * (1.0 + beta * lm));
        const double l1g = std::clamp(l1 * inv_e2, lmin, lmax);
        const double l2g = std::clamp(l2 * inv_e2, lmin, lmax);
        const double p11 = Dot(d1, frame.tangent1[v]), p12 = Dot(d1, frame.tangent2[v]);
        const double p21 = Dot(d2, frame.tangent1[v]), p22 = Dot(d2, frame.tangent2[v]);
        const TangentMetric2D prop{std::clamp(l1g * p11 * p11 + l2g * p21 * p21, lmin, lmax),
                                   l1g * p11 * p12 + l2g * p21 * p22,
                                   std::clamp(l1g * p12 * p12 + l2g * p22 * p22, lmin, lmax)};
        const auto next = Intersect2D(metrics[v], prop);
        if (next.Density() > metrics[v].Density() * (1.0 + 1e-4)) {
          metrics[v] = next;
          changed = true;
        }
      }
    }
    if (!changed) break;
  }
}

// Fit the tangential derivative of the normal, constrained to be symmetric.
struct NormalDerivative {
  double a = 0, b = 0, c = 0, xx = 0, xy = 0, yy = 0;

  void Add(double x, double y, double nx, double ny) {
    const double length2 = x * x + y * y;
    if (length2 <= 1e-24) return;
    a += x * x / length2;
    b += x * y / length2;
    c += y * y / length2;
    xx += x * nx / length2;
    xy += (y * nx + x * ny) / length2;
    yy += y * ny / length2;
  }

  std::array<double, 2> PrincipalCurvatures() const {
    const double weight = a + c;
    if (!(weight > 0)) return {};
    // Solve S A + A S = B + B^T, where A is the Gram matrix of unit tangent directions.
    // The minimum-norm fit sets the unobserved normal curvature to zero at rank one.
    const double det = a * c - b * b;
    const double trace = det > std::numeric_limits<double>::epsilon() * weight * weight
                             ? (c * xx + a * yy - b * xy) / det
                             : (xx + yy) / weight;
    const double half = 0.5 * trace;
    const double radius = std::hypot(xx - yy + (c - a) * half, xy - b * trace) / weight;
    return {half + radius, half - radius};
  }
};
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

std::vector<double> WallVertexAltitudes(World& world, const Owned& working, const WallSurfaceMesh& wall) {
  static constexpr int opposite[4][3] = {{1, 2, 3}, {0, 2, 3}, {0, 1, 3}, {0, 1, 2}};
  std::vector<double> local(wall.vertex_ids.size(), 1e30);
  for (const auto& [cid, row] : working) {
    const auto& v = row.cell.v;
    for (unsigned k = 0; k < 4; ++k) {
      const auto it = wall.id_to_index.find(v[k].id);
      if (it == wall.id_to_index.end()) continue;
      const auto& f = opposite[k];
      const auto& a = v[f[0]].p;
      const auto normal = Cross(Sub(v[f[1]].p, a), Sub(v[f[2]].p, a));
      const double area2 = Norm(normal);
      if (area2 > 1e-30) {
        const double altitude = std::abs(Dot(Sub(v[k].p, a), normal)) / area2;
        local[it->second] = std::min(local[it->second], altitude);
      }
    }
  }
  if (world.size == 1) return local;
  std::vector<double> global(local.size());
  CPassiveComm::Allreduce(local.data(), global.data(), local.size(), CPassiveComm::Op::MIN, world.comm);
  return global;
}

BLWallFrame BuildBLWallFrame(const WallSurfaceMesh& wall, const std::vector<BLWallSpec>& specs,
                             const std::vector<WallH0Sample>* h0_samples,
                             const std::vector<double>* vol_alt_cap) {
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
  frame.h0_loc.assign(nv, 0.0);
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
    const auto& sp = specs[frame.vertex_spec[v]];
    frame.t_raw[v] = sp.thickness;
    frame.h0_loc[v] = sp.h0;
    std::sort(v_nbrs[v].begin(), v_nbrs[v].end());
    v_nbrs[v].erase(std::unique(v_nbrs[v].begin(), v_nbrs[v].end()), v_nbrs[v].end());
  }

  // Both edge laws are monotone and never offer less than the source. Settle each vertex
  // once, including minima that must travel against the numbering over a long strip.
  auto propagate = [&](std::vector<double>& field, const auto& bound) {
    using Entry = std::pair<double, uint32_t>;
    const double highest = *std::max_element(field.begin(), field.end());
    std::vector<Entry> seeds;
    for (uint32_t v = 0; v < nv; ++v)
      if (field[v] < highest) seeds.emplace_back(field[v], v);
    if (seeds.empty()) return;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue(std::greater<Entry>{}, std::move(seeds));
    std::vector<uint8_t> limited(nv, 0);
    while (!queue.empty()) {
      const auto [value, u] = queue.top();
      queue.pop();
      if (value != field[u]) continue;
      for (uint32_t w : v_nbrs[u]) {
        if (value >= field[w]) continue;
        const double offer = bound(w, value, Norm(Sub(wall.coords[w], wall.coords[u])));
        // Test activation against the original request, then retain the smallest offer regardless of arrival order.
        if (offer >= field[w] || (!limited[w] && offer >= field[w] * (1.0 - 1e-6))) continue;
        field[w] = offer;
        limited[w] = 1;
        queue.emplace(offer, w);
      }
    }
  };

  // 1b. Optional variable first height h0_loc(v) from y+ / Spalding samples:
  //     spatial nearest-sample mapping -> clamp [h0_min, h0_max] -> 1-ring median -> conservative downward gradation
  //     across all solid wall edges (including marker junctions) so high-Cf peaks stay <= y+_target and prism heights
  //     vary smoothly across separation lines and marker seams.
  if (h0_samples && !h0_samples->empty()) {
    double max_edge = 0.0;
    for (uint32_t u = 0; u < nv; ++u)
      for (uint32_t w : v_nbrs[u]) max_edge = std::max(max_edge, Norm(Sub(wall.coords[w], wall.coords[u])));
    const double cell_sz = std::max(max_edge, 1e-4);
    const double inv_cell = 1.0 / cell_sz;
    auto voxel_key = [&](double x, double y, double z) -> uint64_t {
      const auto ix = uint64_t(int64_t(std::floor(x * inv_cell)) & 0x1FFFFF);
      const auto iy = uint64_t(int64_t(std::floor(y * inv_cell)) & 0x1FFFFF);
      const auto iz = uint64_t(int64_t(std::floor(z * inv_cell)) & 0x1FFFFF);
      return (ix << 42) | (iy << 21) | iz;
    };
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid_h0;
    grid_h0.reserve(h0_samples->size() * 2);
    for (size_t i = 0; i < h0_samples->size(); ++i) {
      const auto& p = (*h0_samples)[i].p;
      grid_h0[voxel_key(p.x, p.y, p.z)].push_back(uint32_t(i));
    }
    for (uint32_t v = 0; v < nv; ++v) {
      const auto& sp = specs[frame.vertex_spec[v]];
      const double h0_lo = sp.h0;
      const double h0_hi = (sp.h0_max > 0.0) ? std::max(h0_lo, sp.h0_max) : std::max(h0_lo, 0.05 * sp.thickness);
      const Point& pv = wall.coords[v];
      const int64_t cx = int64_t(std::floor(pv.x * inv_cell));
      const int64_t cy = int64_t(std::floor(pv.y * inv_cell));
      const int64_t cz = int64_t(std::floor(pv.z * inv_cell));
      double best_d2 = 1e300;
      double best_h0 = h0_lo;
      for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
          for (int dz = -1; dz <= 1; ++dz) {
            const uint64_t key = (uint64_t((cx + dx) & 0x1FFFFF) << 42) |
                                 (uint64_t((cy + dy) & 0x1FFFFF) << 21) | uint64_t((cz + dz) & 0x1FFFFF);
            const auto it = grid_h0.find(key);
            if (it == grid_h0.end()) continue;
            for (uint32_t si : it->second) {
              const Vec3 d = Sub((*h0_samples)[si].p, pv);
              const double d2 = Dot(d, d);
              if (d2 < best_d2) { best_d2 = d2; best_h0 = (*h0_samples)[si].h0; }
            }
          }
      // An unvisited voxel is at least one voxel width away.
      if (best_d2 > cell_sz * cell_sz) {
        for (const auto& s : *h0_samples) {
          const Vec3 d = Sub(s.p, pv);
          const double d2 = Dot(d, d);
          if (d2 < best_d2) { best_d2 = d2; best_h0 = s.h0; }
        }
      }
      double min_e = 1e30;
      for (uint32_t w : v_nbrs[v]) {
        const double L = Norm(Sub(wall.coords[w], wall.coords[v]));
        if (L > 1e-12) min_e = std::min(min_e, L);
      }
      const double h0_mesh_cap = (min_e < 1e20) ? std::max(h0_lo, 0.20 * min_e) : h0_hi;
      frame.h0_loc[v] = std::clamp(best_h0, h0_lo, std::min(h0_hi, h0_mesh_cap));
    }
    std::vector<double> med_h0 = frame.h0_loc;
    std::vector<double> ring_vals;
    for (uint32_t v = 0; v < nv; ++v) {
      ring_vals.clear();
      ring_vals.push_back(frame.h0_loc[v]);
      for (uint32_t w : v_nbrs[v]) ring_vals.push_back(frame.h0_loc[w]);
      std::sort(ring_vals.begin(), ring_vals.end());
      med_h0[v] = ring_vals[ring_vals.size() / 2];
    }
    frame.h0_loc.swap(med_h0);
    // Cap variable h0_loc AFTER 1-ring median and BEFORE 1.14x downward gradation so no sharp tip/tail-cone
    // requests a first-row height larger than 0.35x the adjacent pre-BL volume tet altitude (which would invert
    // the volume tet on layer 1 and leave the face unextruded). Never goes below sp.h0 (y+<=1 preserved).
    if (vol_alt_cap && vol_alt_cap->size() == nv) {
      for (uint32_t v = 0; v < nv; ++v) {
        const double alt = (*vol_alt_cap)[v];
        if (alt < 1e20) {
          const double h0_lo = specs[frame.vertex_spec[v]].h0;
          frame.h0_loc[v] = std::min(frame.h0_loc[v], std::max(h0_lo, 0.35 * alt));
        }
      }
    }
    // The 1.14 ratio keeps the minimum first height above 0.90 of its face mean.
    propagate(frame.h0_loc, [&](uint32_t w, double h, double length) {
      return std::max(specs[frame.vertex_spec[w]].h0, std::min(h + 0.05 * length, 1.14 * h));
    });
  }

  // 2. Sharp crease detection (convex vs concave) + concave corner angle for Decision 5.
  std::vector<double> concave_tan_half(nv, 1e9);
  std::vector<std::pair<double, Id>> tightest(nv, {1.0, std::numeric_limits<Id>::max()});
  for (const auto& [ek, ef] : edge_map) {
    const uint32_t u = uint32_t(ek >> 32), v = uint32_t(ek & 0xffffffffULL);
    if (ef.f1 == UINT32_MAX) {
      frame.rim.push_back(u);
      frame.rim.push_back(v);
      continue;
    }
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
    if (!concave) {
      const auto j = std::find(t0.begin(), t0.end(), u) - t0.begin();
      if (t0[(j + 1) % 3] == v)
        frame.ridges.push_back({u, v, ef.f0, ef.f1});
      else
        frame.ridges.push_back({v, u, ef.f0, ef.f1});
    }
    const Vec3 edir = Normalize(Sub(wall.coords[v], wall.coords[u]));
    const Vec3 bisector = Normalize(Add(face_n[ef.f0], face_n[ef.f1]));
    const double fluid_angle = kPi - std::acos(cos_turn);  // fluid-side angle theta in (0, pi)
    const double th = std::tan(0.5 * std::max(0.05, fluid_angle));
    for (uint32_t vv : {u, v}) {
      // At a junction use one pair for the tangent and bisector. Smaller cosine means a tighter turn.
      const auto other = vv == u ? v : u;
      const auto turn = std::make_pair(cos_turn, wall.vertex_ids.size() == nv ? wall.vertex_ids[other] : Id(other));
      if (kind > frame.crease_kind[vv] || (kind == frame.crease_kind[vv] && turn < tightest[vv])) {
        tightest[vv] = turn;
        frame.crease_kind[vv] = kind;
        frame.crease_dir[vv] = edir;
        frame.growth_dir[vv] = bisector;
      }
      if (concave) {
        concave_tan_half[vv] = std::min(concave_tan_half[vv], th);
      }
    }
  }
  for (uint32_t v = 0; v < nv; ++v) {
    if (frame.crease_kind[v] == 1) ++frame.convex_crease_vertices;
    else if (frame.crease_kind[v] == 2) ++frame.concave_crease_vertices;
  }

  std::sort(frame.ridges.begin(), frame.ridges.end());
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
        const double lim = std::max(frame.h0_loc[v], frame.t_raw[v] * 0.1);
        if (lim < frame.t_raw[v]) { frame.t_raw[v] = lim; ++frame.corner_limited_vertices; }
      } else if (dist[v] < 1e20) {
        const double lim = std::max(frame.h0_loc[v], kCornerThicknessFactor * dist[v] * src_tan[v]);
        if (lim < frame.t_raw[v]) { frame.t_raw[v] = lim; ++frame.corner_limited_vertices; }
      }
    }
  }

  // 4. Signed principal curvatures (k1, k2) from exact OCCT BRepAdaptor_Surface (CAD-3D) when available on
  //    smooth vertices, falling back to 1-ring vertex normal variation (+ convex, - concave).
  // P1.7: Two separate passes so CAD normal updates never depend on vertex enumeration order when fallback
  //       vertices read neighbor normals frame.normal[w].
  const bool have_cad_diff = (wall.cad_has_diff.size() == nv && wall.cad_normal.size() == nv &&
                              wall.cad_k1.size() == nv && wall.cad_k2.size() == nv);
  std::vector<uint8_t> cad_curv_applied(nv, 0);
  if (have_cad_diff) {
    for (uint32_t v = 0; v < nv; ++v) {
      if (frame.crease_kind[v] != 0 || !wall.cad_has_diff[v]) continue;
      Vec3 cn = wall.cad_normal[v];
      double ck1 = wall.cad_k1[v];
      double ck2 = wall.cad_k2[v];
      if (Dot(cn, frame.normal[v]) < 0.0) {
        cn = Scale(cn, -1.0);
        ck1 = -ck1;
        ck2 = -ck2;
      }
      if (Dot(cn, frame.normal[v]) > 0.5 && std::isfinite(ck1) && std::isfinite(ck2)) {
        const bool on_plane = (v < wall.plane_normal.size() && Norm(wall.plane_normal[v]) > 0.5);
        bool visible_all = !on_plane;
        if (visible_all) {
          for (uint32_t ti : v_tris[v]) {
            if (Dot(cn, face_n[ti]) <= 0.7) {
              visible_all = false;
              break;
            }
          }
        }
        if (visible_all) {
          frame.normal[v] = cn;
          frame.growth_dir[v] = cn;
          BuildTangentBasis(frame.normal[v], frame.tangent1[v], frame.tangent2[v]);
        }
        constexpr double kMaxCurv = 1e4;
        frame.k1[v] = std::clamp(ck1, -kMaxCurv, kMaxCurv);
        frame.k2[v] = std::clamp(ck2, -kMaxCurv, kMaxCurv);
        const double k_min = std::min(frame.k1[v], frame.k2[v]);
        if (k_min < -1e-12) {
          const double lim = std::max(frame.h0_loc[v], kCurvThicknessFactor / std::abs(k_min));
          if (lim < frame.t_raw[v]) {
            frame.t_raw[v] = lim;
            ++frame.curvature_limited_vertices;
          }
        }
        cad_curv_applied[v] = 1;
      }
    }
  }
  for (uint32_t v = 0; v < nv; ++v) {
    if (frame.crease_kind[v] != 0 || cad_curv_applied[v]) continue;
    NormalDerivative fit;
    for (uint32_t w : v_nbrs[v]) {
      const auto dx = Sub(wall.coords[w], wall.coords[v]);
      const auto dn = Sub(frame.normal[w], frame.normal[v]);
      fit.Add(Dot(dx, frame.tangent1[v]), Dot(dx, frame.tangent2[v]), Dot(dn, frame.tangent1[v]),
              Dot(dn, frame.tangent2[v]));
    }
    const auto curvatures = fit.PrincipalCurvatures();
    frame.k1[v] = curvatures[0];
    frame.k2[v] = curvatures[1];
    // Decision 4(a) & 5: Concave smooth wall limit T_loc <= c_curv / |k_min|.
    const double k_min = std::min(frame.k1[v], frame.k2[v]);
    if (k_min < -1e-12) {
      const double lim = std::max(frame.h0_loc[v], kCurvThicknessFactor / std::abs(k_min));
      if (lim < frame.t_raw[v]) {
        frame.t_raw[v] = lim;
        ++frame.curvature_limited_vertices;
      }
    }
  }

  // 5. Facing-wall gap limit (Decision 5): search every facing triangle whose clearance can lower T.
  double max_T = 0.0;
  for (const auto& sp : specs) max_T = std::max(max_T, sp.thickness);
  WallSpatialGrid grid;
  grid.Build(wall, std::max(max_T, 1e-4));
  std::vector<uint8_t> adj_mark(nv, 0);
  for (uint32_t v = 0; v < nv; ++v) {
    const double search_r = 2.0 * frame.t_raw[v] / kGapThicknessFactor;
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
      const double lim = std::max(frame.h0_loc[v], kGapThicknessFactor * 0.5 * min_gap);
      if (lim < frame.t_raw[v]) {
        frame.t_raw[v] = lim;
        ++frame.gap_limited_vertices;
      }
    }
  }

  // 5b. Isotropic-transition thickness cap: never extrude structured BL layers thicker than 1.5x the local
  //     tangential surface edge length (avoids tall vertical prisms on fine LE/TE curvature while preserving full
  //     thickness T where the surface is coarser, e.g. under the main shock / rear wing).
  for (uint32_t v = 0; v < nv; ++v) {
    if (v_nbrs[v].empty()) continue;
    double h_edge_min = 1e30;
    for (uint32_t w : v_nbrs[v]) {
      const double L = Norm(Sub(wall.coords[w], wall.coords[v]));
      if (L > 1e-12) h_edge_min = std::min(h_edge_min, L);
    }
    if (h_edge_min < 1e20) {
      const auto& sp = specs[frame.vertex_spec[v]];
      const double t_iso = 1.5 * h_edge_min / std::max(sp.growth - 1.0, 0.05);
      const double t_cap = std::max(0.10 * sp.thickness, t_iso);
      if (t_cap < frame.t_raw[v]) frame.t_raw[v] = t_cap;
    }
  }

  // 6. Monotone slope-limited smoothing of T_loc (never exceeds t_raw!).
  frame.t_loc = frame.t_raw;
  propagate(frame.t_loc, [&](uint32_t w, double thickness, double length) {
    return std::max(frame.h0_loc[w], thickness + kThicknessSlopeLimit * length);
  });

  // 7. Smooth each neighbourhood independently of remote creases. Keep concave bisectors and symmetry planes.
  auto project_plane = [&](size_t v, Vec3 d) -> Vec3 {
    if (wall.plane_normal.size() != nv) return d;
    const Vec3 pn = wall.plane_normal[v];
    if (Norm(pn) <= 1e-12) return d;
    const Vec3 proj = Sub(d, Scale(pn, Dot(d, pn)));
    return (Norm(proj) > 1e-12) ? Normalize(proj) : d;
  };
  for (uint32_t v = 0; v < nv; ++v) frame.growth_dir[v] = project_plane(v, frame.growth_dir[v]);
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
    // Exact lower-bound miter for layer 1 (every incident face has h >= 1.0 * h0 even on very sharp curved CAD creases;
    // any face with h > 1.08 * h0 gets an exact interior 1-to-4 stellar cap in layer 1 so H9 stays inside [0.99, 1.08]).
    // Layers >= 2 cap miter at 2.85 to avoid over-extrusion at sharp creases.
    frame.miter_scale[v] = std::clamp((min_cos > 0.08) ? (1.0 / min_cos) : 12.5, 1.0, 12.5);
    const auto& sp = specs[frame.vertex_spec[v]];
    frame.rows[v] = AnalyticBLRows(frame.h0_loc[v], sp.growth, frame.t_loc[v]);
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

/*! Euclidean altitude-to-max-edge ratio hmin / lmax in [0, 0.816]; prevents 1e-14 sliver squashing during BL push-back. */
double TetHeightRatio(Point a, Point b, Point c, Point d) {
  const Vec3 ab = Sub(b, a), ac = Sub(c, a), ad = Sub(d, a);
  const Vec3 bc = Sub(c, b), bd = Sub(d, b), cd = Sub(d, c);
  const double vol6 = std::abs(Dot(ab, Cross(ac, ad)));
  const double max_a2 = std::max({Norm(Cross(bc, bd)), Norm(Cross(ac, ad)), Norm(Cross(ab, ad)), Norm(Cross(ab, ac))});
  const double lmax = std::max({Norm(ab), Norm(ac), Norm(ad), Norm(bc), Norm(bd), Norm(cd)});
  if (!(max_a2 > 0.0 && lmax > 0.0)) return 0.0;
  return vol6 / (max_a2 * lmax);
}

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
    const double h0_v = (frame.h0_loc.size() == nv) ? frame.h0_loc[v] : sp.h0;
    const double miter = (frame.miter_scale.size() == nv) ? frame.miter_scale[v] : 1.0;
    const double step = std::min(h0_v * miter, frame.t_loc[v]);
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
  for (size_t v = 0; v < nv; ++v)
    next_step[v] = (frame.h0_loc.size() == nv) ? frame.h0_loc[v] : specs[frame.vertex_spec[v]].h0;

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
      const double h0_v = (frame.h0_loc.size() == nv) ? frame.h0_loc[v] : specs[frame.vertex_spec[v]].h0;
      const double st = std::min(next_step[v], std::max(h0_v, rem));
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
      const double h0_v = (frame.h0_loc.size() == nv) ? frame.h0_loc[v] : specs[frame.vertex_spec[v]].h0;
      const double rem = std::max(h0_v, frame.t_loc[v] - height_so_far[v]);
      const double raw_miter = (frame.miter_scale.size() == nv) ? frame.miter_scale[v] : 1.0;
      const double miter = (layer == 1) ? raw_miter : std::min(raw_miter, 2.85);
      const double st = (layer == 1) ? std::min(h0_v * miter, frame.t_loc[v])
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
          const auto& wt = wall.triangles[ti];
          const double h0 = (frame.h0_loc.size() == nv)
                                ? ((frame.h0_loc[wt[0]] + frame.h0_loc[wt[1]] + frame.h0_loc[wt[2]]) / 3.0)
                                : specs[wall.tri_spec[ti]].h0;
          const Vec3 cr = Cross(Sub(tv[1].p, tv[0].p), Sub(tv[2].p, tv[0].p));
          const double area2 = Norm(cr);
          const double h_cur = (area2 > 1e-30) ? std::abs(Dot(Sub(tv[3].p, tv[0].p), cr)) / area2 : h0;
          if (h_cur > 1.08 * h0) {
            const double lam = h0 / h_cur;
            const double wb = (1.0 - lam) / 3.0;
            const Point p_apex{
                tv[0].p.x + wb * ((tv[1].p.x - tv[0].p.x) + (tv[2].p.x - tv[0].p.x)) + lam * (tv[3].p.x - tv[0].p.x),
                tv[0].p.y + wb * ((tv[1].p.y - tv[0].p.y) + (tv[2].p.y - tv[0].p.y)) + lam * (tv[3].p.y - tv[0].p.y),
                tv[0].p.z + wb * ((tv[1].p.z - tv[0].p.z) + (tv[2].p.z - tv[0].p.z)) + lam * (tv[3].p.z - tv[0].p.z)};
            const Node np{++next_pid, p_apex};
            const std::array<std::array<Node, 4>, 4> sub{{{tv[0], tv[1], tv[2], np},
                                                          {tv[0], tv[1], np, tv[3]},
                                                          {tv[1], tv[2], np, tv[3]},
                                                          {tv[2], tv[0], np, tv[3]}}};
            bool all_sub_pos = true;
            for (int s = 0; s < 4; ++s) {
              if (!IsPositiveTet(sub[s][0].p, sub[s][1].p, sub[s][2].p, sub[s][3].p)) { all_sub_pos = false; break; }
            }
            if (all_sub_pos) {
              ++res.stellar_points;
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

#include "CNativeLocalBLMotion.inc"

namespace {
double ColumnStep(double step, double remaining) {
  if (remaining <= 1.e-15 || remaining < .25 * step) return 0.;
  return std::min(step, remaining);
}
}  // namespace


namespace {
namespace rows {
// A local failure must reach all owners before the next shared-edge decision.
template <class Work>
void Local(World& world, Work work) {
  CLocalFailure failure;
  try {
    work();
  } catch (const std::exception& e) {
    failure.Set(3, 0, e.what());
  }
  if (const auto elected = world.elect(failure); elected.any) throw elected;
}
}  // namespace rows
}  // namespace

#include "CNativeLocalBLFront.inc"
#include "CNativeLocalBLSections.inc"
#include "CNativeLocalBLStars.inc"

#include "CNativeLocalBLVolume.inc"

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

  // The motion solve and the positivity checks share the local cell indices.
  bool all_sensors = true;
  Id reserved = 0;
  std::vector<VolCellRef> vol_cells;
  vol_cells.reserve(working.size());

  for (const auto& [cid, row] : working) {
    all_sensors = all_sensors && row.sensor_present;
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

  // 2. Assemble shared displacement and diagonal contributions on the MPI border.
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
    if (n_global_border > 0) {
      std::vector<uint8_t> fix_in(n_global_border, 0), fix_out(n_global_border, 0);
      for (size_t b = 0; b < border_local_idx.size(); ++b) {
        fix_in[border_global_slot[b]] = is_fixed[border_local_idx[b]];
      }
      MPI_Allreduce(fix_in.data(), fix_out.data(), int(n_global_border), MPI_UINT8_T, MPI_MAX, world.comm);
      for (size_t b = 0; b < border_local_idx.size(); ++b) {
        is_fixed[border_local_idx[b]] = fix_out[border_global_slot[b]];
      }
    }
#endif
  }

  // 3. Each rank advances the same wall front and extends that displacement through its volume.
  WallSurfaceMesh front = wall;
  std::vector<double> height_so_far(nv, 0.0);
  std::vector<double> next_step(nv, 0.0);
  std::vector<uint8_t> active(nv, 1);
  for (size_t v = 0; v < nv; ++v) {
    next_step[v] = (frame.h0_loc.size() == nv) ? frame.h0_loc[v] : specs[frame.vertex_spec[v]].h0;
    if (frame.t_loc[v] <= 0.0 || next_step[v] <= 0.0) active[v] = 0;
  }

  std::vector<std::vector<uint32_t>> v_tris(nv);
  for (uint32_t ti = 0; ti < nt; ++ti) {
    for (int k = 0; k < 3; ++k) v_tris[wall.triangles[ti][k]].push_back(ti);
  }
  const auto order = FirstAdvanceOrder(wall, frame, v_tris, next_step, options.first_height_tolerance);
  AdvanceSchedule schedule{order};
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
  std::vector<std::vector<Id>> stations;
  std::unordered_map<Id,Point> moved;
  std::vector<unsigned> fixed_wall(nv), anchored(nv);
  for (auto v : frame.rim) fixed_wall.at(v)=1;
  for (size_t v=0; v<nv; ++v) {
    if (v<frame.crease_kind.size() && frame.crease_kind[v]) fixed_wall[v]=1;
    if (v<wall.plane_normal.size() && Norm(wall.plane_normal[v])>0.) fixed_wall[v]=1;
  }
  for (size_t i=0; i<local_pids.size(); ++i)
    if ((is_fixed[i] || has_slip[i]) && local_to_wall[i]!=UINT32_MAX) fixed_wall[local_to_wall[i]]=1;
  if (world.size>1)
    CPassiveComm::Allreduce(fixed_wall.data(), anchored.data(), nv, CPassiveComm::Op::MAX, world.comm);
  else
    anchored.swap(fixed_wall);
  res.vertex_layers.assign(nv, 0);
  if (options.retain_tets) res.tets.reserve(nt * 3 * std::min<unsigned>(options.max_layers, 16));
  Id next_pid = top_point_id_base;
  Id next_cid = cell_id_base;

  const size_t n_local = local_pids.size();
  // Number every tetrahedron in global front order, but stage it only on its wall triangle's owner.
  Owned staged;
  BLStitchResult st;
  std::vector<uint8_t> extruded(nt, 0);
  std::vector<const Tensor*> wall_sensor(nv, nullptr);
  for (size_t i = 0; i < n_local; ++i)
    if (local_to_wall[i] != UINT32_MAX) wall_sensor[local_to_wall[i]] = &local_sensor[i];

  res.wall_sensors.resize(nv);
  for (size_t v = 0; v < nv; ++v)
    if (wall_sensor[v]) res.wall_sensors[v] = *wall_sensor[v];

  auto emit = [&](const BLExtrudedTet& et, const std::array<Node, 3>& bot, const std::array<Node, 3>& top) {
    if (options.retain_tets) res.tets.push_back(et);
    const auto binding = wall_tri_binding.find(et.wall_tri);
    if (binding == wall_tri_binding.end()) return;
    extruded[et.wall_tri] = 1;

    const auto& t = wall.triangles[et.wall_tri];
    Tensor fallback{100.0, 0.0, 0.0, 100.0, 0.0, 100.0};
    for (auto v : t)
      if (wall_sensor[v]) {
        fallback = *wall_sensor[v];
        break;
      }
    OwnedCell oc;
    oc.cell = et.cell;
    oc.sensor_present = true;
    if (et.on_wall) oc.physical[3] = binding->second;
    // Both layers of a prism (also a pinched one) share the same three columns.
    // The interior H9 point keeps the first available corner sensor and is never on a slip face.
    std::array<uint32_t, 4> column{};
    for (unsigned k = 0; k < 4; ++k) {
      const auto id = oc.cell.v[k].id;
      column[k] = UINT32_MAX;
      for (unsigned c = 0; c < 3; ++c)
        if (id == bot[c].id || id == top[c].id) column[k] = t[c];
      const Tensor* sensor = column[k] == UINT32_MAX ? nullptr : wall_sensor[column[k]];
      oc.sensor[k] = sensor ? *sensor : fallback;
    }
    if (!slip_boundary_edges.empty()) {
      for (unsigned f = 0; f < 4; ++f) {
        if (oc.physical[f].present) continue;
        const auto& face = fidx[f];
        std::array<uint32_t, 3> wv{column[face[0]], column[face[1]], column[face[2]]};
        std::sort(wv.begin(), wv.end());
        if (wv[2] == UINT32_MAX || wv[0] == wv[2] || (wv[1] != wv[0] && wv[1] != wv[2])) continue;
        if (slip_boundary_edges.count((uint64_t(wv[0]) << 32) | wv[2])) oc.physical[f] = options.slip_plane_binding;
      }
    }
    uint8_t corners = 0;
    for (unsigned j = 0; j < 4; ++j) {
      unsigned c = 0;
      while (c < 3 && t[c] != column[j]) ++c;
      corners |= uint8_t(c << (2 * j));
    }
    res.local_rows.push_back({et.cell.id, et.wall_tri, et.layer_id, corners});
    staged.emplace_hint(staged.end(), et.cell.id, std::move(oc));
    st.protection.cell_layer.emplace(et.cell.id, et.layer_id);
    ++st.inserted_bl_tets;
  };
  std::vector<Vec3> du(n_local, {0.0, 0.0, 0.0});
  std::vector<Vec3> acc_sum(n_local, {0.0, 0.0, 0.0});
  std::vector<double> acc_cnt(n_local, 0.0);
  std::vector<double> border_buf(n_global_border * 4, 0.0);
  std::vector<double> border_out(n_global_border * 4, 0.0);
  std::vector<uint8_t> vol_displaced(n_local, 0);

  auto sync_motion = [&]() {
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
  };

  // Record initial outer-tet height ratio so multi-layer push-back never cumulatively squashes outer tets into 1e-14 slivers.
  std::vector<double> min_vol_ratio(vol_cells.size(), 0.0);
  for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
    const auto& vc = vol_cells[ci];
    const double r0 = TetHeightRatio(cur_pos[vc.pts[0]], cur_pos[vc.pts[1]], cur_pos[vc.pts[2]], cur_pos[vc.pts[3]]);
    min_vol_ratio[ci] = std::min(options.min_outer_tet_ratio, 0.5 * r0);
  }

  // Strictly env-gated CAD-2 Layer-1 provenance tracker (zero effect when SU2_NATIVE_CAD2_DIAG is unset).
  const char* cad2_dir = std::getenv("SU2_NATIVE_CAD2_DIAG");
  const bool cad2_on = (cad2_dir && cad2_dir[0] != '\0');
  const char* bl_diag_env = std::getenv("SU2_NATIVE_BL_LAYER_DIAG");
  const bool bl_diag_on = (bl_diag_env && bl_diag_env[0] == '1');
  const Id cad2_p_base_start = next_pid;
  std::vector<int> cad2_l1_stop_reason(nv, 0);   // 0=ok, 1=thick, 2=collision, 3=bl_val, 4=vol_direct, 5=vol_cluster, 6=fallback
  std::vector<int> cad2_l1_stop_retry(nv, -1);
  std::vector<double> cad2_l1_init_step(nv, 0.0);
  std::vector<Point> cad2_l1_cand_top(nv);
  std::vector<std::string> cad2_l1_stop_detail(nv);

  // Linear elasticity on the current tetrahedra. Equal energy per unit strain per element
  // makes a displacement across a thin altitude expensive before the element inverts.
  using Matrix = std::array<Vec3, 3>;
  std::vector<Matrix> gradients(vol_cells.size());
  std::vector<Vec3> residual(n_local), direction(n_local);
  std::vector<double> diagonal(n_local), local_weight(n_local);
  const auto strain = [](const Matrix& g, const std::array<uint32_t, 4>& t, const std::vector<Vec3>& field) {
    Matrix f{};
    for (unsigned j = 0; j < 3; ++j) {
      const auto dx = Sub(field[t[j + 1]], field[t[0]]);
      for (unsigned r = 0; r < 3; ++r) f[r] = Add(f[r], Scale(g[j], dx[r]));
    }
    const double trace = f[0][0] + f[1][1] + f[2][2];
    Matrix stress{};
    double work = trace * trace;
    for (unsigned r = 0; r < 3; ++r) {
      for (unsigned c = 0; c < 3; ++c) {
        const double s = f[r][c] + f[c][r];
        work += .5 * s * s;
        stress[r][c] = s + (r == c ? trace : 0.);
      }
    }
    return std::make_pair(stress, work);
  };
  const auto global_sum = [&](double value) {
    return world.size == 1 ? value : CPassiveComm::Allreduce(value, CPassiveComm::Op::SUM, world.comm);
  };
  const auto tangent = [&](size_t i, Vec3 v) -> Vec3 {
    if (local_to_wall[i] != UINT32_MAX || is_fixed[i]) return {};
    return has_slip[i] ? Sub(v, Scale(slip_n[i], Dot(slip_n[i], v))) : v;
  };
  const auto stiffness = [&](const std::vector<Vec3>& field) {
    std::fill(acc_sum.begin(), acc_sum.end(), Vec3{});
    double energy = 0.;
    for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
      const auto& t = vol_cells[ci].pts;
      const auto& g = gradients[ci];
      const auto [stress, work] = strain(g, t, field);
      energy += work;
      for (unsigned j = 0; j < 3; ++j) {
        const Vec3 force{Dot(stress[0], g[j]), Dot(stress[1], g[j]), Dot(stress[2], g[j])};
        acc_sum[t[j + 1]] = Add(acc_sum[t[j + 1]], force);
        acc_sum[t[0]] = Sub(acc_sum[t[0]], force);
      }
    }
    sync_motion();
    return global_sum(energy);
  };

  unsigned assembled_layer = 0;
  const auto extend_front = [&](const std::vector<Vec3>& dx, unsigned limit, unsigned layer) {
    if (assembled_layer != layer) {
      assembled_layer = layer;
      std::fill(local_weight.begin(), local_weight.end(), 0.);
      for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
        const auto& t = vol_cells[ci].pts;
        const Point p = cur_pos[t[0]];
        const Vec3 a = Sub(cur_pos[t[1]], p), b = Sub(cur_pos[t[2]], p), c = Sub(cur_pos[t[3]], p);
        auto& g = gradients[ci];
        g = {Cross(b, c), Cross(c, a), Cross(a, b)};
        const double det = Dot(a, g[0]);
        if (!(det > 0.)) throw std::runtime_error("Unrepresentable positive motion element");
        Vec3 sum{};
        for (unsigned j = 0; j < 3; ++j) {
          g[j] = Scale(g[j], 1. / det);
          sum = Add(sum, g[j]);
          local_weight[t[j + 1]] += Dot(g[j], g[j]);
        }
        local_weight[t[0]] += Dot(sum, sum);
      }
    }
    for (size_t i = 0; i < n_local; ++i) du[i] = local_to_wall[i] == UINT32_MAX ? Vec3{} : dx[local_to_wall[i]];
    acc_cnt = local_weight;
    stiffness(du);
    diagonal = acc_cnt;
    std::fill(acc_cnt.begin(), acc_cnt.end(), 0.);
    // At a shared vertex each rank contributes its own fraction of the assembled diagonal.
    const auto product = [&]() {
      double value = 0.;
      for (size_t i = 0; i < n_local; ++i) {
        const auto z = Scale(residual[i], 1. / diagonal[i]);
        value += local_weight[i] * Dot(z, z);
      }
      return global_sum(value);
    };
    for (size_t i = 0; i < n_local; ++i) {
      if (!(diagonal[i] > 0.)) throw std::logic_error("Empty elastic diagonal");
      residual[i] = tangent(i, Scale(acc_sum[i], -1.));
      direction[i] = Scale(residual[i], 1. / diagonal[i]);
    }
    double rho = product();
    unsigned it = 0;
    for (; it < limit && rho > 0.; ++it) {
      const double denom = stiffness(direction);
      if (!(denom > 0.) || !std::isfinite(denom)) throw std::runtime_error("Invalid elastic energy");
      const double alpha = rho / denom;
      for (size_t i = 0; i < n_local; ++i) {
        du[i] = Add(du[i], Scale(direction[i], alpha));
        residual[i] = tangent(i, Sub(residual[i], Scale(acc_sum[i], alpha)));
      }
      const double next = product();
      for (size_t i = 0; i < n_local; ++i)
        direction[i] = Add(Scale(residual[i], 1. / diagonal[i]), Scale(direction[i], next / rho));
      rho = next;
    }
    if (!std::isfinite(rho)) throw std::runtime_error("Invalid elastic residual");
    for (size_t i = 0; i < n_local; ++i) {
      if (local_to_wall[i] != UINT32_MAX) {
        if (dx[local_to_wall[i]] != du[i]) throw std::logic_error("Moving wall constraint");
      } else if (is_fixed[i]) {
        if (du[i] != Vec3{}) throw std::logic_error("Fixed constraint");
      } else {
        du[i] = tangent(i, du[i]);
      }
    }
  };

  for (unsigned layer = 1; layer <= options.max_layers; ++layer) {
    auto is_valid_pushed_tet = [&](size_t ci, Point p0, Point p1, Point p2, Point p3) -> bool {
      const auto& vc = vol_cells[ci];
      // CAD-4A: an unmoved outer tet was already validated in the previous layer and must never fail this layer.
      if (Norm(du[vc.pts[0]]) == 0.0 && Norm(du[vc.pts[1]]) == 0.0 &&
          Norm(du[vc.pts[2]]) == 0.0 && Norm(du[vc.pts[3]]) == 0.0) {
        return true;
      }
      if (!IsPositiveTet(p0, p1, p2, p3)) return false;
      if (layer == 1) return true;  // Layer 1 (h0) stays strictly positivity-only so H9 is never compromised.
      return TetHeightRatio(p0, p1, p2, p3) >= min_vol_ratio[ci];
    };
    std::vector<uint8_t> step_active = active;
    std::vector<double> actual_step(nv, 0.0);
    std::vector<Point> cand_top(nv);
    std::vector<Vec3> wall_dx(nv, {0.0, 0.0, 0.0});
    size_t n_cand = 0;
    double max_step = 0.0;
    const size_t thick_before = res.stopped_by_thickness;
    const size_t col_before = res.stopped_by_collision;
    size_t active_entry = 0;
    for (size_t v = 0; v < nv; ++v) active_entry += (step_active[v] != 0);

    for (size_t v = 0; v < nv; ++v) {
      cand_top[v] = front.coords[v];
      if (!step_active[v]) continue;
      const double rem = frame.t_loc[v] - height_so_far[v];
      const double h = ColumnStep(next_step[v], rem);
      if (!h) {
        step_active[v] = 0;
        active[v] = 0;
        ++res.stopped_by_thickness;
        continue;
      }
      actual_step[v] = h;
      const double raw_miter = (v < frame.miter_scale.size()) ? frame.miter_scale[v] : 1.0;
      const double miter = (layer == 1) ? raw_miter : std::min(raw_miter, 2.85);
      const Vec3 dx = Scale(frame.growth_dir[v], h * miter);
      wall_dx[v] = dx;
      cand_top[v] = Add(front.coords[v], dx);
      if (cad2_on && layer == 1) {
        cad2_l1_init_step[v] = h * miter;
        cad2_l1_cand_top[v] = cand_top[v];
      }
      max_step = std::max(max_step, h * miter);
      ++n_cand;
    }
    if (n_cand == 0) break;

    // Reactive H6 front-collision check against non-adjacent triangles.
    WallSpatialGrid front_grid;
    front_grid.Build(front, std::max(max_step * 2.5, 1e-4));
    const auto collides = [&](size_t v, Point site) {
      const auto h = actual_step[v];
      const double clearance_req = 1.5 * h;
      bool collided = false;
      front_grid.QueryBox(site, clearance_req, [&](uint32_t ti) {
        if (collided) return;
        const auto& t = front.triangles[ti];
        if (t[0] == v || t[1] == v || t[2] == v) return;
        bool is_adj = false;
        for (int k = 0; k < 3; ++k) {
          if (std::binary_search(v_neighbors[v].begin(), v_neighbors[v].end(), t[k])) { is_adj = true; break; }
        }
        if (is_adj) return;
        int corner = 0;
        const double d2 = PointTriangleDistSq(site, front.coords[t[0]], front.coords[t[1]], front.coords[t[2]], corner);
        if (d2 < clearance_req * clearance_req) collided = true;
      });
      return collided;
    };
    for (size_t v=0; v<nv; ++v) {
      if (!step_active[v]) continue;
      if (collides(v,cand_top[v])) {
        if (cad2_on && layer == 1) { cad2_l1_stop_reason[v] = 2; cad2_l1_stop_retry[v] = -1; }
        step_active[v] = 0;
        active[v] = 0;
        cand_top[v] = front.coords[v];
        wall_dx[v] = {0.0, 0.0, 0.0};
        ++res.stopped_by_collision;
      }
    }

    if (bl_diag_on && world.rank == 0 && layer <= 4) {
      size_t active_after_col = 0;
      for (size_t v = 0; v < nv; ++v) active_after_col += (step_active[v] != 0);
      std::cout << "CAD4A_LAYER_START layer=" << layer << " active_in=" << active_entry
                << " stop_thick=" << (res.stopped_by_thickness - thick_before)
                << " stop_col=" << (res.stopped_by_collision - col_before)
                << " active_post_col=" << active_after_col << " max_step=" << max_step << std::endl;
    }

    // Assign tentative global IDs for this layer.
    std::vector<Id> new_ids(nv, 0);
    for (size_t v = 0; v < nv; ++v) new_ids[v] = step_active[v] ? (++next_pid) : front.vertex_ids[v];

    // Coupled reactive positivity filter: BOTH BL tets AND pushed-back volume tets must stay strictly positive!
    const auto prescribed = wall_dx;
    bool any_stopped = true;
    for (int retry = 0; retry < 32 && any_stopped; ++retry) {
      any_stopped = false;
      if (retry && layer>1)
        for (size_t v=0; v<nv; ++v)
          if (step_active[v] && wall_dx[v]!=prescribed[v]) {
            wall_dx[v]=prescribed[v];
            cand_top[v]=Add(front.coords[v],wall_dx[v]);
          }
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
        if (!AdvanceTriangle(t, layer, schedule, height_so_far, actual_step, bot, top, act, layer_tets, cnt)) {
          const auto keep = schedule.Recover(layer, t, front, v_tris, step_active, height_so_far, actual_step, cand_top);
          for (int k = 0; k < 3; ++k) {
            if (step_active[t[k]] && !keep[k]) {
              if (cad2_on && layer == 1 && cad2_l1_stop_reason[t[k]] == 0) {
                cad2_l1_stop_reason[t[k]] = 3;
                cad2_l1_stop_retry[t[k]] = retry;
              }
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

      extend_front(wall_dx, std::max<unsigned>(options.smoothing_iters, 30), layer);
      // The exterior and the upper section use a shared point ID in the
      // elasticity problem. Include both in the same clearance inequalities.
      bool slide = false;
      const auto sheet = [&](uint32_t v, Vec3 z) -> Vec3 {
        if (!slide || layer == 1 || !step_active[v] || anchored[v]) return {};
        const auto axis = frame.growth_dir[v];
        return Scale(Sub(z, Scale(axis, Dot(axis, z) / Dot(axis, axis))), actual_step[v]);
      };
      const auto correction_dof = [&](uint32_t i, Vec3 g) {
        const auto v = local_to_wall[i];
        return v == UINT32_MAX ? Scale(tangent(i, g), 1. / std::sqrt(diagonal[i])) : sheet(v, g);
      };
      const auto fits_panel = [&](const std::array<uint32_t, 3>& t, unsigned held) {
        std::array<Node, 3> bot, top;
        std::array<bool, 3> act;
        for (unsigned j = 0; j < 3; ++j) {
          const auto u = t[j];
          bot[j] = {front.vertex_ids[u], front.coords[u]};
          top[j] = {new_ids[u], cand_top[u]};
          act[j] = step_active[u] && !(held & (1u << j));
        }
        std::array<std::array<Node, 4>, 3> proposal;
        int count = 0;
        if (!AdvanceTriangle(t, layer, schedule, height_so_far, actual_step, bot, top, act, proposal, count)) return false;
        // Reconstruct the unshifted proposal, including any columns already
        // stopped below this station. Repeated corrections use one fixed bound.
        for (int i = 0; i < count; ++i) {
          const auto& cell = proposal[i];
          std::array<Point, 4> initial;
          double step = std::numeric_limits<double>::infinity();
          for (unsigned j = 0; j < 4; ++j) {
            initial[j] = cell[j].p;
            for (unsigned c = 0; c < 3; ++c) {
              if (!act[c] || cell[j].id != new_ids[t[c]]) continue;
              initial[j] = Add(bot[c].p, prescribed[t[c]]);
              step = std::min(step, actual_step[t[c]]);
            }
          }
          const auto required = front::LayerFloor(initial, step, options.min_outer_tet_ratio);
          if (TetHeightRatio(cell[0].p, cell[1].p, cell[2].p, cell[3].p) < required) return false;
        }
        return true;
      };
      const auto fits = [&](uint32_t v) {
        if (collides(v, cand_top[v])) return false;
        for (auto f : v_tris[v])
          if (!fits_panel(front.triangles[f], 0)) return false;
        return true;
      };
      const auto adjust = [&](const clearance::Field& correction) {
        std::vector<uint32_t> upper;
        for (const auto& [id, z] : correction) {
          const auto wall_slot = wall.id_to_index.find(id);
          if (wall_slot != wall.id_to_index.end()) {
            upper.push_back(wall_slot->second);
            continue;
          }
          const auto pos = pid_to_local.find(id);
          if (pos == pid_to_local.end()) continue;
          const auto i = pos->second;
          if (is_fixed[i]) throw std::logic_error("Moving a constrained point");
          du[i] = Add(du[i], correction_dof(i, z));
        }
        // Every rank visits the same candidate vertices, including nonlocal
        // ones. Test the entire new slab incident to a vertex before moving on.
        std::sort(upper.begin(), upper.end());
        for (const auto v : upper) {
          const auto id = wall.vertex_ids[v];
          const auto dz = sheet(v, correction.at(id));
          const auto old = wall_dx[v];
          const auto trial = Sub(Add(old, dz), prescribed[v]);
          const auto extent = Norm(trial);
          if (!std::isfinite(extent)) throw std::logic_error("Non-finite BL displacement");
          const auto target = Add(prescribed[v], extent > actual_step[v] ? Scale(trial, actual_step[v] / extent) : trial);
          const auto step = Sub(target, old);
          const auto original = cand_top[v];
          for (double alpha = 1.; alpha > 0.; alpha *= .5) {
            const auto dx = Add(old, Scale(step, alpha));
            const auto x = Add(front.coords[v], dx);
            if (x.x == original.x && x.y == original.y && x.z == original.z) break;
            cand_top[v] = x;
            if (fits(v)) {
              wall_dx[v] = dx;
              const auto pos = pid_to_local.find(id);
              if (pos != pid_to_local.end()) du[pos->second] = dx;
              break;
            }
            cand_top[v] = original;
          }
        }
      };
      // Keep every constraint reached during this displacement, including cells just made admissible.
      std::vector<size_t> touched, rejected;
      // A linearized correction can invert neighbours that were already clear.
      // Keep the entire coupled displacement for the least obstructed iterate.
      uint64_t best = std::numeric_limits<uint64_t>::max();
      std::vector<size_t> best_rejected;
      std::vector<Vec3> best_du, best_wall;
      std::vector<Point> best_top;
      uint64_t obstacles = 0;
      for (unsigned sweep = 0;;) {
        rejected.clear();
        for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
          const auto& t = vol_cells[ci].pts;
          const auto point = [&](unsigned j) { return Add(cur_pos[t[j]], du[t[j]]); };
          if (!is_valid_pushed_tet(ci, point(0), point(1), point(2), point(3))) {
            touched.push_back(ci);
            rejected.push_back(ci);
          }
        }
        const auto bad = world.reduce<uint64_t>(rejected.size(), CPassiveComm::Op::SUM);
        obstacles = bad;
        if (!bad) break;
        if (layer > 1 && bad < best) {
          best = bad;
          best_rejected = rejected;
          best_du = du;
          best_wall = wall_dx;
          best_top = cand_top;
        }
        // Preserve the regular advance whenever the exterior alone can
        // accommodate it. Carry its active constraints into the larger space.
        if (sweep == 12) {
          if (slide || layer == 1) break;
          slide = true;
          sweep = 0;
        }

        std::sort(touched.begin(), touched.end());
        touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
        std::vector<clearance::Plane> local;
        for (const auto ci : touched) {
          const auto& v = vol_cells[ci];
          std::array<Point, 4> p;
          for (unsigned j = 0; j < 4; ++j) p[j] = Add(cur_pos[v.pts[j]], du[v.pts[j]]);
          const auto c = OuterClearance(p, layer == 1 ? 0. : min_vol_ratio[ci]);
          clearance::Plane row{v.cid, {}, {}, c.roundoff - c.value};
          double squared = 0.;
          for (unsigned j = 0; j < 4; ++j) {
            const auto i = v.pts[j];
            row.id[j] = local_pids[i];
            row.gradient[j] = correction_dof(i,c.gradient[j]);
            squared += Dot(row.gradient[j], row.gradient[j]);
          }
          if (!(squared > 0.)) continue;
          const double inv = 1. / std::sqrt(squared);
          for (auto& g : row.gradient) g = Scale(g, inv);
          row.bound *= inv;
          local.push_back(row);
        }
        auto rows = world.size > 1 ? CPassiveComm::Allgatherv(local, nullptr, world.comm) : std::move(local);
        const auto correction = clearance::Solve(rows);
        if (correction.empty()) {
          if (slide || layer == 1) break;
          slide = true;
          sweep = 0;
          continue;
        }
        ++sweep;
        adjust(correction);
      }

      if (obstacles > best) {
        obstacles = best;
        rejected.swap(best_rejected);
        du.swap(best_du);
        wall_dx.swap(best_wall);
        cand_top.swap(best_top);
      }
      front::Retiling patch;
      const bool reconnect = layer > 1 && obstacles;
      if (reconnect) {
        rows::Local(world, [&] {
          if (all_sensors)
            patch.Propose(vol_cells, cur_pos, du, options.min_outer_tet_ratio, rejected);
        });
      }
      std::vector<uint8_t> stop_wall_local(nv, 0);
      bool held_wall = false;
      if (reconnect) {
        std::set<Id> held;
        if (front::CoordinateMotion(world, vol_cells, patch, rejected, local_pids, cur_pos, du, min_vol_ratio,
                                    options.min_outer_tet_ratio, wall, step_active, fits_panel, held)) {
          rejected.clear();
          for (auto id : held) {
            const auto v = wall.id_to_index.find(id);
            if (v != wall.id_to_index.end()) {
              stop_wall_local[v->second] = 1;
              held_wall = true;
            }
            const auto pos = pid_to_local.find(id);
            if (pos != pid_to_local.end()) du[pos->second] = {};
          }
        }
      }
      size_t bad_vol_local = 0;
      size_t bad_pos_local = 0;
      size_t bad_ratio_local = 0;
      size_t bad_nowall_local = 0;
      std::vector<std::string> bad_samples;
      for (const auto ci : rejected) {
        const auto& vc = vol_cells[ci];
        const Point p0 = Add(cur_pos[vc.pts[0]], du[vc.pts[0]]);
        const Point p1 = Add(cur_pos[vc.pts[1]], du[vc.pts[1]]);
        const Point p2 = Add(cur_pos[vc.pts[2]], du[vc.pts[2]]);
        const Point p3 = Add(cur_pos[vc.pts[3]], du[vc.pts[3]]);
        if (!is_valid_pushed_tet(ci, p0, p1, p2, p3)) {
          ++bad_vol_local;
          const bool pos_ok = IsPositiveTet(p0, p1, p2, p3);
          if (!pos_ok) ++bad_pos_local;
          else ++bad_ratio_local;
          bool found_wall = false;
          for (int k = 0; k < 4; ++k) {
            const uint32_t wv = local_to_wall[vc.pts[k]];
            if (wv != UINT32_MAX && step_active[wv]) {
              stop_wall_local[wv] = 1;
              if (cad2_on && layer == 1 && cad2_l1_stop_reason[wv] == 0) {
                cad2_l1_stop_reason[wv] = 4;
                cad2_l1_stop_retry[wv] = retry;
                if (cad2_l1_stop_detail[wv].empty()) {
                  std::ostringstream ds;
                  ds << "vol_tet_cid=" << vc.cid << " ids=[" << local_pids[vc.pts[0]] << "," << local_pids[vc.pts[1]]
                     << "," << local_pids[vc.pts[2]] << "," << local_pids[vc.pts[3]] << "]"
                     << " pre_vol_pos=" << IsPositiveTet(cur_pos[vc.pts[0]], cur_pos[vc.pts[1]], cur_pos[vc.pts[2]], cur_pos[vc.pts[3]])
                     << " du_norms=[" << Norm(du[vc.pts[0]]) << "," << Norm(du[vc.pts[1]]) << ","
                     << Norm(du[vc.pts[2]]) << "," << Norm(du[vc.pts[3]]) << "]";
                  cad2_l1_stop_detail[wv] = ds.str();
                }
              }
              if (retry >= 6) {
                for (uint32_t nb : v_neighbors[wv]) if (step_active[nb]) {
                  stop_wall_local[nb] = 1;
                  if (cad2_on && layer == 1 && cad2_l1_stop_reason[nb] == 0) {
                    cad2_l1_stop_reason[nb] = 5;
                    cad2_l1_stop_retry[nb] = retry;
                  }
                }
              }
              found_wall = true;
            }
          }
          if (!found_wall) ++bad_nowall_local;
          if (bl_diag_on && layer <= 3 && bad_samples.size() < 3) {
            const double pre_r = TetHeightRatio(cur_pos[vc.pts[0]], cur_pos[vc.pts[1]], cur_pos[vc.pts[2]], cur_pos[vc.pts[3]]);
            const double cur_r = TetHeightRatio(p0, p1, p2, p3);
            const Point ctr{(p0.x + p1.x + p2.x + p3.x) * 0.25, (p0.y + p1.y + p2.y + p3.y) * 0.25,
                            (p0.z + p1.z + p2.z + p3.z) * 0.25};
            std::ostringstream ss;
            ss << "cid=" << vc.cid << " pos=" << (pos_ok ? 1 : 0) << " r=" << cur_r << " pre_r=" << pre_r
               << " min_r=" << min_vol_ratio[ci] << " fw=" << (found_wall ? 1 : 0)
               << " du_max=" << std::max({Norm(du[vc.pts[0]]), Norm(du[vc.pts[1]]), Norm(du[vc.pts[2]]), Norm(du[vc.pts[3]])})
               << " xyz=(" << ctr.x << "," << ctr.y << "," << ctr.z << ")";
            bad_samples.push_back(ss.str());
          }
          if (!found_wall) {
            const Point ctr{(p0.x + p1.x + p2.x + p3.x) * 0.25, (p0.y + p1.y + p2.y + p3.y) * 0.25,
                            (p0.z + p1.z + p2.z + p3.z) * 0.25};
            const double cluster_r = (retry >= 12) ? std::max(max_step * 8.0, 0.03) : std::max(max_step * 4.0, 0.015);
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
                for (uint32_t nb : v_neighbors[best_wv]) {
                  if (step_active[nb]) stop_wall_local[nb] = 1;
                  if (retry >= 16) {
                    for (uint32_t nb2 : v_neighbors[nb]) if (step_active[nb2]) stop_wall_local[nb2] = 1;
                  }
                }
              }
            }
          }
        }
      }
      uint64_t bad_vol_global = bad_vol_local;
      uint64_t bad_pos_global = bad_pos_local;
      uint64_t bad_ratio_global = bad_ratio_local;
      uint64_t bad_nowall_global = bad_nowall_local;
      if (world.size > 1) {
        bad_vol_global = CPassiveComm::Allreduce(uint64_t(bad_vol_local), CPassiveComm::Op::SUM, world.comm);
        if (bl_diag_on) {
          bad_pos_global = CPassiveComm::Allreduce(uint64_t(bad_pos_local), CPassiveComm::Op::SUM, world.comm);
          bad_ratio_global = CPassiveComm::Allreduce(uint64_t(bad_ratio_local), CPassiveComm::Op::SUM, world.comm);
          bad_nowall_global = CPassiveComm::Allreduce(uint64_t(bad_nowall_local), CPassiveComm::Op::SUM, world.comm);
        }
      }
      if (bad_vol_global > 0 || held_wall) {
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
        if (bl_diag_on && layer <= 3) {
          if (world.rank == 0) {
            std::cout << "CAD4A_RETRY layer=" << layer << " retry=" << retry
                      << " bad_vol=" << bad_vol_global << " bad_pos=" << bad_pos_global
                      << " bad_ratio=" << bad_ratio_global << " bad_nowall=" << bad_nowall_global
                      << " newly_stopped=" << newly_stopped << std::endl;
          }
          if (!bad_samples.empty() && (retry == 0 || retry == 31 || newly_stopped == 0)) {
            for (const auto& s : bad_samples)
              std::cout << "CAD4A_BAD_TET rank=" << world.rank << " layer=" << layer << " retry=" << retry
                        << " " << s << std::endl;
          }
        }
        if (newly_stopped == 0) {
          result.reason = "BL layer " + std::to_string(layer) + " retry failed to isolate invalid volume cells.";
          size_t killed = 0;
          // Fallback: stop all remaining active vertices for this layer cleanly so zero inversions occur.
          for (size_t v = 0; v < nv; ++v) {
            if (step_active[v]) {
              step_active[v] = 0;
              active[v] = 0;
              cand_top[v] = front.coords[v];
              wall_dx[v] = {0.0, 0.0, 0.0};
              new_ids[v] = front.vertex_ids[v];
              ++res.stopped_by_validity;
              ++killed;
            }
          }
          if (bl_diag_on && world.rank == 0) {
            std::cout << "CAD4A_LAYER_ABORT layer=" << layer << " cause=newly_stopped_0 retry=" << retry
                      << " killed=" << killed << " bad_vol=" << bad_vol_global << std::endl;
          }
          std::fill(du.begin(), du.end(), Vec3{0.0, 0.0, 0.0});
          break;
        }
        // A coordinated hold already includes the incident layer cells and the exterior displacement.
        any_stopped = bad_vol_global > 0;
        if (held_wall && std::none_of(step_active.begin(), step_active.end(), [](uint8_t v) { return v; })) break;
      }
      if (!any_stopped && reconnect) {
        // Unresolved obstacles on any owner discard the entire trial. Only an
        // accepted advance may change the stencil used at the next station.
        const Id width = world.reduce<uint64_t>(patch.fresh.size(), CPassiveComm::Op::MAX);
        if (width > (std::numeric_limits<Id>::max() - next_cid) / world.size)
          throw std::overflow_error("Invalid BL exterior cell numbering.");
        rows::Local(world, [&] {
          std::sort(patch.old.rbegin(), patch.old.rend());
          for (auto i : patch.old) {
            vol_cells[i] = vol_cells.back();
            vol_cells.pop_back();
            min_vol_ratio[i] = min_vol_ratio.back();
            min_vol_ratio.pop_back();
          }
          for (size_t j = 0; j < patch.fresh.size(); ++j) {
            const Id cid = next_cid + 1 + width * world.rank + j;
            vol_cells.push_back({cid, patch.fresh[j]});
            min_vol_ratio.push_back(options.min_outer_tet_ratio);
          }
          gradients.resize(vol_cells.size());
        });
        next_cid += width * world.size;
        reserved += width * world.size;
      }
    }
    if (any_stopped) {
      result.reason = "BL layer " + std::to_string(layer) + " exhausted the positivity retry budget.";
      size_t killed = 0;
      // Retry budget exhausted while bad_vol_global > 0: abort this layer cleanly so zero inversions are ever committed.
      for (size_t v = 0; v < nv; ++v) {
        if (step_active[v]) {
          step_active[v] = 0;
          active[v] = 0;
          cand_top[v] = front.coords[v];
          wall_dx[v] = {0.0, 0.0, 0.0};
          new_ids[v] = front.vertex_ids[v];
          ++res.stopped_by_validity;
          ++killed;
        }
      }
      if (bl_diag_on && world.rank == 0) {
        std::cout << "CAD4A_LAYER_ABORT layer=" << layer << " cause=retry_exhausted killed=" << killed << std::endl;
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
    // CAD-4A: Layer 1 is positivity-only (H9 priority); re-clamp min_vol_ratio to post-Layer-1 ratios
    // so Layer 2+ never demands an impossible pre-Layer-1 ratio on a tet legitimately compressed in Layer 1.
    if (layer == 1) {
      for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
        const auto& vc = vol_cells[ci];
        if (vol_displaced[vc.pts[0]] || vol_displaced[vc.pts[1]] ||
            vol_displaced[vc.pts[2]] || vol_displaced[vc.pts[3]]) {
          const double r1 = TetHeightRatio(cur_pos[vc.pts[0]], cur_pos[vc.pts[1]],
                                           cur_pos[vc.pts[2]], cur_pos[vc.pts[3]]);
          min_vol_ratio[ci] = std::min(min_vol_ratio[ci], 0.5 * r1);
        }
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
      if (!AdvanceTriangle(t, layer, schedule, height_so_far, actual_step, bot, top, act, layer_tets, cnt)) {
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
          const auto& wt = wall.triangles[ti];
          const double h0 = (frame.h0_loc.size() == nv)
                                ? ((frame.h0_loc[wt[0]] + frame.h0_loc[wt[1]] + frame.h0_loc[wt[2]]) / 3.0)
                                : specs[wall.tri_spec[ti]].h0;
          const Vec3 cr = Cross(Sub(tv[1].p, tv[0].p), Sub(tv[2].p, tv[0].p));
          const double area2 = Norm(cr);
          const double h_cur = (area2 > 1e-30) ? std::abs(Dot(Sub(tv[3].p, tv[0].p), cr)) / area2 : h0;
          if (h_cur > 1.08 * h0) {
            const double lam = h0 / h_cur;
            const double wb = (1.0 - lam) / 3.0;
            const Point p_apex{
                tv[0].p.x + wb * ((tv[1].p.x - tv[0].p.x) + (tv[2].p.x - tv[0].p.x)) + lam * (tv[3].p.x - tv[0].p.x),
                tv[0].p.y + wb * ((tv[1].p.y - tv[0].p.y) + (tv[2].p.y - tv[0].p.y)) + lam * (tv[3].p.y - tv[0].p.y),
                tv[0].p.z + wb * ((tv[1].p.z - tv[0].p.z) + (tv[2].p.z - tv[0].p.z)) + lam * (tv[3].p.z - tv[0].p.z)};
            const Node np{++next_pid, p_apex};
            const std::array<std::array<Node, 4>, 4> sub{{{tv[0], tv[1], tv[2], np},
                                                          {tv[0], tv[1], np, tv[3]},
                                                          {tv[1], tv[2], np, tv[3]},
                                                          {tv[2], tv[0], np, tv[3]}}};
            bool all_sub_pos = true;
            for (int s = 0; s < 4; ++s) {
              if (!IsPositiveTet(sub[s][0].p, sub[s][1].p, sub[s][2].p, sub[s][3].p)) { all_sub_pos = false; break; }
            }
            if (all_sub_pos) {
              ++res.stellar_points;
              for (int s = 0; s < 4; ++s) {
                BLExtrudedTet et;
                et.cell.id = ++next_cid;
                et.cell.v = sub[s];
                et.layer_id = 1;
                et.wall_tri = ti;
                et.spec_index = wall.tri_spec[ti];
                et.on_wall = (s == 0);
                emit(et, bot, top);
              }
              continue;
            }
          }
        }
        BLExtrudedTet et;
        et.cell.id = ++next_cid;
        et.cell.v = layer_tets[k];
        et.layer_id = uint8_t(std::min<unsigned>(layer, 255));
        et.wall_tri = ti;
        et.spec_index = wall.tri_spec[ti];
        et.on_wall = (layer == 1 && k == 0);
        emit(et, bot, top);
      }
    }

    // Advance front surface.
    for (size_t v = 0; v < nv; ++v) {
      if (step_active[v]) {
        if (wall_dx[v]!=prescribed[v] && !frame.ridges.empty()) moved.emplace(new_ids[v],cand_top[v]);
        front.vertex_ids[v] = new_ids[v];
        front.coords[v] = cand_top[v];
        height_so_far[v] += actual_step[v];
        next_step[v] *= specs[frame.vertex_spec[v]].growth;
        ++res.vertex_layers[v];
      }
    }
    if (!frame.ridges.empty()) stations.push_back(front.vertex_ids);
    res.layers_built = layer;
  }

  front.BuildIndex();
  result.generated_tets = size_t(next_cid - cell_id_base - reserved);
  res.outer_skin = std::move(front);
  res.valid = result.reason.empty() && res.layers_built > 0;
  // P1.6: Report per-column layer and thickness/T_loc distributions explicitly (distinguishing physical vs validity stops).
  if (world.rank == 0 && nv > 0) {
    std::vector<unsigned> lay_sorted(res.vertex_layers.begin(), res.vertex_layers.end());
    std::sort(lay_sorted.begin(), lay_sorted.end());
    std::vector<double> t_ratio;
    t_ratio.reserve(nv);
    for (size_t v = 0; v < nv; ++v) {
      const double t_loc = (v < frame.t_loc.size() && frame.t_loc[v] > 1e-30) ? frame.t_loc[v] : 1.0;
      t_ratio.push_back(height_so_far[v] / t_loc);
    }
    std::sort(t_ratio.begin(), t_ratio.end());
    auto pct_u = [&](double p) { return lay_sorted[std::min(nv - 1, size_t(p * double(nv - 1)))]; };
    auto pct_d = [&](double p) { return t_ratio[std::min(nv - 1, size_t(p * double(nv - 1)))]; };
    std::cout << "NATIVE3D_BL_COLUMN_DIST nv=" << nv
              << " layers_min/p10/p50/p90/max=" << lay_sorted.front() << "/" << pct_u(0.10) << "/" << pct_u(0.50)
              << "/" << pct_u(0.90) << "/" << lay_sorted.back()
              << " T_ratio_min/p10/p50/p90/max=" << t_ratio.front() << "/" << pct_d(0.10) << "/" << pct_d(0.50)
              << "/" << pct_d(0.90) << "/" << t_ratio.back()
              << " stop_valid=" << res.stopped_by_validity
              << " stop_collision=" << res.stopped_by_collision
              << " stop_thickness=" << res.stopped_by_thickness << std::endl;
  }
  if (!res.valid) {
    if (result.reason.empty()) result.reason = "ExtrudeAndStitchBLMultiLayer built zero layers.";
    res.reason = result.reason;
    return result;
  }

  // 4. Build final stitched mesh: update volume coordinates, remap wall IDs -> outer_skin IDs, insert BL tets.
  for (size_t i = 0; i < n_local; ++i) {
    if (vol_displaced[i] && local_to_wall[i] == UINT32_MAX) ++st.displaced_volume_vertices;
  }

  // Keep the donor immutable until both the exterior and the BL are valid.
  std::unordered_map<FaceKey, SU2Native3D::FacetBinding, FaceKeyHash> bindings;
  if (reserved) {
    for (const auto& entry : working) {
      const auto& original = entry.second;
      for (unsigned j = 0; j < 4; ++j) {
        if (!original.physical[j].present) continue;
        const auto& v = original.cell.v;
        bindings.emplace(MakeFaceKey(v[(j + 1) % 4].id, v[(j + 2) % 4].id, v[(j + 3) % 4].id),
                         original.physical[j]);
      }
    }
  }
  size_t local_bad = 0;
  auto hint = staged.begin();
  for (const auto& vc : vol_cells) {
    const bool created = vc.cid > cell_id_base;
    const auto installed = staged.emplace_hint(hint, vc.cid, created ? OwnedCell{} : working.at(vc.cid));
    hint = std::next(installed);
    auto& row = installed->second;
    if (created) {
      row.cell.id = vc.cid;
      row.sensor_present = true;
      for (unsigned k = 0; k < 4; ++k) {
        row.cell.v[k].id = local_pids[vc.pts[k]];
        row.sensor[k] = local_sensor[vc.pts[k]];
      }
    }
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
      const auto face = fidx[f];
      const auto fk = MakeFaceKey(local_pids[vc.pts[face[0]]], local_pids[vc.pts[face[1]]], local_pids[vc.pts[face[2]]]);
      if (created) {
        const auto it = bindings.find(fk);
        if (it != bindings.end()) row.physical[f] = it->second;
      }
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
  if (staged.size() != vol_cells.size() + st.inserted_bl_tets) ++local_bad;
  const uint64_t global_bad =
      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(local_bad), CPassiveComm::Op::SUM, world.comm) : local_bad;
  st.non_positive_volume_cells = size_t(global_bad);
  if (global_bad > 0) {
    result.stitch.non_positive_volume_cells = st.non_positive_volume_cells;
    result.reason = "Coupled multi-layer BL stitch produced invalid or duplicate volume cells (rolled back).";
    return result;
  }

  uint64_t local_stellar = 0;
  // Exact 1-to-4 interior stellar H9 guarantee for any wall triangle that pinched out at layer 1 (0 extruded layers):
  // splits ONLY that single owned wall-adjacent tet at p_apex = ((1-lam)/3)*(a+b+c) + lam*apex with lam = h0 / h_cur,
  // preserving 100% outer face conformity, positive volumes, physical bindings, and exact altitude = 1.000000 * h0!
  {
    Id fb_pid = next_pid + 100 + Id(world.rank);
    Id fb_cid = next_cid + 100 + Id(world.rank);
    const Id stride = Id(std::max(1, world.size));
    auto next_fb_pid = [&]() { const Id v = fb_pid; fb_pid += stride; return v; };
    auto next_fb_cid = [&]() { const Id v = fb_cid; fb_cid += stride; return v; };
    std::vector<uint32_t> unextruded_tris;
    for (uint32_t ti : local_wall_tris)
      if (!extruded[ti]) unextruded_tris.push_back(ti);
    if (!unextruded_tris.empty()) {
      std::unordered_map<FaceKey, uint32_t, FaceKeyHash> unext_map;
      for (uint32_t ti : unextruded_tris) {
        const auto& t = wall.triangles[ti];
        unext_map.emplace(MakeFaceKey(wall.vertex_ids[t[0]], wall.vertex_ids[t[1]], wall.vertex_ids[t[2]]), ti);
      }
      // Repeat up to 4 passes so even a tet bridging 2 or 3 unextruded wall faces (e.g. sharp trailing edge)
      // has EVERY unextruded wall face capped simultaneously with exact barycentric weights w[f] = h0 / h[f]!
      for (int pass = 0; pass < 4 && !unext_map.empty(); ++pass) {
        struct UnextCellTask {
          Id cid;
          std::vector<std::pair<unsigned, uint32_t>> faces;  // (local face index f, wall triangle index ti)
        };
        std::vector<UnextCellTask> to_split;
        for (const auto& [cid, row] : staged) {
          if (st.protection.IsProtectedCell(cid)) continue;
          UnextCellTask task;
          task.cid = cid;
          for (unsigned f = 0; f < 4; ++f) {
            const FaceKey fk = MakeFaceKey(row.cell.v[fidx[f][0]].id, row.cell.v[fidx[f][1]].id,
                                           row.cell.v[fidx[f][2]].id);
            const auto uit = unext_map.find(fk);
            if (uit != unext_map.end()) task.faces.push_back({f, uit->second});
          }
          if (!task.faces.empty()) to_split.push_back(std::move(task));
        }
        if (to_split.empty()) break;
        for (const auto& task : to_split) {
          const Id cid = task.cid;
          const auto orig_row = staged.at(cid);
          const auto& v = orig_row.cell.v;
          std::array<double, 4> h_face{0.0, 0.0, 0.0, 0.0};
          std::array<double, 4> h0_face{0.0, 0.0, 0.0, 0.0};
          std::array<bool, 4> is_wf{false, false, false, false};
          bool any_tall = false;
          unsigned tallest_f = 0;
          double max_ratio = 0.0;
          for (const auto& [wf, ti] : task.faces) {
            is_wf[wf] = true;
            const auto& wt = wall.triangles[ti];
            h0_face[wf] = (frame.h0_loc.size() == nv)
                              ? ((frame.h0_loc[wt[0]] + frame.h0_loc[wt[1]] + frame.h0_loc[wt[2]]) / 3.0)
                              : specs[wall.tri_spec[ti]].h0;
            const Point& pa = v[fidx[wf][0]].p;
            const Point& pb = v[fidx[wf][1]].p;
            const Point& pc = v[fidx[wf][2]].p;
            const Point& pd = v[wf].p;
            const Vec3 cr = Cross(Sub(pb, pa), Sub(pc, pa));
            const double area2 = Norm(cr);
            h_face[wf] = (area2 > 1e-30) ? std::abs(Dot(Sub(pd, pa), cr)) / area2 : h0_face[wf];
            const double ratio = h_face[wf] / h0_face[wf];
            if (h_face[wf] > 1.08 * h0_face[wf]) any_tall = true;
            if (ratio > max_ratio) {
              max_ratio = ratio;
              tallest_f = wf;
            }
          }
          if (!any_tall) {
            if (cad2_on) {
              for (const auto& [wf, ti] : task.faces) {
                if (h_face[wf] < 0.90 * h0_face[wf]) {
                  const auto& wt = wall.triangles[ti];
                  const Point ctr{(v[fidx[wf][0]].p.x + v[fidx[wf][1]].p.x + v[fidx[wf][2]].p.x) / 3.0,
                                  (v[fidx[wf][0]].p.y + v[fidx[wf][1]].p.y + v[fidx[wf][2]].p.y) / 3.0,
                                  (v[fidx[wf][0]].p.z + v[fidx[wf][1]].p.z + v[fidx[wf][2]].p.z) / 3.0};
                  std::ofstream mf(std::string(cad2_dir) + "/cad2_unext_r" + std::to_string(world.rank) + ".txt", std::ios::app);
                  mf << "CAD2_UNEXT_SHORT rank=" << world.rank << " cid=" << cid << " tri=" << ti
                     << " h_face=" << h_face[wf] << " h0=" << h0_face[wf] << " ratio=" << (h_face[wf] / h0_face[wf])
                     << " apex_id=" << v[wf].id << " is_orig_vol=" << (v[wf].id <= cad2_p_base_start ? 1 : 0)
                     << " apex_xyz=(" << v[wf].p.x << "," << v[wf].p.y << "," << v[wf].p.z << ")"
                     << " ctr=(" << ctr.x << "," << ctr.y << "," << ctr.z << ")\n";
                  for (int c = 0; c < 3; ++c) {
                    const uint32_t wv = wt[c];
                    const Point& wp = wall.coords[wv];
                    mf << "  wall_v[" << c << "] idx=" << wv << " id=" << wall.vertex_ids[wv]
                       << " xyz=(" << wp.x << "," << wp.y << "," << wp.z << ")"
                       << " h0_loc=" << (wv < frame.h0_loc.size() ? frame.h0_loc[wv] : specs[frame.vertex_spec[wv]].h0)
                       << " t_loc=" << frame.t_loc[wv] << " miter=" << frame.miter_scale[wv]
                       << " gdir=(" << frame.growth_dir[wv][0] << "," << frame.growth_dir[wv][1] << "," << frame.growth_dir[wv][2] << ")"
                       << " nrm=(" << frame.normal[wv][0] << "," << frame.normal[wv][1] << "," << frame.normal[wv][2] << ")"
                       << " crease=" << int(frame.crease_kind[wv]) << " layers=" << res.vertex_layers[wv]
                       << " l1_stop=" << cad2_l1_stop_reason[wv] << " l1_retry=" << cad2_l1_stop_retry[wv]
                       << " l1_step=" << cad2_l1_init_step[wv]
                       << " detail=" << (cad2_l1_stop_detail[wv].empty() ? "none" : cad2_l1_stop_detail[wv]) << "\n";
                  }
                }
              }
            }
            for (const auto& [wf, ti] : task.faces) {
              unext_map.erase(MakeFaceKey(v[fidx[wf][0]].id, v[fidx[wf][1]].id, v[fidx[wf][2]].id));
            }
            for (const auto& face : task.faces) res.caps[cid].push_back(face.second);
            st.protection.cell_layer.emplace(cid, uint8_t(1));
            continue;
          }

          // Compute simultaneous barycentric weights w[0..3] so every wall face f gets altitude w[f]*h_face[f] ~ h0.
          std::array<bool, 4> cap_mask = is_wf;
          auto build_weights = [&](const std::array<bool, 4>& mask, double scale, std::array<double, 4>& w) -> bool {
            w = {0.0, 0.0, 0.0, 0.0};
            double sum_w = 0.0;
            int n_free = 0;
            for (unsigned j = 0; j < 4; ++j) {
              if (mask[j]) {
                w[j] = std::clamp(scale * h0_face[j] / std::max(h_face[j], 1e-30), 1e-6, 0.94);
                sum_w += w[j];
              } else {
                ++n_free;
              }
            }
            if (n_free == 0 || sum_w >= 0.995) return false;
            const double w_free = (1.0 - sum_w) / double(n_free);
            for (unsigned j = 0; j < 4; ++j) if (!mask[j]) w[j] = w_free;
            return true;
          };
          std::array<double, 4> w{};
          if (!build_weights(cap_mask, 1.0, w)) {
            cap_mask = {false, false, false, false};
            cap_mask[tallest_f] = true;
          }
          static constexpr std::array<double, 8> kScales{1.00, 1.02, 0.98, 1.04, 0.96, 1.06, 0.94, 1.07};
          Point p_apex{};
          std::array<std::array<Node, 4>, 4> sub_v{};
          Node np{};
          bool all_sub_pos = false;
          for (double sc : kScales) {
            if (!build_weights(cap_mask, sc, w)) continue;
            p_apex = {
                v[0].p.x + w[1] * (v[1].p.x - v[0].p.x) + w[2] * (v[2].p.x - v[0].p.x) + w[3] * (v[3].p.x - v[0].p.x),
                v[0].p.y + w[1] * (v[1].p.y - v[0].p.y) + w[2] * (v[2].p.y - v[0].p.y) + w[3] * (v[3].p.y - v[0].p.y),
                v[0].p.z + w[1] * (v[1].p.z - v[0].p.z) + w[2] * (v[2].p.z - v[0].p.z) + w[3] * (v[3].p.z - v[0].p.z)};
            np = {0, p_apex};
            all_sub_pos = true;
            for (unsigned s = 0; s < 4; ++s) {
              sub_v[s] = v;
              sub_v[s][s] = np;
              if (!IsPositiveTet(sub_v[s][0].p, sub_v[s][1].p, sub_v[s][2].p, sub_v[s][3].p)) {
                all_sub_pos = false;
                break;
              }
            }
            if (all_sub_pos) break;
          }
          if (all_sub_pos) {
            ++local_stellar;
            np.id = next_fb_pid();
            for (unsigned s = 0; s < 4; ++s) sub_v[s][s] = np;
            Tensor snp{0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
            for (unsigned j = 0; j < 4; ++j) {
              snp.xx += w[j] * orig_row.sensor[j].xx; snp.xy += w[j] * orig_row.sensor[j].xy;
              snp.xz += w[j] * orig_row.sensor[j].xz; snp.yy += w[j] * orig_row.sensor[j].yy;
              snp.yz += w[j] * orig_row.sensor[j].yz; snp.zz += w[j] * orig_row.sensor[j].zz;
            }
            std::unordered_map<FaceKey, SU2Native3D::FacetBinding, FaceKeyHash> orig_phys;
            for (unsigned f = 0; f < 4; ++f) {
              if (!orig_row.physical[f].present) continue;
              orig_phys.emplace(MakeFaceKey(v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id),
                                orig_row.physical[f]);
            }
            for (const auto& [wf, ti] : task.faces) {
              if (cap_mask[wf]) unext_map.erase(MakeFaceKey(v[fidx[wf][0]].id, v[fidx[wf][1]].id, v[fidx[wf][2]].id));
            }
            staged.erase(cid);
            for (unsigned s = 0; s < 4; ++s) {
              OwnedCell oc;
              oc.cell.id = next_fb_cid();
              oc.cell.v = sub_v[s];
              oc.sensor = orig_row.sensor;
              oc.sensor[s] = snp;
              oc.sensor_present = orig_row.sensor_present;
              for (unsigned f = 0; f < 4; ++f) {
                const FaceKey fk = MakeFaceKey(oc.cell.v[fidx[f][0]].id, oc.cell.v[fidx[f][1]].id,
                                               oc.cell.v[fidx[f][2]].id);
                const auto pit = orig_phys.find(fk);
                if (pit != orig_phys.end()) oc.physical[f] = pit->second;
              }
              const Id new_cid = oc.cell.id;
              staged.emplace(new_cid, std::move(oc));
              if (cap_mask[s]) {
                for (const auto& face : task.faces)
                  if (face.first == s) res.caps[new_cid].push_back(face.second);
                st.protection.cell_layer.emplace(new_cid, uint8_t(1));
                ++st.inserted_bl_tets;
              }
            }
          } else {
            for (const auto& [wf, ti] : task.faces) {
              unext_map.erase(MakeFaceKey(v[fidx[wf][0]].id, v[fidx[wf][1]].id, v[fidx[wf][2]].id));
            }
            for (const auto& face : task.faces) res.caps[cid].push_back(face.second);
            st.protection.cell_layer.emplace(cid, uint8_t(1));
          }
        }
      }
    }
  }
  if (!frame.ridges.empty()) {
    front::ShareRidgeMetrics(world, frame, wall_sensor, res.wall_sensors);
    // The local first-row caps use rank-strided IDs. Reserve everything
    // above their high water mark for deterministic section changes.
    for (const auto& entry : staged) {
      next_cid = std::max(next_cid, entry.first);
      for (const auto& node : entry.second.cell.v) next_pid = std::max(next_pid, node.id);
    }
    next_cid = world.reduce<uint64_t>(next_cid, CPassiveComm::Op::MAX);
    next_pid = world.reduce<uint64_t>(next_pid, CPassiveComm::Op::MAX);
    const auto skin = res.outer_skin;
    std::unordered_set<Id> previous_skin_cells;
    previous_skin_cells.swap(st.protection.outer_skin_tets);
    std::vector<uint8_t> blocked(nv);
    std::unordered_map<Id, double> reduced;
    for (size_t i = 0; i < vol_cells.size(); ++i)
      if (min_vol_ratio[i] < options.min_outer_tet_ratio) reduced.emplace(vol_cells[i].cid, min_vol_ratio[i]);

    size_t previous = nv + 1;
    for (;;) {
      front::Sections phase{wall, frame, specs, stations, schedule, wall_tri_binding, options.retain_tets,
                            res, st, staged, next_pid, next_cid, {}, {}, {}, {}, {}, {}, {}};
      phase.layout.Build(wall, frame.ridges, frame.crease_kind, res.wall_sensors);
      const auto cut = phase.Plan(v_neighbors, height_so_far, next_step, active, blocked);
      const size_t openings = std::count(phase.open.begin(), phase.open.end(), uint8_t(1));
      if (!openings) {
        previous_skin_cells.swap(st.protection.outer_skin_tets);
        break;
      }
      if (openings >= previous) throw std::logic_error("Non-decreasing BL opening conflict set.");
      previous = openings;
      rows::Local(world, [&] {
        phase.Grow(height_so_far, moved, cut, next_step, active);
        phase.Join();
      });
      if (!front::SameBoundary(world, phase.entries)) {
        result.reason = "The change of BL sections left an unmatched oriented face.";
        return result;
      }
      std::vector<uint32_t> conflicts;
      if (front::Recover(world, phase, reduced, options.min_outer_tet_ratio, conflicts)) {
        // Keep only directions from the accepted opening, never those of a discarded candidate.
        for (const auto& cut : phase.replacement) {
          const auto& arc = cut.second;
          for (unsigned j = 0; j <= arc.intervals; ++j) {
            const auto id = arc.PointId(j);
            res.fan_axis.emplace(id, phase.sites.at(id).normal);
          }
        }
        for (size_t v = 0; v < res.released.size(); ++v)
          if (res.released[v] > 1) res.fan_axis.emplace(stations.at(res.released[v] - 2)[v], Vec3{});
        result.generated_tets += phase.generated;
        break;
      }
      if (world.size > 1) {
        const auto all = CPassiveComm::Allgatherv(conflicts, nullptr, world.comm);
        bool different = all.size() != world.size * conflicts.size();
        if (!different)
          for (int r = 0; r < world.size; ++r)
            different |= !std::equal(conflicts.begin(), conflicts.end(), all.begin() + r * conflicts.size());
        if (world.reduce<unsigned>(different, CPassiveComm::Op::MAX))
          throw std::logic_error("Inconsistent BL sector selection.");
      }
      if (conflicts.empty()) {
        result.reason = "Cannot join the BL sections to the outer volume at positive clearance.";
        return result;
      }
      rows::Local(world, [&] {
        for (const auto v : conflicts) blocked.at(v) = 1;
        phase.Restore(skin, next_cid);
      });
    }
  }

  res.stellar_points += world.reduce(local_stellar, CPassiveComm::Op::SUM);
  for (Id id : wall.vertex_ids) st.protection.wall_vertices.insert(id);
  for (Id id : res.outer_skin.vertex_ids) st.protection.outer_skin_vertices.insert(id);

  working.swap(staged);
  st.valid = true;
  result.stitch = std::move(st);
  result.valid = true;
  return result;
}

namespace {
// Impose the dual normal spacing without changing any tangent-plane quadratic form.
void ConstrainNormal(Tensor& t, const Vec3& n, double h) {
  // For M=LL^T the squared dual length is |L^-1 n|^2.
  const double a = std::sqrt(t.xx), b = t.xy / a, c = t.xz / a;
  const double d = std::sqrt(t.yy - b * b), e = (t.yz - b * c) / d;
  const double f = std::sqrt(t.zz - c * c - e * e);
  const double u = n[0] / a, v = (n[1] - b * u) / d, w = (n[2] - c * u - e * v) / f;
  const double dual = u * u + v * v + w * w;
  if (!(dual > 0) || !std::isfinite(dual)) throw std::runtime_error("Invalid sensor in BL transition.");
  const double gain = std::max(0., 1. / (h * h) - 1. / dual);
  t.xx += gain * n[0] * n[0];
  t.xy += gain * n[0] * n[1];
  t.xz += gain * n[0] * n[2];
  t.yy += gain * n[1] * n[1];
  t.yz += gain * n[1] * n[2];
  t.zz += gain * n[2] * n[2];
}
}  // namespace

void ApplyBLTransition(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                       const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion, unsigned max_layers,
                       Owned& outer, Owned& layers) {
  const auto& skin = extrusion.outer_skin;
  const auto nv = wall.coords.size();
  const auto ns = skin.coords.size();
  if (!nv) return;
  const double slope = std::max(1.4, specs.at(0).hgrad) - 1.;
  const double hmin = std::max(1.e-6, specs.front().hmin), hmax = std::max(hmin, specs.front().hmax);
  std::vector<Point> predicted = wall.coords;
  std::vector<double> height(nv);
  std::vector<Vec3> normal(nv);
  // Determine the frame from the prescribed offsets, independently of any validity stops during motion.
  for (size_t i = 0; i < nv; ++i) {
    const auto& spec = specs.at(frame.vertex_spec.at(i));
    const double first = frame.h0_loc.size() == nv ? frame.h0_loc[i] : spec.h0;
    const auto count = std::max<unsigned>(1, extrusion.vertex_layers.at(i));
    const double last = first * std::pow(spec.growth, double(count - 1));
    height[i] = std::clamp(std::max(2. * last, 5.e-4), hmin, hmax);
    double depth = 0., step = first;
    for (unsigned k = 0; k < max_layers; ++k) {
      const auto delta = ColumnStep(step, frame.t_loc[i] - depth);
      if (!delta) break;
      depth += delta;
      step *= spec.growth;
    }
    const double initial = std::min(depth, first);
    const double miter = i < frame.miter_scale.size() ? frame.miter_scale[i] : 1.;
    const double offset = initial * miter + (depth - initial) * std::min(miter, 2.85);
    predicted[i] = Add(wall.coords[i], Scale(frame.growth_dir[i], offset));
  }
  for (const auto& t : wall.triangles) {
    const auto a = predicted[t[0]];
    const auto area = Cross(Sub(predicted[t[1]], a), Sub(predicted[t[2]], a));
    for (auto v : t) normal[v] = Add(normal[v], area);
  }
  for (auto& n : normal) {
    if (!(Norm(n) > 0.)) throw std::runtime_error("Undefined BL transition normal.");
    n = Normalize(n);
  }

  using Label = std::pair<double, Id>;
  struct Site {
    Point p;
    Label label;
    std::vector<Id> adjacent;
    bool changed = false;
  };
  struct Update {
    Id vertex, source;
    double h;
  };
  std::unordered_map<Id, Site> sites;
  std::unordered_map<Id, size_t> column;
  sites.reserve(outer.size() / 4 + nv);
  std::priority_queue<std::pair<Label, Id>, std::vector<std::pair<Label, Id>>, std::greater<>> queue;
  if (!extrusion.source.empty()) {
    height.resize(ns);
    normal.resize(ns);
    for (size_t i = 0; i < ns; ++i) {
      if (i >= nv) height[i] = height.at(extrusion.source.at(i));
      if (Norm(extrusion.skin_normal.at(i)) > 0.) normal[i] = extrusion.skin_normal[i];
    }
  }
  for (size_t i = 0; i < ns; ++i) {
    const Id id = skin.vertex_ids.at(i);
    if (!column.emplace(id, i).second) throw std::runtime_error("Duplicate BL transition seed.");
    sites.emplace(id, Site{skin.coords.at(i), {height[i], id}, {}});
    if (height[i] < hmax) queue.emplace(Label{height[i], id}, id);
  }
  for (const auto& entry : outer) {
    const auto& nodes = entry.second.cell.v;
    for (auto& v : nodes) {
      auto& links = sites.try_emplace(v.id, Site{v.p, {hmax, 0}, {}}).first->second.adjacent;
      for (auto& w : nodes)
        if (w.id != v.id) links.push_back(w.id);
    }
  }
  for (auto& entry : sites) {
    auto& links = entry.second.adjacent;
    std::sort(links.begin(), links.end());
    links.erase(std::unique(links.begin(), links.end()), links.end());
  }
  // Alternate a complete local shortest-path solve with the exchange of newly improved labels.
  // Compare source IDs as well as sizes so both copies use the same normal even for an exact tie.
  const auto relax = [&](Id id, Site& site, Label offered, bool local) {
    if (offered >= site.label) return;
    site.label = offered;
    site.changed = local;
    queue.emplace(offered, id);
  };
  for (;;) {
    while (!queue.empty()) {
      const auto [label, id] = queue.top();
      queue.pop();
      const auto& from = sites.at(id);
      if (from.label != label) continue;
      for (auto dst : from.adjacent) {
        auto& to = sites.at(dst);
        const auto d = Sub(from.p, to.p);
        relax(dst, to, {label.first + slope * std::hypot(d[0], d[1], d[2]), label.second}, true);
      }
    }
    if (world.size == 1) break;
    std::vector<Update> updates;
    for (auto& [id, site] : sites)
      if (site.changed) {
        updates.push_back({id, site.label.second, site.label.first});
        site.changed = false;
      }
    for (const auto& u : CPassiveComm::Allgatherv(updates, nullptr, world.comm)) {
      auto found = sites.find(u.vertex);
      if (found != sites.end()) relax(u.vertex, found->second, {u.h, u.source}, false);
    }
    if (!world.reduce<unsigned>(!queue.empty(), CPassiveComm::Op::MAX)) break;
  }
  for (auto* cells : {&outer, &layers}) {
    for (auto& entry : *cells) {
      auto& row = entry.second;
      for (unsigned k = 0; k < 4; ++k) {
        const auto it = sites.find(row.cell.v[k].id);
        if (it == sites.end()) continue;
        const auto [h, source] = it->second.label;
        if (h < hmax * .99) ConstrainNormal(row.sensor[k], normal[column.at(source)], h);
      }
    }
  }
}

#include "CNativeLocalBLRows.inc"
#include "CNativeLocalBLMerge.inc"
#include "CNativeLocalBLQuality.inc"

BLHeightAudit VerifyBLFirstHeights(World& world, const Owned& working, const WallSurfaceMesh& wall,
                                   const std::vector<BLWallSpec>& specs, const BLProtectionState& protection,
                                   double tolerance, const BLWallFrame* frame) {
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
      const auto& wt = wall.triangles[ti];
      const double h0 = (frame && frame->h0_loc.size() == wall.coords.size())
                            ? ((frame->h0_loc[wt[0]] + frame->h0_loc[wt[1]] + frame->h0_loc[wt[2]]) / 3.0)
                            : specs[wall.tri_spec[ti]].h0;
      const Point a = v[fidx[f][0]].p, b = v[fidx[f][1]].p, c = v[fidx[f][2]].p, apex = v[f].p;
      const Vec3 cr = Cross(Sub(b, a), Sub(c, a));
      const double area2 = Norm(cr);
      const double h_actual = (area2 > 1e-30) ? std::abs(Dot(Sub(apex, a), cr)) / area2 : 0.0;
      const double ratio = h_actual / h0;
      local_min = std::min(local_min, ratio);
      local_max = std::max(local_max, ratio);
      ++local_total;
      if (std::abs(ratio - 1.0) <= tolerance && IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p)) ++local_pass;
      else {
        if (local_fail < 8) {
          const Vec3 fn = (area2 > 1e-30) ? Scale(cr, 1.0 / area2) : Vec3{0, 0, 0};
          const double d_a = Norm(Sub(apex, a)), d_b = Norm(Sub(apex, b)), d_c = Norm(Sub(apex, c));
          const bool apex_wall = protection.wall_vertices.count(v[f].id) > 0;
          std::cout << "NATIVE3D_BL_H9_FAIL rank=" << world.rank << " tri=" << ti << " ratio=" << ratio
                    << " h_actual=" << h_actual << " h0=" << h0
                    << " pos=" << IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p)
                    << " apex_wall=" << apex_wall << " apex_id=" << v[f].id
                    << " min_d=" << std::min({d_a, d_b, d_c});
          if (frame && frame->miter_scale.size() == wall.coords.size()) {
            std::cout << " miter=[" << frame->miter_scale[wt[0]] << "," << frame->miter_scale[wt[1]] << ","
                      << frame->miter_scale[wt[2]] << "]"
                      << " t_loc=[" << frame->t_loc[wt[0]] << "," << frame->t_loc[wt[1]] << ","
                      << frame->t_loc[wt[2]] << "]"
                      << " cos=[" << std::abs(Dot(frame->growth_dir[wt[0]], fn)) << ","
                      << std::abs(Dot(frame->growth_dir[wt[1]], fn)) << ","
                      << std::abs(Dot(frame->growth_dir[wt[2]], fn)) << "]";
          }
          std::cout << " xyz=" << ((a.x + b.x + c.x) / 3.0) << "," << ((a.y + b.y + c.y) / 3.0) << ","
                    << ((a.z + b.z + c.z) / 3.0) << std::endl;
        }
        ++local_fail;
      }
    }
  }

  // Strictly env-gated CAD-2 local cavity VTU + incident-cell dump on any rank with H9 failures.
  if (const char* cad2_dir = std::getenv("SU2_NATIVE_CAD2_DIAG")) {
    if (cad2_dir[0] != '\0' && local_fail > 0) {
      std::vector<Point> fail_ctrs;
      std::unordered_set<Id> fail_cids, fail_apex_ids;
      std::ofstream hf(std::string(cad2_dir) + "/cad2_h9_r" + std::to_string(world.rank) + ".txt");
      hf << std::setprecision(std::numeric_limits<double>::max_digits10);
      for (const auto& [cid, row] : working) {
        if (!protection.IsProtectedCell(cid)) continue;
        const auto& v = row.cell.v;
        for (unsigned f = 0; f < 4; ++f) {
          const FaceKey fk = MakeFaceKey(v[fidx[f][0]].id, v[fidx[f][1]].id, v[fidx[f][2]].id);
          const auto it = wall_face_to_tri.find(fk);
          if (it == wall_face_to_tri.end()) continue;
          const uint32_t ti = it->second;
          const auto& wt = wall.triangles[ti];
          const double h0 = (frame && frame->h0_loc.size() == wall.coords.size())
                                ? ((frame->h0_loc[wt[0]] + frame->h0_loc[wt[1]] + frame->h0_loc[wt[2]]) / 3.0)
                                : specs[wall.tri_spec[ti]].h0;
          const Point a = v[fidx[f][0]].p, b = v[fidx[f][1]].p, c = v[fidx[f][2]].p, apex = v[f].p;
          const Vec3 cr = Cross(Sub(b, a), Sub(c, a));
          const double area2 = Norm(cr);
          const double h_actual = (area2 > 1e-30) ? std::abs(Dot(Sub(apex, a), cr)) / area2 : 0.0;
          const double ratio = h_actual / h0;
          if (!(std::abs(ratio - 1.0) <= tolerance && IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p))) {
            fail_cids.insert(cid);
            fail_apex_ids.insert(v[f].id);
            fail_ctrs.push_back({(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0, (a.z + b.z + c.z) / 3.0});
            const Vec3 fn = (area2 > 1e-30) ? Scale(cr, 1.0 / area2) : Vec3{0, 0, 0};
            hf << "H9_FAIL cid=" << cid << " tri=" << ti << " h_actual=" << h_actual << " h0=" << h0
               << " ratio=" << ratio << " pos=" << IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p)
               << " apex_id=" << v[f].id << " apex_xyz=(" << apex.x << "," << apex.y << "," << apex.z << ")"
               << " fn=(" << fn[0] << "," << fn[1] << "," << fn[2] << ")\n";
            for (int k = 0; k < 3; ++k) {
              const auto& vn = v[fidx[f][k]];
              hf << "  face_v[" << k << "] id=" << vn.id << " xyz=(" << vn.p.x << "," << vn.p.y << "," << vn.p.z << ")\n";
            }
          }
        }
      }
      // Dump all cells incident to any failing apex AND export local cavity VTU (radius 4.0 around fail_ctrs).
      struct CavCell { Id cid; std::array<uint32_t, 4> pt; int prot; int h9f; int apex_inc; };
      std::vector<Point> vtu_pts;
      std::vector<Id> vtu_pids;
      std::unordered_map<Id, uint32_t> pid_map;
      std::vector<CavCell> cav;
      auto get_pt = [&](const Node& n) -> uint32_t {
        auto it = pid_map.find(n.id);
        if (it != pid_map.end()) return it->second;
        uint32_t idx = uint32_t(vtu_pts.size());
        pid_map.emplace(n.id, idx);
        vtu_pts.push_back(n.p);
        vtu_pids.push_back(n.id);
        return idx;
      };
      for (const auto& [cid, row] : working) {
        const auto& v = row.cell.v;
        const Point ctr{(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) * 0.25,
                        (v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) * 0.25,
                        (v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) * 0.25};
        bool near = false, apex_inc = false;
        for (unsigned k = 0; k < 4; ++k) if (fail_apex_ids.count(v[k].id)) apex_inc = true;
        for (const auto& fc : fail_ctrs) {
          if (Norm(Sub(ctr, fc)) <= 4.0) { near = true; break; }
        }
        if (!near && !apex_inc) continue;
        if (apex_inc) {
          hf << "APEX_CELL cid=" << cid << " prot=" << int(protection.IsProtectedCell(cid))
             << " h9f=" << int(fail_cids.count(cid) > 0)
             << " pos=" << IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p);
          for (unsigned k = 0; k < 4; ++k)
            hf << " v" << k << "=" << v[k].id << "(" << v[k].p.x << "," << v[k].p.y << "," << v[k].p.z << ")";
          hf << "\n";
        }
        cav.push_back({cid, {get_pt(v[0]), get_pt(v[1]), get_pt(v[2]), get_pt(v[3])},
                       int(protection.IsProtectedCell(cid)), int(fail_cids.count(cid) > 0), int(apex_inc)});
      }
      std::ofstream vf(std::string(cad2_dir) + "/cad2_cavity_r" + std::to_string(world.rank) + ".vtu");
      vf << std::setprecision(std::numeric_limits<double>::max_digits10);
      vf << "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"0.1\" byte_order=\"LittleEndian\">\n"
         << "<UnstructuredGrid>\n<Piece NumberOfPoints=\"" << vtu_pts.size() << "\" NumberOfCells=\"" << cav.size() << "\">\n"
         << "<Points><DataArray type=\"Float64\" NumberOfComponents=\"3\" format=\"ascii\">\n";
      for (const auto& p : vtu_pts) vf << p.x << " " << p.y << " " << p.z << "\n";
      vf << "</DataArray></Points>\n<PointData><DataArray type=\"Int64\" Name=\"GlobalID\" format=\"ascii\">\n";
      for (Id pid : vtu_pids) vf << pid << "\n";
      vf << "</DataArray></PointData>\n<Cells><DataArray type=\"Int32\" Name=\"connectivity\" format=\"ascii\">\n";
      for (const auto& c : cav) vf << c.pt[0] << " " << c.pt[1] << " " << c.pt[2] << " " << c.pt[3] << "\n";
      vf << "</DataArray><DataArray type=\"Int32\" Name=\"offsets\" format=\"ascii\">\n";
      for (size_t i = 1; i <= cav.size(); ++i) vf << (4 * i) << "\n";
      vf << "</DataArray><DataArray type=\"UInt8\" Name=\"types\" format=\"ascii\">\n";
      for (size_t i = 0; i < cav.size(); ++i) vf << "10\n";
      vf << "</DataArray></Cells>\n<CellData>\n"
         << "<DataArray type=\"Int32\" Name=\"IsProtected\" format=\"ascii\">\n";
      for (const auto& c : cav) vf << c.prot << "\n";
      vf << "</DataArray>\n<DataArray type=\"Int32\" Name=\"IsH9Fail\" format=\"ascii\">\n";
      for (const auto& c : cav) vf << c.h9f << "\n";
      vf << "</DataArray>\n<DataArray type=\"Int32\" Name=\"ApexIncident\" format=\"ascii\">\n";
      for (const auto& c : cav) vf << c.apex_inc << "\n";
      vf << "</DataArray>\n</CellData>\n</Piece>\n</UnstructuredGrid>\n</VTKFile>\n";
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

/* --- BL-6: Strip & Re-extrude (Event 2+ full surface + BL regeneration) --- */

namespace {

const void* AuthorityKey(const SU2Native3D::PlanarReference& ref) {
  if (ref.Mapped() && ref.Parameters() && ref.Parameters()->Authority()) {
    return static_cast<const void*>(ref.Parameters()->Authority().get());
  }
  if (const auto def = ref.DefinitionHandle()) return static_cast<const void*>(def.get());
  return static_cast<const void*>(&ref);
}

struct BLFreeBaseCacheEntry {
  int world_size = 0;
  int world_rank = 0;
  BLFreeBase base;
};

std::mutex& BLFreeBaseCacheMutex() {
  static std::mutex mtx;
  return mtx;
}

std::unordered_map<const void*, BLFreeBaseCacheEntry>& BLFreeBaseCacheMap() {
  static std::unordered_map<const void*, BLFreeBaseCacheEntry> cache;
  return cache;
}

/*! Exact cyclic Jacobi eigendecomposition of a 3x3 symmetric matrix T.
 *  Output: eigenvalues val[0..2], orthonormal eigenvectors as columns vec[row][e]. */
void EigenSym3x3(const Tensor& t, double val[3], double vec[3][3]) {
  double a[3][3] = {{t.xx, t.xy, t.xz}, {t.xy, t.yy, t.yz}, {t.xz, t.yz, t.zz}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) vec[i][j] = (i == j) ? 1.0 : 0.0;
  for (int sweep = 0; sweep < 12; ++sweep) {
    double off = std::abs(a[0][1]) + std::abs(a[0][2]) + std::abs(a[1][2]);
    if (off <= 1e-15 * (std::abs(a[0][0]) + std::abs(a[1][1]) + std::abs(a[2][2]) + 1e-30)) break;
    constexpr int pairs[3][2] = {{0, 1}, {0, 2}, {1, 2}};
    for (int p = 0; p < 3; ++p) {
      const int i = pairs[p][0], j = pairs[p][1];
      const double aij = a[i][j];
      if (std::abs(aij) <= 1e-30) continue;
      const double tau = (a[j][j] - a[i][i]) / (2.0 * aij);
      const double t_rot = (tau >= 0.0) ? (1.0 / (tau + std::hypot(1.0, tau)))
                                        : (-1.0 / (-tau + std::hypot(1.0, tau)));
      const double c = 1.0 / std::hypot(1.0, t_rot);
      const double s = t_rot * c;
      const double aii = a[i][i], ajj = a[j][j];
      a[i][i] = c * c * aii - 2.0 * s * c * aij + s * s * ajj;
      a[j][j] = s * s * aii + 2.0 * s * c * aij + c * c * ajj;
      a[i][j] = a[j][i] = 0.0;
      const int k = 3 - i - j;
      const double aik = a[i][k], ajk = a[j][k];
      a[i][k] = a[k][i] = c * aik - s * ajk;
      a[j][k] = a[k][j] = s * aik + c * ajk;
      for (int r = 0; r < 3; ++r) {
        const double vi = vec[r][i], vj = vec[r][j];
        vec[r][i] = c * vi - s * vj;
        vec[r][j] = s * vi + c * vj;
      }
    }
  }
  val[0] = a[0][0];
  val[1] = a[1][1];
  val[2] = a[2][2];
}

Tensor ReconstructTensor3x3(const double val[3], const double vec[3][3]) {
  double r[3][3]{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int e = 0; e < 3; ++e) r[i][j] += vec[i][e] * val[e] * vec[j][e];
  return {r[0][0], r[0][1], r[0][2], r[1][1], r[1][2], r[2][2]};
}

/*! Strip wall-normal shear eigenvalue (1/h0^2 inside a resolved BL) while preserving tangential shock/wake modes. */
Tensor StripNormalEigenvalue(const Tensor& t, const Vec3& n_wall, double hmin, double hmax) {
  const double lmin = 1.0 / (hmax * hmax);
  const double lmax = 1.0 / (hmin * hmin);
  double val[3], vec[3][3];
  EigenSym3x3(t, val, vec);
  for (int e = 0; e < 3; ++e) val[e] = std::clamp(val[e], lmin, lmax);
  int best_e = 0;
  double best_dot = -1.0;
  for (int e = 0; e < 3; ++e) {
    const double d = std::abs(vec[0][e] * n_wall[0] + vec[1][e] * n_wall[1] + vec[2][e] * n_wall[2]);
    if (d > best_dot) {
      best_dot = d;
      best_e = e;
    }
  }
  if (best_dot > 0.70710678) {
    double other_max = lmin;
    for (int e = 0; e < 3; ++e) {
      if (e != best_e) other_max = std::max(other_max, val[e]);
    }
    if (val[best_e] > other_max) val[best_e] = other_max;
  }
  return ReconstructTensor3x3(val, vec);
}

/*! Clamp 3x3 SPD tensor eigenvalues to [1/hmax^2, 1/hmin^2] and enforce max aspect ratio <= max_ar. */
Tensor CapTensorAR(const Tensor& t, double max_ar, double hmin, double hmax) {
  const double lmin = 1.0 / (hmax * hmax);
  const double lmax_bnd = 1.0 / (hmin * hmin);
  double val[3], vec[3][3];
  EigenSym3x3(t, val, vec);
  for (int e = 0; e < 3; ++e) val[e] = std::clamp(val[e], lmin, lmax_bnd);
  const double lhi = std::max({val[0], val[1], val[2], lmin});
  const double lfloor = std::max(lmin, lhi / (max_ar * max_ar));
  for (int e = 0; e < 3; ++e) val[e] = std::max(val[e], lfloor);
  return ReconstructTensor3x3(val, vec);
}

Tensor ScaleAndClampTensor(const Tensor& t, double alpha, double hmin, double hmax) {
  const double lmin = 1.0 / (hmax * hmax);
  const double lmax_bnd = 1.0 / (hmin * hmin);
  double val[3], vec[3][3];
  EigenSym3x3(t, val, vec);
  for (int e = 0; e < 3; ++e) val[e] = std::clamp(val[e] * alpha, lmin, lmax_bnd);
  return ReconstructTensor3x3(val, vec);
}

double TensorDetSqrt(const Tensor& t) {
  const double det = t.xx * (t.yy * t.zz - t.yz * t.yz) - t.xy * (t.xy * t.zz - t.yz * t.xz) +
                     t.xz * (t.xy * t.yz - t.yy * t.xz);
  return (det > 1e-30 && std::isfinite(det)) ? std::sqrt(det) : 0.0;
}

/*! Compact median-split 3D AABB BVH over a static array of query points (~240 KB for 30k points). */
struct PointBVH {
  struct Node {
    Point lo{}, hi{};
    uint32_t left = 0;
    uint32_t right = 0;  // If count > 0: leaf covering order[left .. left + count).
    uint32_t count = 0;
  };
  std::vector<uint32_t> order;
  std::vector<Node> nodes;

  void Build(const std::vector<Point>& pts) {
    order.resize(pts.size());
    std::iota(order.begin(), order.end(), 0u);
    nodes.clear();
    if (pts.empty()) return;
    nodes.reserve(pts.size() / 4 + 16);
    BuildRange(pts, 0, uint32_t(pts.size()));
  }

  uint32_t BuildRange(const std::vector<Point>& pts, uint32_t beg, uint32_t end) {
    const uint32_t idx = uint32_t(nodes.size());
    nodes.push_back({});
    Point lo = pts[order[beg]], hi = lo;
    for (uint32_t i = beg + 1; i < end; ++i) {
      const auto& p = pts[order[i]];
      lo.x = std::min(lo.x, p.x); lo.y = std::min(lo.y, p.y); lo.z = std::min(lo.z, p.z);
      hi.x = std::max(hi.x, p.x); hi.y = std::max(hi.y, p.y); hi.z = std::max(hi.z, p.z);
    }
    nodes[idx].lo = lo;
    nodes[idx].hi = hi;
    const uint32_t cnt = end - beg;
    if (cnt <= 8) {
      nodes[idx].left = beg;
      nodes[idx].count = cnt;
      return idx;
    }
    const double dx = hi.x - lo.x, dy = hi.y - lo.y, dz = hi.z - lo.z;
    const int axis = (dx >= dy && dx >= dz) ? 0 : ((dy >= dz) ? 1 : 2);
    const uint32_t mid = beg + cnt / 2;
    std::nth_element(order.begin() + beg, order.begin() + mid, order.begin() + end,
                     [&](uint32_t a, uint32_t b) {
                       const auto& pa = pts[a];
                       const auto& pb = pts[b];
                       if (axis == 0) return pa.x < pb.x;
                       if (axis == 1) return pa.y < pb.y;
                       return pa.z < pb.z;
                     });
    const uint32_t l = BuildRange(pts, beg, mid);
    const uint32_t r = BuildRange(pts, mid, end);
    nodes[idx].left = l;
    nodes[idx].right = r;
    nodes[idx].count = 0;
    return idx;
  }

  template <class Fn>
  void QueryBox(const Point& qlo, const Point& qhi, Fn&& fn) const {
    if (nodes.empty()) return;
    uint32_t stack[64];
    int top = 0;
    stack[top++] = 0;
    while (top > 0) {
      const auto& nd = nodes[stack[--top]];
      if (nd.hi.x < qlo.x || nd.lo.x > qhi.x ||
          nd.hi.y < qlo.y || nd.lo.y > qhi.y ||
          nd.hi.z < qlo.z || nd.lo.z > qhi.z) continue;
      if (nd.count > 0) {
        for (uint32_t i = 0; i < nd.count; ++i) fn(order[nd.left + i]);
      } else {
        stack[top++] = nd.left;
        stack[top++] = nd.right;
      }
    }
  }

  double NearestDistSq(const std::vector<Point>& pts, const Point& q) const {
    if (nodes.empty()) return 0.0;
    auto box_d2 = [&](const Node& nd) {
      const double dx = (q.x < nd.lo.x) ? (nd.lo.x - q.x) : ((q.x > nd.hi.x) ? (q.x - nd.hi.x) : 0.0);
      const double dy = (q.y < nd.lo.y) ? (nd.lo.y - q.y) : ((q.y > nd.hi.y) ? (q.y - nd.hi.y) : 0.0);
      const double dz = (q.z < nd.lo.z) ? (nd.lo.z - q.z) : ((q.z > nd.hi.z) ? (q.z - nd.hi.z) : 0.0);
      return dx * dx + dy * dy + dz * dz;
    };
    double best = 1e300;
    uint32_t stack[64];
    int top = 0;
    stack[top++] = 0;
    while (top > 0) {
      const auto& nd = nodes[stack[--top]];
      if (box_d2(nd) >= best) continue;
      if (nd.count > 0) {
        for (uint32_t i = 0; i < nd.count; ++i) {
          const Point& p = pts[order[nd.left + i]];
          const double dx = q.x - p.x, dy = q.y - p.y, dz = q.z - p.z;
          const double d2 = dx * dx + dy * dy + dz * dz;
          if (d2 < best) best = d2;
        }
      } else {
        const double dl = box_d2(nodes[nd.left]);
        const double dr = box_d2(nodes[nd.right]);
        if (dl < dr) {
          if (dr < best) stack[top++] = nd.right;
          if (dl < best) stack[top++] = nd.left;
        } else {
          if (dl < best) stack[top++] = nd.left;
          if (dr < best) stack[top++] = nd.right;
        }
      }
    }
    return best;
  }
};

/*! Exact barycentric coordinates of p inside tetrahedron (a, b, c, d), independent of orientation. */
bool BarycentricInTet(const Point& p, const Point& a, const Point& b, const Point& c, const Point& d,
                      double w[4], double tol = 1e-6) {
  const Vec3 e1 = Sub(b, a), e2 = Sub(c, a), e3 = Sub(d, a), rhs = Sub(p, a);
  const Vec3 c23 = Cross(e2, e3);
  const double det = Dot(e1, c23);
  if (std::abs(det) <= 1e-30) return false;
  const double inv = 1.0 / det;
  w[1] = Dot(rhs, c23) * inv;
  if (w[1] < -tol || w[1] > 1.0 + tol) return false;
  w[2] = Dot(e1, Cross(rhs, e3)) * inv;
  if (w[2] < -tol || w[2] > 1.0 + tol) return false;
  w[3] = Dot(e1, Cross(e2, rhs)) * inv;
  if (w[3] < -tol || w[3] > 1.0 + tol) return false;
  w[0] = 1.0 - w[1] - w[2] - w[3];
  if (w[0] < -tol || w[0] > 1.0 + tol) return false;
  double sum = 0.0;
  for (int k = 0; k < 4; ++k) {
    w[k] = std::max(0.0, w[k]);
    sum += w[k];
  }
  if (sum <= 1e-30) return false;
  for (int k = 0; k < 4; ++k) w[k] /= sum;
  return true;
}

/*! Exact closest point on triangle (a, b, c) to query point p. */
Point ClosestPointOnTriangle(const Point& p, const Point& a, const Point& b, const Point& c) {
  const Vec3 ab = Sub(b, a), ac = Sub(c, a), ap = Sub(p, a);
  const double d1 = Dot(ab, ap), d2 = Dot(ac, ap);
  if (d1 <= 0.0 && d2 <= 0.0) return a;
  const Vec3 bp = Sub(p, b);
  const double d3 = Dot(ab, bp), d4 = Dot(ac, bp);
  if (d3 >= 0.0 && d4 <= d3) return b;
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
    const double v = d1 / (d1 - d3);
    return Add(a, Scale(ab, v));
  }
  const Vec3 cp = Sub(p, c);
  const double d5 = Dot(ab, cp), d6 = Dot(ac, cp);
  if (d6 >= 0.0 && d5 <= d6) return c;
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
    const double w = d2 / (d2 - d6);
    return Add(a, Scale(ac, w));
  }
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
    const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    return Add(b, Scale(Sub(c, b), w));
  }
  const double denom = 1.0 / (va + vb + vc);
  const double v = vb * denom, w = vc * denom;
  return Add(a, Add(Scale(ab, v), Scale(ac, w)));
}

/*! Replicate a WallSurfaceMesh from distributed Owned cells + PlanarReference. */
WallSurfaceMesh ExtractWallSurfaceFromOwned(World& world, const Owned& working,
                                            const SU2Native3D::PlanarReference& reference,
                                            const std::unordered_map<int, uint32_t>& marker_to_spec,
                                            std::vector<SU2Native3D::FacetBinding>* tri_bindings_out = nullptr) {
  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
  struct PackedTri {
    uint64_t ids[3];
    double coords[9];
    uint32_t spec;
    uint64_t facet;
  };
  std::vector<PackedTri> local_tris;
  for (const auto& [cid, row] : working) {
    const auto& v = row.cell.v;
    for (unsigned f = 0; f < 4; ++f) {
      if (!row.physical[f].present) continue;
      const int marker = reference.Get(row.physical[f].facet).marker;
      const auto sit = marker_to_spec.find(marker);
      if (sit == marker_to_spec.end()) continue;
      unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
      if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) > 0)) std::swap(b, c);
      PackedTri pt;
      pt.ids[0] = v[a].id; pt.ids[1] = v[b].id; pt.ids[2] = v[c].id;
      pt.coords[0] = v[a].p.x; pt.coords[1] = v[a].p.y; pt.coords[2] = v[a].p.z;
      pt.coords[3] = v[b].p.x; pt.coords[4] = v[b].p.y; pt.coords[5] = v[b].p.z;
      pt.coords[6] = v[c].p.x; pt.coords[7] = v[c].p.y; pt.coords[8] = v[c].p.z;
      pt.spec = sit->second;
      pt.facet = uint64_t(row.physical[f].facet);
      local_tris.push_back(pt);
    }
  }
  std::vector<PackedTri> all_tris = local_tris;
  if (world.size > 1) {
#ifdef HAVE_MPI
    int loc_bytes = int(local_tris.size() * sizeof(PackedTri));
    std::vector<int> counts(world.size, 0), displs(world.size, 0);
    MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
    int tot_bytes = 0;
    for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
    all_tris.resize(size_t(tot_bytes) / sizeof(PackedTri));
    MPI_Allgatherv(local_tris.data(), loc_bytes, MPI_BYTE, all_tris.data(), counts.data(), displs.data(),
                   MPI_BYTE, world.comm);
#endif
  }
  std::sort(all_tris.begin(), all_tris.end(), [](const PackedTri& a, const PackedTri& b) {
    return std::tie(a.ids[0], a.ids[1], a.ids[2]) < std::tie(b.ids[0], b.ids[1], b.ids[2]);
  });
  WallSurfaceMesh wall;
  if (tri_bindings_out) tri_bindings_out->clear();
  for (const auto& pt : all_tris) {
    std::array<uint32_t, 3> ltri{};
    for (int k = 0; k < 3; ++k) {
      const Id gid = Id(pt.ids[k]);
      auto it = wall.id_to_index.find(gid);
      if (it == wall.id_to_index.end()) {
        const uint32_t idx = uint32_t(wall.vertex_ids.size());
        wall.id_to_index.emplace(gid, idx);
        wall.vertex_ids.push_back(gid);
        wall.coords.push_back({pt.coords[3 * k], pt.coords[3 * k + 1], pt.coords[3 * k + 2]});
        wall.plane_normal.push_back({0.0, 0.0, 0.0});
        ltri[k] = idx;
      } else {
        ltri[k] = it->second;
      }
    }
    wall.triangles.push_back(ltri);
    wall.tri_spec.push_back(pt.spec);
    if (tri_bindings_out) {
      SU2Native3D::FacetBinding fb{};
      fb.present = true;
      fb.facet = Id(pt.facet);
      tri_bindings_out->push_back(fb);
    }
  }
  // CAD-3D: populate exact OCCT normals and principal curvatures for smooth BL wall vertices (MPI-sharded).
  if (const auto* params = reference.Parameters();
      params && params->CADAttachment() && params->CADAttachment()->model && !wall.vertex_ids.empty()) {
    const auto& att = *params->CADAttachment();
    const auto& cad = *att.model;
    const size_t nv = wall.vertex_ids.size();
    std::vector<double> loc_buf(nv * 5, 0.0);  // nx, ny, nz, k1, k2
    std::vector<int> loc_ok(nv, 0);
    for (size_t v = size_t(world.rank); v < nv; v += size_t(world.size)) {
      const Id gid = wall.vertex_ids[v];
      int fid = -1;
      double u = 0.0, vv = 0.0;
      if (const auto* bp = params->Find(gid); bp && SU2NativeGeometry::IsCADBinding(bp->binding) &&
                                              bp->binding.dimension == 2) {
        fid = int(bp->binding.feature);
        u = bp->binding.u;
        vv = bp->binding.v;
      } else if (const auto it = att.vertex_associations.find(gid);
                 it != att.vertex_associations.end() && it->second.dim == 2 && it->second.Valid()) {
        fid = it->second.entity_id;
        u = it->second.u;
        vv = it->second.v;
      }
      if (fid >= 0) {
        const auto pr = cad.EvaluateFace(fid, u, vv, /*with_curvature=*/true, /*need_normal=*/true);
        const double nl = std::hypot(pr.normal.x, pr.normal.y, pr.normal.z);
        if (pr.valid && pr.in_trim && pr.has_curvature && nl > 0.5) {
          loc_buf[5 * v + 0] = pr.normal.x / nl;
          loc_buf[5 * v + 1] = pr.normal.y / nl;
          loc_buf[5 * v + 2] = pr.normal.z / nl;
          loc_buf[5 * v + 3] = pr.k1;
          loc_buf[5 * v + 4] = pr.k2;
          loc_ok[v] = 1;
        }
      }
    }
    std::vector<double> glob_buf(nv * 5, 0.0);
    std::vector<int> glob_ok(nv, 0);
#ifdef HAVE_MPI
    if (world.size > 1) {
      MPI_Allreduce(loc_buf.data(), glob_buf.data(), int(nv * 5), MPI_DOUBLE, MPI_SUM, world.comm);
      MPI_Allreduce(loc_ok.data(), glob_ok.data(), int(nv), MPI_INT, MPI_SUM, world.comm);
    } else
#endif
    {
      glob_buf.swap(loc_buf);
      glob_ok.swap(loc_ok);
    }
    wall.cad_normal.assign(nv, {0.0, 0.0, 0.0});
    wall.cad_k1.assign(nv, 0.0);
    wall.cad_k2.assign(nv, 0.0);
    wall.cad_has_diff.assign(nv, 0);
    for (size_t v = 0; v < nv; ++v) {
      if (glob_ok[v] != 0) {
        wall.cad_normal[v] = {glob_buf[5 * v + 0], glob_buf[5 * v + 1], glob_buf[5 * v + 2]};
        wall.cad_k1[v] = glob_buf[5 * v + 3];
        wall.cad_k2[v] = glob_buf[5 * v + 4];
        wall.cad_has_diff[v] = 1;
      }
    }
  }
  return wall;
}

uint64_t Part1By2(uint64_t n) {
  n &= 0x1fffffULL;
  n = (n | (n << 32)) & 0x1f00000000ffffULL;
  n = (n | (n << 16)) & 0x1f0000ff0000ffULL;
  n = (n | (n << 8)) & 0x100f00f00f00f00fULL;
  n = (n | (n << 4)) & 0x10c30c30c30c30c3ULL;
  n = (n | (n << 2)) & 0x1249249249249249ULL;
  return n;
}

uint64_t Morton3D(double x, double y, double z, const Point& lo, const Point& inv_span) {
  const auto q = [](double u) -> uint64_t {
    const double c = std::clamp(u, 0.0, 1.0);
    return uint64_t(c * 2097151.0);
  };
  return (Part1By2(q((x - lo.x) * inv_span.x)) << 2) |
         (Part1By2(q((y - lo.y) * inv_span.y)) << 1) |
         Part1By2(q((z - lo.z) * inv_span.z));
}

constexpr uint64_t kBLBaseMagic = 0x535532424C424153ULL;  // "SU2BLBAS"
constexpr uint32_t kBLBaseVersion = 2;

struct DiskBLVert {
  uint64_t id;
  double p[3];
  double s[6];
};

struct DiskBLCell {
  uint64_t cid;
  uint64_t vid[4];
  uint64_t facet[4];
  uint8_t phys_mask;
  uint8_t sensor_present;
  uint8_t pad[2];
  uint32_t owner;  // Last four reserved bytes in v1.
};
static_assert(sizeof(DiskBLCell) == 80 && offsetof(DiskBLCell, owner) == 76 && sizeof(DiskBLVert) == 80,
              "Changing the BL-free record layout requires a new reader.");

}  // namespace

void StoreBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank,
                     BLFreeBase base) {
  std::lock_guard<std::mutex> lock(BLFreeBaseCacheMutex());
  BLFreeBaseCacheMap()[AuthorityKey(authority_owner)] = BLFreeBaseCacheEntry{world_size, world_rank, std::move(base)};
}

bool HasBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank) {
  std::lock_guard<std::mutex> lock(BLFreeBaseCacheMutex());
  const auto& cache = BLFreeBaseCacheMap();
  const auto it = cache.find(AuthorityKey(authority_owner));
  return it != cache.end() && it->second.world_size == world_size && it->second.world_rank == world_rank;
}

bool LoadBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank,
                    BLFreeBase& out) {
  std::lock_guard<std::mutex> lock(BLFreeBaseCacheMutex());
  const auto& cache = BLFreeBaseCacheMap();
  const auto it = cache.find(AuthorityKey(authority_owner));
  if (it == cache.end()) return false;
  if (it->second.world_size != world_size || it->second.world_rank != world_rank) return false;
  out = it->second.base;
  return true;
}

void ClearBLFreeBaseCache() {
  std::lock_guard<std::mutex> lock(BLFreeBaseCacheMutex());
  BLFreeBaseCacheMap().clear();
}

static bool WritePartitionedBase(World& world, const std::string& path, const BLFreeBase& base, int workers,
                                 int owner, std::string& reason) {
  std::unordered_map<Id, DiskBLVert> loc_vmap;
  loc_vmap.reserve(base.working.size());
  std::vector<DiskBLCell> loc_cells;
  loc_cells.reserve(base.working.size());
  for (const auto& [cid, row] : base.working) {
    DiskBLCell dc{};
    dc.cid = uint64_t(cid);
    dc.owner = uint32_t(owner);
    dc.sensor_present = row.sensor_present ? 1 : 0;
    for (unsigned k = 0; k < 4; ++k) {
      const auto& nd = row.cell.v[k];
      dc.vid[k] = uint64_t(nd.id);
      if (row.physical[k].present) {
        dc.phys_mask |= uint8_t(1u << k);
        dc.facet[k] = uint64_t(row.physical[k].facet);
      }
      if (!loc_vmap.count(nd.id)) {
        DiskBLVert dv{};
        dv.id = uint64_t(nd.id);
        dv.p[0] = nd.p.x;
        dv.p[1] = nd.p.y;
        dv.p[2] = nd.p.z;
        dv.s[0] = row.sensor[k].xx; dv.s[1] = row.sensor[k].xy; dv.s[2] = row.sensor[k].xz;
        dv.s[3] = row.sensor[k].yy; dv.s[4] = row.sensor[k].yz; dv.s[5] = row.sensor[k].zz;
        loc_vmap.emplace(nd.id, dv);
      }
    }
    loc_cells.push_back(dc);
  }
  std::vector<DiskBLVert> loc_verts;
  loc_verts.reserve(loc_vmap.size());
  for (const auto& [id, dv] : loc_vmap) loc_verts.push_back(dv);

  std::vector<DiskBLVert> all_verts;
  std::vector<DiskBLCell> all_cells;
  if (world.size > 1) {
#ifdef HAVE_MPI
    auto gather_to_root = [&](const auto& send_vec, auto& recv_vec) {
      using Elem = typename std::decay_t<decltype(send_vec)>::value_type;
      int loc_bytes = int(send_vec.size() * sizeof(Elem));
      std::vector<int> counts(world.rank == 0 ? world.size : 0, 0);
      std::vector<int> displs(world.rank == 0 ? world.size : 0, 0);
      MPI_Gather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, 0, world.comm);
      int tot_bytes = 0;
      if (world.rank == 0) {
        for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
        recv_vec.resize(size_t(tot_bytes) / sizeof(Elem));
      }
      MPI_Gatherv(send_vec.data(), loc_bytes, MPI_BYTE,
                  world.rank == 0 ? recv_vec.data() : nullptr,
                  counts.data(), displs.data(), MPI_BYTE, 0, world.comm);
    };
    gather_to_root(loc_verts, all_verts);
    gather_to_root(loc_cells, all_cells);
#endif
  } else {
    all_verts.swap(loc_verts);
    all_cells.swap(loc_cells);
  }

  int ok = 1;
  if (world.rank == 0) {
    try {
      std::sort(all_verts.begin(), all_verts.end(),
                [](const DiskBLVert& a, const DiskBLVert& b) { return a.id < b.id; });
      all_verts.erase(std::unique(all_verts.begin(), all_verts.end(),
                                  [](const DiskBLVert& a, const DiskBLVert& b) { return a.id == b.id; }),
                      all_verts.end());
      std::sort(all_cells.begin(), all_cells.end(),
                [](const DiskBLCell& a, const DiskBLCell& b) { return a.cid < b.cid; });

      std::vector<char> payload;
      if (base.reference && base.reference->Mapped() && base.reference->Parameters()) {
        payload = base.reference->Parameters()->Payload();
      }
      const uint64_t magic = kBLBaseMagic;
      const uint32_t version = kBLBaseVersion;
      const uint32_t partition_size = uint32_t(workers);
      const uint64_t wall_faces = uint64_t(base.wall_faces);
      const uint64_t n_verts = uint64_t(all_verts.size());
      const uint64_t n_cells = uint64_t(all_cells.size());
      const uint64_t payload_bytes = uint64_t(payload.size());

      std::ofstream out(path, std::ios::binary | std::ios::trunc);
      if (!out) throw std::runtime_error("Failed to open BL-free base sidecar for writing: " + path);
      auto wr = [&](const void* ptr, size_t n) {
        if (n > 0) out.write(reinterpret_cast<const char*>(ptr), std::streamsize(n));
      };
      wr(&magic, sizeof(magic));
      wr(&version, sizeof(version));
      wr(&partition_size, sizeof(partition_size));
      wr(&wall_faces, sizeof(wall_faces));
      wr(&n_verts, sizeof(n_verts));
      wr(&n_cells, sizeof(n_cells));
      wr(&payload_bytes, sizeof(payload_bytes));
      wr(all_verts.data(), all_verts.size() * sizeof(DiskBLVert));
      wr(all_cells.data(), all_cells.size() * sizeof(DiskBLCell));
      wr(payload.data(), payload.size());
      out.flush();
      if (!out) throw std::runtime_error("Write failure on BL-free base sidecar: " + path);
    } catch (const std::exception& e) {
      ok = 0;
      reason = e.what();
    }
  }
  if (world.size > 1) ok = CPassiveComm::Allreduce(ok, CPassiveComm::Op::MIN, world.comm);
  if (!ok && reason.empty()) reason = "Rank 0 failed writing BL-free base sidecar.";
  return ok != 0;
}

bool WriteBLFreeBase(World& world, const std::string& path, const BLFreeBase& base, std::string& reason) {
  return WritePartitionedBase(world, path, base, world.size, world.rank, reason);
}

bool WriteCachedBLFreeBase(World& world, const SU2Native3D::PlanarReference& authority_owner,
                           const std::string& path, std::string& reason) {
  BLFreeBase local_base;
  // The driver writes on the parent communicator, which can include idle ranks.
  int workers = 0, owner = -1;
  {
    std::lock_guard<std::mutex> lock(BLFreeBaseCacheMutex());
    const auto& cache = BLFreeBaseCacheMap();
    const auto it = cache.find(AuthorityKey(authority_owner));
    if (it != cache.end()) {
      local_base = it->second.base;
      workers = it->second.world_size;
      owner = it->second.world_rank;
    }
  }
  if (world.size > 1) workers = CPassiveComm::Allreduce(workers, CPassiveComm::Op::MAX, world.comm);
  if (!workers) return true;  // Non-BL / Euler / FIRST_ROW: clean no-op.
  return WritePartitionedBase(world, path, local_base, workers, owner, reason);
}

bool ReadBLFreeBase(World& world, const std::string& path,
                    const std::shared_ptr<const SU2Native3D::PlanarReference>& current_reference,
                    size_t memory_ceiling, BLFreeBase& out, std::string& reason) {
  reason.clear();
  std::vector<char> raw;
  uint64_t raw_size = 0;
  int found = 0;
  if (world.rank == 0) {
    errno = 0;
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (in) {
      const auto size = in.tellg();
      found = -1;
      if (size >= std::streampos(48) && uint64_t(size) <= memory_ceiling) {
        try {
          raw.resize(size_t(size));
          in.seekg(0, std::ios::beg);
          if (in.read(raw.data(), size)) {
            found = 1;
            raw_size = raw.size();
          }
        } catch (const std::bad_alloc&) {
          found = -1;
        }
      }
    } else if (errno != ENOENT) {
      found = -1;
    }
  }
#ifdef HAVE_MPI
  if (world.size > 1) MPI_Bcast(&found, 1, MPI_INT, 0, world.comm);
#endif
  if (found != 1) {
    if (found < 0) reason = "Unreadable, truncated or over-budget BL-free base sidecar: " + path;
    return false;
  }
#ifdef HAVE_MPI
  if (world.size > 1) {
    MPI_Bcast(&raw_size, 1, MPI_UINT64_T, 0, world.comm);
    int ready = raw_size <= memory_ceiling;
    try {
      if (ready && world.rank != 0) raw.resize(size_t(raw_size));
    } catch (const std::bad_alloc&) {
      ready = 0;
    }
    if (!CPassiveComm::Allreduce(ready, CPassiveComm::Op::MIN, world.comm)) {
      reason = "Insufficient memory for BL-free base sidecar: " + path;
      return false;
    }
    // Broadcast in bounded 64 MiB chunks to stay MPI-int-safe.
    size_t off = 0;
    constexpr size_t kChunk = 64ULL * 1024ULL * 1024ULL;
    while (off < size_t(raw_size)) {
      const int n = int(std::min(kChunk, size_t(raw_size) - off));
      MPI_Bcast(raw.data() + off, n, MPI_BYTE, 0, world.comm);
      off += size_t(n);
    }
  }
#endif

  int ok = 1;
  BLFreeBase restored;
  try {
    size_t pos = 0;
    auto rd = [&](void* dst, size_t n) {
      if (n > raw.size() - pos) throw std::runtime_error("Truncated BL-free base sidecar: " + path);
      if (n > 0) std::memcpy(dst, raw.data() + pos, n);
      pos += n;
    };
    uint64_t magic = 0, wall_faces = 0, n_verts = 0, n_cells = 0, payload_bytes = 0;
    uint32_t version = 0, partition_size = 0;
    rd(&magic, sizeof(magic));
    rd(&version, sizeof(version));
    rd(&partition_size, sizeof(partition_size));
    rd(&wall_faces, sizeof(wall_faces));
    rd(&n_verts, sizeof(n_verts));
    rd(&n_cells, sizeof(n_cells));
    rd(&payload_bytes, sizeof(payload_bytes));
    const bool legacy = version == 1 && partition_size == 0;
    const bool partitioned = version == kBLBaseVersion && partition_size > 0 &&
                             partition_size <= uint32_t(std::numeric_limits<int>::max());
    if (magic != kBLBaseMagic || !(legacy || partitioned))
      throw std::runtime_error("Unsupported BL-free base sidecar header: " + path);
    if (n_verts > (raw.size() - pos) / sizeof(DiskBLVert))
      throw std::runtime_error("Invalid BL-free vertex count: " + path);
    std::vector<DiskBLVert> verts(static_cast<size_t>(n_verts));
    rd(verts.data(), verts.size() * sizeof(DiskBLVert));
    if (n_cells > (raw.size() - pos) / sizeof(DiskBLCell) ||
        payload_bytes != raw.size() - pos - n_cells * sizeof(DiskBLCell))
      throw std::runtime_error("Invalid BL-free cell or payload length: " + path);

    std::unordered_map<Id, size_t> vid_to_idx;
    vid_to_idx.reserve(verts.size() * 2);
    Point lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
    for (size_t i = 0; i < verts.size(); ++i) {
      vid_to_idx.emplace(Id(verts[i].id), i);
      lo.x = std::min(lo.x, verts[i].p[0]); hi.x = std::max(hi.x, verts[i].p[0]);
      lo.y = std::min(lo.y, verts[i].p[1]); hi.y = std::max(hi.y, verts[i].p[1]);
      lo.z = std::min(lo.z, verts[i].p[2]); hi.z = std::max(hi.z, verts[i].p[2]);
    }
    Owned loaded;
    auto install = [&](const DiskBLCell& dc) {
      SU2Native3D::OwnedCell oc{};
      oc.cell.id = Id(dc.cid);
      oc.sensor_present = (dc.sensor_present != 0);
      for (unsigned k = 0; k < 4; ++k) {
        const auto& dv = verts[vid_to_idx.at(Id(dc.vid[k]))];
        oc.cell.v[k] = {Id(dv.id), {dv.p[0], dv.p[1], dv.p[2]}};
        oc.sensor[k] = {dv.s[0], dv.s[1], dv.s[2], dv.s[3], dv.s[4], dv.s[5]};
        if (dc.phys_mask & (1u << k)) {
          oc.physical[k].present = true;
          oc.physical[k].facet = Id(dc.facet[k]);
        }
      }
      if (!loaded.emplace(oc.cell.id, std::move(oc)).second)
        throw std::runtime_error("Duplicate BL-free cell ID: " + path);
    };

    uint64_t previous = 0;
    auto read_cell = [&](DiskBLCell& dc, uint64_t index) {
      rd(&dc, sizeof(dc));
      if ((!legacy && dc.owner >= partition_size) || (index && dc.cid <= previous))
        throw std::runtime_error("Invalid BL-free cell owner or ID order: " + path);
      previous = dc.cid;
    };
    if (partition_size == uint32_t(world.size)) {
      // Preserve the local stars used by the in-memory pass without copying or sorting the global cell table.
      for (uint64_t i = 0; i < n_cells; ++i) {
        DiskBLCell dc;
        read_cell(dc, i);
        if (dc.owner == uint32_t(world.rank)) install(dc);
      }
    } else {
      std::vector<DiskBLCell> cells(static_cast<size_t>(n_cells));
      for (size_t i = 0; i < cells.size(); ++i) read_cell(cells[i], i);
      const Point inv_span{1.0 / std::max(hi.x - lo.x, 1e-12),
                           1.0 / std::max(hi.y - lo.y, 1e-12),
                           1.0 / std::max(hi.z - lo.z, 1e-12)};

      // Version 1 and changed communicator sizes have no reusable assignment.
      std::vector<std::pair<uint64_t, size_t>> order;
      order.reserve(cells.size());
      for (size_t i = 0; i < cells.size(); ++i) {
        double cx = 0.0, cy = 0.0, cz = 0.0;
        for (int k = 0; k < 4; ++k) {
          const auto& dv = verts[vid_to_idx.at(Id(cells[i].vid[k]))];
          cx += dv.p[0]; cy += dv.p[1]; cz += dv.p[2];
        }
        order.emplace_back(Morton3D(0.25 * cx, 0.25 * cy, 0.25 * cz, lo, inv_span), i);
      }
      std::sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
        return std::tie(a.first, cells[a.second].cid) < std::tie(b.first, cells[b.second].cid);
      });

      // Keep the original boundary-weighted Morton cuts.
      std::vector<uint64_t> prefix(order.size() + 1, 0);
      for (size_t o = 0; o < order.size(); ++o) {
        const uint64_t w = (cells[order[o].second].phys_mask != 0) ? 40ull : 1ull;
        prefix[o + 1] = prefix[o] + w;
      }
      const uint64_t total_w = prefix.back();
      auto cut_idx = [&](int r) -> size_t {
        if (r <= 0) return 0;
        if (r >= world.size) return order.size();
        const uint64_t target = (total_w * uint64_t(r)) / uint64_t(world.size);
        return size_t(std::lower_bound(prefix.begin(), prefix.end(), target) - prefix.begin());
      };
      const size_t beg = cut_idx(world.rank);
      const size_t end = cut_idx(world.rank + 1);
      for (size_t o = beg; o < end; ++o) install(cells[order[o].second]);
    }

    std::vector<char> payload(static_cast<size_t>(payload_bytes));
    rd(payload.data(), payload.size());
    std::shared_ptr<const SU2Native3D::PlanarReference> loaded_ref = current_reference;
    if (!payload.empty()) {
      if (!current_reference || !current_reference->Mapped() || !current_reference->Parameters()) {
        throw std::runtime_error("BL-free base sidecar requires a mapped current reference.");
      }
      auto params = SU2Native3D::BoundaryParameterState::FromPayload(
          current_reference->Parameters()->Authority(), payload, memory_ceiling, 0,
          current_reference->Parameters()->CADAttachment());
      loaded_ref = current_reference->WithParameterState(std::move(params));
      if (loaded_ref && loaded_ref->Mapped() && loaded_ref->Parameters()) {
        const auto* bp = loaded_ref->Parameters();
        for (auto& [cid, row] : loaded) {
          for (unsigned k = 0; k < 4; ++k) {
            if (const auto* rec = bp->Find(row.cell.v[k].id)) row.cell.v[k].p = rec->node.p;
          }
        }
      }
    }

    restored.working = std::move(loaded);
    restored.reference = std::move(loaded_ref);
    restored.wall_faces = size_t(wall_faces);
  } catch (const std::exception& e) {
    ok = 0;
    reason = e.what();
  }
  if (world.size > 1) ok = CPassiveComm::Allreduce(ok, CPassiveComm::Op::MIN, world.comm);
  if (!ok && reason.empty()) reason = "Failed reading BL-free base sidecar on another rank.";
  if (ok) out = std::move(restored);
  return ok != 0;
}

BLMetricProjectionResult ProjectMetricOntoBLFreeBase(
    World& world, const Owned& donor_working, Owned& base_working,
    const SU2Native3D::PlanarReference& base_reference,
    const std::unordered_map<int, uint32_t>& marker_to_spec,
    const std::vector<BLWallSpec>& specs,
    double target_points, double surface_tolerance,
    bool hausd_aniso, double geom_angle_deg,
    const std::vector<WallH0Sample>* h0_samples) {
  BLMetricProjectionResult res;
  if (specs.empty()) {
    res.reason = "ProjectMetricOntoBLFreeBase received empty BLWallSpec list.";
    return res;
  }

  // 1. Collect & replicate all unique vertices of base_working (~30k vertices on M6, < 1 MB).
  struct BaseVert {
    uint64_t id;
    double p[3];
  };
  std::unordered_map<Id, Point> loc_bmap;
  loc_bmap.reserve(base_working.size());
  for (const auto& [cid, row] : base_working) {
    for (unsigned k = 0; k < 4; ++k) loc_bmap.emplace(row.cell.v[k].id, row.cell.v[k].p);
  }
  std::vector<BaseVert> loc_bverts;
  loc_bverts.reserve(loc_bmap.size());
  for (const auto& [id, p] : loc_bmap) loc_bverts.push_back({uint64_t(id), {p.x, p.y, p.z}});

  std::vector<BaseVert> all_bverts = loc_bverts;
  if (world.size > 1) {
#ifdef HAVE_MPI
    int loc_bytes = int(loc_bverts.size() * sizeof(BaseVert));
    std::vector<int> counts(world.size, 0), displs(world.size, 0);
    MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
    int tot_bytes = 0;
    for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
    all_bverts.resize(size_t(tot_bytes) / sizeof(BaseVert));
    MPI_Allgatherv(loc_bverts.data(), loc_bytes, MPI_BYTE, all_bverts.data(), counts.data(), displs.data(),
                   MPI_BYTE, world.comm);
#endif
  }
  std::sort(all_bverts.begin(), all_bverts.end(),
            [](const BaseVert& a, const BaseVert& b) { return a.id < b.id; });
  all_bverts.erase(std::unique(all_bverts.begin(), all_bverts.end(),
                               [](const BaseVert& a, const BaseVert& b) { return a.id == b.id; }),
                   all_bverts.end());

  const size_t nb = all_bverts.size();
  if (nb == 0) {
    res.reason = "ProjectMetricOntoBLFreeBase: empty base_working mesh.";
    return res;
  }
  res.base_vertices = nb;
  std::vector<Id> base_ids(nb);
  std::vector<Point> base_pts(nb);
  std::unordered_map<Id, uint32_t> base_id_to_idx;
  base_id_to_idx.reserve(nb * 2);
  for (size_t i = 0; i < nb; ++i) {
    base_ids[i] = Id(all_bverts[i].id);
    base_pts[i] = {all_bverts[i].p[0], all_bverts[i].p[1], all_bverts[i].p[2]};
    base_id_to_idx.emplace(base_ids[i], uint32_t(i));
  }

  // 2. Build tiny median-split BVH over base_pts and perform exact P1 barycentric interpolation from donor_working.
  PointBVH bvh;
  bvh.Build(base_pts);

  std::vector<double> loc_dist2(nb, 1e300);
  std::vector<uint64_t> loc_cid(nb, UINT64_MAX);
  std::vector<Tensor> loc_sens(nb, Tensor{1.0, 0.0, 0.0, 1.0, 0.0, 1.0});
  std::vector<uint8_t> loc_exact(nb, 0);

  for (const auto& [cid, row] : donor_working) {
    const auto& v = row.cell.v;
    Point lo = v[0].p, hi = v[0].p;
    for (unsigned k = 1; k < 4; ++k) {
      lo.x = std::min(lo.x, v[k].p.x); lo.y = std::min(lo.y, v[k].p.y); lo.z = std::min(lo.z, v[k].p.z);
      hi.x = std::max(hi.x, v[k].p.x); hi.y = std::max(hi.y, v[k].p.y); hi.z = std::max(hi.z, v[k].p.z);
    }
    const double pad = 1e-8 * std::max({1.0, hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
    lo.x -= pad; lo.y -= pad; lo.z -= pad;
    hi.x += pad; hi.y += pad; hi.z += pad;
    bvh.QueryBox(lo, hi, [&](uint32_t bi) {
      double w[4];
      if (!BarycentricInTet(base_pts[bi], v[0].p, v[1].p, v[2].p, v[3].p, w, 1e-5)) return;
      if (!loc_exact[bi] || uint64_t(cid) < loc_cid[bi]) {
        Tensor interp{0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        for (int k = 0; k < 4; ++k) {
          interp.xx += w[k] * row.sensor[k].xx;
          interp.xy += w[k] * row.sensor[k].xy;
          interp.xz += w[k] * row.sensor[k].xz;
          interp.yy += w[k] * row.sensor[k].yy;
          interp.yz += w[k] * row.sensor[k].yz;
          interp.zz += w[k] * row.sensor[k].zz;
        }
        loc_exact[bi] = 1;
        loc_dist2[bi] = -1.0;
        loc_cid[bi] = uint64_t(cid);
        loc_sens[bi] = interp;
      }
    });
  }

  // Check globally which base_pts still need nearest-donor-vertex fallback (curved boundary roundoff).
  std::vector<uint8_t> glob_exact = loc_exact;
  if (world.size > 1) {
#ifdef HAVE_MPI
    MPI_Allreduce(loc_exact.data(), glob_exact.data(), int(nb), MPI_UINT8_T, MPI_MAX, world.comm);
#endif
  }
  std::vector<uint32_t> miss_indices;
  for (size_t i = 0; i < nb; ++i) {
    if (glob_exact[i]) ++res.p1_hits;
    else miss_indices.push_back(uint32_t(i));
  }
  res.fallback_hits = miss_indices.size();

  if (!miss_indices.empty()) {
    std::unordered_map<Id, std::pair<Point, Tensor>> loc_dverts;
    loc_dverts.reserve(donor_working.size());
    for (const auto& [cid, row] : donor_working) {
      for (unsigned k = 0; k < 4; ++k) loc_dverts.emplace(row.cell.v[k].id, std::make_pair(row.cell.v[k].p, row.sensor[k]));
    }
    for (uint32_t bi : miss_indices) {
      const Point& q = base_pts[bi];
      double best_d2 = 1e300;
      uint64_t best_id = UINT64_MAX;
      Tensor best_t{1.0, 0.0, 0.0, 1.0, 0.0, 1.0};
      for (const auto& [did, pt] : loc_dverts) {
        const Vec3 df = Sub(q, pt.first);
        const double d2 = Dot(df, df);
        if (d2 < best_d2 || (d2 == best_d2 && uint64_t(did) < best_id)) {
          best_d2 = d2;
          best_id = uint64_t(did);
          best_t = pt.second;
        }
      }
      loc_dist2[bi] = best_d2;
      loc_cid[bi] = best_id;
      loc_sens[bi] = best_t;
    }
  }

  // Deterministic rank-consensus selection of winning sensor for each base vertex.
  std::vector<Tensor> glob_sens(nb);
  if (world.size > 1) {
#ifdef HAVE_MPI
    struct Score {
      double d2;
      uint64_t cid;
    };
    std::vector<Score> loc_scores(nb);
    for (size_t i = 0; i < nb; ++i) loc_scores[i] = {loc_dist2[i], loc_cid[i]};
    std::vector<Score> all_scores(nb * size_t(world.size));
    MPI_Allgather(loc_scores.data(), int(nb * sizeof(Score)), MPI_BYTE,
                  all_scores.data(), int(nb * sizeof(Score)), MPI_BYTE, world.comm);

    struct PackedSens {
      uint32_t idx;
      double s[6];
    };
    std::vector<PackedSens> send_sens;
    send_sens.reserve(nb / size_t(world.size) + 64);
    for (size_t i = 0; i < nb; ++i) {
      int win_r = 0;
      Score best = all_scores[i];
      for (int r = 1; r < world.size; ++r) {
        const Score cand = all_scores[size_t(r) * nb + i];
        if (cand.d2 < best.d2 || (cand.d2 == best.d2 && cand.cid < best.cid)) {
          best = cand;
          win_r = r;
        }
      }
      if (win_r == world.rank) {
        const auto& t = loc_sens[i];
        send_sens.push_back({uint32_t(i), {t.xx, t.xy, t.xz, t.yy, t.yz, t.zz}});
      }
    }
    int loc_bytes = int(send_sens.size() * sizeof(PackedSens));
    std::vector<int> counts(world.size, 0), displs(world.size, 0);
    MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
    int tot_bytes = 0;
    for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
    std::vector<PackedSens> all_sens(size_t(tot_bytes) / sizeof(PackedSens));
    MPI_Allgatherv(send_sens.data(), loc_bytes, MPI_BYTE, all_sens.data(), counts.data(), displs.data(),
                   MPI_BYTE, world.comm);
    for (const auto& ps : all_sens) {
      glob_sens[ps.idx] = {ps.s[0], ps.s[1], ps.s[2], ps.s[3], ps.s[4], ps.s[5]};
    }
#endif
  } else {
    glob_sens.swap(loc_sens);
  }

  // 3. Extract wall_base + geometric frame + normal-stripped column projection of Cycle N RANS metric onto wall_base!
  const WallSurfaceMesh wall_base = ExtractWallSurfaceFromOwned(world, base_working, base_reference, marker_to_spec);
  double hmin_g = specs[0].hmin, hmax_g = specs[0].hmax, max_T = 0.0, min_h0 = specs[0].h0;
  for (const auto& sp : specs) {
    hmin_g = std::min(hmin_g, sp.hmin);
    hmax_g = std::max(hmax_g, sp.hmax);
    max_T = std::max(max_T, sp.thickness);
    min_h0 = std::min(min_h0, sp.h0);
  }
  // Keep pre-BL tangential surface/outer sizes well above the BL normal h0 and viscous sublayer shear
  // (BL extrusion creates h0 = 2e-6; clamping pre-BL tangential/outer hmin to >= max(50*h0, 0.15*max_T)
  // prevents viscous-sublayer singularities from dominating c_bl_0 and collapsing proj_alpha across the shock!).
  if (target_points > 0.0) hmin_g = std::max({hmin_g, 50.0 * min_h0, 0.15 * max_T});

  double kMaxOuterAR = 20.0;
  if (const char* v = std::getenv("SU2_NATIVE_BL_SURFACE_AR")) {
    char* end = nullptr;
    const double parsed = std::strtod(v, &end);
    if (end && end != v && std::isfinite(parsed)) kMaxOuterAR = std::max(1.5, std::min(50.0, parsed));
  }
  std::vector<uint8_t> is_wall_base(nb, 0);
  BLWallFrame frame_base;
  std::vector<TangentMetric2D> wall_m2d;
  WallSpatialGrid wall_grid;

  if (!wall_base.Empty()) {
    const bool sampled = h0_samples && !h0_samples->empty();
    const auto altitudes = sampled ? WallVertexAltitudes(world, base_working, wall_base) : std::vector<double>{};
    frame_base = BuildBLWallFrame(wall_base, specs, h0_samples, sampled ? &altitudes : nullptr);
    const double col_outer_max = (target_points > 0.0) ? (1.8 * max_T) : max_T;
    wall_grid.Build(wall_base, std::max(col_outer_max, 1e-4));
    const size_t nv_w = wall_base.coords.size();
    const bool use_outer_only = (target_points > 0.0);
    std::vector<TangentMetric2D> loc_wall_m(nv_w, {0.0, 0.0, 0.0});
    std::vector<uint8_t> loc_wall_hit(nv_w, 0);

    // Mark wall vertices in base_working. For unit tests (target_points <= 0), seed with the
    // normal-stripped wall metric and take the Intersect2D envelope across [0, T]. For production
    // runs (target_points > 0), NEVER mix the viscous-sublayer wall-vertex Hessian into the outer
    // band [0.6*T, 1.5*T]: take the Intersect2D envelope ONLY over outer samples so thin shocks
    // stay sharp without tilted wall-normal BL eigenvectors injecting fake spikes on smooth walls.
    for (size_t wv = 0; wv < nv_w; ++wv) {
      const uint32_t bi = base_id_to_idx.at(wall_base.vertex_ids[wv]);
      is_wall_base[bi] = 1;
      if (!use_outer_only) {
        const auto& sp = specs[frame_base.vertex_spec[wv]];
        const Tensor clean = StripNormalEigenvalue(glob_sens[bi], frame_base.normal[wv], sp.hmin, sp.hmax);
        loc_wall_m[wv] = RestrictToTangent(clean, frame_base.tangent1[wv], frame_base.tangent2[wv], sp.hmin, sp.hmax);
        loc_wall_hit[wv] = 1;
      }
    }

    // BL-14a: Exact P1 barycentric (SPD-preserving) interpolation of the donor 3D CFD metric at the geometric
    // BL outer edge x_T(v) = x_wall(v) + t_loc(v) * growth_dir(v), replacing the Intersect2D column envelope
    // over [0.6*T, 1.5*T]. For unit tests (target_points <= 0), keep the legacy [0, T] column projection.
    const bool bl13b = (std::getenv("SU2_NATIVE_BL13_DIAG") != nullptr);
    wall_m2d.assign(nv_w, {0.0, 0.0, 0.0});
    std::vector<uint8_t> has_val(nv_w, 0);

    if (use_outer_only) {
      std::vector<Point> wall_t_pts(nv_w);
      for (size_t wv = 0; wv < nv_w; ++wv) {
        wall_t_pts[wv] = Add(wall_base.coords[wv], Scale(frame_base.growth_dir[wv], frame_base.t_loc[wv]));
      }
      PointBVH wall_t_bvh;
      wall_t_bvh.Build(wall_t_pts);

      std::vector<uint64_t> loc_tcid(nv_w, UINT64_MAX);
      std::vector<Tensor> loc_tsens(nv_w, Tensor{1.0, 0.0, 0.0, 1.0, 0.0, 1.0});
      std::vector<uint8_t> loc_texact(nv_w, 0);

      for (const auto& [cid, row] : donor_working) {
        const auto& v = row.cell.v;
        Point lo = v[0].p, hi = v[0].p;
        for (unsigned k = 1; k < 4; ++k) {
          lo.x = std::min(lo.x, v[k].p.x); lo.y = std::min(lo.y, v[k].p.y); lo.z = std::min(lo.z, v[k].p.z);
          hi.x = std::max(hi.x, v[k].p.x); hi.y = std::max(hi.y, v[k].p.y); hi.z = std::max(hi.z, v[k].p.z);
        }
        const double pad = 1e-8 * std::max({1.0, hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
        lo.x -= pad; lo.y -= pad; lo.z -= pad;
        hi.x += pad; hi.y += pad; hi.z += pad;
        wall_t_bvh.QueryBox(lo, hi, [&](uint32_t wv) {
          double w[4];
          if (!BarycentricInTet(wall_t_pts[wv], v[0].p, v[1].p, v[2].p, v[3].p, w, 1e-5)) return;
          if (!loc_texact[wv] || uint64_t(cid) < loc_tcid[wv]) {
            double wsum = 0.0;
            for (int k = 0; k < 4; ++k) { w[k] = std::max(0.0, w[k]); wsum += w[k]; }
            const double inv_w = (wsum > 1e-30) ? (1.0 / wsum) : 0.25;
            Tensor interp{0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
            for (int k = 0; k < 4; ++k) {
              const double wk = (wsum > 1e-30) ? (w[k] * inv_w) : 0.25;
              interp.xx += wk * row.sensor[k].xx;
              interp.xy += wk * row.sensor[k].xy;
              interp.xz += wk * row.sensor[k].xz;
              interp.yy += wk * row.sensor[k].yy;
              interp.yz += wk * row.sensor[k].yz;
              interp.zz += wk * row.sensor[k].zz;
            }
            loc_texact[wv] = 1;
            loc_tcid[wv] = uint64_t(cid);
            loc_tsens[wv] = interp;
          }
        });
      }

      // Deterministic MPI rank-consensus (smallest donor cid wins) -> bit-identical across any rank count.
      std::vector<Tensor> glob_tsens(nv_w);
      if (world.size > 1) {
#ifdef HAVE_MPI
        std::vector<uint64_t> all_tcid(nv_w * size_t(world.size), UINT64_MAX);
        MPI_Allgather(loc_tcid.data(), int(nv_w), MPI_UINT64_T, all_tcid.data(), int(nv_w), MPI_UINT64_T, world.comm);
        struct PackedWallT { uint32_t wv; double s[6]; };
        std::vector<PackedWallT> send_t;
        send_t.reserve(nv_w / size_t(world.size) + 64);
        for (size_t wv = 0; wv < nv_w; ++wv) {
          int win_r = -1;
          uint64_t best_c = UINT64_MAX;
          for (int r = 0; r < world.size; ++r) {
            const uint64_t c = all_tcid[size_t(r) * nv_w + wv];
            if (c < best_c) { best_c = c; win_r = r; }
          }
          if (win_r >= 0) {
            has_val[wv] = 1;
            if (win_r == world.rank) {
              const auto& t = loc_tsens[wv];
              send_t.push_back({uint32_t(wv), {t.xx, t.xy, t.xz, t.yy, t.yz, t.zz}});
            }
          }
        }
        int loc_bytes = int(send_t.size() * sizeof(PackedWallT));
        std::vector<int> counts(world.size, 0), displs(world.size, 0);
        MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
        int tot_bytes = 0;
        for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
        std::vector<PackedWallT> all_t(size_t(tot_bytes) / sizeof(PackedWallT));
        MPI_Allgatherv(send_t.data(), loc_bytes, MPI_BYTE, all_t.data(), counts.data(), displs.data(),
                       MPI_BYTE, world.comm);
        for (const auto& pt : all_t) {
          glob_tsens[pt.wv] = {pt.s[0], pt.s[1], pt.s[2], pt.s[3], pt.s[4], pt.s[5]};
        }
#endif
      } else {
        for (size_t wv = 0; wv < nv_w; ++wv) {
          if (loc_texact[wv]) { has_val[wv] = 1; glob_tsens[wv] = loc_tsens[wv]; }
        }
      }

      size_t exact_t_hits = 0;
      for (size_t wv = 0; wv < nv_w; ++wv) {
        if (!has_val[wv]) continue;
        ++exact_t_hits;
        const auto& sp = specs[frame_base.vertex_spec[wv]];
        const double hmin_eff = std::max(sp.hmin, hmin_g);
        const Tensor clean = StripNormalEigenvalue(glob_tsens[wv], frame_base.normal[wv], hmin_eff, sp.hmax);
        wall_m2d[wv] = RestrictToTangent(clean, frame_base.tangent1[wv], frame_base.tangent2[wv], hmin_eff, sp.hmax);
      }
      res.column_hits = exact_t_hits;
    } else {
      // Legacy [0, T] column projection for unit tests (target_points <= 0).
      Point wlo = wall_base.coords[0], whi = wlo;
      for (const auto& p : wall_base.coords) {
        wlo.x = std::min(wlo.x, p.x); wlo.y = std::min(wlo.y, p.y); wlo.z = std::min(wlo.z, p.z);
        whi.x = std::max(whi.x, p.x); whi.y = std::max(whi.y, p.y); whi.z = std::max(whi.z, p.z);
      }
      wlo.x -= col_outer_max; wlo.y -= col_outer_max; wlo.z -= col_outer_max;
      whi.x += col_outer_max; whi.y += col_outer_max; whi.z += col_outer_max;

      std::unordered_set<Id> visited_donor_v;
      visited_donor_v.reserve(donor_working.size());
      uint64_t loc_col_hits = 0;
      for (const auto& [cid, row] : donor_working) {
        for (unsigned k = 0; k < 4; ++k) {
          const auto& nd = row.cell.v[k];
          if (nd.p.x < wlo.x || nd.p.x > whi.x || nd.p.y < wlo.y || nd.p.y > whi.y ||
              nd.p.z < wlo.z || nd.p.z > whi.z) continue;
          if (!visited_donor_v.insert(nd.id).second) continue;

          double best_d2 = col_outer_max * col_outer_max;
          uint32_t best_wv = UINT32_MAX;
          wall_grid.QueryBox(nd.p, col_outer_max, [&](uint32_t ti) {
            const auto& t = wall_base.triangles[ti];
            int corner = 0;
            const double d2 = PointTriangleDistSq(nd.p, wall_base.coords[t[0]], wall_base.coords[t[1]],
                                                  wall_base.coords[t[2]], corner);
            if (d2 <= best_d2) { best_d2 = d2; best_wv = t[corner]; }
          });
          if (best_wv == UINT32_MAX) continue;
          const auto& sp = specs[frame_base.vertex_spec[best_wv]];
          const double d = std::sqrt(best_d2);
          if (d > sp.thickness * (1.0 + 1e-9)) continue;
          const Vec3 rel = Sub(nd.p, wall_base.coords[best_wv]);
          if (Dot(rel, frame_base.normal[best_wv]) < -0.5 * sp.h0 && d > 2.0 * sp.h0) continue;
          ++loc_col_hits;

          const Tensor clean = StripNormalEigenvalue(row.sensor[k], frame_base.normal[best_wv], sp.hmin, sp.hmax);
          const TangentMetric2D m2 = RestrictToTangent(clean, frame_base.tangent1[best_wv],
                                                       frame_base.tangent2[best_wv], sp.hmin, sp.hmax);
          if (!loc_wall_hit[best_wv]) { loc_wall_m[best_wv] = m2; loc_wall_hit[best_wv] = 1; }
          else { loc_wall_m[best_wv] = Intersect2D(loc_wall_m[best_wv], m2); }
        }
      }
      if (world.size > 1) {
#ifdef HAVE_MPI
        res.column_hits = size_t(CPassiveComm::Allreduce(loc_col_hits, CPassiveComm::Op::SUM, world.comm));
        std::vector<double> send_buf(nv_w * 4);
        for (size_t v = 0; v < nv_w; ++v) {
          send_buf[4 * v + 0] = loc_wall_m[v].m00; send_buf[4 * v + 1] = loc_wall_m[v].m01;
          send_buf[4 * v + 2] = loc_wall_m[v].m11; send_buf[4 * v + 3] = double(loc_wall_hit[v]);
        }
        std::vector<double> recv_buf(nv_w * 4 * size_t(world.size));
        SU2_MPI::Allgather(send_buf.data(), int(send_buf.size()), MPI_DOUBLE,
                           recv_buf.data(), int(send_buf.size()), MPI_DOUBLE, world.comm);
        std::vector<TangentMetric2D> rlist;
        rlist.reserve(size_t(world.size));
        for (size_t v = 0; v < nv_w; ++v) {
          rlist.clear();
          for (int r = 0; r < world.size; ++r) {
            const size_t off = (size_t(r) * nv_w + v) * 4;
            if (recv_buf[off + 3] > 0.5) rlist.push_back({recv_buf[off], recv_buf[off + 1], recv_buf[off + 2]});
          }
          if (rlist.empty()) continue;
          std::sort(rlist.begin(), rlist.end(), [](const TangentMetric2D& a, const TangentMetric2D& b) {
            return std::make_tuple(a.Density(), a.m00, a.m11, a.m01) >
                   std::make_tuple(b.Density(), b.m00, b.m11, b.m01);
          });
          TangentMetric2D merged = rlist[0];
          for (size_t r = 1; r < rlist.size(); ++r) merged = Intersect2D(merged, rlist[r]);
          wall_m2d[v] = merged; has_val[v] = 1;
        }
#endif
      } else {
        res.column_hits = size_t(loc_col_hits);
        for (size_t v = 0; v < nv_w; ++v)
          if (loc_wall_hit[v]) { wall_m2d[v] = loc_wall_m[v]; has_val[v] = 1; }
      }
    }

    // Build 1-ring wall adjacency once for missing-sample fill and isolated-spike filtering.
    std::vector<std::vector<uint32_t>> wall_nbrs(nv_w);
    if (use_outer_only) {
      for (const auto& t : wall_base.triangles) {
        for (int k = 0; k < 3; ++k) {
          const uint32_t u = t[k], w = t[(k + 1) % 3];
          wall_nbrs[u].push_back(w);
          wall_nbrs[w].push_back(u);
        }
      }
      for (auto& nb : wall_nbrs) {
        std::sort(nb.begin(), nb.end());
        nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
      }

      // Fill any wall vertex with zero outer samples from adjacent wall vertices (up to 4 rings),
      // falling back to the wall vertex only if completely isolated.
      size_t n_missing = 0;
      for (size_t v = 0; v < nv_w; ++v)
        if (!has_val[v]) ++n_missing;
      if (n_missing > 0) {
        for (int pass = 0; pass < 4 && n_missing > 0; ++pass) {
          std::vector<TangentMetric2D> next_m = wall_m2d;
          std::vector<uint8_t> next_has = has_val;
          size_t filled = 0;
          for (size_t v = 0; v < nv_w; ++v) {
            if (has_val[v]) continue;
            TangentMetric2D acc{0.0, 0.0, 0.0};
            size_t cnt = 0;
            for (uint32_t nb_v : wall_nbrs[v]) {
              if (!has_val[nb_v]) continue;
              acc.m00 += wall_m2d[nb_v].m00;
              acc.m01 += wall_m2d[nb_v].m01;
              acc.m11 += wall_m2d[nb_v].m11;
              ++cnt;
            }
            if (cnt > 0) {
              const double inv = 1.0 / double(cnt);
              next_m[v] = {acc.m00 * inv, acc.m01 * inv, acc.m11 * inv};
              next_has[v] = 1;
              ++filled;
            }
          }
          wall_m2d.swap(next_m);
          has_val.swap(next_has);
          n_missing -= filled;
          if (filled == 0) break;
        }
        for (size_t v = 0; v < nv_w; ++v) {
          if (has_val[v]) continue;
          const uint32_t bi = base_id_to_idx.at(wall_base.vertex_ids[v]);
          const auto& sp = specs[frame_base.vertex_spec[v]];
          const double hmin_eff = std::max(sp.hmin, hmin_g);
          const Tensor clean = StripNormalEigenvalue(glob_sens[bi], frame_base.normal[v], hmin_eff, sp.hmax);
          wall_m2d[v] = RestrictToTangent(clean, frame_base.tangent1[v], frame_base.tangent2[v], hmin_eff, sp.hmax);
        }
      }

      // Morphological 2nd-largest-neighbor spike filter: caps isolated 1- or 2-vertex Hessian spikes
      // (where < 2 wall neighbors share the high eigenvalue) while preserving 100% of 1D shock curves
      // (every vertex on a shock curve has >= 2 shock neighbors).
      std::vector<double> lmax_v(nv_w, 0.0);
      for (size_t v = 0; v < nv_w; ++v) {
        const double tr = 0.5 * (wall_m2d[v].m00 + wall_m2d[v].m11);
        const double df = 0.5 * (wall_m2d[v].m00 - wall_m2d[v].m11);
        lmax_v[v] = std::max(0.0, tr + std::hypot(df, wall_m2d[v].m01));
      }
      for (size_t v = 0; v < nv_w; ++v) {
        const auto& nb = wall_nbrs[v];
        if (nb.size() < 3 || !(lmax_v[v] > 1e-12)) continue;
        double top1 = 0.0, top2 = 0.0;
        for (uint32_t u : nb) {
          const double lu = lmax_v[u];
          if (lu > top1) { top2 = top1; top1 = lu; }
          else if (lu > top2) { top2 = lu; }
        }
        if (top2 > 1e-12 && lmax_v[v] > top2) {
          const double scale = top2 / lmax_v[v];
          wall_m2d[v].m00 *= scale;
          wall_m2d[v].m01 *= scale;
          wall_m2d[v].m11 *= scale;
        }
      }
    }

    // Optional opt-in anisotropic principal-curvature Hausdorff metric (ADAP_HAUSD_ANISO=YES + ADAP_GEOM_ANGLE):
    // computed once on the replicated global wall_base BEFORE 2D/3D gradation and complexity normalization so
    // surface & volume metrics stay smoothly gradated and 100% MPI-invariant (zero bad_listed jump!).
    // Preserve unscaled geometric surface metric separately so alpha_wall scales ONLY the flow-sensor
    // component and never shrinks m_geom or lets curved geometry erase the flow sensor on flat shocks.
    std::vector<TangentMetric2D> geom_m2d(nv_w, {0.0, 0.0, 0.0});
    std::vector<uint8_t> has_geom_m2d(nv_w, 0);
    if (hausd_aniso && surface_tolerance > 0.0) {
      std::vector<std::vector<uint32_t>> w_nbrs(nv_w);
      // Per-vertex Hausdorff tolerance: use each marker's ADAP_HAUSD (and the tighter value along marker seams).
      std::vector<double> v_eps(nv_w, 1e300);
      for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
        const auto& t = wall_base.triangles[ti];
        const double sp_h = specs[wall_base.tri_spec[ti]].hausd;
        const double t_eps = (sp_h > 0.0) ? sp_h : surface_tolerance;
        for (int k = 0; k < 3; ++k) {
          const uint32_t u = t[k], w = t[(k + 1) % 3];
          w_nbrs[u].push_back(w);
          w_nbrs[w].push_back(u);
          v_eps[u] = std::min(v_eps[u], t_eps);
        }
      }
      const double sin_half_ang =
          (geom_angle_deg > 0.0) ? std::sin(0.5 * std::min(geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0) : 0.0;
      const double min_geom_ratio = 1.0 / (kMaxOuterAR * kMaxOuterAR);

      for (size_t v = 0; v < nv_w; ++v) {
        const double eps = (v_eps[v] < 1e200) ? v_eps[v] : surface_tolerance;
        const double h_floor = std::max(10.0 * eps, hmin_g);
        const double l_cap = 1.0 / (h_floor * h_floor);
        const double k_cap = 1.0 / (5.0 * eps);
        auto& nb = w_nbrs[v];
        std::sort(nb.begin(), nb.end());
        nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
        const Vec3& nv = frame_base.normal[v];
        const Vec3& t1 = frame_base.tangent1[v];
        const Vec3& t2 = frame_base.tangent2[v];
        double ata[3][3]{}, atb[3]{};
        double max_k = 0.0;
        size_t used = 0;
        for (uint32_t u : nb) {
          if (Dot(nv, frame_base.normal[u]) < 0.7) continue;  // skip sharp creases (>45 deg)
          const Vec3 dx = Sub(wall_base.coords[u], wall_base.coords[v]);
          const double len2 = Dot(dx, dx);
          if (!(len2 > 1e-24)) continue;
          const Vec3 dn = Sub(frame_base.normal[u], nv);
          const double kappa = std::clamp(Dot(dn, dx) / len2, -k_cap, k_cap);
          double c = Dot(dx, t1), s = Dot(dx, t2);
          const double tlen = std::hypot(c, s);
          if (!(tlen > 1e-12)) continue;
          c /= tlen; s /= tlen;
          const double row[3] = {c * c, 2.0 * c * s, s * s};
          for (int i = 0; i < 3; ++i) {
            atb[i] += row[i] * kappa;
            for (int j = 0; j < 3; ++j) ata[i][j] += row[i] * row[j];
          }
          max_k = std::max(max_k, std::abs(kappa));
          ++used;
        }
        if (used < 3 || max_k < 1e-9) continue;
        // Tikhonov ridge regularization prevents rank-2 degree-4 stars (two opposite edge pairs -> 2 distinct rows
        // for 3 unknowns) from blowing up cond(ata) ~ 1e12 and injecting fake sub-mm isotropic curvature bullseyes.
        for (int i = 0; i < 3; ++i) ata[i][i] += 1e-2;
        double h[3]{0.0, 0.0, 0.0};
        bool solved = true;
        for (int col = 0; col < 3; ++col) {
          int piv = col;
          for (int r = col + 1; r < 3; ++r)
            if (std::abs(ata[r][col]) > std::abs(ata[piv][col])) piv = r;
          if (std::abs(ata[piv][col]) < 1e-18) { solved = false; break; }
          if (piv != col) {
            for (int j = col; j < 3; ++j) std::swap(ata[col][j], ata[piv][j]);
            std::swap(atb[col], atb[piv]);
          }
          for (int r = col + 1; r < 3; ++r) {
            const double f = ata[r][col] / ata[col][col];
            for (int j = col; j < 3; ++j) ata[r][j] -= f * ata[col][j];
            atb[r] -= f * atb[col];
          }
        }
        if (!solved) continue;
        for (int r = 2; r >= 0; --r) {
          double sum = atb[r];
          for (int j = r + 1; j < 3; ++j) sum -= ata[r][j] * h[j];
          h[r] = sum / ata[r][r];
        }
        const double tr = 0.5 * (h[0] + h[2]);
        const double df = 0.5 * (h[0] - h[2]);
        const double rad = std::hypot(df, h[1]);
        double k1 = std::min(std::abs(tr + rad), 2.0 * max_k);
        double k2 = std::min(std::abs(tr - rad), 2.0 * max_k);
        double ang = (rad > 1e-30) ? (0.5 * std::atan2(h[1], df)) : 0.0;
        if (k2 > k1) { std::swap(k1, k2); ang += 0.5 * 3.14159265358979323846; }
        const auto eig_for_k = [&](double k) -> double {
          if (!(k > 1e-12)) return 0.0;
          double h_sz = std::sqrt(8.0 * eps / k);
          if (sin_half_ang > 0.0) h_sz = std::max(h_sz, 2.0 * sin_half_ang / k);
          h_sz = std::max(h_sz, h_floor);
          return std::min(l_cap, 1.0 / (h_sz * h_sz));
        };
        const double lg1 = eig_for_k(k1);
        if (!(lg1 > 0.0)) continue;
        const double lg2 = std::max(eig_for_k(k2), lg1 * min_geom_ratio);
        const double ca = std::cos(ang), sa = std::sin(ang);
        geom_m2d[v] = {lg1 * ca * ca + lg2 * sa * sa,
                       (lg1 - lg2) * ca * sa,
                       lg1 * sa * sa + lg2 * ca * ca};
        has_geom_m2d[v] = 1;
      }
    }

    auto cap_2d = [&](const TangentMetric2D& m, const BLWallSpec& sp) -> TangentMetric2D {
      const double tr = 0.5 * (m.m00 + m.m11);
      const double df = 0.5 * (m.m00 - m.m11);
      const double rad = std::hypot(df, m.m01);
      const double lmin = 1.0 / (sp.hmax * sp.hmax);
      const double lmax = 1.0 / (sp.hmin * sp.hmin);
      const double l1 = std::clamp(tr + rad, lmin, lmax);
      const double l2 = std::max({std::clamp(tr - rad, lmin, lmax), l1 / (kMaxOuterAR * kMaxOuterAR), lmin});
      if (rad <= 1e-30) return {l1, 0.0, l2};
      const double ang = 0.5 * std::atan2(m.m01, df);
      const double c = std::cos(ang), s = std::sin(ang);
      return {l1 * c * c + l2 * s * s, (l1 - l2) * c * s, l1 * s * s + l2 * c * c};
    };

    auto combine_wall_2d = [&](size_t v, double aw) -> TangentMetric2D {
      TangentMetric2D m{wall_m2d[v].m00 * aw, wall_m2d[v].m01 * aw, wall_m2d[v].m11 * aw};
      if (has_geom_m2d[v]) m = Intersect2D(m, geom_m2d[v]);
      return cap_2d(m, specs[frame_base.vertex_spec[v]]);
    };

    // 4. Strip wall-normal shear eigenvalue on near-wall interior base vertices (0 < d <= 2*max_T) + AR cap!
    //    Also record blend_t in [0, 1] (0 on wall, 1 beyond 2*max_T) for smooth wall/outer alpha decoupling.
    const double near_r = 2.0 * max_T;
    std::vector<double> blend_t(nb, 1.0);
    for (size_t i = 0; i < nb; ++i) {
      if (is_wall_base[i]) {
        blend_t[i] = 0.0;
        continue;
      }
      double best_d2 = near_r * near_r;
      uint32_t best_wv = UINT32_MAX;
      wall_grid.QueryBox(base_pts[i], near_r, [&](uint32_t ti) {
        const auto& t = wall_base.triangles[ti];
        int corner = 0;
        const double d2 = PointTriangleDistSq(base_pts[i], wall_base.coords[t[0]], wall_base.coords[t[1]],
                                              wall_base.coords[t[2]], corner);
        if (d2 <= best_d2) {
          best_d2 = d2;
          best_wv = t[corner];
        }
      });
      if (best_wv != UINT32_MAX) {
        const auto& sp = specs[frame_base.vertex_spec[best_wv]];
        glob_sens[i] = StripNormalEigenvalue(glob_sens[i], frame_base.normal[best_wv], sp.hmin, sp.hmax);
        blend_t[i] = (near_r > 1e-12) ? std::clamp(std::sqrt(best_d2) / near_r, 0.0, 1.0) : 1.0;
      }
      glob_sens[i] = CapTensorAR(glob_sens[i], kMaxOuterAR, hmin_g, hmax_g);
    }

  // 5. Decoupled complexity scaling for wall/BL (alpha_wall) vs outer volume (alpha_outer), keeping m_geom
  //    unscaled during the alpha_wall solve so curved LE/TE geometry cannot erase the flow sensor on flat shocks.
  double alpha_wall = 1.0, alpha_outer = 1.0;
  auto eval_bl_clamped = [&](double aw, bool include_geom = true) {
    if (wall_base.Empty()) return 0.0;
    std::vector<double> rho2d_v(nv_w);
    for (size_t v = 0; v < nv_w; ++v) {
      if (include_geom) {
        rho2d_v[v] = combine_wall_2d(v, aw).Density();
      } else {
        TangentMetric2D m{wall_m2d[v].m00 * aw, wall_m2d[v].m01 * aw, wall_m2d[v].m11 * aw};
        rho2d_v[v] = cap_2d(m, specs[frame_base.vertex_spec[v]]).Density();
      }
    }
    const double inv_sqrt3_x2 = 2.0 / std::sqrt(3.0);
    double c_bl = 0.0;
    for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
      const auto& t = wall_base.triangles[ti];
      const double area = 0.5 * Norm(Cross(Sub(wall_base.coords[t[1]], wall_base.coords[t[0]]),
                                           Sub(wall_base.coords[t[2]], wall_base.coords[t[0]])));
      const double rho2d = (rho2d_v[t[0]] + rho2d_v[t[1]] + rho2d_v[t[2]]) / 3.0;
      const double rows = (frame_base.rows[t[0]] + frame_base.rows[t[1]] + frame_base.rows[t[2]]) / 3.0;
      c_bl += inv_sqrt3_x2 * area * rho2d * (1.0 + 1.25 * rows);
    }
    return c_bl;
  };

  struct LocalTet {
    double vol;
    uint32_t idx[4];
  };
  std::vector<LocalTet> loc_tets;
  loc_tets.reserve(base_working.size());
  for (const auto& [cid, row] : base_working) {
    const auto& v = row.cell.v;
    const double vol = std::abs(Dot(Sub(v[3].p, v[0].p), Cross(Sub(v[1].p, v[0].p), Sub(v[2].p, v[0].p)))) / 6.0;
    loc_tets.push_back({vol, {base_id_to_idx.at(v[0].id), base_id_to_idx.at(v[1].id),
                              base_id_to_idx.at(v[2].id), base_id_to_idx.at(v[3].id)}});
  }

  auto lift_wall_2d = [&](double aw) {
    std::vector<TangentMetric2D> final_m2d(nv_w);
    for (size_t v = 0; v < nv_w; ++v) final_m2d[v] = combine_wall_2d(v, aw);
    const char* mg_env = std::getenv("SU2_NATIVE_BL_METRIC_GRAD");
    if (mg_env && mg_env[0] == '1') {
      GradateSurfaceMetricsMetricLength(wall_base, frame_base, specs, final_m2d);
    } else {
      GradateSurfaceMetrics(wall_base, frame_base, specs, final_m2d);
    }
    for (size_t wv = 0; wv < nv_w; ++wv) {
      const uint32_t bi = base_id_to_idx.at(wall_base.vertex_ids[wv]);
      const auto& sp = specs[frame_base.vertex_spec[wv]];
      const auto sz = final_m2d[wv].Sizes();
      const double h_n = std::clamp(sz[1], sp.hmin, sp.hmax);
      const Tensor lifted = final_m2d[wv].Lift3D(frame_base.tangent1[wv], frame_base.tangent2[wv],
                                                 frame_base.normal[wv], h_n);
      glob_sens[bi] = CapTensorAR(lifted, kMaxOuterAR, sp.hmin, sp.hmax);
    }
  };

  auto eval_outer_clamped = [&](double aw, double ao) {
    const double log_aw = std::log(aw);
    const double log_ao = std::log(ao);
    std::vector<double> rho(nb);
    for (size_t i = 0; i < nb; ++i) {
      if (is_wall_base[i]) {
        rho[i] = TensorDetSqrt(glob_sens[i]);
      } else {
        const double ai = std::exp((1.0 - blend_t[i]) * log_aw + blend_t[i] * log_ao);
        rho[i] = TensorDetSqrt(ScaleAndClampTensor(glob_sens[i], ai, hmin_g, hmax_g));
      }
    }
    double loc_c = 0.0;
    for (const auto& t : loc_tets) {
      loc_c += t.vol * 0.25 * (rho[t.idx[0]] + rho[t.idx[1]] + rho[t.idx[2]] + rho[t.idx[3]]);
    }
    return (world.size > 1) ? CPassiveComm::Allreduce(loc_c, CPassiveComm::Op::SUM, world.comm) : loc_c;
  };

  // BL-15b: Coherent single-alpha post-gradation global complexity normalizer:
  //   C_BL_post(alpha) + 1.4 * C_outer_post(alpha) = target_points
  // Both BL and outer volume use the EXACT SAME post-gradated surface metric M_S(alpha) = Gradate(Cap(M_geom \cap alpha M_flow))
  // with (1 + rows), eliminating the empirical 0.70 factor, 1.25 multiplier, 0.85 threshold, and pre/post mismatch.
  struct PostEval {
    double c_surf = 0.0;
    double c_bl = 0.0;
    double c_outer_10 = 0.0;
    double c_outer_14 = 0.0;
  };
  const double inv_s3_2_b15 = 2.0 / std::sqrt(3.0);
  std::vector<double> wall_tri_area(wall_base.triangles.size(), 0.0);
  std::vector<double> wall_tri_rows(wall_base.triangles.size(), 0.0);
  for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
    const auto& t = wall_base.triangles[ti];
    wall_tri_area[ti] = 0.5 * Norm(Cross(Sub(wall_base.coords[t[1]], wall_base.coords[t[0]]),
                                         Sub(wall_base.coords[t[2]], wall_base.coords[t[0]])));
    wall_tri_rows[ti] = (frame_base.rows[t[0]] + frame_base.rows[t[1]] + frame_base.rows[t[2]]) / 3.0;
  }
  std::vector<uint32_t> wall_to_base_idx(nv_w, 0);
  for (size_t wv = 0; wv < nv_w; ++wv) wall_to_base_idx[wv] = base_id_to_idx.at(wall_base.vertex_ids[wv]);

  auto eval_total_post = [&](double a) -> PostEval {
    PostEval out;
    std::vector<TangentMetric2D> m_post(nv_w);
    if (!wall_base.Empty()) {
      for (size_t v = 0; v < nv_w; ++v) m_post[v] = combine_wall_2d(v, a);
      GradateSurfaceMetrics(wall_base, frame_base, specs, m_post);
      for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
        const auto& t = wall_base.triangles[ti];
        const double r = (m_post[t[0]].Density() + m_post[t[1]].Density() + m_post[t[2]].Density()) / 3.0;
        const double dv = inv_s3_2_b15 * wall_tri_area[ti] * r;
        out.c_surf += dv;
        out.c_bl += dv * (1.0 + wall_tri_rows[ti]);
      }
    }
    std::vector<double> rho(nb);
    for (size_t i = 0; i < nb; ++i) {
      if (!is_wall_base[i]) {
        rho[i] = TensorDetSqrt(ScaleAndClampTensor(glob_sens[i], a, hmin_g, hmax_g));
      }
    }
    for (size_t wv = 0; wv < nv_w; ++wv) {
      const auto& sp = specs[frame_base.vertex_spec[wv]];
      const auto sz = m_post[wv].Sizes();
      const double h_n = std::clamp(sz[1], sp.hmin, sp.hmax);
      rho[wall_to_base_idx[wv]] = m_post[wv].Density() / std::max(h_n, 1e-30);
    }
    double loc_c = 0.0;
    for (const auto& t : loc_tets) {
      loc_c += t.vol * 0.25 * (rho[t.idx[0]] + rho[t.idx[1]] + rho[t.idx[2]] + rho[t.idx[3]]);
    }
    out.c_outer_10 = (world.size > 1) ? CPassiveComm::Allreduce(loc_c, CPassiveComm::Op::SUM, world.comm) : loc_c;
    out.c_outer_14 = 1.4 * out.c_outer_10;
    return out;
  };

  double predicted_outer = 0.0;
  double predicted_bl = 0.0;
  if (target_points > 0.0) {
    const double t_b0 = world.seconds();
    const PostEval c_min = eval_total_post(0.0);
    const double c_min_tot = c_min.c_bl + c_min.c_outer_14;
    double alpha = 1e-6;
    int bisect_iters = 0;
    bool floor_exceeded = (target_points <= c_min_tot);
    if (floor_exceeded) {
      if (world.rank == 0) {
        std::cout << "BL15B_FLOOR_EXCEEDED target=" << target_points << " c_min_tot=" << c_min_tot
                  << " c_min_bl=" << c_min.c_bl << " c_min_outer14=" << c_min.c_outer_14 << std::endl;
      }
      alpha = 1e-6;
    } else {
      double lo = 1e-6, hi = 1e6;
      for (int it = 0; it < 28; ++it) {
        ++bisect_iters;
        const double mid = std::sqrt(lo * hi);
        const PostEval ev = eval_total_post(mid);
        const double tot = ev.c_bl + ev.c_outer_14;
        if (std::abs(tot - target_points) <= 1e-3 * target_points) {
          lo = hi = mid;
          break;
        }
        if (tot < target_points) lo = mid;
        else hi = mid;
      }
      alpha = std::sqrt(lo * hi);
    }
    if (const char* ao = std::getenv("SU2_NATIVE_BL_ALPHA_OVERRIDE")) {
      const double v = std::atof(ao);
      if (v > 0.0) alpha = v;
    }
    alpha_wall = alpha;
    alpha_outer = alpha;

    const PostEval ev_final = eval_total_post(alpha);
    const double t_bisect = world.seconds() - t_b0;
    const double outer_10_bisection = ev_final.c_outer_10;
    const double outer_14_bisection = ev_final.c_outer_14;
    const double geom_bl_floor = c_min.c_bl;
    const bool include_geom_in_solve = true;
    if (world.rank == 0) {
      std::cout << "BL15B_SOLVE target=" << target_points << " c_min=" << c_min_tot
                << " floor_exceeded=" << int(floor_exceeded) << " alpha=" << alpha
                << " c_surf_post=" << ev_final.c_surf << " c_bl_post=" << ev_final.c_bl
                << " c_outer_10=" << ev_final.c_outer_10 << " c_outer_14=" << ev_final.c_outer_14
                << " pred_tot=" << (ev_final.c_bl + ev_final.c_outer_14)
                << " iters=" << bisect_iters << " t_bisect=" << t_bisect << std::endl;
    }
    if (std::getenv("SU2_NATIVE_BL15C_DIAG") && !wall_base.Empty()) {
      // C2: compare constant-h0 vs varh0 local layer prediction on the exact same post-gradated M_S(alpha).
      std::vector<TangentMetric2D> m_post(nv_w);
      for (size_t v = 0; v < nv_w; ++v) m_post[v] = combine_wall_2d(v, alpha);
      GradateSurfaceMetrics(wall_base, frame_base, specs, m_post);
      if (world.rank == 0 && h0_samples && !h0_samples->empty()) {
        const auto nominal = BuildBLWallFrame(wall_base, specs);
        double cb_c = 0.0, area_tot = 0.0, rw_c_sum = 0.0, rw_v_sum = 0.0;
        for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
          const auto& t = wall_base.triangles[ti];
          const double r = (m_post[t[0]].Density() + m_post[t[1]].Density() + m_post[t[2]].Density()) / 3.0;
          const double rwc = (nominal.rows[t[0]] + nominal.rows[t[1]] + nominal.rows[t[2]]) / 3.0;
          const double rwv = wall_tri_rows[ti];
          const double dv = inv_s3_2_b15 * wall_tri_area[ti] * r;
          cb_c += dv * (1.0 + rwc);
          area_tot += wall_tri_area[ti];
          rw_c_sum += wall_tri_area[ti] * rwc;
          rw_v_sum += wall_tri_area[ti] * rwv;
        }
        std::cout << "BL15C_C2 target=" << target_points << " alpha=" << alpha
                  << " c_bl_const=" << cb_c << " c_bl_varh0=" << ev_final.c_bl
                  << " avg_rows_const=" << (rw_c_sum / std::max(area_tot, 1e-30))
                  << " avg_rows_varh0=" << (rw_v_sum / std::max(area_tot, 1e-30)) << std::endl;
      }
      // C3 (predicted): integrate 1.4 * sqrt(det M_V(alpha)) over 7 disjoint outer-volume spatial regions.
      auto classify_vol = [](double x, double y, double z) -> int {
        const double r = std::sqrt(x * x + y * y + z * z);
        if (r > 3.0) return 0;            // Farfield
        if (y < 0.002) return 1;          // Symmetry band
        const double yb = y / 1.1963;
        const double c = 0.8059 + (0.4510 - 0.8059) * std::clamp(yb, 0.0, 1.0);
        const double x_le = y * 0.5773502691896257;
        const double xc = (x - x_le) / std::max(c, 1e-12);
        const bool in_wing_xy = (yb <= 1.04 && xc >= -0.05 && xc <= 1.05);
        if (in_wing_xy && std::abs(z) <= 0.06) return 2;                       // BL_Transition / immediate wing box
        if (yb <= 1.05 && z > 0.06 && z <= 0.45 && xc >= 0.05 && xc <= 0.80) return 4;  // VolShock
        if (yb <= 1.15 && xc > 1.05 && x < 2.5 && std::abs(z) <= 0.20) return 5;        // Wake
        if (r <= 1.8 && yb <= 1.3 && std::abs(z) <= 0.5) return 3;             // NearField
        return 6;                                                               // RestVolume
      };
      std::vector<double> rho(nb);
      for (size_t i = 0; i < nb; ++i)
        if (!is_wall_base[i]) rho[i] = TensorDetSqrt(ScaleAndClampTensor(glob_sens[i], alpha, hmin_g, hmax_g));
      for (size_t wv = 0; wv < nv_w; ++wv) {
        const auto& sp = specs[frame_base.vertex_spec[wv]];
        const double h_n = std::clamp(m_post[wv].Sizes()[1], sp.hmin, sp.hmax);
        rho[wall_to_base_idx[wv]] = m_post[wv].Density() / std::max(h_n, 1e-30);
      }
      std::array<double, 7> loc_reg{};
      for (const auto& t : loc_tets) {
        double xc = 0, yc = 0, zc = 0;
        for (int k = 0; k < 4; ++k) {
          xc += base_pts[t.idx[k]].x; yc += base_pts[t.idx[k]].y; zc += base_pts[t.idx[k]].z;
        }
        const int rg = classify_vol(0.25 * xc, 0.25 * yc, 0.25 * zc);
        loc_reg[rg] += 1.4 * t.vol * 0.25 * (rho[t.idx[0]] + rho[t.idx[1]] + rho[t.idx[2]] + rho[t.idx[3]]);
      }
      std::array<double, 7> glob_reg{};
      for (int rg = 0; rg < 7; ++rg)
        glob_reg[rg] = (world.size > 1) ? CPassiveComm::Allreduce(loc_reg[rg], CPassiveComm::Op::SUM, world.comm) : loc_reg[rg];
      if (world.rank == 0) {
        std::cout << "BL15C_C3_PRED target=" << target_points << " Farfield=" << glob_reg[0]
                  << " Symmetry=" << glob_reg[1] << " BLTrans=" << glob_reg[2] << " NearField=" << glob_reg[3]
                  << " VolShock=" << glob_reg[4] << " Wake=" << glob_reg[5] << " RestVol=" << glob_reg[6] << std::endl;
      }
    }

    const char* bl14b_dump = std::getenv("SU2_NATIVE_BL14B_DUMP");
    if ((bl13b || (bl14b_dump && bl14b_dump[0] != '\0')) && world.rank == 0 && !wall_base.Empty()) {
      const double inv_s3_2 = 2.0 / std::sqrt(3.0);
      double tot_a = 0.0;
      std::vector<double> va(nv_w, 0.0);
      for (const auto& t : wall_base.triangles) {
        const double area = 0.5 * Norm(Cross(Sub(wall_base.coords[t[1]], wall_base.coords[t[0]]),
                                             Sub(wall_base.coords[t[2]], wall_base.coords[t[0]])));
        tot_a += area;
        for (int k = 0; k < 3; ++k) va[t[k]] += area / 3.0;
      }
      auto wp_pair = [&](std::vector<std::pair<double,double>>& arr, double q) {
        std::sort(arr.begin(), arr.end());
        double acc = 0.0, tgt = q * tot_a;
        for (const auto& [val, w] : arr) { acc += w; if (acc >= tgt) return val; }
        return arr.back().first;
      };
      std::vector<TangentMetric2D> m_geom_pre(nv_w), m_geom_eucl(nv_w), m_geom_mlen(nv_w);
      std::vector<TangentMetric2D> m_geom_rodr(nv_w), m_geom_algn(nv_w);
      std::vector<TangentMetric2D> m_flow_pre(nv_w), m_comp_pre(nv_w), m_comp_eucl(nv_w), m_comp_mlen(nv_w);
      for (size_t v = 0; v < nv_w; ++v) {
        const auto& sp = specs[frame_base.vertex_spec[v]];
        m_geom_pre[v] = has_geom_m2d[v] ? cap_2d(geom_m2d[v], sp) : cap_2d({0.0, 0.0, 0.0}, sp);
        m_flow_pre[v] = cap_2d({wall_m2d[v].m00 * alpha, wall_m2d[v].m01 * alpha, wall_m2d[v].m11 * alpha}, sp);
        m_comp_pre[v] = combine_wall_2d(v, alpha);
      }
      m_geom_eucl = m_geom_pre;
      GradateSurfaceMetrics(wall_base, frame_base, specs, m_geom_eucl);
      m_geom_mlen = m_geom_pre;
      GradateSurfaceMetricsMetricLength(wall_base, frame_base, specs, m_geom_mlen);
      // C3 diagnostic controls: (a) Rodrigues rotation transport between tangent planes, (b) artificially aligned eigen-frames.
      {
        std::vector<std::vector<std::pair<uint32_t, double>>> adj_l(nv_w);
        for (const auto& t : wall_base.triangles)
          for (int k = 0; k < 3; ++k) {
            const uint32_t u = t[k], v = t[(k + 1) % 3];
            const double L = Norm(Sub(wall_base.coords[v], wall_base.coords[u]));
            adj_l[u].push_back({v, L});
            adj_l[v].push_back({u, L});
          }
        auto rot_rodrigues = [](Vec3 d, Vec3 nu, Vec3 nv_vec) -> Vec3 {
          const double cd = std::clamp(Dot(nu, nv_vec), -1.0, 1.0);
          if (cd > 1.0 - 1e-12) return d;
          const Vec3 ax = Cross(nu, nv_vec);
          const double s = Norm(ax);
          if (s < 1e-12) return d;
          const Vec3 k = Scale(ax, 1.0 / s);
          return Add(Add(Scale(d, cd), Scale(Cross(k, d), s)), Scale(k, Dot(k, d) * (1.0 - cd)));
        };
        m_geom_rodr = m_geom_pre;
        for (int iter = 0; iter < 16; ++iter) {
          bool ch = false;
          for (uint32_t u = 0; u < nv_w; ++u) {
            const auto& sp = specs[frame_base.vertex_spec[u]];
            const double beta = std::log(std::max(1.01, sp.hgrad));
            const double lmin = 1.0 / (sp.hmax * sp.hmax), lmax = 1.0 / (sp.hmin * sp.hmin);
            const auto& mu = m_geom_rodr[u];
            const double tr = 0.5 * (mu.m00 + mu.m11), df = 0.5 * (mu.m00 - mu.m11), rad = std::hypot(df, mu.m01);
            const double l1 = std::clamp(tr + rad, lmin, lmax), l2 = std::clamp(tr - rad, lmin, lmax);
            const double ang = (rad > 1e-30) ? 0.5 * std::atan2(mu.m01, df) : 0.0;
            const double c = std::cos(ang), s = std::sin(ang);
            const Vec3 d1 = Add(Scale(frame_base.tangent1[u], c), Scale(frame_base.tangent2[u], s));
            const Vec3 d2 = Add(Scale(frame_base.tangent1[u], -s), Scale(frame_base.tangent2[u], c));
            for (const auto& [v, L] : adj_l[u]) {
              const double h1 = std::min(sp.hmax, 1.0 / std::sqrt(l1) + beta * L);
              const double h2 = std::min(sp.hmax, 1.0 / std::sqrt(l2) + beta * L);
              const double l1g = 1.0 / (h1 * h1), l2g = 1.0 / (h2 * h2);
              const Vec3 r1 = rot_rodrigues(d1, frame_base.normal[u], frame_base.normal[v]);
              const Vec3 r2 = rot_rodrigues(d2, frame_base.normal[u], frame_base.normal[v]);
              const double p11 = Dot(r1, frame_base.tangent1[v]), p12 = Dot(r1, frame_base.tangent2[v]);
              const double p21 = Dot(r2, frame_base.tangent1[v]), p22 = Dot(r2, frame_base.tangent2[v]);
              const TangentMetric2D prop{std::clamp(l1g * p11 * p11 + l2g * p21 * p21, lmin, lmax),
                                         l1g * p11 * p12 + l2g * p21 * p22,
                                         std::clamp(l1g * p12 * p12 + l2g * p22 * p22, lmin, lmax)};
              const auto nxt = Intersect2D(m_geom_rodr[v], prop);
              if (nxt.Density() > m_geom_rodr[v].Density() * (1.0 + 1e-4)) { m_geom_rodr[v] = nxt; ch = true; }
            }
          }
          if (!ch) break;
        }
        m_geom_algn = m_geom_pre;
        for (int iter = 0; iter < 16; ++iter) {
          bool ch = false;
          for (uint32_t u = 0; u < nv_w; ++u) {
            const auto& sp = specs[frame_base.vertex_spec[u]];
            const double beta = std::log(std::max(1.01, sp.hgrad));
            const double lmin = 1.0 / (sp.hmax * sp.hmax), lmax = 1.0 / (sp.hmin * sp.hmin);
            const auto sz_u = m_geom_algn[u].Sizes();
            for (const auto& [v, L] : adj_l[u]) {
              const double h1p = std::min(sp.hmax, sz_u[0] + beta * L);
              const double h2p = std::min(sp.hmax, sz_u[1] + beta * L);
              const auto& mv = m_geom_algn[v];
              const double tr = 0.5 * (mv.m00 + mv.m11), df = 0.5 * (mv.m00 - mv.m11), rad = std::hypot(df, mv.m01);
              const double l1v = std::clamp(tr + rad, lmin, lmax), l2v = std::clamp(tr - rad, lmin, lmax);
              const double l1n = std::max(l1v, 1.0 / (h1p * h1p));
              const double l2n = std::max(l2v, 1.0 / (h2p * h2p));
              if (std::sqrt(l1n * l2n) > std::sqrt(l1v * l2v) * (1.0 + 1e-4)) {
                const double ang = (rad > 1e-30) ? 0.5 * std::atan2(mv.m01, df) : 0.0;
                const double c = std::cos(ang), s = std::sin(ang);
                m_geom_algn[v] = {l1n * c * c + l2n * s * s, (l1n - l2n) * c * s, l1n * s * s + l2n * c * c};
                ch = true;
              }
            }
          }
          if (!ch) break;
        }
      }
      m_comp_eucl = m_comp_pre;
      GradateSurfaceMetrics(wall_base, frame_base, specs, m_comp_eucl);
      m_comp_mlen = m_comp_pre;
      GradateSurfaceMetricsMetricLength(wall_base, frame_base, specs, m_comp_mlen);
      auto rep_grad = [&](const char* tag, const std::vector<TangentMetric2D>& mets) {
        double cs = 0, cb125 = 0, cb100 = 0;
        std::vector<std::pair<double,double>> ars;
        for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
          const auto& t = wall_base.triangles[ti];
          const double area = 0.5 * Norm(Cross(Sub(wall_base.coords[t[1]], wall_base.coords[t[0]]),
                                               Sub(wall_base.coords[t[2]], wall_base.coords[t[0]])));
          const double r = (mets[t[0]].Density() + mets[t[1]].Density() + mets[t[2]].Density()) / 3.0;
          const double rw = (frame_base.rows[t[0]] + frame_base.rows[t[1]] + frame_base.rows[t[2]]) / 3.0;
          cs += inv_s3_2 * area * r; cb125 += inv_s3_2 * area * r * (1.0 + 1.25 * rw); cb100 += inv_s3_2 * area * r * (1.0 + rw);
        }
        for (size_t v = 0; v < nv_w; ++v) {
          const auto sz = mets[v].Sizes();
          ars.push_back({sz[1] / std::max(sz[0], 1e-30), va[v]});
        }
        std::cout << "BL14A_GRAD tag=" << tag << " surf_v=" << cs << " bl_125=" << cb125 << " bl_100=" << cb100
                  << " ar_a_p10/p50/p90=" << wp_pair(ars, 0.1) << "/" << wp_pair(ars, 0.5) << "/" << wp_pair(ars, 0.9) << std::endl;
      };
      rep_grad("geom_pregrad", m_geom_pre);
      rep_grad("geom_eucl_grad", m_geom_eucl);
      rep_grad("geom_rodrigues_grad", m_geom_rodr);
      rep_grad("geom_aligned_grad", m_geom_algn);
      rep_grad("geom_mlen_grad", m_geom_mlen);
      rep_grad("flow_pregrad", m_flow_pre);
      rep_grad("composed_pregrad", m_comp_pre);
      rep_grad("composed_eucl_grad", m_comp_eucl);
      rep_grad("composed_mlen_grad", m_comp_mlen);
      std::cout << "BL14A_BISECT p1_hits=" << res.column_hits << "/" << nv_w
                << " target=" << target_points << " alpha=" << alpha
                << " bl_pre=" << eval_bl_clamped(alpha, include_geom_in_solve)
                << " outer_14_true=" << outer_14_bisection
                << " outer_share_pct=" << (100.0 * outer_14_bisection / std::max(target_points, 1.0))
                << " ratio_bl_outer=" << (eval_bl_clamped(alpha, include_geom_in_solve) / std::max(outer_14_bisection, 1e-9))
                << std::endl;
      if (bl14b_dump && bl14b_dump[0] != '\0') {
        std::ofstream ofs(bl14b_dump);
        ofs << "xc,yc,zc,area,rows,rho_geom,rho_geom_eucl,rho_geom_rodr,rho_geom_algn,rho_geom_mlen,rho_flow,rho_pre,rho_eucl,rho_mlen,ar_geom,ar_geom_eucl,ar_geom_rodr,ar_geom_algn,ar_geom_mlen,ar_flow,ar_eucl,ar_mlen\n";
        auto tri_rho = [&](const std::vector<TangentMetric2D>& m, const std::array<uint32_t, 3>& t) {
          return (m[t[0]].Density() + m[t[1]].Density() + m[t[2]].Density()) / 3.0;
        };
        auto tri_ar = [&](const std::vector<TangentMetric2D>& m, const std::array<uint32_t, 3>& t) {
          double s = 0.0;
          for (int k = 0; k < 3; ++k) {
            const auto sz = m[t[k]].Sizes();
            s += sz[1] / std::max(sz[0], 1e-30);
          }
          return s / 3.0;
        };
        for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
          const auto& t = wall_base.triangles[ti];
          const auto& p0 = wall_base.coords[t[0]];
          const auto& p1 = wall_base.coords[t[1]];
          const auto& p2 = wall_base.coords[t[2]];
          const double xc = (p0.x + p1.x + p2.x) / 3.0;
          const double yc = (p0.y + p1.y + p2.y) / 3.0;
          const double zc = (p0.z + p1.z + p2.z) / 3.0;
          const double area = 0.5 * Norm(Cross(Sub(p1, p0), Sub(p2, p0)));
          const double rw = (frame_base.rows[t[0]] + frame_base.rows[t[1]] + frame_base.rows[t[2]]) / 3.0;
          ofs << xc << "," << yc << "," << zc << "," << area << "," << rw << ","
              << tri_rho(m_geom_pre, t) << "," << tri_rho(m_geom_eucl, t) << ","
              << tri_rho(m_geom_rodr, t) << "," << tri_rho(m_geom_algn, t) << "," << tri_rho(m_geom_mlen, t) << ","
              << tri_rho(m_flow_pre, t) << "," << tri_rho(m_comp_pre, t) << ","
              << tri_rho(m_comp_eucl, t) << "," << tri_rho(m_comp_mlen, t) << ","
              << tri_ar(m_geom_pre, t) << "," << tri_ar(m_geom_eucl, t) << ","
              << tri_ar(m_geom_rodr, t) << "," << tri_ar(m_geom_algn, t) << "," << tri_ar(m_geom_mlen, t) << ","
              << tri_ar(m_flow_pre, t) << "," << tri_ar(m_comp_eucl, t) << "," << tri_ar(m_comp_mlen, t) << "\n";
        }
      }
    }

    if (!wall_base.Empty()) lift_wall_2d(alpha);
    for (size_t i = 0; i < nb; ++i) {
      if (is_wall_base[i]) continue;
      glob_sens[i] = ScaleAndClampTensor(glob_sens[i], alpha, hmin_g, hmax_g);
    }
    predicted_bl = ev_final.c_bl;
    predicted_outer = outer_14_bisection;
    if (world.rank == 0 && std::getenv("SU2_NATIVE_BL13_DIAG") && !wall_base.Empty()) {
      auto diag_2d = [&](const char* tag, const std::vector<TangentMetric2D>& mets) {
        const double inv_s3_2 = 2.0 / std::sqrt(3.0);
        double c_surf = 0.0, c_bl125 = 0.0, c_bl100 = 0.0, tot_a = 0.0;
        std::vector<std::pair<double, double>> ar_a;
        ar_a.reserve(nv_w);
        std::vector<double> va(nv_w, 0.0);
        for (size_t ti = 0; ti < wall_base.triangles.size(); ++ti) {
          const auto& t = wall_base.triangles[ti];
          const double area = 0.5 * Norm(Cross(Sub(wall_base.coords[t[1]], wall_base.coords[t[0]]),
                                               Sub(wall_base.coords[t[2]], wall_base.coords[t[0]])));
          tot_a += area;
          for (int k = 0; k < 3; ++k) va[t[k]] += area / 3.0;
          const double r = (mets[t[0]].Density() + mets[t[1]].Density() + mets[t[2]].Density()) / 3.0;
          const double rw = (frame_base.rows[t[0]] + frame_base.rows[t[1]] + frame_base.rows[t[2]]) / 3.0;
          c_surf += inv_s3_2 * area * r;
          c_bl125 += inv_s3_2 * area * r * (1.0 + 1.25 * rw);
          c_bl100 += inv_s3_2 * area * r * (1.0 + rw);
        }
        for (size_t v = 0; v < nv_w; ++v) {
          const auto sz = mets[v].Sizes();
          ar_a.push_back({sz[1] / std::max(sz[0], 1e-30), va[v]});
        }
        std::sort(ar_a.begin(), ar_a.end());
        auto wp = [&](double q) {
          double acc = 0.0, tgt = q * tot_a;
          for (const auto& [val, w] : ar_a) { acc += w; if (acc >= tgt) return val; }
          return ar_a.back().first;
        };
        std::cout << "BL13_DIAG stage=" << tag << " surf_v=" << c_surf << " bl_125=" << c_bl125
                  << " bl_100=" << c_bl100 << " ar_a_p10=" << wp(0.10) << " ar_a_p50=" << wp(0.50)
                  << " ar_a_p90=" << wp(0.90) << std::endl;
      };
      std::vector<TangentMetric2D> m_geom_only(nv_w), m_flow_only(nv_w), m_comp_pre(nv_w), m_comp_post(nv_w);
      for (size_t v = 0; v < nv_w; ++v) {
        const auto& sp = specs[frame_base.vertex_spec[v]];
        m_geom_only[v] = has_geom_m2d[v] ? cap_2d(geom_m2d[v], sp) : cap_2d({0.0, 0.0, 0.0}, sp);
        m_flow_only[v] = cap_2d({wall_m2d[v].m00 * alpha, wall_m2d[v].m01 * alpha, wall_m2d[v].m11 * alpha}, sp);
        m_comp_pre[v] = combine_wall_2d(v, alpha);
      }
      m_comp_post = m_comp_pre;
      GradateSurfaceMetrics(wall_base, frame_base, specs, m_comp_post);
      std::cout << "BL13_NORM target=" << target_points << " alpha=" << alpha
                << " c_min_geom_bl125=" << geom_bl_floor << " bl_flow_only=" << eval_bl_clamped(alpha, false)
                << " bl_comp_pre=" << predicted_bl << " outer_14=" << predicted_outer
                << " outer_10=" << (predicted_outer / 1.4) << " include_geom=" << int(include_geom_in_solve)
                << std::endl;
      diag_2d("geom_only_pregrad", m_geom_only);
      diag_2d("flow_only_alpha", m_flow_only);
      diag_2d("composed_pregrad", m_comp_pre);
      diag_2d("composed_postgrad", m_comp_post);
    }
  } else {
    if (!wall_base.Empty()) lift_wall_2d(1.0);
    predicted_bl = eval_bl_clamped(1.0);
    predicted_outer = 1.4 * eval_outer_clamped(1.0, 1.0);
  }
  res.sensor_scale_alpha = alpha_wall;
  res.outer_scale_alpha = alpha_outer;
  res.predicted_total_points = predicted_outer + predicted_bl;
  } else {
    for (size_t i = 0; i < nb; ++i) glob_sens[i] = CapTensorAR(glob_sens[i], kMaxOuterAR, hmin_g, hmax_g);
    res.sensor_scale_alpha = 1.0;
    res.outer_scale_alpha = 1.0;
  }

  // 6. Write bit-identical projected tensors onto all base_working cell vertices.
  for (auto& [cid, row] : base_working) {
    row.sensor_present = true;
    for (unsigned k = 0; k < 4; ++k) {
      row.sensor[k] = glob_sens[base_id_to_idx.at(row.cell.v[k].id)];
    }
  }

  res.valid = true;
  return res;
}

BLStripResult StripBLFromVolume(World& world, Owned& working,
                                const SU2Native3D::PlanarReference& reference,
                                const std::unordered_map<int, uint32_t>& marker_to_spec,
                                const std::vector<BLWallSpec>& specs) {
  BLStripResult res;
  if (specs.empty()) {
    res.reason = "StripBLFromVolume received empty BLWallSpec list.";
    return res;
  }
  std::vector<SU2Native3D::FacetBinding> wall_bindings;
  const WallSurfaceMesh wall = ExtractWallSurfaceFromOwned(world, working, reference, marker_to_spec, &wall_bindings);
  if (wall.Empty()) {
    res.reason = "StripBLFromVolume found no wall faces matching BLWallSpec.";
    return res;
  }
  const BLWallFrame frame = BuildBLWallFrame(wall, specs);
  double max_T = 0.0;
  for (const auto& sp : specs) max_T = std::max(max_T, sp.thickness);
  WallSpatialGrid grid;
  grid.Build(wall, std::max(max_T, 1e-4));

  // Compute Euclidean distance to wall for every local vertex once.
  std::unordered_map<Id, double> v_dist;
  std::unordered_map<Id, uint32_t> v_near_tri;
  std::unordered_map<Id, Point> v_foot;
  v_dist.reserve(working.size());
  v_near_tri.reserve(working.size());
  v_foot.reserve(working.size());

  const double search_r = 1.15 * max_T;
  for (const auto& [cid, row] : working) {
    for (unsigned k = 0; k < 4; ++k) {
      const auto& nd = row.cell.v[k];
      if (v_dist.count(nd.id)) continue;
      if (wall.id_to_index.count(nd.id)) {
        v_dist.emplace(nd.id, 0.0);
        v_foot.emplace(nd.id, nd.p);
        v_near_tri.emplace(nd.id, 0u);
        continue;
      }
      double best_d2 = search_r * search_r;
      uint32_t best_ti = UINT32_MAX;
      grid.QueryBox(nd.p, search_r, [&](uint32_t ti) {
        const auto& t = wall.triangles[ti];
        int corner = 0;
        const double d2 = PointTriangleDistSq(nd.p, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]], corner);
        if (d2 < best_d2) {
          best_d2 = d2;
          best_ti = ti;
        }
      });
      if (best_ti != UINT32_MAX) {
        const auto& t = wall.triangles[best_ti];
        v_dist.emplace(nd.id, std::sqrt(best_d2));
        v_near_tri.emplace(nd.id, best_ti);
        v_foot.emplace(nd.id, ClosestPointOnTriangle(nd.p, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]]));
      } else {
        v_dist.emplace(nd.id, 1e30);
      }
    }
  }

  // Distributed connected-component BFS from wall vertices: every cell with all 4 vertices within 1.05 * t_loc
  // (or touching a wall face directly) and connected to the wall is a BL cell.
  std::unordered_set<Id> bl_verts(wall.vertex_ids.begin(), wall.vertex_ids.end());
  std::unordered_set<Id> bl_cells;
  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
  for (int hop = 0; hop < 64; ++hop) {
    std::vector<uint64_t> newly_marked;
    for (const auto& [cid, row] : working) {
      if (bl_cells.count(cid)) continue;
      bool touches_bl = false;
      bool all_inside = true;
      bool touches_wall_face = false;
      for (unsigned f = 0; f < 4; ++f) {
        if (row.physical[f].present && marker_to_spec.count(reference.Get(row.physical[f].facet).marker)) {
          touches_wall_face = true;
          break;
        }
      }
      for (unsigned k = 0; k < 4; ++k) {
        const Id vid = row.cell.v[k].id;
        if (bl_verts.count(vid)) touches_bl = true;
        const double d = v_dist.at(vid);
        if (d > 1.05 * max_T) {
          all_inside = false;
        } else if (d > 0.0) {
          const auto tit = v_near_tri.find(vid);
          if (tit != v_near_tri.end()) {
            const auto& t = wall.triangles[tit->second];
            const double t_lim = std::max({frame.t_loc[t[0]], frame.t_loc[t[1]], frame.t_loc[t[2]]});
            if (d > 1.08 * t_lim) all_inside = false;
          }
        }
      }
      if (touches_wall_face || (touches_bl && all_inside)) {
        bl_cells.insert(cid);
        for (unsigned k = 0; k < 4; ++k) {
          if (bl_verts.insert(row.cell.v[k].id).second) newly_marked.push_back(uint64_t(row.cell.v[k].id));
        }
      }
    }
    uint64_t glob_new = uint64_t(newly_marked.size());
    if (world.size > 1) {
#ifdef HAVE_MPI
      glob_new = CPassiveComm::Allreduce(glob_new, CPassiveComm::Op::SUM, world.comm);
      if (glob_new > 0) {
        int loc_cnt = int(newly_marked.size());
        std::vector<int> counts(world.size, 0), displs(world.size, 0);
        MPI_Allgather(&loc_cnt, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
        int tot = 0;
        for (int r = 0; r < world.size; ++r) { displs[r] = tot; tot += counts[r]; }
        std::vector<uint64_t> all_new(static_cast<size_t>(tot));
        MPI_Allgatherv(newly_marked.data(), loc_cnt, MPI_UINT64_T, all_new.data(), counts.data(), displs.data(),
                       MPI_UINT64_T, world.comm);
        for (uint64_t id : all_new) bl_verts.insert(Id(id));
      }
#endif
    }
    if (glob_new == 0) break;
  }

  res.removed_bl_cells = size_t(world.size > 1
      ? CPassiveComm::Allreduce(uint64_t(bl_cells.size()), CPassiveComm::Op::SUM, world.comm)
      : uint64_t(bl_cells.size()));
  if (res.removed_bl_cells == 0) {
    res.reason = "StripBLFromVolume identified zero BL cells.";
    return res;
  }

  // Collect global interface faces (faces belonging to bl_cells) so outer_cells can restore wall physical bindings
  // and identify outer_skin vertices across MPI rank boundaries cleanly!
  struct PackedFace {
    uint64_t v[3];
  };
  std::vector<PackedFace> loc_bl_faces;
  loc_bl_faces.reserve(bl_cells.size() * 2);
  for (Id cid : bl_cells) {
    const auto& row = working.at(cid);
    for (unsigned f = 0; f < 4; ++f) {
      const FaceKey fk = MakeFaceKey(row.cell.v[fidx[f][0]].id, row.cell.v[fidx[f][1]].id, row.cell.v[fidx[f][2]].id);
      loc_bl_faces.push_back({{uint64_t(fk.v[0]), uint64_t(fk.v[1]), uint64_t(fk.v[2])}});
    }
  }
  // Keep only boundary faces of bl_cells (occurring once locally; rank-border faces occur once per side, handled below).
  std::unordered_map<FaceKey, uint32_t, FaceKeyHash> bl_face_cnt;
  bl_face_cnt.reserve(loc_bl_faces.size());
  for (const auto& pf : loc_bl_faces) ++bl_face_cnt[FaceKey{{Id(pf.v[0]), Id(pf.v[1]), Id(pf.v[2])}}];
  loc_bl_faces.clear();
  for (const auto& [fk, c] : bl_face_cnt) {
    if (c == 1) loc_bl_faces.push_back({{uint64_t(fk.v[0]), uint64_t(fk.v[1]), uint64_t(fk.v[2])}});
  }
  std::vector<PackedFace> all_bl_faces = loc_bl_faces;
  if (world.size > 1) {
#ifdef HAVE_MPI
    int loc_bytes = int(loc_bl_faces.size() * sizeof(PackedFace));
    std::vector<int> counts(world.size, 0), displs(world.size, 0);
    MPI_Allgather(&loc_bytes, 1, MPI_INT, counts.data(), 1, MPI_INT, world.comm);
    int tot_bytes = 0;
    for (int r = 0; r < world.size; ++r) { displs[r] = tot_bytes; tot_bytes += counts[r]; }
    all_bl_faces.resize(size_t(tot_bytes) / sizeof(PackedFace));
    MPI_Allgatherv(loc_bl_faces.data(), loc_bytes, MPI_BYTE, all_bl_faces.data(), counts.data(), displs.data(),
                   MPI_BYTE, world.comm);
#endif
  }
  std::unordered_set<FaceKey, FaceKeyHash> bl_skin_faces;
  bl_skin_faces.reserve(all_bl_faces.size() * 2);
  for (const auto& pf : all_bl_faces) bl_skin_faces.insert(FaceKey{{Id(pf.v[0]), Id(pf.v[1]), Id(pf.v[2])}});

  // Build candidate stripped outer mesh: copy non-BL cells, snap exposed outer_skin vertices back to wall footprint,
  // and re-attach wall physical bindings on every interface face.
  Owned staged;
  std::unordered_set<Id> snapped_ids;
  size_t local_bad = 0;
  for (const auto& [cid, row] : working) {
    if (bl_cells.count(cid)) continue;
    SU2Native3D::OwnedCell oc = row;
    for (unsigned k = 0; k < 4; ++k) {
      const Id vid = oc.cell.v[k].id;
      if (bl_verts.count(vid) && !wall.id_to_index.count(vid)) {
        const auto fit = v_foot.find(vid);
        if (fit != v_foot.end()) {
          oc.cell.v[k].p = CanonicalBLPoint(fit->second);
          snapped_ids.insert(vid);
        }
      }
    }
    for (unsigned f = 0; f < 4; ++f) {
      if (oc.physical[f].present) continue;
      const FaceKey fk = MakeFaceKey(oc.cell.v[fidx[f][0]].id, oc.cell.v[fidx[f][1]].id, oc.cell.v[fidx[f][2]].id);
      if (bl_skin_faces.count(fk)) {
        const Point fc{(oc.cell.v[fidx[f][0]].p.x + oc.cell.v[fidx[f][1]].p.x + oc.cell.v[fidx[f][2]].p.x) / 3.0,
                       (oc.cell.v[fidx[f][0]].p.y + oc.cell.v[fidx[f][1]].p.y + oc.cell.v[fidx[f][2]].p.y) / 3.0,
                       (oc.cell.v[fidx[f][0]].p.z + oc.cell.v[fidx[f][1]].p.z + oc.cell.v[fidx[f][2]].p.z) / 3.0};
        double best_d2 = 1e300;
        uint32_t best_ti = 0;
        grid.QueryBox(fc, std::max(search_r, 1e-2), [&](uint32_t ti) {
          const auto& t = wall.triangles[ti];
          int corner = 0;
          const double d2 = PointTriangleDistSq(fc, wall.coords[t[0]], wall.coords[t[1]], wall.coords[t[2]], corner);
          if (d2 < best_d2) { best_d2 = d2; best_ti = ti; }
        });
        oc.physical[f] = wall_bindings[best_ti];
      }
    }
    if (!IsPositiveTet(oc.cell.v[0].p, oc.cell.v[1].p, oc.cell.v[2].p, oc.cell.v[3].p)) ++local_bad;
    staged.emplace(cid, std::move(oc));
  }

  const uint64_t glob_bad = (world.size > 1)
      ? CPassiveComm::Allreduce(uint64_t(local_bad), CPassiveComm::Op::SUM, world.comm)
      : uint64_t(local_bad);
  res.inverted_outer_cells = size_t(glob_bad);
  res.snapped_vertices = size_t(world.size > 1
      ? CPassiveComm::Allreduce(uint64_t(snapped_ids.size()), CPassiveComm::Op::SUM, world.comm)
      : uint64_t(snapped_ids.size()));

  // Empty ranks must still participate in the projected-metric and directory collectives.
  const int any_outer = world.reduce<int>(staged.empty() ? 0 : 1, CPassiveComm::Op::MAX);
  if (glob_bad > 0 || !any_outer) {
    res.reason = (glob_bad > 0)
        ? ("StripBLFromVolume produced " + std::to_string(glob_bad) + " inverted outer cells (rolled back).")
        : "StripBLFromVolume removed all cells.";
    return res;
  }

  working.swap(staged);
  res.valid = true;
  return res;
}

}  // namespace SU2NativeLocal3D
