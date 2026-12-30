          if (world.rank == 0) {
            std::set<uint32_t> panels;
            for (auto v : t)
              if (step_active[v]) panels.insert(v_tris[v].begin(), v_tris[v].end());
            for (auto f : panels)
              for (auto v : front.triangles[f]) {
                const auto a = front.coords[v], b = cand_top[v];
                const auto middle = layer == 1 ? 0. : height_so_far[v] + .5 * actual_step[v];
                slab << layer << ',' << retry << ',' << ti << ',' << f << ',' << v << ',' << int(step_active[v])
                     << ',' << order[v] << ',' << middle << ',' << anchored[v] << ',' << actual_step[v]
                     << ',' << a.x << ',' << a.y << ',' << a.z << ',' << b.x << ',' << b.y << ',' << b.z;
                for (auto x : frame.growth_dir[v]) slab << ',' << x;
                slab << '\n';
              }
          }
