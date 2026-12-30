      if (obstacles) {
        std::vector<Id> local;
        for (size_t i : rejected)
          for (auto v : vol_cells[i].pts) local.push_back(local_pids[v]);
        const auto all = CPassiveComm::Allgatherv(local, nullptr, world.comm);
        if (!all.empty()) rows::Local(world, [&] {
          std::vector<uint8_t> support(local_pids.size()), flags(vol_cells.size());
          for (auto id : all) {
            const auto v = pid_to_local.find(id);
            if (v != pid_to_local.end()) support[v->second] = 1;
          }
          for (auto i : rejected) flags[i] = 1;
          for (auto i : patch.old) flags[i] = 2;
          for (size_t i = 0; i < vol_cells.size(); ++i) {
            const auto& t = vol_cells[i].pts;
            if (!(support[t[0]] || support[t[1]] || support[t[2]] || support[t[3]])) continue;
            struct Obstacle {
              Id cid;
              std::array<Id,4> ids;
              std::array<Point,4> before, after;
              double floor, ratio0, ratio1, clearance;
              uint32_t level, trial;
              uint8_t active, wall, fixed, slip, failed, used, positive, rank;
            } x{};
            static_assert(sizeof(x)==280);
            x.cid = vol_cells[i].cid;
            x.clearance = options.min_outer_tet_ratio;
            x.floor = layer == 1 ? 0. : min_vol_ratio[i];
            x.level = layer;
            x.trial = retry;
            x.rank = world.rank;
            x.failed = flags[i] == 1;
            x.used = flags[i] == 2;
            for (unsigned j = 0; j < 4; ++j) {
              const auto v = t[j], w = local_to_wall[v];
              x.ids[j] = local_pids[v];
              x.before[j] = cur_pos[v];
              x.after[j] = Add(cur_pos[v],du[v]);
              if (w != UINT32_MAX) {
                if (x.ids[j] != wall.vertex_ids.at(w)) throw std::logic_error("Changed BL support ID");
                x.wall |= 1u << j;
                if (step_active[w]) x.active |= 1u << j;
              }
              if (is_fixed[v]) x.fixed |= 1u << j;
              if (has_slip[v]) x.slip |= 1u << j;
            }
            const auto& a = x.before;
            const auto& b = x.after;
            x.ratio0 = TetHeightRatio(a[0],a[1],a[2],a[3]);
            x.ratio1 = TetHeightRatio(b[0],b[1],b[2],b[3]);
            x.positive = IsPositiveTet(b[0],b[1],b[2],b[3]);
            witness.write(reinterpret_cast<const char*>(&x),sizeof(x));
          }
        });
      }
