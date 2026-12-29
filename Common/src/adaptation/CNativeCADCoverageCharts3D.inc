/*!
 * \brief Bernstein nets and conservative trim tests for the continuous CAD wall proof.
 * Included by CNativeCADCoverage3D.inc.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

// Restrict a B-spline span by polar evaluation. Repeated knots never appear in a denominator
// unless they enclose the entire nonempty span. Elevation preserves the polynomial exactly.
using Controls = std::array<Point, 6>;
Point Mix(Point a, Point b, double t) {
  return {(1 - t) * a.x + t * b.x, (1 - t) * a.y + t * b.y, (1 - t) * a.z + t * b.z};
}
struct Axis {
  int degree;
  std::vector<double> knots;
  explicit Axis(int p, const TColStd_Array1OfReal& input) : degree(p) {
    Check(p >= 1 && p <= 5 && input.Length() >= 2 * p + 2 && input.Length() <= 65536);
    for (int i = input.Lower(); i <= input.Upper(); ++i) {
      const auto x = input(i);
      Check(std::isfinite(x) && (knots.empty() || x >= knots.back()));
      knots.push_back(x);
    }
    Check(knots[p] == knots.front() && knots[knots.size() - 1 - p] == knots.back() && knots.front() < knots.back());
  }
  template <class Function>
  void Spans(Function apply) const {
    for (int i = degree; i < int(knots.size()) - degree - 1; ++i)
      if (knots[i] < knots[i + 1]) apply(i, knots[i], knots[i + 1]);
  }
  template <class Pole>
  Controls Bezier(int span, double lo, double hi, Pole pole) const {
    Controls result{};
    for (int j = 0; j <= degree; ++j) {
      Controls work{};
      for (int i = 0; i <= degree; ++i) work[i] = pole(span - degree + i + 1);
      for (int step = 1; step <= degree; ++step) {
        const double t = step <= j ? hi : lo;
        for (int i = degree; i >= step; --i) {
          const double a = knots[span - degree + i], b = knots[span + i + 1 - step];
          Check(a <= t && t <= b && std::isnormal(b - a));
          work[i] = Mix(work[i - 1], work[i], (t - a) / (b - a));
        }
      }
      result[j] = work[degree];
    }
    for (int d = degree + 1; d <= 5; ++d) {
      result[d] = result[d - 1];
      for (int i = d - 1; i > 0; --i) result[i] = Mix(result[i], result[i - 1], double(i) / d);
    }
    return result;
  }
};

Point XYZ(const gp_Pnt& p) { return {p.X(), p.Y(), p.Z()}; }
Point XY(const gp_Pnt2d& p) { return {p.X(), p.Y(), 0}; }
I Gap(UV a, UV b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }

// Flatten the parameter curves with a hull bound. The expanded boxes in Trim::classify
// also cover the rounding at input, recursive halving and nominal wire closure.
void Flatten(const Row& c, Trim& trim, int depth = 0) {
  Check(depth <= 48 && trim.ring.size() < 65536);
  I error = 0;
  for (int j = 1; j < 5; ++j)
    for (int axis = 0; axis < 2; ++axis)
      error = std::max(error, std::abs(5 * c[j][axis] - (5 - j) * c[0][axis] - j * c[5][axis]));
  if (error <= trim.band) {
    trim.ring.push_back({c[0][0], c[0][1]});
    return;
  }
  Row line = c, left{}, right{};
  for (int i = 0; i <= 5; ++i) {
    left[i] = line[0];
    right[5 - i] = line[5 - i];
    for (int j = 0; j < 5 - i; ++j) line[j] = mid(line[j], line[j + 1]);
  }
  Flatten(left, trim, depth + 1);
  Flatten(right, trim, depth + 1);
}

I Outline(const FaceRecord& face, const Grid& uv, Trim& trim) {
  auto f = face.face;
  f.Orientation(TopAbs_FORWARD);
  TopExp_Explorer wires(f, TopAbs_WIRE);
  Check(wires.More());
  const auto wire = TopoDS::Wire(wires.Current());
  wires.Next();
  // A hole or an incomplete traversal cannot be interpreted as filled material.
  Check(!wires.More() && wire.IsSame(BRepTools::OuterWire(f)));
  int edges = 0;
  for (TopExp_Explorer e(wire, TopAbs_EDGE); e.More(); e.Next()) ++edges;
  bool straight = true;
  I gap = 0;
  for (BRepTools_WireExplorer e(wire, f); e.More(); e.Next()) {
    Check(--edges >= 0);
    const auto& edge = e.Current();
    double lo, hi;
    auto curve = BRep_Tool::CurveOnSurface(edge, f, lo, hi);
    Check(!curve.IsNull() && lo < hi);
    if (auto trimmed = Handle(Geom2d_TrimmedCurve)::DownCast(curve)) curve = trimmed->BasisCurve();
    const auto begin = trim.ring.size();
    if (auto line = Handle(Geom2d_Line)::DownCast(curve)) {
      for (double t : {lo, hi}) {
        const auto p = line->Value(t);
        Check(std::abs(t * uv.scale) <= 4 * Q);
        trim.ring.push_back({uv.Coord(p.X()), uv.Coord(p.Y())});
      }
    } else {
      straight = false;
      auto bs = Handle(Geom2d_BSplineCurve)::DownCast(curve);
      Check(!bs.IsNull() && !bs->IsPeriodic() && !bs->IsRational());
      const Axis axis(bs->Degree(), bs->KnotSequence());
      Check(lo >= axis.knots.front() && hi <= axis.knots.back());
      axis.Spans([&](int i, double a, double b) {
        a = std::max(a, lo);
        b = std::min(b, hi);
        if (!(a < b)) return;
        const auto controls = axis.Bezier(i, a, b, [&](int k) {
          const auto p = XY(bs->Pole(k));
          uv.Position(p);
          return p;
        });
        Row row{};
        for (int j = 0; j <= 5; ++j) row[j] = uv.Position(controls[j]);
        const UV start{row[0][0], row[0][1]};
        if (trim.ring.size() != begin) Check(Gap(trim.ring.back(), start) <= 2);
        Flatten(row, trim);
        trim.ring.push_back({row[5][0], row[5][1]});
      });
    }
    Check(trim.ring.size() >= begin + 2 && trim.ring.size() <= 65536);
    Check(edge.Orientation() == TopAbs_REVERSED || edge.Orientation() == TopAbs_FORWARD);
    if (edge.Orientation() == TopAbs_REVERSED) std::reverse(trim.ring.begin() + begin, trim.ring.end());
    if (begin) gap = std::max(gap, Gap(trim.ring[begin - 1], trim.ring[begin]));
  }
  Check(edges == 0 && trim.ring.size() >= 6);
  gap = std::max(gap, Gap(trim.ring.front(), trim.ring.back()));
  Check(gap <= trim.band);
  // Collinear subdivisions of a straight trim add no curve deflection.
  if (straight) trim.band = gap + 4;
  return straight && trim.ring.size() == 8 ? trim.band : 0;
}

// Bound the Lipschitz constant from UV grid units to spatial grid units in the L1 norm.
double Slope(const Net& n) {
  const auto du = n.box.u1 - n.box.u0 - 2, dv = n.box.v1 - n.box.v0 - 2;
  Check(du > 0 && dv > 0);
  I u = 0, v = 0;
  for (int j = 0; j <= 5; ++j)
    for (int i = 1; i <= 5; ++i) {
      u = std::max(u, l1(n.c[i][j] - n.c[i - 1][j]));
      v = std::max(v, l1(n.c[j][i] - n.c[j][i - 1]));
    }
  return 6 * std::max(double(u + 12) / du, double(v + 12) / dv);
}

void Spline(Atlas& atlas, const FaceRecord& face, const Handle(Geom_BSplineSurface) & s) {
  Check(!s->IsURational() && !s->IsVRational() && !s->IsUPeriodic() && !s->IsVPeriodic());
  const Axis u(s->UDegree(), s->UKnotSequence()), v(s->VDegree(), s->VKnotSequence());
  const Grid uv(2 * std::max({std::abs(u.knots.front()), std::abs(u.knots.back()), std::abs(v.knots.front()),
                              std::abs(v.knots.back())}));
  const Param box{uv.Coord(u.knots.front()), uv.Coord(u.knots.back()), uv.Coord(v.knots.front()),
                  uv.Coord(v.knots.back())};
  std::vector<Net> nets;
  double slope = 0;
  u.Spans([&](int i, double a, double b) {
    v.Spans([&](int j, double c, double d) {
      Check(nets.size() < 32768);
      Net net;
      net.box = {uv.Coord(a), uv.Coord(b), uv.Coord(c), uv.Coord(d)};
      std::array<Controls, 6> rows{};
      for (int k = 0; k <= u.degree; ++k) {
        rows[k] = v.Bezier(j, c, d, [&](int n) {
          const Point p = XYZ(s->Pole(i - u.degree + k + 1, n));
          atlas.grid.Position(p);
          return p;
        });
      }
      for (int l = 0; l <= 5; ++l) {
        const auto col = u.Bezier(i, a, b, [&](int n) { return rows[n - (i - u.degree + 1)][l]; });
        for (int k = 0; k <= 5; ++k) net.c[k][l] = atlas.grid.Position(col[k]);
      }
      slope = std::max(slope, Slope(net));
      nets.push_back(net);
    });
  });
  Check(!nets.empty() && slope > 0);
  auto& trim = atlas.trim;
  trim.band = 512 + I(std::min(double(Q / 64), atlas.goal / (256 * slope)));
  Outline(face, uv, trim);
  const I pad = trim.band + 256;
  const Param inner{box.u0 + 2 * pad, box.u1 - 2 * pad, box.v0 + 2 * pad, box.v1 - 2 * pad};
  const bool full = inner.u0 < inner.u1 && inner.v0 < inner.v1 && trim.classify(inner) == 1;
  if (full) {
    // Every point of the full rectangle can move to the proved inner box by at most 2*pad per axis.
    const double charge = 6 * pad * slope;
    Check(charge < atlas.goal / 8);
    atlas.extra = I(std::ceil(charge));
  } else {
    for (auto p : trim.ring)
      Check(p.x >= box.u0 + pad && p.x <= box.u1 - pad && p.y >= box.v0 + pad && p.y <= box.v1 - pad);
  }
  for (const auto& net : nets) atlas.Tile(net, full);
}

void Plane(Atlas& atlas, const FaceRecord& face, const Handle(Geom_Plane) & plane) {
  const Grid uv(2 * std::max({std::abs(face.umin), std::abs(face.umax), std::abs(face.vmin), std::abs(face.vmax)}));
  const double scale = atlas.grid.scale / uv.scale;
  Check(std::isnormal(scale) && scale < atlas.goal / 65536.);
  atlas.trim.band = 512 + I(std::min(double(Q / 64), atlas.goal / (512 * scale)));
  const auto quad = Outline(face, uv, atlas.trim);
  const auto& ring = atlas.trim.ring;
  Net net;
  std::array<UV, 4> corners;
  if (quad) {
    for (int i = 0; i < 4; ++i) corners[i] = ring[2 * i];
    const auto turn = side(corners[0], corners[1], corners[2]);
    for (int i = 0; i < 4; ++i) {
      auto next = side(corners[i], corners[(i + 1) % 4], corners[(i + 2) % 4]);
      Check(next && (next > 0) == (turn > 0));
    }
    // Outside the endpoint band the straight loop and its closed quadrilateral have equal winding.
    const double charge = 8 * quad * scale;
    Check(charge < atlas.goal / 8);
    atlas.extra = I(std::ceil(charge));
    net.box = {0, Q, 0, Q};
  } else {
    auto& b = net.box;
    b = {Q, -Q, Q, -Q};
    for (auto p : ring) {
      b.u0 = std::min(b.u0, p.x);
      b.u1 = std::max(b.u1, p.x);
      b.v0 = std::min(b.v0, p.y);
      b.v1 = std::max(b.v1, p.y);
    }
    const auto pad = atlas.trim.band + 128;
    b.u0 -= pad;
    b.v0 -= pad;
    b.u1 += pad;
    b.v1 += pad;
    corners = {UV{b.u0, b.v0}, UV{b.u1, b.v0}, UV{b.u1, b.v1}, UV{b.u0, b.v1}};
  }
  std::array<Point, 4> points;
  atlas.grid.Position(XYZ(plane->Location()));
  for (int i = 0; i < 4; ++i) {
    const auto p = corners[i];
    Check(scale * std::max(std::abs(p.x), std::abs(p.y)) <= 4 * Q);
    points[i] = XYZ(plane->Value(p.x / uv.scale, p.y / uv.scale));
  }
  for (int i = 0; i <= 5; ++i)
    for (int j = 0; j <= 5; ++j)
      net.c[i][j] =
          atlas.grid.Position(Mix(Mix(points[0], points[1], i / 5.), Mix(points[3], points[2], i / 5.), j / 5.));
  atlas.Tile(net, quad != 0);
}
