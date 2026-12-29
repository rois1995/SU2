  using namespace coverage;
  static_assert(sizeof(Net) == 896, "Unexpected grid layout");
  Row check{};
  check[3] = {13, 0, 0};
  check[4] = {88, 0, 0};
  check[5] = {100, 0, 0};
  if (!InChordBand(check, 0)) throw std::logic_error("Nonuniform line");
  check[3][1] = -2;
  if (InChordBand(check, 9) || !InChordBand(check, 10)) throw std::logic_error("Offset witness");
  check[3] = {-2,0,0};
  if (InChordBand(check, 9) || !InChordBand(check, 10)) throw std::logic_error("Endpoint witness");
  std::reverse(check.begin(),check.end());
  if (InChordBand(check, 9) || !InChordBand(check, 10)) throw std::logic_error("Reversed witness");
  std::ifstream in(argv[2]);
  const Grid grid(2435.);
  const BVH tree(Targets(1));
  int id, count = 0, supported = 0, outside = 0, unknown = 0, failed = 0;
  size_t inner = 0, edge = 0, work = 0;
  double tol;
  while (in >> id >> tol) {
    ++count;
    auto f = TopoDS::Face(faces(id + 1));
    FaceRecord rec{f, BRep_Tool::Surface(f), 0, 0, 0, 0};
    BRepTools::UVBounds(f, rec.umin, rec.umax, rec.vmin, rec.vmax);
    Atlas a(grid, tree, grid.Radius(.005));
    a.radius = grid.Radius(tol);
    auto label = std::to_string(id);
    a.out.exceptions(std::ios::badbit | std::ios::failbit);
    a.out.open("net-" + label + ".bin", std::ios::binary);
    bool ok = false;
    try {
      if (auto s = Handle(Geom_BSplineSurface)::DownCast(rec.surface))
        Spline(a, rec, s);
      else if (auto p = Handle(Geom_Plane)::DownCast(rec.surface))
        Plane(a, rec, p);
      else
        throw Incomplete{};
      Check(a.inside_count > 0 && a.uv_scale > 0 && a.largest_roundoff < Reserve / 2);
      ++supported;
      ok = true;
    } catch (const Incomplete&) {
      std::cout << "unsupported face " << id << " at " << last_line << std::endl;
    }
    a.out.close();
    a.out.open("trim-" + label + ".bin", std::ios::binary);
    a.write(grid.scale); a.write(a.uv_scale); a.write(a.goal); a.write(a.radius); a.write(a.extra); a.write(a.trim.band);
    a.write(uint64_t(a.trim.ring.size())); a.write(uint64_t(a.trim.gaps.size())); a.write(uint64_t(a.roots));
    for (auto v : a.trim.ring) a.write(v);
    for (auto b : a.trim.gaps) a.write(b);
    a.write(uint64_t(a.trim.holes.size()));
    for (const auto& hole : a.trim.holes) {
      a.write(hole.band);
      a.write(uint64_t(hole.ring.size()));
      a.write(uint64_t(hole.gaps.size()));
      for (auto v : hole.ring) a.write(v);
      for (auto b : hole.gaps) a.write(b);
    }
    a.out.close();
    std::cout << "face " << id << " ready " << ok << " tol " << tol << " spans " << a.roots << " full " << a.full_count
              << " trim " << a.trim.ring.size() << " holes " << a.trim.holes.size() << " gaps " << a.trim.gaps.size() << " comparisons " << a.baseline_checks
              << " eval " << a.edge_samples << " max_delta " << a.largest_roundoff << " inner " << a.inside_count
              << " boundary " << a.boundary << " work " << a.splits << std::endl;
    BRepTopAdaptor_FClass2d classifier(f, 1.e-7);
    int ordinal = 0;
    for (TopExp_Explorer it(f, TopAbs_EDGE); it.More(); it.Next(), ++ordinal) {
      const auto& edge = TopoDS::Edge(it.Current());
      Bnd_Box2d box;
      BRepTools::AddUVBounds(f, edge, box);
      double lo, hi;
      const auto curve = BRep_Tool::CurveOnSurface(edge, f, lo, hi);
      if (box.IsVoid() || curve.IsNull() || !std::isfinite(lo) || !std::isfinite(hi)) {
        ++failed;
        continue;
      }
      for (double t : {lo, .5 * (lo + hi), hi}) {
        const auto p = curve->Value(t);
        const auto st = classifier.Perform(p);
        if (st == TopAbs_IN || st == TopAbs_ON) continue;
        outside += st == TopAbs_OUT;
        unknown += st != TopAbs_OUT;
        const auto x = rec.surface->Value(p.X(), p.Y());
        const I u = std::llround(p.X() * a.uv_scale), v = std::llround(p.Y() * a.uv_scale);
        const int cls = ok ? a.trim.classify({u,u,v,v}) : 2;
        std::cout << std::setprecision(17) << "trim_sample " << id << " edge " << ordinal << " state " << int(st)
                  << " site " << (t == lo ? "start" : t == hi ? "end" : "mid") << " enclosure " << cls
                  << " xyz " << x.X() << ' ' << x.Y() << ' ' << x.Z() << std::endl;
      }
    }
    inner += a.inside_count;
    edge += a.boundary;
    work += a.splits;
  }
  std::cout << "domains " << supported << '/' << count << " interior " << inner << " uncertain " << edge
            << " splits " << work << " OUT " << outside << " unknown " << unknown << " failed " << failed << std::endl;
  return count == 27 && supported == count && in.eof() && failed == 0 ? 0 : 1;
}
