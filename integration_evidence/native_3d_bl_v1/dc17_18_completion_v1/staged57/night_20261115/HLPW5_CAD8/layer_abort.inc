// Append to the stock CNativeLocalBL3D_tests.cpp in a private test translation unit.
TEST_CASE("BL growth distinguishes layer 2 retry exhaustion from a thickness stop", "[LayerAbort]") {
  World world;
  constexpr unsigned nx = 72;
  WallSurfaceMesh wall;
  AppendPlate(wall, nx, 1, 0, nx * .05, 0, .05, 0, false, 0);
  Owned base;
  BLMultiStitchOptions opt;
  opt.max_layers = 2;
  const Id nv = wall.coords.size();
  // Kuhn simplices in a sheared strip. The cap is fixed at .035, two grid spacings downstream.
  constexpr unsigned faces[6][2] = {{1, 2}, {2, 3}, {3, 7}, {7, 4}, {4, 5}, {5, 1}};
  for (unsigned i = 0; i < nx; ++i) {
    if (int(i % world.size) != world.rank) continue;
    const unsigned bottom[4] = {i, i + 1, i + nx + 2, i + nx + 1};
    for (unsigned t = 0; t < 6; ++t) {
      auto& row = base[i * 6 + t + 1];
      row.cell.id = i * 6 + t + 1;
      const unsigned order[4] = {0, faces[t][0], faces[t][1], 6};
      for (unsigned k = 0; k < 4; ++k) {
        const unsigned j = bottom[order[k] % 4];
        auto& node = row.cell.v[k];
        node = {wall.vertex_ids[j], wall.coords[j]};
        if (order[k] >= 4) {
          node.p.x += .10;
          node.p.z = .035;
          node.id += nv;
          opt.fixed_boundary_ids.insert(node.id);
        }
        row.sensor[k] = {100., 0., 0., 100., 0., 100.};
      }
      row.sensor_present = true;
      const auto& v = row.cell.v;
      REQUIRE(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
      if (t < 2) {
        row.physical[3].present = true;
        row.physical[3].facet = row.cell.id;
      }
    }
  }
  const std::vector<BLWallSpec> specs{{"WALL", .01, 1.2, .022, 1.3, 60., 1e-6, 100.}};
  auto frame = BuildBLWallFrame(wall, specs);
  for (unsigned trial = 0; trial < 3; ++trial) {
    auto volume = base;
    frame.t_loc.assign(nv, trial == 1 ? .01 : .022);
    // One stopped column tilts the face into the next cap cell, propagating the stop to the right.
    if (trial == 2) frame.t_loc[0] = frame.t_loc[nx + 1] = .01;
    const auto r = ExtrudeAndStitchBLMultiLayer(world, volume, wall, frame, specs, 2 * nv + 10, 6 * nx + 10, opt);
    CAPTURE(trial, r.reason, r.extrusion.stopped_by_validity, r.extrusion.layers_built);
    if (trial < 2) {
      REQUIRE(r.valid);
      CHECK(r.extrusion.layers_built == 2 - trial);
      CHECK(r.extrusion.stopped_by_validity == 0);
    } else {
      CHECK_FALSE(r.valid);
      CHECK_FALSE(r.extrusion.valid);
      CHECK_FALSE(r.stitch.valid);
      CHECK(r.extrusion.layers_built == 1);
      CHECK(r.reason.find("layer 2") != std::string::npos);
      CHECK(r.reason.find("retry") != std::string::npos);
      CHECK(volume.size() == base.size());
    }
  }
}
