
TEST_CASE("A CAD wall can keep a constrained center and change its sector", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  auto cells = BuildCylinderSingleApexMesh(2, 2, -.05, .05, -.5, .5, geom.radius, true, geom);
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  geom.feature_edges.insert({6, 7});
  bool pivot = true;
  SECTION("replace the adverse wall chord") {}
  SECTION("lock the chord") {
    geom.feature_edges.insert({4, 8});
    pivot = false;
  }
  SECTION("refuse the new surface during commitment") {
    geom.force_reject_entity = true;
    pivot = false;
  }
  auto& center = geom.points.at(7);
  center.node.p = {geom.radius * std::cos(.024), geom.radius * std::sin(.024), -.24};
  center.binding.u = .024;
  center.binding.v = -.24;
  for (auto& [id, row] : cells)
    for (auto& node : row.cell.v)
      if (node.id == 7) node = center.node;
  Mesh mesh(cells, false, opts);
  mesh.Check();
  REQUIRE(HasEdge(mesh, 4, 8));
  REQUIRE_FALSE(HasEdge(mesh, 5, 7));
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.ImproveBLWall(geom, ids, 128, stats, nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  CHECK(HasEdge(mesh, 5, 7) == pivot);
  CHECK(HasEdge(mesh, 6, 7));
  CHECK(geom.Find(7) != nullptr);
  CHECK_FALSE(geom.in_trial);
}
