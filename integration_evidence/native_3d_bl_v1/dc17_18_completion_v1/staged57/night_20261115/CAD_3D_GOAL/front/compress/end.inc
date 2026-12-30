// Both last increments are retained when the new point lies in the
// intersection of the prescribed tangent planes.
bool CommonEnd(Point a, Vec3 n, Point b, Vec3 m, Point& p) {
  const auto dx = Scale(Sub(b, a), .5);
  const auto u = Normalize(n), v = Normalize(m);
  const auto cosine = Dot(u, v);
  const auto tangent = Sub(v, Scale(u, cosine));
  const auto sine2 = Dot(tangent, tangent);
  if (!(sine2 > std::numeric_limits<double>::epsilon() && cosine > 0.)) return false;
  const auto alpha = -Dot(dx, u);
  const auto beta = (Dot(dx, v) - cosine * alpha) / sine2;
  p = Add(Add(a, dx), Add(Scale(u, alpha), Scale(tangent, beta)));
  const double scale = Norm(Sub(a, Point{})) + Norm(Sub(b, Point{})) + Norm(dx);
  return std::max(std::abs(Dot(Sub(p,a),u)), std::abs(Dot(Sub(p,b),v))) <=
         128. * std::numeric_limits<double>::epsilon() * scale;
}

struct EndStars {
  std::ofstream out;
  std::unordered_set<Id> focus;

  void Start(const WallSurfaceMesh& wall, const BLWallFrame& frame, const BLExtrusionResult& result, int rank) {
    std::ofstream pairs;
    if (!rank) {
      pairs.exceptions(std::ios::badbit | std::ios::failbit);
      pairs.open("pairs.csv");
      pairs << "a,b,wall_a,wall_b,k,ratio,x,y,z\n" << std::setprecision(17);
    }
    const auto& skin = result.outer_skin;
    const auto regular = [&](uint32_t v) {
      return !frame.crease_kind.at(v) && result.vertex_layers.at(v) > 1 &&
             (v >= wall.plane_normal.size() || Norm(wall.plane_normal[v]) == 0.);
    };
    for (const auto& t : wall.triangles) {
      for (unsigned j = 0; j < 3; ++j) {
        const auto i = t[j], k = t[(j+1)%3];
        if (k <= i || !regular(i) || !regular(k) || result.vertex_layers[i] != result.vertex_layers[k]) continue;
        const auto a = skin.coords.at(i), b = skin.coords.at(k);
        const auto side = Norm(Sub(wall.coords[i], wall.coords[k]));
        const auto d = Norm(Sub(a,b));
        if (!(d < side)) continue;
        Point p;
        if (!CommonEnd(a, frame.growth_dir[i], b, frame.growth_dir[k], p)) continue;
        if (!(std::max(Norm(Sub(p,a)),Norm(Sub(p,b))) < .5 * side)) continue;
        const auto u = skin.vertex_ids.at(i), v = skin.vertex_ids.at(k);
        focus.insert(u);
        focus.insert(v);
        if (!rank)
          pairs << u << ',' << v << ',' << wall.vertex_ids[i] << ',' << wall.vertex_ids[k] << ','
                << unsigned(result.vertex_layers[i]) << ',' << d / side << ',' << p.x << ',' << p.y << ',' << p.z << '\n';
      }
    }
    if (!rank) pairs.close();
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.open("ends-" + std::to_string(rank) + ".bin", std::ios::binary);
  }

  void Record(const OwnedCell& row, unsigned k, unsigned skin) {
    const auto& v = row.cell.v;
    if (!skin || std::none_of(v.begin(),v.end(),[&](const Node& n) { return focus.count(n.id); })) return;
    struct EndCell {
      Id id, v[4];
      Point p[4];
      std::array<double, 6> metric[4];
      uint32_t level;
      uint8_t skin, physical, reserved[2];
    };
    static_assert(sizeof(EndCell)==336);
    EndCell r{};
    r.id = row.cell.id;
    r.level = k;
    r.skin = uint8_t(skin);
    for (unsigned i = 0; i < 4; ++i) {
      r.v[i] = v[i].id;
      r.p[i] = v[i].p;
      const auto& t = row.sensor[i];
      r.metric[i] = {t.xx, t.xy, t.xz, t.yy, t.yz, t.zz};
      if (row.physical[i].present) r.physical |= uint8_t(1u << i);
    }
    out.write(reinterpret_cast<const char*>(&r), sizeof r);
  }
};
