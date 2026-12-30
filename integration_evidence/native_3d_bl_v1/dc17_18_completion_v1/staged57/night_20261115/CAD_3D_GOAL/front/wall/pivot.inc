
TEST_CASE("A CAD wall can keep a constrained center and change its sector", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  bool rim = false, locked = false;
  SECTION("replace the adverse wall chord") {}
  SECTION("lock the chord") { locked = true; }
  SECTION("refuse the new surface during commitment") { geom.force_reject_entity = true; }
  SECTION("unresolved outer cap edges freeze the only possible pivots") { rim = true; }
  const int n = rim ? 2 : 4;
  auto cells = BuildCylinderSingleApexMesh(n, n, -.025 * n, .025 * n, -.25 * n, .25 * n, geom.radius, true, geom);
  const Id c = 3 + n / 2 * (n + 2), a = c - n - 1, b = c + 1, d = a + 1;
  geom.feature_edges.insert({c - 1, c});
  if (!rim) {
    // Isolate the two-panel disk from competing center removals.
    geom.feature_edges.insert({{a, d}, {d, b}, {c, b}, {a, c}});
  }
  if (locked) geom.feature_edges.insert({a, b});
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  auto& center = geom.points.at(c);
  center.node.p = {geom.radius * std::cos(.024), geom.radius * std::sin(.024), -.24};
  center.binding.u = .024;
  center.binding.v = -.24;
  for (auto& [id, row] : cells)
    for (auto& node : row.cell.v)
      if (node.id == c) node = center.node;
  Mesh mesh(cells, false, opts);
  mesh.Check();
  const auto unresolved = UnresolvedSurfacePoints(cells);
  REQUIRE(std::binary_search(unresolved.begin(), unresolved.end(), a) == rim);
  REQUIRE(std::binary_search(unresolved.begin(), unresolved.end(), b) == rim);
  REQUIRE(HasEdge(mesh, a, b));
  REQUIRE_FALSE(HasEdge(mesh, d, c));
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.ImproveBLWall(geom, ids, 128, stats, nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  const bool pivot = !locked && !rim && !geom.force_reject_entity;
  CHECK(HasEdge(mesh, d, c) == pivot);
  CHECK(HasEdge(mesh, c - 1, c));
  CHECK(geom.Find(c) != nullptr);
  CHECK_FALSE(geom.in_trial);
}
