/*!
 * \brief Compare open IGES boundary curves without sewing or modifying their parent faces.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
namespace {

struct PolynomialArc {
  Handle(Geom_BSplineCurve) curve;
  double a, b;

  static PolynomialArc From(const EdgeRecord& edge) {
    auto c = edge.curve;
    if (auto t = Handle(Geom_TrimmedCurve)::DownCast(c)) c = t->BasisCurve();
    auto s = Handle(Geom_BSplineCurve)::DownCast(c);
    // shortcut: the Bernstein bound covers non-periodic polynomial spans through degree five only.
    if (!s || s->IsRational() || s->IsPeriodic() || s->Degree() > 5 || edge.first < s->FirstParameter() ||
        edge.last > s->LastParameter()) s.Nullify();
    return {s, edge.first, edge.last};
  }

  double Middle() const { return a + 0.5 * (b - a); }

  // Newton only chooses an interior cut. Both child intervals must pass the bound independently.
  double Cut(const gp_Pnt& p) const {
    double u = Middle();
    for (unsigned k = 0; k < 6; ++k) {
      gp_Pnt q;
      gp_Vec t;
      curve->D1(u, q, t);
      if (!(t.SquareMagnitude() > 0)) break;
      const double v = u + t.Dot(gp_Vec(q, p)) / t.SquareMagnitude();
      if (!(v > std::min(a, b) && v < std::max(a, b)) || u == v) break;
      u = v;
    }
    return u;
  }

  // Bound curve minus linear interpolant by its six Bernstein coefficients on each knot span.
  double ChordError() const {
    const gp_Pnt origin = curve->Value(a);
    const gp_Vec chord(origin, curve->Value(b));
    double bound = 0.0;
    for (int i = curve->FirstUKnotIndex(); i < curve->LastUKnotIndex(); ++i) {
      const auto lo = std::max(std::min(a, b), curve->Knot(i));
      const auto hi = std::min(std::max(a, b), curve->Knot(i + 1));
      if (lo >= hi) continue;
      for (double t : {lo, hi}) {
        gp_Pnt p;
        gp_Vec first, second;
        curve->LocalD2(t, i, i + 1, p, first, second);
        const auto d = gp_Vec(origin, p) - chord * ((t - a) / (b - a));
        const auto v = first - chord / (b - a);
        const double h = t == lo ? hi - lo : lo - hi;
        for (const auto& pole : {d, d + v * (h / 5), d + v * (2 * h / 5) + second * (h * h / 20)}) {
          const double error = pole.Magnitude();
          if (!std::isfinite(error)) return std::numeric_limits<double>::infinity();
          bound = std::max(bound, error);
        }
      }
    }
    return bound;
  }
};

bool MatchArcs(const PolynomialArc& a, const PolynomialArc& b, double resolution, unsigned& calls, int depth = 0) {
  if (++calls > 32768 || depth > 32) return false;
  const double start = a.curve->Value(a.a).Distance(b.curve->Value(b.a));
  const double end = a.curve->Value(a.b).Distance(b.curve->Value(b.b));
  if (!(start < resolution && end < resolution)) return false;
  if (std::max(start, end) + a.ChordError() + b.ChordError() < resolution) return true;
  const double u = a.Middle(), v = b.Cut(a.curve->Value(u));
  if (u == a.a || u == a.b || v == b.a || v == b.b) return false;
  return MatchArcs({a.curve, a.a, u}, {b.curve, b.a, v}, resolution, calls, depth + 1) &&
         MatchArcs({a.curve, u, a.b}, {b.curve, v, b.b}, resolution, calls, depth + 1);
}

int BoundaryDirection(const EdgeRecord& e, const FaceRecord& face) {
  int dir = 0;
  for (TopExp_Explorer it(face.face, TopAbs_EDGE); it.More(); it.Next()) {
    if (!it.Current().IsSame(e.edge)) continue;
    if (dir != 0) return 0;
    const auto orientation = it.Current().Orientation();
    if (orientation != TopAbs_FORWARD && orientation != TopAbs_REVERSED) return 0;
    dir = orientation == TopAbs_FORWARD ? 1 : -1;
  }
  return dir;
}

}  // namespace

std::vector<CADFreeCurvePair> CADModel3D::FreeCurvePairs() const {
  const double res = impl_->iges_resolution;
  if (!(res > 0.0 && std::isfinite(res))) return {};
  const auto& edges = impl_->edges;
  const auto& faces = impl_->faces;
  std::multimap<double, int> starts;
  std::vector<int> mate(edges.size(), -1);
  for (int i = 0; i < int(edges.size()); ++i) {
    const auto& e = edges[i];
    if (e.face0 < 0 || e.face1 >= 0 || Norm(Sub(e.p_first, e.p_last)) <= 2 * res) continue;
    const double x = std::min(e.p_first.x, e.p_last.x);
    for (auto k = starts.lower_bound(x - res); k != starts.end() && k->first <= x + res; ++k) {
      const int j = k->second;
      const auto& f = edges[j];
      const bool along = Norm(Sub(e.p_first, f.p_first)) < res && Norm(Sub(e.p_last, f.p_last)) < res;
      const bool reverse = Norm(Sub(e.p_first, f.p_last)) < res && Norm(Sub(e.p_last, f.p_first)) < res;
      if (!along && !reverse) continue;
      mate[i] = mate[i] == -1 ? j : -2;
      mate[j] = mate[j] == -1 ? i : -2;
    }
    starts.emplace(x, i);
  }

  std::vector<CADFreeCurvePair> pairs;
  for (int i = 0; i < int(edges.size()); ++i) {
    const int j = mate[i];
    if (j <= i || mate[j] != i) continue;
    const auto& e = edges[i];
    const auto& f = edges[j];
    if (FacesAdjacent(e.face0, f.face0)) continue;
    try {
      auto a = PolynomialArc::From(e), b = PolynomialArc::From(f);
      if (!a.curve || !b.curve) continue;
      const int direction = Norm(Sub(e.p_first, f.p_first)) < res ? 1 : -1;
      if (direction < 0) std::swap(b.a, b.b);
      unsigned calls = 0;
      if (!MatchArcs(a, b, res, calls)) continue;

      // For a consistent wall the two directed trim boundaries run in opposite directions.
      const int sign = -direction * BoundaryDirection(e, faces[e.face0]) * BoundaryDirection(f, faces[f.face0]);
      if (!sign) continue;
      const auto normal = [&](const EdgeRecord& edge, double t, Point p, Point& n) {
        double lo = 0, hi = 0;
        const auto uv = BRep_Tool::CurveOnSurface(edge.edge, faces[edge.face0].face, lo, hi);
        if (!uv || !(lo <= t && t <= hi)) return false;
        const auto q = uv->Value(t);
        const auto value = EvaluateFace(edge.face0, q.X(), q.Y());
        n = value.normal;
        return value.valid && value.in_trim && Norm(Sub(value.point, p)) <= res;
      };
      constexpr double cos15 = 0.9659258262890683;
      bool smooth = true;
      for (double fraction : {0.25, 0.5, 0.75}) {
        const double u = a.a + fraction * (a.b - a.a);
        double v, gap;
        Point p{}, q{}, t{}, w{}, n{}, m{};
        if (!EvaluateEdge(i, u, p, t) || !ProjectOnSpecificEdgeParam(p, j, q, v, gap) || !(gap < res) ||
            !EvaluateEdge(j, v, q, w) || !(direction * Dot(t, w) >= cos15) ||
            !normal(e, u, p, n) || !normal(f, v, q, m) || !(sign * Dot(n, m) >= cos15)) {
          smooth = false;
          break;
        }
      }
      if (smooth) pairs.push_back({std::min(e.face0, f.face0), std::max(e.face0, f.face0), sign, res});
    } catch (const Standard_Failure&) {
      // A kernel failure leaves both free edges protected.
    }
  }
  return pairs;
}
