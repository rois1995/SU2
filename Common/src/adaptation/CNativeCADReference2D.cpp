/*!
 * \file CNativeCADReference2D.cpp
 * \brief Exact 2D CAD, tabulated airfoil (.dat), and analytic curve reference geometry for native 2D adaptation.
 * \version 8.5.0 "Harrier"
 */

#include "../../include/adaptation/CNativeCADReference2D.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>

#ifdef HAVE_OCCT
#include <BRepAdaptor_Curve.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Geom_Curve.hxx>
#include <IGESControl_Reader.hxx>
#include <Interface_Static.hxx>
#include <STEPControl_Reader.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#endif

namespace SU2NativeCAD2D {

namespace {

constexpr double kPi = 3.1415926535897932384626433832795;

std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

std::string ToUpper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

std::string ToLower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::vector<std::string> Split(const std::string& s, char delim) {
  std::vector<std::string> out;
  std::stringstream ss(s);
  std::string item;
  while (std::getline(ss, item, delim)) out.push_back(Trim(item));
  return out;
}

inline double Norm2D(Point p) { return std::hypot(p.x, p.y); }
inline double Dist2D(Point a, Point b) { return std::hypot(b.x - a.x, b.y - a.y); }
inline double Dot2D(Point a, Point b) { return a.x * b.x + a.y * b.y; }
inline double Cross2D(Point a, Point b) { return a.x * b.y - a.y * b.x; }

struct Affine2D {
  double chord = 1.0;
  double x0 = 0.0;
  double y0 = 0.0;
  double c = 1.0;
  double s = 0.0;

  Affine2D() = default;
  Affine2D(double ch, double ox, double oy, double rot_deg) : chord(ch), x0(ox), y0(oy) {
    const double rad = rot_deg * kPi / 180.0;
    c = std::cos(rad);
    s = std::sin(rad);
  }
  Point ApplyPoint(Point p) const {
    const double sx = chord * p.x, sy = chord * p.y;
    return {x0 + c * sx - s * sy, y0 + s * sx + c * sy};
  }
  Point ApplyVec(Point v) const {
    const double sx = chord * v.x, sy = chord * v.y;
    return {c * sx - s * sy, s * sx + c * sy};
  }
};

struct Segment2D {
  double t0 = 0.0;
  double t1 = 1.0;
  double arc_start = 0.0;
  double arc_end = 0.0;
  std::function<void(double t, Point& p, Point& dp, Point& ddp)> eval;

  // Precomputed arc-length and projection lookup table (deterministic, O(log N) inversion).
  std::vector<double> ts;
  std::vector<double> arcs;
  std::vector<Point> pts;

  void BuildTable(size_t n_sub = 256) {
    ts.resize(n_sub + 1);
    arcs.resize(n_sub + 1);
    pts.resize(n_sub + 1);
    // 5-point Gauss-Legendre on [0, 1] for exact arc-length integration.
    static constexpr double kGX[5] = {0.04691007703066800, 0.23076534494715845, 0.50000000000000000,
                                      0.76923465505284155, 0.95308992296933200};
    static constexpr double kGW[5] = {0.11846344252809454, 0.23931433524968324, 0.28444444444444444,
                                      0.23931433524968324, 0.11846344252809454};
    const double dt = (t1 - t0) / double(n_sub);
    double acc = arc_start;
    for (size_t i = 0; i <= n_sub; ++i) {
      const double t = (i == n_sub) ? t1 : (t0 + double(i) * dt);
      ts[i] = t;
      arcs[i] = acc;
      Point p{}, dp{}, ddp{};
      eval(t, p, dp, ddp);
      pts[i] = p;
      if (i < n_sub) {
        double sub_len = 0.0;
        for (int g = 0; g < 5; ++g) {
          const double tg = t + kGX[g] * dt;
          Point gp{}, gdp{}, gddp{};
          eval(tg, gp, gdp, gddp);
          sub_len += kGW[g] * Norm2D(gdp);
        }
        acc += sub_len * std::abs(dt);
      }
    }
    arc_end = acc;
  }

  double ArcLengthIntegral(double ta, double tb) const {
    static constexpr double kGX[5] = {0.04691007703066800, 0.23076534494715845, 0.50000000000000000,
                                      0.76923465505284155, 0.95308992296933200};
    static constexpr double kGW[5] = {0.11846344252809454, 0.23931433524968324, 0.28444444444444444,
                                      0.23931433524968324, 0.11846344252809454};
    const double dt = tb - ta;
    double sum = 0.0;
    for (int g = 0; g < 5; ++g) {
      Point p{}, dp{}, ddp{};
      eval(ta + kGX[g] * dt, p, dp, ddp);
      sum += kGW[g] * Norm2D(dp);
    }
    return sum * dt;
  }

  double ParamToArc(double t) const {
    t = std::clamp(t, t0, t1);
    auto it = std::upper_bound(ts.begin(), ts.end(), t);
    const size_t i = (it == ts.begin()) ? 0 : std::min(ts.size() - 2, size_t(it - ts.begin() - 1));
    return arcs[i] + ArcLengthIntegral(ts[i], t);
  }

  double ArcToParam(double s) const {
    s = std::clamp(s, arc_start, arc_end);
    auto it = std::upper_bound(arcs.begin(), arcs.end(), s);
    const size_t i = (it == arcs.begin()) ? 0 : std::min(arcs.size() - 2, size_t(it - arcs.begin() - 1));
    const double ds_seg = arcs[i + 1] - arcs[i];
    double frac = (ds_seg > 1e-30) ? (s - arcs[i]) / ds_seg : 0.0;
    double t = ts[i] + frac * (ts[i + 1] - ts[i]);
    // 5 Newton iterations on Arc(t) = s (monotone, quadratic convergence to ~1e-14).
    for (int iter = 0; iter < 6; ++iter) {
      const double cur_s = arcs[i] + ArcLengthIntegral(ts[i], t);
      const double err = cur_s - s;
      if (std::abs(err) <= 1e-13 * std::max(1.0, arc_end - arc_start)) break;
      Point p{}, dp{}, ddp{};
      eval(t, p, dp, ddp);
      const double spd = Norm2D(dp);
      if (!(spd > 1e-30)) break;
      t = std::clamp(t - err / spd, ts[i], ts[i + 1]);
    }
    return t;
  }

  CurveEvaluation2D EvaluateAtArc(double s) const {
    const double t = ArcToParam(s);
    Point p{}, dp{}, ddp{};
    eval(t, p, dp, ddp);
    CurveEvaluation2D out;
    out.point = p;
    const double spd = Norm2D(dp);
    if (spd > 1e-30) {
      out.tangent = {dp.x / spd, dp.y / spd};
      out.curvature = Cross2D(dp, ddp) / (spd * spd * spd);
      out.valid = std::isfinite(p.x) && std::isfinite(p.y);
    }
    return out;
  }

