  if (!frame.ridges.empty()) {
    front::ShareRidgeMetrics(world, frame, wall_sensor, res.wall_sensors);
    // The local first-row caps use rank-strided IDs. Reserve everything
    // above their high water mark for deterministic section changes.
    for (const auto& entry : staged) {
      next_cid = std::max(next_cid, entry.first);
      for (const auto& node : entry.second.cell.v) next_pid = std::max(next_pid, node.id);
    }
    next_cid = world.reduce<uint64_t>(next_cid, CPassiveComm::Op::MAX);
    next_pid = world.reduce<uint64_t>(next_pid, CPassiveComm::Op::MAX);
    front::Sections phase{wall, frame, specs, stations, order, wall_tri_binding, options.retain_tets,
                          res, st, staged, next_pid, next_cid, {}, {}, {}, {}, {}, {}, {}};
    phase.layout.Build(wall, frame.ridges, frame.crease_kind, res.wall_sensors);
    phase.open.resize(nv);
    for (size_t v = 0; v < nv; ++v) {
      const auto i = phase.layout.line[v];
      const bool constrained = v < wall.plane_normal.size() && Norm(wall.plane_normal[v]) > .5;
      phase.open[v] = i != UINT32_MAX && res.vertex_layers[v] > 1 && !constrained &&
                      height_so_far[v] * phase.layout.sector[i].opening >= 1.;
    }
    if (std::count(phase.open.begin(), phase.open.end(), uint8_t(1))) {
      rows::Local(world, [&]() {
        phase.Grow(height_so_far);
        phase.Join();
      });
      if (!front::SameBoundary(world, phase.entries)) {
        result.reason = "The change of BL sections left an unmatched oriented face.";
        return result;
      }
      std::unordered_map<Id, double> reduced;
      for (size_t i = 0; i < vol_cells.size(); ++i)
        if (min_vol_ratio[i] < options.min_outer_tet_ratio) reduced.emplace(vol_cells[i].cid, min_vol_ratio[i]);
      if (!front::Recover(world, phase, reduced, options.min_outer_tet_ratio)) {
        result.reason = "Cannot join the BL sections to the outer volume at positive clearance.";
        return result;
      }
      result.generated_tets += phase.generated;
    }
  }
