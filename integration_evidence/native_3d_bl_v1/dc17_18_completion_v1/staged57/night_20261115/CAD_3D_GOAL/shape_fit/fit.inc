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