  // Monotone damped Newton closest-point projection seeded from the best local minima of the lookup table.
  // Evaluating multiple local-minimum seeds prevents trapping on the opposite side of a thin/closed trailing edge
  // where both segment endpoints (t0 and t1) coincide at the same physical point.
  void Project(Point q, double& best_arc, Point& best_pt, double& best_dist) const {
    const size_t n = pts.size();
    std::vector<std::pair<double, size_t>> seeds;
    seeds.reserve(8);
    double min_d = std::numeric_limits<double>::infinity();
    size_t min_idx = 0;
    for (size_t i = 0; i < n; ++i) {
      const double d = Dist2D(q, pts[i]);
      if (d < min_d) {
        min_d = d;
        min_idx = i;
      }
      const bool le_prev = (i == 0) || (d <= Dist2D(q, pts[i - 1]));
      const bool le_next = (i + 1 == n) || (d <= Dist2D(q, pts[i + 1]));
      if (le_prev && le_next) seeds.emplace_back(d, i);
    }
    if (seeds.empty()) seeds.emplace_back(min_d, min_idx);
    std::sort(seeds.begin(), seeds.end());
    if (seeds.size() > 4) seeds.resize(4);

    best_dist = std::numeric_limits<double>::infinity();
    best_arc = arc_start;
    best_pt = pts.front();

    for (const auto& seed : seeds) {
      double t = ts[seed.second];
      Point p{}, dp{}, ddp{};
      eval(t, p, dp, ddp);
      double d2 = (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y);
      for (int iter = 0; iter < 14; ++iter) {
        const Point r{p.x - q.x, p.y - q.y};
        const double g = Dot2D(r, dp);
        const double spd = Norm2D(dp);
        if (!(spd > 1e-30)) break;
        if (std::abs(g) <= 1e-12 * spd * std::max(1.0, std::sqrt(d2))) break;
        double h = Dot2D(dp, dp) + Dot2D(r, ddp);
        if (!(h > 1e-12 * spd * spd)) h = spd * spd;
        double dt = -g / h;
        if (!std::isfinite(dt)) break;
        bool accepted = false;
        double alpha = 1.0;
        for (int ls = 0; ls < 6; ++ls) {
          const double tn = std::clamp(t + alpha * dt, t0, t1);
          Point pn{}, dpn{}, ddpn{};
          eval(tn, pn, dpn, ddpn);
          const double d2n = (pn.x - q.x) * (pn.x - q.x) + (pn.y - q.y) * (pn.y - q.y);
          if (d2n <= d2) {
            const double step = Dist2D(p, pn);
            t = tn;
            p = pn;
            dp = dpn;
            ddp = ddpn;
            d2 = d2n;
            accepted = true;
            if (step <= 1e-13) iter = 14;
            break;
          }
          alpha *= 0.5;
        }
        if (!accepted) break;
      }
      const double dist = std::sqrt(std::max(0.0, d2));
      if (dist < best_dist) {
        best_dist = dist;
        best_pt = p;
        best_arc = ParamToArc(t);
      }
    }
  }
};

Segment2D MakeLineSegment(Point a, Point b) {
  Segment2D seg;
  seg.t0 = 0.0;
  seg.t1 = 1.0;
  const Point d{b.x - a.x, b.y - a.y};
  seg.eval = [a, d](double t, Point& p, Point& dp, Point& ddp) {
    p = {a.x + t * d.x, a.y + t * d.y};
    dp = d;
    ddp = {0.0, 0.0};
  };
  return seg;
}

// Generic finite-difference wrapper for smooth analytic position functions (used when analytical ddp is lengthy).
std::function<void(double, Point&, Point&, Point&)> MakeSmoothEval(std::function<Point(double)> pos_fn,
                                                                   double t0, double t1) {
  return [pos_fn = std::move(pos_fn), t0, t1](double t, Point& p, Point& dp, Point& ddp) {
    p = pos_fn(t);
    const double span = std::max(1e-6, t1 - t0);
    const double h = 1e-6 * span;
    if (t - h >= t0 && t + h <= t1) {
      const Point pm = pos_fn(t - h);
      const Point pp = pos_fn(t + h);
      dp = {(pp.x - pm.x) / (2.0 * h), (pp.y - pm.y) / (2.0 * h)};
      ddp = {(pp.x - 2.0 * p.x + pm.x) / (h * h), (pp.y - 2.0 * p.y + pm.y) / (h * h)};
    } else if (t + 2.0 * h <= t1) {
      const Point p1 = pos_fn(t + h);
      const Point p2 = pos_fn(t + 2.0 * h);
      dp = {(-3.0 * p.x + 4.0 * p1.x - p2.x) / (2.0 * h), (-3.0 * p.y + 4.0 * p1.y - p2.y) / (2.0 * h)};
      ddp = {(p.x - 2.0 * p1.x + p2.x) / (h * h), (p.y - 2.0 * p1.y + p2.y) / (h * h)};
    } else {
      const Point p1 = pos_fn(t - h);
      const Point p2 = pos_fn(t - 2.0 * h);
      dp = {(3.0 * p.x - 4.0 * p1.x + p2.x) / (2.0 * h), (3.0 * p.y - 4.0 * p1.y + p2.y) / (2.0 * h)};
      ddp = {(p.x - 2.0 * p1.x + p2.x) / (h * h), (p.y - 2.0 * p1.y + p2.y) / (h * h)};
    }
  };
}

// Natural C2 cubic spline in 1D.
struct CubicSpline1D {
  std::vector<double> x, a, b, c, d;

  void Build(const std::vector<double>& xs, const std::vector<double>& ys) {
    const size_t n = xs.size();
    if (n < 2 || ys.size() != n) throw std::invalid_argument("CubicSpline1D requires at least 2 points.");
    x = xs;
    a = ys;
    b.assign(n - 1, 0.0);
    c.assign(n, 0.0);
    d.assign(n - 1, 0.0);
    if (n == 2) {
      b[0] = (ys[1] - ys[0]) / (xs[1] - xs[0]);
      return;
    }
    std::vector<double> h(n - 1), alpha(n, 0.0), l(n, 1.0), mu(n, 0.0), z(n, 0.0);
    for (size_t i = 0; i + 1 < n; ++i) h[i] = xs[i + 1] - xs[i];
    for (size_t i = 1; i + 1 < n; ++i)
      alpha[i] = 3.0 * (a[i + 1] - a[i]) / h[i] - 3.0 * (a[i] - a[i - 1]) / h[i - 1];
    for (size_t i = 1; i + 1 < n; ++i) {
      l[i] = 2.0 * (xs[i + 1] - xs[i - 1]) - h[i - 1] * mu[i - 1];
      mu[i] = h[i] / l[i];
      z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }
    for (size_t j = n - 1; j-- > 0;) {
      c[j] = z[j] - mu[j] * c[j + 1];
      b[j] = (a[j + 1] - a[j]) / h[j] - h[j] * (c[j + 1] + 2.0 * c[j]) / 3.0;
      d[j] = (c[j + 1] - c[j]) / (3.0 * h[j]);
    }
  }

  void Eval(double q, double& val, double& d1, double& d2) const {
    q = std::clamp(q, x.front(), x.back());
    auto it = std::upper_bound(x.begin(), x.end(), q);
    const size_t i = (it == x.begin()) ? 0 : std::min(x.size() - 2, size_t(it - x.begin() - 1));
    const double dx = q - x[i];
    val = a[i] + dx * (b[i] + dx * (c[i] + dx * d[i]));
    d1 = b[i] + dx * (2.0 * c[i] + 3.0 * dx * d[i]);
    d2 = 2.0 * c[i] + 6.0 * dx * d[i];
  }
};

}  // namespace

struct Curve2D::Impl {
  std::vector<Segment2D> segments;
  std::vector<double> feature_arcs;
  bool closed = false;
  bool reversed = false;
  double total_length = 0.0;
  std::string description;

