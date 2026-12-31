
TEST_CASE("A CAD wall can move a free center without admissible new diagonals", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  auto cells = BuildCylinderSingleApexMesh(2, 2, -.05, .05, -.5, .5, geom.radius, true, geom);
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  // The nonconsecutive chord lengths exceed the metric bound. The only
  // free vertex sits just inside one edge, away from the kernel center.
  const auto set = [&](Id id, double s, double z) {
    auto& bp = geom.points.at(id);
    const double u = s / geom.radius;
    bp.node.p = {geom.radius * std::cos(u), geom.radius * std::sin(u), z};
    bp.binding.u = u < 0 ? 2 * kPi + u : u;
    bp.binding.v = z;
  };
  const std::array<Id, 6> rim{3, 4, 8, 11, 10, 6};
  for (size_t j = 0; j < rim.size(); ++j) {
    const double theta = (j - 2.5) * kPi / 3.;
    set(rim[j], 1.1 * std::cos(theta), 1.1 * std::sin(theta));
    const auto [a, b] = std::minmax(rim[j], rim[(j + 1) % rim.size()]);
    geom.feature_edges.insert({a, b});
  }
  bool move = false, unresolved = false;
  SECTION("regular closed fan") { move = true; }
  SECTION("protected radius") { geom.feature_edges.insert({6, 7}); }
  SECTION("projection failed") { geom.force_proj_fail = true; }
  SECTION("outside the entity") { geom.force_reject_entity = true; }
  SECTION("no final pre-BL check") { opts.cad_wall = CADWallStage::Adapt; }
  SECTION("unresolved spoke") { unresolved = true; }
  if (unresolved) {
    set(7, .93, 0.);
  } else {
    // All spokes are within the bound, including those opposite the thin panel.
    set(3, -.875, -.35);
    set(4, 0., -1.42);
    set(8, .875, -.81);
    set(11, .875, .81);
    set(10, 0., 1.42);
    set(6, -.875, .35);
    set(7, .85, 0.);
  }
  // Place the two other perimeter points between their incident rim vertices.
  set(5, 1.1, -1.1);
  set(9, -1.1, 1.1);
  for (auto& [id, row] : cells)
    for (unsigned k = 0; k < 4; ++k) {
      auto& node = row.cell.v[k];
      if (node.id > 2) node = geom.points.at(node.id).node;
      row.sensor[k] = {.01, 0., 0., 1., 0., 1.};
    }
  const auto marked = UnresolvedSurfacePoints(cells);
  REQUIRE(std::binary_search(marked.begin(), marked.end(), Id(7)) == unresolved);
  for (size_t j = 0; j < rim.size(); ++j)
    for (size_t k = j + 2; k < rim.size() && k < j + rim.size() - 1; ++k) {
      const auto a = geom.points.at(rim[j]).node.p, b = geom.points.at(rim[k]).node.p;
      REQUIRE(std::hypot(a.y - b.y, a.z - b.z) > LongEdge);
    }
  Mesh mesh(cells, false, opts);
  mesh.Check();
  for (auto v : rim) REQUIRE(HasEdge(mesh, 7, v));
  IdSequence ids(11);
  PassStats stats;
  const auto old_count = geom.points.size();
  mesh.ImproveBLWall(geom, ids, 128, stats, nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  CHECK(geom.points.size() == old_count);
  CHECK_FALSE(geom.in_trial);
  CHECK((geom.Find(7) == nullptr) == move);
  for (auto v : rim) CHECK(geom.Find(v) != nullptr);
  if (move) {
    const auto& center = geom.points.rbegin()->second;
    CHECK(center.node.id > 11);
    CHECK(std::abs(center.node.p.y) < .85);
    CHECK(std::abs(std::hypot(center.node.p.x, center.node.p.y) - geom.radius) < 1.e-12);
    for (auto v : rim) CHECK(HasEdge(mesh, v, center.node.id));
  }
}
