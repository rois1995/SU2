Vec3 Sub(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 Sub(Vec3 a, Vec3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 Add(Vec3 a, Vec3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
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
double TensorQuadForm(const Tensor& t, Vec3 v) {
  return t.xx * v[0] * v[0] + 2.0 * t.xy * v[0] * v[1] + 2.0 * t.xz * v[0] * v[2] +
         t.yy * v[1] * v[1] + 2.0 * t.yz * v[1] * v[2] + t.zz * v[2] * v[2];
}
double ColumnStep(double step, double remaining) {
  if (remaining <= 1.e-15 || remaining < .25 * step) return 0.;
  return std::min(step, remaining);
}
void BuildTangentBasis(Vec3 n, Vec3& e1, Vec3& e2) {
  const Vec3 ref = (std::abs(n[0]) < 0.8) ? Vec3{1.0, 0.0, 0.0} : Vec3{0.0, 1.0, 0.0};
  e1 = Normalize(Cross(n, ref));
  e2 = Normalize(Cross(n, e1));
}
