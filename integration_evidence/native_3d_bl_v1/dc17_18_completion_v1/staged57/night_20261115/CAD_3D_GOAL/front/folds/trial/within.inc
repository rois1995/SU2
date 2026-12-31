// Connectivity and valence are fixed. Inherited obtuse angles may improve in stages.
// Do not create a new violation on a panel that already satisfies the angle bound.
bool WallPlacementWithin(const std::vector<PointRow>& points, const std::vector<Face>& before, Slot to,
                         double limit, double cosine) {
  const Slot from = before.front()[0];
  std::set<Slot> rim;
  std::vector<Face> after;
  double old_min = cosine, new_min = cosine;
  const auto point = [&](Slot v) { return Coordinates(points[v].node.p); };
  for (const auto& t : before) {
    const auto a = t[1], b = t[2];
    const auto u = MinTriangleCosMetric(points[from], points[a], points[b]);
    const auto v = MinTriangleCosMetric(points[to], points[a], points[b]);
    if (u >= cosine && v < cosine) return false;
    old_min = std::min(old_min, u);
    new_min = std::min(new_min, v);
    const auto normal = [&](Slot p) { return Cross(Sub<3>(point(a), point(p)), Sub<3>(point(b), point(p))); };
    const auto n = normal(from), m = normal(to);
    if (!(Dot<3>(n, m) >= 0.7071067811865475 * std::sqrt(Dot<3>(n, n) * Dot<3>(m, m)))) return false;
    rim.insert(a);
    after.push_back({to, a, b});
  }
  if (new_min < old_min || (old_min < cosine && new_min == old_min)) return false;
  double maximum = 0.;
  return ReverseWithin(points, {from, to}, before, after, rim, rim, limit, maximum);
}
