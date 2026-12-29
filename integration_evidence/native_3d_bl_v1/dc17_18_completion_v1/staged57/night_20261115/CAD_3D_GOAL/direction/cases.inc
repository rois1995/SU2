TEST_CASE("BL wall frames are local to the incident geometry", "[NativeLocalBL3D][FrameLocality]") {
  const std::vector<BLWallSpec> specs{{"WALL", 1.e-4, 1.2, .01, 1.3, 60., 1.e-6, 100.}};
  SECTION("A disconnected corner cannot switch smoothing on a cylinder") {
    auto wall = MakeConcaveCylinder(16, 3, .05, .1);
    const auto single = BuildBLWallFrame(wall, specs);
    const auto corner = MakeConcaveCorner(2, .1);
    const auto offset = uint32_t(wall.coords.size());
    for (auto p : corner.coords) {
      p.x += .5;
      wall.coords.push_back(p);
      wall.vertex_ids.push_back(Id(wall.coords.size()));
    }
    for (auto t : corner.triangles) {
      for (auto& i : t) i += offset;
      wall.triangles.push_back(t);
      wall.tri_spec.push_back(0);
    }
    wall.BuildIndex();
    const auto both = BuildBLWallFrame(wall, specs);
    REQUIRE(single.concave_crease_vertices == 0);
    REQUIRE(both.concave_crease_vertices > 0);
    for (unsigned i = 0; i < offset; ++i) {
      CHECK(single.growth_dir[i] == both.growth_dir[i]);
      CHECK(single.miter_scale[i] == both.miter_scale[i]);
    }
  }
  SECTION("The active clearance is independent of the spatial grid origin") {
    WallSurfaceMesh wall;
    AppendPlate(wall, 2, 2, 0., .1, 0., .1, 0., false, 0);
    AppendPlate(wall, 2, 2, 0., .1, 0., .1, .028, true, 0);
    const auto channel = BuildBLWallFrame(wall, specs);
    AppendPlate(wall, 1, 1, .5, .6, 0., .1, -.004, false, 0);
    const auto shifted = BuildBLWallFrame(wall, specs);
    for (size_t i = 0; i < channel.t_raw.size(); ++i) {
      CHECK(channel.t_raw[i] == Approx(.325 * .028));
      CHECK(shifted.t_raw[i] == channel.t_raw[i]);
    }
  }
  SECTION("Three sharp edges have a common choice independent of hash insertion order") {
    WallSurfaceMesh wall;
    wall.vertex_ids = {0, 1, 2, 3};
    wall.coords = {{0., 0., 0.}, {.1, 0., 0.}, {0., .1, 0.}, {0., 0., .1}};
    wall.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 1}};
    wall.tri_spec = {0, 0, 0};
    wall.BuildIndex();
    const auto first = BuildBLWallFrame(wall, specs);
    REQUIRE(first.crease_kind[0] == 2);
    std::reverse(wall.triangles.begin(), wall.triangles.end());
    wall.BuildIndex();
    const auto second = BuildBLWallFrame(wall, specs);
    CHECK(first.crease_dir[0] == second.crease_dir[0]);
    CHECK(first.growth_dir[0] == second.growth_dir[0]);
  }
}

