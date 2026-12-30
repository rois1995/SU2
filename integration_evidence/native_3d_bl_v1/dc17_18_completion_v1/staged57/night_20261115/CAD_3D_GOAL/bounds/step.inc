// Minimize the damped tangent-plane residual on the UV box. Clipping both coordinates
// independently leaves a spurious tangential force when the parameter lines are oblique.
inline void BoundNewtonStep(const FaceRecord& face, double u, double v, double a, double c, double d,
                            double b0, double b1, double& du, double& dv) {
  const double inf = std::numeric_limits<double>::infinity();
  const double lo_u = face.u_periodic ? -inf : face.umin - u;
  const double hi_u = face.u_periodic ? inf : face.umax - u;
  const double lo_v = face.v_periodic ? -inf : face.vmin - v;
  const double hi_v = face.v_periodic ? inf : face.vmax - v;
  if (du >= lo_u && du <= hi_u && dv >= lo_v && dv <= hi_v) return;

  // If the unconstrained optimum lies outside the box, a minimum is on one of its sides.
  double best = 0.;
  du = dv = 0.;
  auto consider = [&](double x, double y) {
    const double decrease = x*(2.*b0 - a*x - c*y) + y*(2.*b1 - d*y - c*x);
    if (decrease > best && std::isfinite(decrease)) {
      du = x;
      dv = y;
      best = decrease;
    }
  };
  if (!face.u_periodic)
    for (double x : {lo_u, hi_u}) consider(x, std::clamp((b1 - c*x)/d, lo_v, hi_v));
  if (!face.v_periodic)
    for (double y : {lo_v, hi_v}) consider(std::clamp((b0 - c*y)/a, lo_u, hi_u), y);
}
