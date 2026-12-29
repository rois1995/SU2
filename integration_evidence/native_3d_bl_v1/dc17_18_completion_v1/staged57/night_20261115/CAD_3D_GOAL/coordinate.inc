// Private single-event replay. Keep the layout of the installed Mesh and CoreOptions unchanged.
namespace SU2NativeLocal3D {
namespace study {
static thread_local std::unordered_map<Id, Vector> shift;

static Vector Offset(const BLWallFrame& frame, size_t i) {
  const double h = frame.h0_loc.at(i), miter = frame.miter_scale.at(i);
  const double distance = h * miter + (frame.t_loc.at(i) - h) * std::min(miter, 2.85);
  return Scale(frame.growth_dir.at(i), distance);
}

void Plan(World& world, const Owned& working, const SU2Native3D::PlanarReference& ref,
          const std::unordered_map<int, uint32_t>& markers, const std::vector<BLWallSpec>& specs,
          const std::vector<WallH0Sample>* samples) {
  const auto wall = ExtractWallSurfaceFromOwned(world, working, ref, markers);
  const auto alt = samples ? WallVertexAltitudes(world, working, wall) : std::vector<double>{};
  const auto frame = BuildBLWallFrame(wall, specs, samples, samples ? &alt : nullptr);
  shift.clear();
  for (size_t i = 0; i < wall.vertex_ids.size(); ++i)
    shift.emplace(wall.vertex_ids[i], Offset(frame, i));
}

void Release() { decltype(shift)().swap(shift); }

void Interpolate(Id a, Id b, Id point) {
  const auto left = shift.find(a), right = shift.find(b);
  if (left != shift.end() && right != shift.end())
    shift[point] = Scale(Add(left->second, right->second), 0.5);
}

double Demand(const PointRow& a, const PointRow& b, double length) {
  const auto left = shift.find(a.node.id), right = shift.find(b.node.id);
  if (left == shift.end() || right == shift.end()) return length;
  auto x = a, y = b;
  x.node.p = Add(x.node.p, left->second);
  y.node.p = Add(y.node.p, right->second);
  return std::hypot(1., std::max(length, Mesh::TrialLength(x, y)));
}

std::vector<Vector> Normals(const WallSurfaceMesh& wall, const BLWallFrame& frame) {
  std::vector<Vector> normal(wall.coords.size(), Vector{});
  auto predicted = wall.coords;
  for (size_t i = 0; i < predicted.size(); ++i) predicted[i] = Add(wall.coords[i], Offset(frame, i));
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
