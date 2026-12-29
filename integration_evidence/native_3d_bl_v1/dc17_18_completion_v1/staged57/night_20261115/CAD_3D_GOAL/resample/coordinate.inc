// Private single-event replay. Keep the layout of the installed Mesh and CoreOptions unchanged.
namespace SU2NativeLocal3D {
namespace study {


static Vector Offset(const BLWallFrame& frame, const Growth& plan, size_t i) {
  const double h = std::min(plan.height.at(i), frame.h0_loc.at(i)), miter = frame.miter_scale.at(i);
  const double distance = h * miter + (plan.height.at(i) - h) * std::min(miter, 2.85);
  return Scale(frame.growth_dir.at(i), distance);
}

void Plan(World& world, const Owned& working, const WallSurfaceMesh& wall,
          const std::vector<BLWallSpec>& specs, const std::vector<WallH0Sample>* samples) {
  const auto alt = samples ? WallVertexAltitudes(world, working, wall) : std::vector<double>{};
  const auto frame = BuildBLWallFrame(wall, specs, samples, samples ? &alt : nullptr);
  const Growth plan(wall, frame, specs, 48);
  const auto normal = Normals(wall, frame, specs);
  shift.clear();
  created.clear();
  for (size_t i = 0; i < wall.vertex_ids.size(); ++i) {
    if (!plan.end[i]) throw std::runtime_error("Missing predicted first layer");
    const auto growth = specs[frame.vertex_spec[i]].growth;
    const auto size = std::max(5.e-4, 2. * frame.h0_loc.at(i) * std::pow(growth, double(plan.end[i] - 1)));
    shift.emplace(wall.vertex_ids[i], End{Offset(frame, plan, i), normal[i], size});
  }
}

void Release() {
  decltype(shift)().swap(shift);
  decltype(created)().swap(created);
}

void Interpolate(Id a, Id b, Id point) {
  const auto left = shift.find(a), right = shift.find(b);
  if (left == shift.end() || right == shift.end()) return;
  const auto& x = left->second;
  const auto& y = right->second;
  const auto axis = Add(x.normal, y.normal);
  if (!(Norm(axis) > 0.)) throw std::runtime_error("Opposite normals at a forecast edge");
  const End end{Scale(Add(x.offset, y.offset), .5), Normalize(axis), .5 * (x.h + y.h)};
  shift[point] = end;
  created.push_back({point, end});
}

double Demand(const PointRow& a, const PointRow& b, double length) {
  const auto left = shift.find(a.node.id), right = shift.find(b.node.id);
  if (left == shift.end() || right == shift.end()) return length;
  auto x = a, y = b;
  x.node.p = Add(x.node.p, left->second.offset);
  y.node.p = Add(y.node.p, right->second.offset);
  const double diagonal = std::hypot(1., std::max(length, Mesh::TrialLength(x, y)));
  Constrain(x.tensor, left->second.normal, left->second.h);
  Constrain(y.tensor, right->second.normal, right->second.h);
  return std::max(diagonal, Mesh::TrialLength(x, y));
}

std::vector<Vector> Normals(const WallSurfaceMesh& wall, const BLWallFrame& frame, const std::vector<BLWallSpec>& specs) {
  const Growth plan(wall, frame, specs, 48);
  std::vector<Vector> normal(wall.coords.size(), Vector{});
  auto predicted = wall.coords;
  for (size_t i = 0; i < predicted.size(); ++i) predicted[i] = Add(wall.coords[i], Offset(frame, plan, i));
  for (const auto& t : wall.triangles) {
    const auto a = predicted[t[0]], b = predicted[t[1]], c = predicted[t[2]];
    const auto area = Cross(Sub(b, a), Sub(c, a));
    for (auto v : t) normal[v] = Add(normal[v], area);
  }
  for (auto& n : normal) {
    if (!(Norm(n) > 1e-30)) throw std::runtime_error("Indeterminate normal on the predicted skin");
    n = Normalize(n);
  }
  return normal;
}

void Constrain(Tensor& t, const Vector& n, double h) {
  // For M=LL^T the squared dual length of n is |L^-1 n|^2.
  const double a = std::sqrt(t.xx), b = t.xy / a, c = t.xz / a;
  const double d = std::sqrt(t.yy - b * b), e = (t.yz - b * c) / d;
  const double f = std::sqrt(t.zz - c * c - e * e);
  const double u = n[0] / a, v = (n[1] - b * u) / d, w = (n[2] - c * u - e * v) / f;
  const double dual = u * u + v * v + w * w;
  if (!(dual > 0) || !std::isfinite(dual)) throw std::runtime_error("Invalid base metric for transition");
  const double gain = std::max(0., 1. / (h * h) - 1. / dual);
  t.xx += gain * n[0] * n[0];
  t.xy += gain * n[0] * n[1];
  t.xz += gain * n[0] * n[2];
  t.yy += gain * n[1] * n[1];
  t.yz += gain * n[1] * n[2];
  t.zz += gain * n[2] * n[2];
}
}  // namespace study
}  // namespace SU2NativeLocal3D