  void Finalize(size_t samples_per_seg = 256) {
    double acc = 0.0;
    feature_arcs.clear();
    for (size_t i = 0; i < segments.size(); ++i) {
      segments[i].arc_start = acc;
      segments[i].BuildTable(samples_per_seg);
      acc = segments[i].arc_end;
      if (i > 0) feature_arcs.push_back(segments[i].arc_start);
    }
    total_length = acc;
    if (total_length <= 0.0 || !std::isfinite(total_length))
      throw std::invalid_argument("Degenerate 2D CAD curve with zero arc length: " + description);
    if (closed) {
      // Check seam angle between end of last segment and start of first segment.
      const auto e0 = segments.front().EvaluateAtArc(0.0);
      const auto e1 = segments.back().EvaluateAtArc(total_length);
      if (e0.valid && e1.valid && Dot2D(e0.tangent, e1.tangent) < 0.996) {
        feature_arcs.insert(feature_arcs.begin(), 0.0);
      }
    }
  }

  double WrapArc(double s) const {
    if (!std::isfinite(s)) throw std::invalid_argument("Nonfinite 2D CAD arc parameter.");
    if (closed) {
      s = std::fmod(s, total_length);
      if (s < 0.0) s += total_length;
      return s;
    }
    return std::clamp(s, 0.0, total_length);
  }

