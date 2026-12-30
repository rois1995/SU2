struct Bound {
  std::array<size_t, 4> site;
  double ratio, margin = 0., norm = 0.;
  unsigned count = 4;
  Vec3 direction{};

  MotionConstraint Evaluate(const std::vector<Point>& points) const {
    if (count == 4) return OuterClearance({points[site[0]], points[site[1]], points[site[2]], points[site[3]]}, ratio);
    const auto a = points[site[0]], b = points[site[1]];
    MotionConstraint c{};
    c.value = Dot(Sub(b, a), direction) - ratio;
    c.gradient[0] = Scale(direction, -1.);
    c.gradient[1] = direction;
    c.roundoff = 32. * std::numeric_limits<double>::epsilon() * (Norm(Sub(a, Point{})) + Norm(Sub(b, Point{})));
    return c;
  }

  // Use the smaller of the nominal normal step and the element span
  // as the length scale of a layer. Leave stationary cells untouched.
  void LayerClearance(const std::vector<Point>& points, const std::vector<Variable>& variables, double floor) {
    double step = std::numeric_limits<double>::infinity(), span = 0.;
    for (unsigned j = 0; j < 4; ++j) {
      const auto length = variables[site[j]].scale;
      if (length > 0.) step = std::min(step, length);
      for (unsigned k = 0; k < j; ++k)
        span = std::max(span, Norm(Sub(points[site[j]], points[site[k]])));
    }
    if (!std::isfinite(step) || !(span > 0.)) return;
    const auto a = points[site[0]], b = points[site[1]], c = points[site[2]], d = points[site[3]];
    ratio = floor * std::min(1., step / span);
    if (Dot(Sub(b, a), Cross(Sub(c, a), Sub(d, a))) > 0.)
      ratio = std::min(ratio, .5 * TetHeightRatio(a, b, c, d));
  }

  // Retain positive separation along the original chord of the sector.
  static Bound Chord(size_t u, size_t v, const std::vector<Point>& points) {
    const auto dx = Sub(points[v], points[u]);
    const double length = Norm(dx);
    if (!(length > 0.)) throw std::logic_error("Null BL sector chord");
    return {{u, v}, .5 * length, 0., 0., 2, Scale(dx, 1. / length)};
  }
};
