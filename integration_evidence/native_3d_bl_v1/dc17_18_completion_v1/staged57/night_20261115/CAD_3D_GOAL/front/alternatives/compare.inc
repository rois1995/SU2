        std::set<Id> held, prior;
        ++front::stamp;
        const auto initial = patch.ends.size();
        front::stats = {};
        const bool ok = front::LegacyMotion(world, vol_cells, patch, rejected, local_pids, cur_pos, du, min_vol_ratio,
                                             options.min_outer_tet_ratio, wall, step_active, fits_panel, prior);
        const auto old = front::stats;
        front::stats = {};
        const bool updated = front::CoordinateMotion(world, vol_cells, patch, rejected, local_pids, cur_pos, du,
                                                      min_vol_ratio, options.min_outer_tet_ratio, wall, step_active,
                                                      fits_panel, held);
        const auto& now = front::stats;
        const auto decision = [&](const std::set<Id>& stops) {
          size_t n = 0;
          for (auto v : stops) n += wall.id_to_index.count(v);
          return n;
        };
        std::ofstream trace("choices-" + std::to_string(world.rank) + ".csv", std::ios::app);
        trace << layer << ',' << retry << ',' << rejected.size() << ',' << initial << ',' << patch.ends.size()
              << ',' << ok << ',' << updated << ',' << (prior == held) << ',' << prior.size() << ',' << held.size()
              << ',' << decision(prior) << ',' << decision(held);
        for (const auto& counters : {old, now})
          trace << ',' << counters.steps << ',' << counters.rows << ',' << counters.empty << ',' << counters.unstable
                << ',' << counters.work << ',' << counters.failed << ',' << counters.clauses;
        trace << std::endl;
        if (updated) {
