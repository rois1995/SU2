struct Audit {
  double begin = 0., forward = 0., reverse = 0., before = 0., after = 0., build = 0.;
  size_t calls = 0, differences = 0, indices = 0, largest = 0, bytes = 0;
};
Audit audit;

static void Stress() {
  WallBucket::Triangles tris;
  std::vector<AABB> boxes;
  WallBucket bucket;
  for (int i = 0; i < 128; ++i) {
    // Repeated triangles in distinct leaves, and a shared edge every other triangle.
    const double x = (19 * i % 64) / 2, z = (i % 5 == 0 ? 1.e-7 : 0.);
    const Point a{x, 0., z}, b{x + 1., 0., z}, c{x, 1., z};
    tris.push_back({a, b, c});
    boxes.push_back({x, 0., z, x + 1., 1., z, true});
    bucket.ids.push_back(i);
  }
  bucket.Build(boxes, 0, tris.size());
  size_t cases=0;
  auto compare=[&](Point q, double bound) {
    double d=bound, best=bound;
    int selected=-1, ref=-1;
    for (size_t j=0; j<tris.size(); ++j) {
      if (boxes[j].MinDistSq(q)>=d) continue;
      const auto& t=tris[j];
      const double v=PointToTriangleDistSq(q,t[0],t[1],t[2]);
      if (v<d) {d=v; ref=int(j);}
    }
    bucket.Nearest(q,boxes,tris,best,selected);
    if (selected!=ref || best!=d) throw std::runtime_error("Triangle witness changed in test");
    ++cases;
    return best;
  };
  for (int i=-6; i<=132; ++i)
    for (int j=-2; j<=6; ++j)
      for (double z : {0., 1.e-7, 1., -1.}) {
        const Point p{i*.25,j*.25,z};
        const double min=compare(p,std::numeric_limits<double>::infinity());
        compare(p,min);
        compare(p,std::nextafter(min,std::numeric_limits<double>::infinity()));
      }
  std::cout<<"triangle controls="<<cases<<std::endl;
}
