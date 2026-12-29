TEST_CASE("A local 3D quality swap next to a rank cut preserves its exact footprint", "[.][NativeLocalQualityBorder]") {
  enum class Case { Plane, Fold, BothEnds, NewEdgeShared, Feature, Length };
  for (auto test : {Case::Plane, Case::Fold, Case::BothEnds, Case::NewEdgeShared, Case::Feature, Case::Length}) {
    CAPTURE(static_cast<int>(test));
    auto points = FlatKitePoints();
    for (auto& p : points) p.z += 1;
    if (test == Case::Fold) points[KiteD].z = std::nextafter(1., 2.);
    auto owned = BoundMesh(points, KiteCells, KiteMetric);
    std::set<Face> cut{{KiteA, KiteC, 4}};
    if (test == Case::BothEnds) cut.insert({KiteB, KiteC, 4});
    if (test == Case::NewEdgeShared) cut.insert({KiteA, KiteD, 4});
    for (auto& [id, row] : owned)
      for (unsigned k = 0; k < 4; ++k)
        if (cut.count(Key(FaceAt(row.cell, k)))) row.physical[k] = {};

    FlipGeometry geometry(owned, test == Case::Feature ? FlipGeometry::Mode::Feature : FlipGeometry::Mode::Accept);
    local::CoreOptions options;
    options.patch_only = true;
    options.surface_flips = test == Case::Length;
    options.closure = options.enable_surface_swap = !options.surface_flips;
    local::Mesh mesh(owned, true, options);
    local::IdSequence pids(100), cids(200);
    mesh.RunPass(pids, 100, false, options, &geometry);
    mesh.Check();
    mesh.WriteBack(owned, cids);

    CHECK(geometry.skin_changes == (test == Case::Plane ? 1 : 0));
    REQUIRE(owned.size() == 2);
    std::map<Face, unsigned> unbound;
    for (const auto& [id, row] : owned) {
      const auto& v = row.cell.v;
      CHECK(Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
      for (unsigned k = 0; k < 4; ++k) {
        const auto& p = points.at(v[k].id);
        CHECK((p.x == v[k].p.x && p.y == v[k].p.y && p.z == v[k].p.z));
        if (!row.physical[k].present) ++unbound[Key(FaceAt(row.cell, k))];
      }
    }
    const Face interior = test == Case::Plane ? Face{KiteC, KiteD, 4} : Face{KiteA, KiteB, 4};
    CHECK(unbound.size() == cut.size() + 1);
    CHECK(unbound.at(interior) == 2);
    for (const auto& f : cut) CHECK(unbound.at(f) == 1);
  }
}

