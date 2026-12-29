// Gradient of signed six-volume minus the height-ratio bound times area and length.
struct MotionConstraint {
  std::array<Vec3,4> gradient;
  double value;
  double roundoff;
};

MotionConstraint OuterClearance(const std::array<Point,4>& p, double ratio) {
  MotionConstraint row{};
  const auto a = Sub(p[1],p[0]), b = Sub(p[2],p[0]), c = Sub(p[3],p[0]);
  auto& g = row.gradient;
  g[1] = Cross(b,c);
  g[2] = Cross(c,a);
  g[3] = Cross(a,b);
  g[0] = Scale(Add(Add(g[1],g[2]),g[3]),-1.);
  row.value = Dot(a,g[1]);
  double area = 0., length = 0., magnitude = 0.;
  unsigned opposite = 0, start = 0, finish = 0;
  Vec3 normal{};
  for (unsigned i = 0; i < 4; ++i) {
    magnitude = std::max({magnitude,std::abs(p[i].x),std::abs(p[i].y),std::abs(p[i].z)});
    for (unsigned j = i + 1; j < 4; ++j) {
      const auto edge = Norm(Sub(p[i],p[j]));
      if (edge > length) {
        start = i;
        finish = j;
        length = edge;
      }
    }
    const auto face = Cross(Sub(p[(i+2)%4],p[(i+1)%4]),Sub(p[(i+3)%4],p[(i+1)%4]));
    const auto size = Norm(face);
    if (size > area) {
      opposite = i;
      normal = Scale(face,1./size);
      area = size;
    }
  }
  row.roundoff = 32.*std::numeric_limits<double>::epsilon()*(magnitude+length)*length*length;
  if (!(area > 0. && length > 0.) || ratio == 0.) return row;
  row.value -= ratio*area*length;
  const std::array<unsigned,3> face{(opposite+1)%4,(opposite+2)%4,(opposite+3)%4};
  for (unsigned i = 0; i < 3; ++i) {
    const auto u = face[i], v = face[(i+1)%3], w = face[(i+2)%3];
    g[u] = Sub(g[u],Scale(Cross(Sub(p[v],p[w]),normal),ratio*length));
  }
  const auto along = Scale(Sub(p[start],p[finish]),ratio*area/length);
  g[start] = Sub(g[start],along);
  g[finish] = Add(g[finish],along);
  return row;
}
