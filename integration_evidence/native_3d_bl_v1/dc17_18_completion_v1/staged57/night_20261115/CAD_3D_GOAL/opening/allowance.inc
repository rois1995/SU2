  // Bound the available width along the original edge at common depth s.
  // Unequal depths can lose at most the inward speed times the slope allowance.
  const auto opening = [&](uint32_t u, uint32_t v, double length) {
    const auto along = Scale(Sub(wall.coords[v], wall.coords[u]), 1. / length);
    const auto speed = [&](uint32_t p, double projection) {
      const auto m = frame.miter_scale[p];
      return std::min(m * projection, std::min(m, 2.85) * projection);
    };
    const auto a = speed(u, -Dot(along, frame.growth_dir[u]));
    const auto b = speed(v, Dot(along, frame.growth_dir[v]));
    const double reserve = 1. + kThicknessSlopeLimit * std::min({0., a, b});
    return std::pair<double, double>{std::max(0., reserve) * length, std::max(0., a + b)};
  };
  auto cap = [&](uint32_t u, uint32_t v, double length, double other) {
    const auto& sp = specs[frame.vertex_spec[v]];
    const double divisor = std::max(sp.growth - 1., 0.05);
    const auto previous = std::max(0.10 * sp.thickness, 1.5 * length / divisor);
    if (!(length > 0.)) return sp.thickness;
    const auto [width, rate] = opening(u, v, length);
    if (!(rate > 0. && width > 0.)) return previous;
    const double bound = 1.5 * (width + rate * other) / divisor;
    if (1.5 * rate >= divisor) return std::max(previous, bound);
    return std::max(previous, std::min(bound, 1.5 * width / (divisor - 1.5 * rate)));
  };
  for (uint32_t v = 0; v < nv; ++v) {
    for (auto u : v_nbrs[v]) {
      const auto limit = cap(u, v, Norm(Sub(wall.coords[v], wall.coords[u])), frame.t_raw[v]);
      frame.t_raw[v] = std::min(frame.t_raw[v], limit);
    }
  }
  frame.t_loc = frame.t_raw;
  propagate(frame.t_loc, [&](uint32_t u, uint32_t w, double thickness, double length) {
    const auto bound = std::min(thickness + kThicknessSlopeLimit * length, cap(u, w, length, thickness));
    return std::max(frame.h0_loc[w], bound);
  });
  for (uint32_t v = 0; v < nv; ++v)
    frame.rows[v] = AnalyticBLRows(frame.h0_loc[v], specs[frame.vertex_spec[v]].growth, frame.t_loc[v]);
