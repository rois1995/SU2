/*!
 * \brief Place the center of a CAD wall fan before growth of a normal layer.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace tangent {
using SU2NativeCurved::Add;
using SU2NativeCurved::Axpy;
using SU2NativeCurved::Cross;
using SU2NativeCurved::Dot;
using SU2NativeCurved::Norm;
using SU2NativeCurved::Scale;
using SU2NativeCurved::Sub;
using SU2NativeCurved::Unit;
using SU2NativeCurved::Vec;
using Vector = Vec<3>;
Vector Position(Point p) { return {p.x, p.y, p.z}; }
Point Location(Vector p) { return {p[0], p[1], p[2]}; }

struct Plane {
  Vector gradient;
  double value;
  double At(const Vector& x) const { return value + Dot<3>(gradient, x); }
};

using Polygon = std::vector<Vector>;
// Intersect a convex polygon in the tangent plane with p(x) >= 0.
void Clip(Polygon& domain, const Plane& p) {
  if (domain.empty()) return;
  Polygon kept;
  kept.reserve(domain.size() + 1);
  auto a = domain.back();
  double u = p.At(a);
  for (const auto& b : domain) {
    const double v = p.At(b);
    if ((u < 0 && v > 0) || (u > 0 && v < 0)) kept.push_back(Axpy<3>(a, u / (u - v), Sub<3>(b, a)));
    if (v >= 0) kept.push_back(b);
    a = b;
    u = v;
  }
  domain.swap(kept);
}

// Maximise the smallest height relative to its opposite edge. On the polygon where
// one panel attains this minimum the objective is affine, so test its vertices.
std::optional<Vector> Center(const Polygon& domain, const std::vector<Plane>& height) {
  double best = std::numeric_limits<double>::infinity();
  for (const auto& h : height) best = std::min(best, h.value);
  std::optional<Vector> result;
  for (const auto& h : height) {
    auto cell = domain;
    for (const auto& g : height) Clip(cell, {Sub<3>(g.gradient, h.gradient), g.value - h.value});
    for (const auto& x : cell) {
      double score = h.At(x);
      for (const auto& g : height) score = std::min(score, g.At(x));
      if (score > best) {
        best = score;
        result = x;
      }
    }
  }
  return result;
}

std::optional<Vector> Direction(const SurfaceGeometry& geometry, int fid, double limit, const Mesh& mesh,
                                const std::vector<Slot>& star, const std::vector<Face>& fan) {
  const Slot center = fan.front()[0];
  const auto at = [&](Slot v) { return Position(mesh.Points()[v].node.p); };
  const auto p = at(center);
  Point foot{}, normal{};
  double u, v, distance;
  bool inside = false;
  if (!geometry.CADProjectOnFace(Location(p), fid, foot, u, v, distance, &normal, inside) || !inside) return {};
  const auto n = Unit<3>(Position(normal));
  double radius = 0.;
  std::vector<Plane> height;
  const auto sign = geometry.CADFaceNormalSign(fid);
  for (const auto& t : fan) {
    const auto a = Sub<3>(at(t[1]), p), b = Sub<3>(at(t[2]), p);
    const auto cross = Cross(n, Sub<3>(b, a));
    const auto square = Dot<3>(cross, cross);
    if (!(square > 0.)) return {};
    const auto gradient = Scale<3>(cross, sign / square);
    const double h = -Dot<3>(a, gradient);
    if (!(h > 0.)) return {};
    height.push_back({gradient, h});
    radius = std::max(radius, Norm<3>(a));
  }
  const auto ex = Scale<3>(Unit<3>(height.front().gradient), radius), ey = Cross(n, ex);
  Polygon domain{Sub<3>(ex, ey), Add<3>(ex, ey), Sub<3>(ey, ex), Scale<3>(Add<3>(ex, ey), -1.)};
  // Opposite faces bound every tetrahedron independently of the surface panels.
  for (Slot c : star) {
    const auto& tet = mesh.Cells()[c].vertices;
    const auto k = std::find(tet.begin(), tet.end(), center);
    const auto face = OrientedFace(tet, static_cast<unsigned>(k - tet.begin()));
    const auto a = at(face[0]);
    const auto g = Cross(Sub<3>(at(face[1]), a), Sub<3>(at(face[2]), a));
    const auto h = Dot<3>(g, Sub<3>(p, a));
    Clip(domain, {Scale<3>(g, h > 0 ? 1. : -1.), std::abs(h)});
  }
  // These linearised distances restrict the proposal only. The projected point
  // and every changed face must still pass the original CAD and volume checks.
  const auto restrict_sample = [&](Vector x, double weight) {
    if (!geometry.CADProjectOnFace(Location(x), fid, foot, u, v, distance, &normal, inside) || !inside ||
        !(distance <= limit)) return false;
    const auto g = Unit<3>(Position(normal));
    const double d = Dot<3>(g, Sub<3>(x, Position(foot)));
    Clip(domain, {Scale<3>(g, weight), limit + d});
    Clip(domain, {Scale<3>(g, -weight), limit - d});
    return !domain.empty();
  };
  for (const auto& t : fan) {
    const auto sum = Add<3>(p, at(t[1]));
    if (!restrict_sample(Scale<3>(sum, .5), .5) ||
        !restrict_sample(Scale<3>(Add<3>(sum, at(t[2])), 1. / 3), 1. / 3)) return {};
  }
  return Center(domain, height);
}
}  // namespace tangent
}  // namespace