  CurveEvaluation2D EvalForward(double s_fwd) const {
    s_fwd = WrapArc(s_fwd);
    for (size_t i = 0; i < segments.size(); ++i) {
      if (s_fwd <= segments[i].arc_end || i + 1 == segments.size()) {
        return segments[i].EvaluateAtArc(s_fwd);
      }
    }
    return {};
  }
};

Curve2D::Curve2D(std::shared_ptr<const Impl> impl) : impl_(std::move(impl)) {}
Curve2D::~Curve2D() = default;

bool Curve2D::Closed() const { return impl_->closed; }
double Curve2D::TotalLength() const { return impl_->total_length; }
const std::vector<double>& Curve2D::FeatureArcs() const { return impl_->feature_arcs; }
std::string Curve2D::Description() const { return impl_->description; }

std::shared_ptr<const Curve2D> Curve2D::Reversed() const {
  auto copy = std::make_shared<Impl>(*impl_);
  copy->reversed = !impl_->reversed;
  std::vector<double> rev_feat;
  rev_feat.reserve(impl_->feature_arcs.size());
  for (double f : impl_->feature_arcs) {
    double rf = copy->total_length - f;
    if (copy->closed && rf >= copy->total_length - 1e-12) rf = 0.0;
    rev_feat.push_back(rf);
  }
  std::sort(rev_feat.begin(), rev_feat.end());
  copy->feature_arcs = std::move(rev_feat);
  return std::make_shared<Curve2D>(std::move(copy));
}

CurveEvaluation2D Curve2D::Evaluate(double s) const {
  const double sw = impl_->WrapArc(s);
  const double s_fwd = impl_->reversed ? (impl_->total_length - sw) : sw;
  CurveEvaluation2D ev = impl_->EvalForward(s_fwd);
  if (impl_->reversed) {
    ev.tangent = {-ev.tangent.x, -ev.tangent.y};
    ev.curvature = -ev.curvature;
  }
  return ev;
}

Point Curve2D::At(double s) const { return Evaluate(s).point; }

double Curve2D::Parameter(Point query, Point* projected, double* distance) const {
  if (!(std::isfinite(query.x) && std::isfinite(query.y)))
    throw std::invalid_argument("Nonfinite 2D CAD projection query.");
  double best_dist = std::numeric_limits<double>::infinity();
  double best_arc = 0.0;
  Point best_pt{};
  for (const auto& seg : impl_->segments) {
    double s_arc = 0.0, s_dist = 0.0;
    Point s_pt{};
    seg.Project(query, s_arc, s_pt, s_dist);
    if (s_dist < best_dist) {
      best_dist = s_dist;
      best_arc = s_arc;
      best_pt = s_pt;
    }
  }
  double out_s = impl_->reversed ? (impl_->total_length - best_arc) : best_arc;
  if (impl_->closed) {
    out_s = std::fmod(out_s, impl_->total_length);
    if (out_s < 0.0) out_s += impl_->total_length;
    if (out_s >= impl_->total_length - 1e-14 * impl_->total_length) out_s = 0.0;
  }
  if (projected) *projected = best_pt;
  if (distance) *distance = best_dist;
  return out_s;
}

std::pair<double, double> Curve2D::Interval(Point a, Point b) const {
  const double first = Parameter(a);
  double last = Parameter(b);
  if (impl_->closed && last <= first) last += impl_->total_length;
  if (!(last > first)) throw std::invalid_argument("2D CAD reference interval reverses component orientation.");
  return {first, last};
}

double Curve2D::Deviation(Point a, Point b) const {
  const auto [s0, s1] = Interval(a, b);
  double max_dev = 0.0;
  const double span = s1 - s0;
  auto sample = [&](double s) {
    const double frac = (s - s0) / span;
    const Point lin{a.x + frac * (b.x - a.x), a.y + frac * (b.y - a.y)};
    max_dev = std::max(max_dev, Dist2D(At(s), lin));
  };
  constexpr int kSamples = 16;
  for (int i = 0; i <= kSamples; ++i) sample(s0 + (double(i) / double(kSamples)) * span);
  for (double f : impl_->feature_arcs) {
    for (int wrap = 0; wrap <= (impl_->closed ? 1 : 0); ++wrap) {
      const double q = f + double(wrap) * impl_->total_length;
      if (q > s0 && q < s1) sample(q);
    }
  }
  return max_dev;
}

/*----------------------------------------------------------------------------*/
/* Exact Analytic Builders                                                    */
/*----------------------------------------------------------------------------*/

std::shared_ptr<const Curve2D> Curve2D::MakeNACA4(int code, bool sharp_te, double chord,
                                                  double x0, double y0, double rot_deg) {
  if (code < 1 || code > 9999 || !(chord > 0.0))
    throw std::invalid_argument("Invalid NACA 4-digit code or chord.");
  const int m_dig = (code / 1000) % 10;
  const int p_dig = (code / 100) % 10;
  const int t_dig = code % 100;
  const double m = 0.01 * double(m_dig);
  const double p = 0.1 * double(p_dig);
  const double t = 0.01 * double(t_dig);
  if (!(t > 0.0)) throw std::invalid_argument("NACA 4-digit thickness must be positive.");
  const double a4 = sharp_te ? -0.1036 : -0.1015;
  const Affine2D xform(chord, x0, y0, rot_deg);

  // Smooth singularity-free parameterization xi in [-1, 1] with x = xi^2:
  // xi = -1 -> upper TE, xi = 0 -> exact LE (smooth through sqrt(x) = |xi|!), xi = +1 -> lower TE.
  auto eval_body = [m, p, t, a4, xform](double xi) -> Point {
    const double x = xi * xi;
    const double side = (xi < 0.0) ? 1.0 : -1.0;
    // Notice side * sqrt(x) == -xi everywhere, completely C^infinity through the leading edge xi = 0!
    const double signed_yt =
        5.0 * t * (-0.2969 * xi + side * (-0.1260 * x - 0.3516 * x * x + 0.2843 * x * x * x + a4 * x * x * x * x));
    double yc = 0.0, dyc = 0.0;
    if (m > 0.0 && p > 0.0 && p < 1.0) {
      if (x < p) {
        yc = (m / (p * p)) * (2.0 * p * x - x * x);
        dyc = (2.0 * m / (p * p)) * (p - x);
      } else {
        const double omp = 1.0 - p;
        yc = (m / (omp * omp)) * ((1.0 - 2.0 * p) + 2.0 * p * x - x * x);
        dyc = (2.0 * m / (omp * omp)) * (p - x);
      }
    }
    const double theta = std::atan(dyc);
    const Point local{x - signed_yt * std::sin(theta), yc + signed_yt * std::cos(theta)};
    return xform.ApplyPoint(local);
  };

  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  std::ostringstream desc;
  desc << "NACA" << std::setw(4) << std::setfill('0') << code << (sharp_te ? ":te=SHARP" : ":te=BLUNT");
  impl->description = desc.str();

  Segment2D body;
  body.t0 = -1.0;
  body.t1 = 1.0;
  body.eval = MakeSmoothEval(eval_body, -1.0, 1.0);
  impl->segments.push_back(std::move(body));

  if (!sharp_te) {
    // Blunt TE cap connecting lower TE (xi = +1) to upper TE (xi = -1).
    const Point te_lower = eval_body(1.0);
    const Point te_upper = eval_body(-1.0);
    if (Dist2D(te_lower, te_upper) > 1e-12) {
      impl->segments.push_back(MakeLineSegment(te_lower, te_upper));
    }
  }
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeNACA5(int code, bool sharp_te, double chord,
                                                  double x0, double y0, double rot_deg) {
  if (code < 10000 || code > 99999 || !(chord > 0.0))
    throw std::invalid_argument("Invalid NACA 5-digit code or chord.");
  const int L = (code / 10000) % 10;
  const int P = (code / 1000) % 10;
  const int Q = (code / 100) % 10;
  const int t_dig = code % 100;
  const double t = 0.01 * double(t_dig);
  if (!(t > 0.0) || (Q != 0 && Q != 1))
    throw std::invalid_argument("Unsupported NACA 5-digit parameters (expected Q in {0,1} and t>0).");

  // Abbott & von Doenhoff 5-digit camber constants (standard Q=0 and reflexed Q=1).
  double m = 0.0, k1 = 0.0, k21 = 0.0;
  if (Q == 0) {
    switch (P) {
      case 1: m = 0.0580; k1 = 361.400; break;
      case 2: m = 0.1260; k1 = 51.640; break;
      case 3: m = 0.2025; k1 = 15.957; break;
      case 4: m = 0.2900; k1 = 6.643; break;
      case 5: m = 0.3910; k1 = 3.230; break;
      default: throw std::invalid_argument("NACA 5-digit P must be in 1..5.");
    }
  } else {
    switch (P) {
      case 2: m = 0.1300; k1 = 51.990; k21 = 0.000764; break;
      case 3: m = 0.2170; k1 = 15.793; k21 = 0.00677; break;
      case 4: m = 0.3180; k1 = 6.520; k21 = 0.0303; break;
      case 5: m = 0.4410; k1 = 3.191; k21 = 0.1355; break;
      default: throw std::invalid_argument("NACA 5-digit reflexed P must be in 2..5.");
    }
  }
  const double cl_scale = (0.15 * double(L)) / 0.3;
  const double a4 = sharp_te ? -0.1036 : -0.1015;
  const Affine2D xform(chord, x0, y0, rot_deg);

  auto eval_body = [m, k1, k21, Q, cl_scale, t, a4, xform](double xi) -> Point {
    const double x = xi * xi;
    const double side = (xi < 0.0) ? 1.0 : -1.0;
    const double signed_yt =
        5.0 * t * (-0.2969 * xi + side * (-0.1260 * x - 0.3516 * x * x + 0.2843 * x * x * x + a4 * x * x * x * x));
    double yc = 0.0, dyc = 0.0;
    if (cl_scale != 0.0) {
      if (Q == 0) {
        if (x < m) {
          yc = (k1 / 6.0) * (x * x * x - 3.0 * m * x * x + m * m * (3.0 - m) * x);
          dyc = (k1 / 6.0) * (3.0 * x * x - 6.0 * m * x + m * m * (3.0 - m));
        } else {
          yc = (k1 * m * m * m / 6.0) * (1.0 - x);
          dyc = -(k1 * m * m * m / 6.0);
        }
      } else {
        const double omm = 1.0 - m;
        if (x < m) {
          yc = (k1 / 6.0) * (std::pow(x - m, 3) - k21 * omm * omm * omm * x - m * m * m * x + m * m * m);
          dyc = (k1 / 6.0) * (3.0 * (x - m) * (x - m) - k21 * omm * omm * omm - m * m * m);
        } else {
          yc = (k1 / 6.0) * (k21 * std::pow(x - m, 3) - k21 * omm * omm * omm * x - m * m * m * x + m * m * m);
          dyc = (k1 / 6.0) * (3.0 * k21 * (x - m) * (x - m) - k21 * omm * omm * omm - m * m * m);
        }
      }
      yc *= cl_scale;
      dyc *= cl_scale;
    }
    const double theta = std::atan(dyc);
    const Point local{x - signed_yt * std::sin(theta), yc + signed_yt * std::cos(theta)};
    return xform.ApplyPoint(local);
  };

  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  std::ostringstream desc;
  desc << "NACA" << std::setw(5) << std::setfill('0') << code << (sharp_te ? ":te=SHARP" : ":te=BLUNT");
  impl->description = desc.str();

  Segment2D body;
  body.t0 = -1.0;
  body.t1 = 1.0;
  body.eval = MakeSmoothEval(eval_body, -1.0, 1.0);
  impl->segments.push_back(std::move(body));

  if (!sharp_te) {
    const Point te_lower = eval_body(1.0);
    const Point te_upper = eval_body(-1.0);
    if (Dist2D(te_lower, te_upper) > 1e-12) {
      impl->segments.push_back(MakeLineSegment(te_lower, te_upper));
    }
  }
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeCST(const std::vector<double>& upper_weights,
                                                const std::vector<double>& lower_weights,
                                                double te_thickness, double n1, double n2,
                                                double chord, double x0, double y0, double rot_deg) {
  if (upper_weights.empty() || lower_weights.empty() || !(chord > 0.0) || te_thickness < 0.0)
    throw std::invalid_argument("Invalid CST airfoil parameters.");
  const Affine2D xform(chord, x0, y0, rot_deg);

  auto bernstein = [](const std::vector<double>& w, double x) -> double {
    const size_t n = w.size() - 1;
    double sum = 0.0;
    double binom = 1.0;
    for (size_t i = 0; i <= n; ++i) {
      if (i > 0) binom = binom * double(n - i + 1) / double(i);
      sum += w[i] * binom * std::pow(x, double(i)) * std::pow(1.0 - x, double(n - i));
    }
    return sum;
  };

  auto eval_body = [upper_weights, lower_weights, te_thickness, n1, n2, xform, bernstein](double xi) -> Point {
    const double x = xi * xi;
    const double c_val = (x <= 0.0) ? 0.0 : (std::pow(x, n1) * std::pow(std::max(0.0, 1.0 - x), n2));
    const double y = (xi < 0.0) ? (c_val * bernstein(upper_weights, x) + 0.5 * te_thickness * x)
                                : (c_val * bernstein(lower_weights, x) - 0.5 * te_thickness * x);
    return xform.ApplyPoint({x, y});
  };

  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  impl->description = "CST";
  Segment2D body;
  body.t0 = -1.0;
  body.t1 = 1.0;
  body.eval = MakeSmoothEval(eval_body, -1.0, 1.0);
  impl->segments.push_back(std::move(body));
  if (te_thickness > 1e-12) {
    impl->segments.push_back(MakeLineSegment(eval_body(1.0), eval_body(-1.0)));
  }
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeCircle(double xc, double yc, double radius) {
  if (!(radius > 0.0 && std::isfinite(radius)))
    throw std::invalid_argument("Circle radius must be positive.");
  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  impl->description = "CIRCLE";
  Segment2D seg;
  seg.t0 = 0.0;
  seg.t1 = 2.0 * kPi;
  seg.eval = [xc, yc, radius](double t, Point& p, Point& dp, Point& ddp) {
    const double ct = std::cos(t), st = std::sin(t);
    p = {xc + radius * ct, yc + radius * st};
    dp = {-radius * st, radius * ct};
    ddp = {-radius * ct, -radius * st};
  };
  impl->segments.push_back(std::move(seg));
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeEllipse(double xc, double yc, double a, double b, double rot_deg) {
  if (!(a > 0.0 && b > 0.0)) throw std::invalid_argument("Ellipse semi-axes must be positive.");
  const double rad = rot_deg * kPi / 180.0;
  const double cr = std::cos(rad), sr = std::sin(rad);
  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  impl->description = "ELLIPSE";
  Segment2D seg;
  seg.t0 = 0.0;
  seg.t1 = 2.0 * kPi;
  seg.eval = [xc, yc, a, b, cr, sr](double t, Point& p, Point& dp, Point& ddp) {
    const double ct = std::cos(t), st = std::sin(t);
    const double lx = a * ct, ly = b * st;
    const double dlx = -a * st, dly = b * ct;
    const double ddlx = -a * ct, ddly = -b * st;
    p = {xc + cr * lx - sr * ly, yc + sr * lx + cr * ly};
    dp = {cr * dlx - sr * dly, sr * dlx + cr * dly};
    ddp = {cr * ddlx - sr * ddly, sr * ddlx + cr * ddly};
  };
  impl->segments.push_back(std::move(seg));
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeSin2Bump(double x0, double x1, double height, double y0,
                                                     double xmin, double xmax) {
  if (!(x1 > x0)) throw std::invalid_argument("SIN2_BUMP requires x1 > x0.");
  const double lo = (xmin < x0) ? xmin : x0;
  const double hi = (xmax > x1) ? xmax : x1;
  auto impl = std::make_shared<Impl>();
  impl->closed = false;
  impl->description = "SIN2_BUMP";
  if (lo < x0) impl->segments.push_back(MakeLineSegment({lo, y0}, {x0, y0}));
  Segment2D bump;
  bump.t0 = x0;
  bump.t1 = x1;
  const double span = x1 - x0;
  bump.eval = [x0, span, height, y0](double x, Point& p, Point& dp, Point& ddp) {
    const double u = (x - x0) / span;
    const double s = std::sin(kPi * u), c = std::cos(kPi * u);
    const double w = kPi / span;
    p = {x, y0 + height * s * s};
    dp = {1.0, height * 2.0 * w * s * c};
    ddp = {0.0, height * 2.0 * w * w * (c * c - s * s)};
  };
  impl->segments.push_back(std::move(bump));
  if (hi > x1) impl->segments.push_back(MakeLineSegment({x1, y0}, {hi, y0}));
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

std::shared_ptr<const Curve2D> Curve2D::MakeGaussBump(double xc, double sigma, double height, double y0,
                                                      double xmin, double xmax) {
  if (!(sigma > 0.0)) throw std::invalid_argument("GAUSS_BUMP requires sigma > 0.");
  const double lo = (xmax > xmin) ? xmin : (xc - 6.0 * sigma);
  const double hi = (xmax > xmin) ? xmax : (xc + 6.0 * sigma);
  auto impl = std::make_shared<Impl>();
  impl->closed = false;
  impl->description = "GAUSS_BUMP";
  Segment2D bump;
  bump.t0 = lo;
  bump.t1 = hi;
  bump.eval = [xc, sigma, height, y0](double x, Point& p, Point& dp, Point& ddp) {
    const double z = (x - xc) / sigma;
    const double e = std::exp(-0.5 * z * z);
    p = {x, y0 + height * e};
    dp = {1.0, height * (-z / sigma) * e};
    ddp = {0.0, height * ((z * z - 1.0) / (sigma * sigma)) * e};
  };
  impl->segments.push_back(std::move(bump));
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

/*----------------------------------------------------------------------------*/
/* Tabulated .dat Airfoil Loader (Selig / Lednicer) with C2 Cubic Spline      */
/*----------------------------------------------------------------------------*/

std::shared_ptr<const Curve2D> Curve2D::LoadDatAirfoil(const std::string& filename, double chord,
                                                       double x0, double y0, double rot_deg) {
  std::ifstream in(filename);
  if (!in) throw std::runtime_error("Cannot open 2D airfoil .dat file: " + filename);
  std::vector<std::vector<Point>> blocks;
  std::vector<Point> cur;
  std::string line;
  bool first_line = true;
  while (std::getline(in, line)) {
    const std::string t = Trim(line);
    if (t.empty()) {
      if (!cur.empty()) { blocks.push_back(std::move(cur)); cur.clear(); }
      continue;
    }
    std::istringstream ss(t);
    double x = 0.0, y = 0.0;
    if (ss >> x >> y) {
      // Skip Lednicer count header (e.g., "65. 65.") on second line.
      if (cur.empty() && blocks.empty() && x > 2.0 && y > 2.0 && std::floor(x) == x && std::floor(y) == y) {
        first_line = false;
        continue;
      }
      cur.push_back({x, y});
    } else if (first_line) {
      first_line = false;
      continue;
    }
    first_line = false;
  }
  if (!cur.empty()) blocks.push_back(std::move(cur));
  if (blocks.empty()) throw std::runtime_error("No coordinates found in .dat file: " + filename);

  std::vector<Point> ordered;
  if (blocks.size() >= 2 && blocks[0].size() >= 2 && blocks[1].size() >= 2) {
    // Lednicer format: block 0 = upper (LE -> TE), block 1 = lower (LE -> TE).
    for (size_t i = blocks[0].size(); i-- > 0;) ordered.push_back(blocks[0][i]);
    const size_t start_lo = (Dist2D(blocks[0].front(), blocks[1].front()) < 1e-10) ? 1 : 0;
    for (size_t i = start_lo; i < blocks[1].size(); ++i) ordered.push_back(blocks[1][i]);
  } else {
    ordered = std::move(blocks[0]);
  }
  if (ordered.size() < 3) throw std::runtime_error("Too few points in .dat file: " + filename);

  const Affine2D xform(chord, x0, y0, rot_deg);
  for (auto& pt : ordered) pt = xform.ApplyPoint(pt);

  // Deduplicate consecutive identical points.
  std::vector<Point> pts;
  pts.push_back(ordered.front());
  for (size_t i = 1; i < ordered.size(); ++i) {
    if (Dist2D(pts.back(), ordered[i]) > 1e-12) pts.push_back(ordered[i]);
  }
  const bool exact_closed = (Dist2D(pts.front(), pts.back()) <= 1e-10);
  if (exact_closed && pts.size() > 3) pts.back() = pts.front();

  std::vector<double> u(pts.size(), 0.0), xs(pts.size()), ys(pts.size());
  for (size_t i = 0; i < pts.size(); ++i) {
    xs[i] = pts[i].x;
    ys[i] = pts[i].y;
    if (i > 0) u[i] = u[i - 1] + Dist2D(pts[i - 1], pts[i]);
  }
  auto sx = std::make_shared<CubicSpline1D>();
  auto sy = std::make_shared<CubicSpline1D>();
  sx->Build(u, xs);
  sy->Build(u, ys);

  auto impl = std::make_shared<Impl>();
  impl->closed = true;
  impl->description = "DAT:" + filename;
  Segment2D body;
  body.t0 = u.front();
  body.t1 = u.back();
  body.eval = [sx, sy](double t, Point& p, Point& dp, Point& ddp) {
    sx->Eval(t, p.x, dp.x, ddp.x);
    sy->Eval(t, p.y, dp.y, ddp.y);
  };
  impl->segments.push_back(std::move(body));
  if (!exact_closed && Dist2D(pts.back(), pts.front()) > 1e-12) {
    impl->segments.push_back(MakeLineSegment(pts.back(), pts.front()));
  }
  impl->Finalize(256);
  return std::make_shared<Curve2D>(std::move(impl));
}

/*----------------------------------------------------------------------------*/
/* OpenCASCADE 2D CAD Loader (.stp/.step, .igs/.iges, .brep/.brp)             */
/*----------------------------------------------------------------------------*/

std::vector<std::shared_ptr<const Curve2D>> Curve2D::LoadOCCTFile(const std::string& filename,
                                                                  const std::string& unit) {
#ifndef HAVE_OCCT
  (void)filename;
  (void)unit;
  throw std::runtime_error(
      "2D CAD file (.stp/.igs/.brep) requires SU2 built with OpenCASCADE support (-Denable-occt=true).");
#else
  const std::string lower = ToLower(filename);
  std::string req_unit = ToUpper(unit.empty() ? std::string("AUTO") : unit);
  const bool is_step = (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".stp") ||
                       (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".step");
  const bool is_iges = (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".igs") ||
                       (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".iges");
  const bool is_brep = (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".brep") ||
                       (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".brp");

  if (req_unit == "AUTO") req_unit = "MM";
  if (req_unit == "INCH" || req_unit == "INCHES") req_unit = "IN";
  if (req_unit == "METER" || req_unit == "METRE") req_unit = "M";
  double length_unit_mm = 1.0;
  if (req_unit == "IN") length_unit_mm = 25.4;
  else if (req_unit == "FT" || req_unit == "FOOT") length_unit_mm = 304.8;
  else if (req_unit == "CM") length_unit_mm = 10.0;
  else if (req_unit == "M") length_unit_mm = 1000.0;

  TopoDS_Shape shape;
  if (is_step) {
    STEPControl_Reader reader;
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    reader.SetSystemLengthUnit(1.0);
    if (reader.ReadFile(filename.c_str()) != IFSelect_RetDone)
      throw std::runtime_error("OpenCASCADE STEPControl_Reader failed on: " + filename);
    reader.TransferRoots();
    shape = reader.OneShape();
  } else if (is_iges) {
    IGESControl_Reader reader;
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    if (reader.ReadFile(filename.c_str()) != IFSelect_RetDone)
      throw std::runtime_error("OpenCASCADE IGESControl_Reader failed on: " + filename);
    reader.TransferRoots();
    shape = reader.OneShape();
  } else if (is_brep) {
    BRep_Builder builder;
    if (!BRepTools::Read(shape, filename.c_str(), builder))
      throw std::runtime_error("OpenCASCADE BRepTools::Read failed on: " + filename);
  } else {
    throw std::invalid_argument("Unsupported 2D CAD extension: " + filename);
  }
  if (shape.IsNull()) throw std::runtime_error("Empty 2D OCCT shape in: " + filename);
  if (std::abs(length_unit_mm - 1.0) > 1e-12) {
    gp_Trsf trsf;
    trsf.SetScale(gp_Pnt(0.0, 0.0, 0.0), 1.0 / length_unit_mm);
    shape = BRepBuilderAPI_Transform(shape, trsf, Standard_True).Shape();
  }

  struct RawEdge {
    Handle(Geom_Curve) curve;
    double first = 0.0, last = 0.0;
    Point p0{}, p1{};
    bool used = false;
  };
  TopTools_IndexedMapOfShape edge_map;
  TopExp::MapShapes(shape, TopAbs_EDGE, edge_map);
  std::vector<RawEdge> edges;
  for (int i = 1; i <= edge_map.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edge_map(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    double first = 0.0, last = 0.0;
    Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, first, last);
    if (curve.IsNull() || !(last > first)) continue;
    const gp_Pnt a = curve->Value(first), b = curve->Value(last);
    edges.push_back({curve, first, last, {a.X(), a.Y()}, {b.X(), b.Y()}, false});
  }

  auto make_seg = [](const RawEdge& re, bool rev) -> Segment2D {
    Segment2D seg;
    seg.t0 = 0.0;
    seg.t1 = 1.0;
    const Handle(Geom_Curve) c = re.curve;
    const double t0 = rev ? re.last : re.first;
    const double dt = rev ? (re.first - re.last) : (re.last - re.first);
    seg.eval = [c, t0, dt](double u, Point& p, Point& dp, Point& ddp) {
      gp_Pnt P;
      gp_Vec D1, D2;
      c->D2(t0 + u * dt, P, D1, D2);
      p = {P.X(), P.Y()};
      dp = {D1.X() * dt, D1.Y() * dt};
      ddp = {D2.X() * dt * dt, D2.Y() * dt * dt};
    };
    return seg;
  };

  std::vector<std::shared_ptr<const Curve2D>> loops;
  constexpr double kConnectTol = 1e-6;
  for (size_t i = 0; i < edges.size(); ++i) {
    if (edges[i].used) continue;
    edges[i].used = true;
    auto impl = std::make_shared<Impl>();
    impl->description = "OCCT:" + filename;
    impl->segments.push_back(make_seg(edges[i], false));
    Point head = edges[i].p0;
    Point tail = edges[i].p1;
    bool progress = true;
    while (progress && Dist2D(head, tail) > kConnectTol) {
      progress = false;
      for (size_t j = 0; j < edges.size(); ++j) {
        if (edges[j].used) continue;
        if (Dist2D(tail, edges[j].p0) <= kConnectTol) {
          edges[j].used = true;
          impl->segments.push_back(make_seg(edges[j], false));
          tail = edges[j].p1;
          progress = true;
          break;
        }
        if (Dist2D(tail, edges[j].p1) <= kConnectTol) {
          edges[j].used = true;
          impl->segments.push_back(make_seg(edges[j], true));
          tail = edges[j].p0;
          progress = true;
          break;
        }
      }
    }
    impl->closed = (Dist2D(head, tail) <= kConnectTol);
    impl->Finalize(128);
    loops.push_back(std::make_shared<Curve2D>(std::move(impl)));
  }
  return loops;
#endif
}

/*----------------------------------------------------------------------------*/
/* Spec String Parser                                                         */
/*----------------------------------------------------------------------------*/

std::shared_ptr<const Curve2D> Curve2D::ParseSpec(const std::string& raw_spec) {
  const std::string spec = Trim(raw_spec);
  if (spec.empty()) throw std::invalid_argument("Empty ADAP_CAD_2D spec.");
  const auto tokens = Split(spec, ':');
  const std::string head = ToUpper(tokens[0]);

  std::map<std::string, std::string> kv;
  for (size_t i = 1; i < tokens.size(); ++i) {
    const size_t eq = tokens[i].find('=');
    if (eq == std::string::npos) {
      kv[ToUpper(tokens[i])] = "YES";
    } else {
      kv[ToUpper(Trim(tokens[i].substr(0, eq)))] = Trim(tokens[i].substr(eq + 1));
    }
  }
  auto get_d = [&](const std::string& k, double def) -> double {
    const auto it = kv.find(k);
    return (it == kv.end()) ? def : std::stod(it->second);
  };
  auto get_te_sharp = [&]() -> bool {
    if (kv.count("BLUNT") || kv.count("OPEN")) return false;
    if (kv.count("SHARP") || kv.count("CLOSED")) return true;
    const auto it = kv.find("TE");
    if (it == kv.end()) return true;
    const std::string v = ToUpper(it->second);
    if (v == "BLUNT" || v == "OPEN") return false;
    if (v == "SHARP" || v == "CLOSED") return true;
    throw std::invalid_argument("ADAP_CAD_2D NACA te= must be SHARP or BLUNT (got: " + it->second + ").");
  };

  if (head.rfind("NACA", 0) == 0) {
    const std::string digits = head.substr(4);
    if (digits.size() == 4 && std::all_of(digits.begin(), digits.end(), ::isdigit)) {
      return MakeNACA4(std::stoi(digits), get_te_sharp(), get_d("CHORD", 1.0), get_d("X0", 0.0), get_d("Y0", 0.0),
                       get_d("ROT", 0.0));
    }
    if (digits.size() == 5 && std::all_of(digits.begin(), digits.end(), ::isdigit)) {
      return MakeNACA5(std::stoi(digits), get_te_sharp(), get_d("CHORD", 1.0), get_d("X0", 0.0), get_d("Y0", 0.0),
                       get_d("ROT", 0.0));
    }
    throw std::invalid_argument("Unsupported NACA designation (expected 4 or 5 digits): " + head);
  }
  if (head == "CST") {
    auto parse_vec = [&](const std::string& k) -> std::vector<double> {
      const auto it = kv.find(k);
      if (it == kv.end()) throw std::invalid_argument("CST spec missing " + k + "=...");
      std::vector<double> out;
      for (const auto& s : Split(it->second, ';'))
        if (!s.empty()) out.push_back(std::stod(s));
      return out;
    };
    return MakeCST(parse_vec("UPPER"), parse_vec("LOWER"), get_d("TE", 0.0), get_d("N1", 0.5), get_d("N2", 1.0),
                   get_d("CHORD", 1.0), get_d("X0", 0.0), get_d("Y0", 0.0), get_d("ROT", 0.0));
  }
  if (head == "CIRCLE") {
    return MakeCircle(get_d("XC", 0.0), get_d("YC", 0.0), get_d("R", 1.0));
  }
  if (head == "ELLIPSE") {
    return MakeEllipse(get_d("XC", 0.0), get_d("YC", 0.0), get_d("A", 1.0), get_d("B", 0.5), get_d("ROT", 0.0));
  }
  if (head == "SIN2_BUMP") {
    return MakeSin2Bump(get_d("X0", 0.0), get_d("X1", 1.0), get_d("H", 0.05), get_d("Y0", 0.0),
                        get_d("XMIN", get_d("X0", 0.0)), get_d("XMAX", get_d("X1", 1.0)));
  }
  if (head == "GAUSS_BUMP") {
    return MakeGaussBump(get_d("XC", 0.5), get_d("SIGMA", 0.1), get_d("H", 0.05), get_d("Y0", 0.0),
                         get_d("XMIN", 0.0), get_d("XMAX", 0.0));
  }
  if (head == "FILE") {
    if (tokens.size() < 2) throw std::invalid_argument("FILE spec requires path: FILE:<path>");
    const std::string path = tokens[1];
    const std::string low = ToLower(path);
    if (low.size() >= 4 && low.substr(low.size() - 4) == ".dat") {
      return LoadDatAirfoil(path, get_d("CHORD", 1.0), get_d("X0", 0.0), get_d("Y0", 0.0), get_d("ROT", 0.0));
    }
    const auto loops = LoadOCCTFile(path, kv.count("UNIT") ? kv.at("UNIT") : "AUTO");
    if (loops.empty()) throw std::runtime_error("No 2D curves found in CAD file: " + path);
    return loops.front();
  }
  throw std::invalid_argument("Unknown ADAP_CAD_2D spec kind: " + spec);
}

/*----------------------------------------------------------------------------*/
/* CADReference2D: Component Binding, Policy & Hausdorff Certification        */
/*----------------------------------------------------------------------------*/

namespace {

std::shared_ptr<const Curve2D> MatchOrientation(const PolylineReference::Component& comp,
                                                std::shared_ptr<const Curve2D> curve) {
  // Check tangent agreement between polyline edges and curve so fluid-on-left orientation is preserved.
  int pos_votes = 0, neg_votes = 0;
  const size_t n_edges = comp.nodes.size() - 1;
  const size_t stride = std::max<size_t>(1, n_edges / 32);
  for (size_t i = 0; i < n_edges; i += stride) {
    const Point a = comp.nodes[i].p;
    const Point b = comp.nodes[i + 1].p;
    const Point mid{0.5 * (a.x + b.x), 0.5 * (a.y + b.y)};
    const double s = curve->Parameter(mid);
    const auto ev = curve->Evaluate(s);
    if (!ev.valid) continue;
    const double d = Dot2D({b.x - a.x, b.y - a.y}, ev.tangent);
    if (d > 0.0) ++pos_votes;
    else if (d < 0.0) ++neg_votes;
  }
  return (neg_votes > pos_votes) ? curve->Reversed() : curve;
}

double MeanComponentDist(const PolylineReference::Component& comp, const Curve2D& curve) {
  const size_t n = comp.nodes.size();
  const size_t stride = std::max<size_t>(1, n / 32);
  double sum = 0.0;
  size_t cnt = 0;
  for (size_t i = 0; i < n; i += stride) {
    double d = 0.0;
    curve.Parameter(comp.nodes[i].p, nullptr, &d);
    sum += d;
    ++cnt;
  }
  return cnt ? (sum / double(cnt)) : std::numeric_limits<double>::infinity();
}

}  // namespace

std::shared_ptr<const CADReference2D> CADReference2D::Build(
    const PolylineReference& poly, const std::vector<std::string>& marker_names,
    const std::string& cad_file, const std::string& cad_unit,
    const std::vector<std::pair<std::string, std::string>>& marker_specs) {
  auto ref = std::make_shared<CADReference2D>();
  std::ostringstream sum;

  // 1. Bind explicit per-marker analytic / file specs (ADAP_CAD_2D).
  for (const auto& [marker_name, spec] : marker_specs) {
    auto curve = Curve2D::ParseSpec(spec);
    bool matched_any = false;
    for (size_t c = 0; c < poly.Components().size(); ++c) {
      const auto& comp = poly.Components()[c];
      if (size_t(comp.marker) < marker_names.size() && marker_names[size_t(comp.marker)] == marker_name) {
        ref->component_curves_[int(c + 1)] = MatchOrientation(comp, curve);
        matched_any = true;
      }
    }
    if (!matched_any)
      throw std::invalid_argument("ADAP_CAD_2D marker not found in 2D boundary components: " + marker_name);
    sum << marker_name << "=" << curve->Description() << " ";
  }

  // 2. Bind global ADAP_CAD_FILE (.dat or OCCT .stp/.igs/.brep) to closest unbound wall/curve components.
  if (!cad_file.empty() && ToUpper(cad_file) != "NONE") {
    std::vector<std::shared_ptr<const Curve2D>> file_curves;
    const std::string low = ToLower(cad_file);
    if (low.size() >= 4 && low.substr(low.size() - 4) == ".dat") {
      file_curves.push_back(Curve2D::LoadDatAirfoil(cad_file));
    } else {
      file_curves = Curve2D::LoadOCCTFile(cad_file, cad_unit);
    }
    for (const auto& fc : file_curves) {
      int best_comp = -1;
      double best_d = std::numeric_limits<double>::infinity();
      for (size_t c = 0; c < poly.Components().size(); ++c) {
        const int cid = int(c + 1);
        if (ref->component_curves_.count(cid)) continue;
        const double d = MeanComponentDist(poly.Components()[c], *fc);
        if (d < best_d) {
          best_d = d;
          best_comp = cid;
        }
      }
      if (best_comp > 0) {
        const auto& comp = poly.Components()[size_t(best_comp - 1)];
        const double scale = std::max(1.0, comp.arc.back());
        if (best_d <= 0.05 * scale) {
          ref->component_curves_[best_comp] = MatchOrientation(comp, fc);
          sum << marker_names[size_t(comp.marker)] << "=" << fc->Description() << " ";
        }
      }
    }
  }
  ref->summary_ = Trim(sum.str());
  return ref;
}

std::shared_ptr<const Curve2D> CADReference2D::GetComponentCurve(int component) const {
  const auto it = component_curves_.find(component);
  return (it == component_curves_.end()) ? nullptr : it->second;
}

Point CADReference2D::At(const PolylineReference& fallback, int component, double s) const {
  if (const auto it = component_curves_.find(component); it != component_curves_.end())
    return it->second->At(s);
  return fallback.At(component, s);
}

double CADReference2D::Parameter(const PolylineReference& fallback, int component, Point p) const {
  if (const auto it = component_curves_.find(component); it != component_curves_.end())
    return it->second->Parameter(p);
  return fallback.Parameter(component, p);
}

std::pair<double, double> CADReference2D::Interval(const PolylineReference& fallback, int component,
                                                   Point a, Point b) const {
  if (const auto it = component_curves_.find(component); it != component_curves_.end())
    return it->second->Interval(a, b);
  return fallback.Interval(component, a, b);
}

double CADReference2D::Deviation(const PolylineReference& fallback, Physical face) const {
  if (const auto it = component_curves_.find(face.marker); it != component_curves_.end())
    return it->second->Deviation(face.a.p, face.b.p);
  return fallback.Deviation(face);
}

Reference CADReference2D::Policy(const PolylineReference& fallback, const std::map<int, double>& heightByMarker,
                                 double heightTolerance) const {
  Reference policy = fallback.Policy(heightByMarker, heightTolerance);
  policy.point = [this, &fallback](int c, double u) { return At(fallback, c, u); };
  policy.interval = [this, &fallback](int c, Point a, Point b) { return Interval(fallback, c, a, b); };
  policy.deviation = [this, &fallback](Physical f) { return Deviation(fallback, f); };
  return policy;
}

CADHausdorffCertificate2D CADReference2D::CertifyHausdorff(const PolylineReference& mesh_poly,
                                                           double tolerance) const {
  CADHausdorffCertificate2D cert;
  for (const auto& [cid, curve] : component_curves_) {
    if (cid <= 0 || size_t(cid) > mesh_poly.Components().size()) continue;
    const auto& comp = mesh_poly.Components()[size_t(cid - 1)];
    ++cert.components_checked;
    // 1. Mesh -> CAD over all boundary edges (7-point quadrature per edge).
    for (size_t i = 0; i + 1 < comp.nodes.size(); ++i) {
      const Point a = comp.nodes[i].p, b = comp.nodes[i + 1].p;
      ++cert.edges_checked;
      for (int k = 0; k <= 6; ++k) {
        const double f = double(k) / 6.0;
        const Point q{a.x + f * (b.x - a.x), a.y + f * (b.y - a.y)};
        double d = 0.0;
        curve->Parameter(q, nullptr, &d);
        cert.mesh_to_cad_max = std::max(cert.mesh_to_cad_max, d);
      }
    }
    // 2. CAD -> Mesh over dense uniform arc-length samples.
    constexpr size_t kCurveSamples = 512;
    const double L = curve->TotalLength();
    for (size_t k = 0; k <= kCurveSamples; ++k) {
      const Point q = curve->At((double(k) / double(kCurveSamples)) * L);
      double best = std::numeric_limits<double>::infinity();
      for (size_t i = 0; i + 1 < comp.nodes.size(); ++i) {
        const Point a = comp.nodes[i].p, b = comp.nodes[i + 1].p;
        const Point ab{b.x - a.x, b.y - a.y};
        const double l2 = Dot2D(ab, ab);
        const double f = (l2 > 1e-30) ? std::clamp(Dot2D({q.x - a.x, q.y - a.y}, ab) / l2, 0.0, 1.0) : 0.0;
        best = std::min(best, Dist2D(q, {a.x + f * ab.x, a.y + f * ab.y}));
      }
      cert.cad_to_mesh_max = std::max(cert.cad_to_mesh_max, best);
      ++cert.samples_checked;
    }
  }
  cert.bidirectional_max = std::max(cert.mesh_to_cad_max, cert.cad_to_mesh_max);
  cert.within_tolerance = (cert.bidirectional_max <= tolerance);
  return cert;
}

std::string CADReference2D::Summary() const { return summary_; }

}  // namespace SU2NativeCAD2D
