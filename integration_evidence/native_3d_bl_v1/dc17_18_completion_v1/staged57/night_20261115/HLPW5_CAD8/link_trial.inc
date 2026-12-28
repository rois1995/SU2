// Test input for the exact saved six-cell example. No link search in the solver.
      if (best_apex == 0) {
        std::ifstream in("link.dat");
        in.exceptions(std::ios::badbit | std::ios::failbit);
        Id a, b;
        size_t before, after;
        in >> a >> b >> before >> after;
        if (ec.key[0] == a && ec.key[1] == b) {
          using Key = std::array<Id, 4>;
          auto read = [&]() {
            Key ids;
            for (Id& v : ids) in >> v;
            return ids;
          };
          std::set<Key> current;
          for (auto sc : star) {
            Key ids;
            for (unsigned j = 0; j < 4; ++j) ids[j] = mesh_.points_[mesh_.cells_[sc].vertices[j]].node.id;
            std::sort(ids.begin(),ids.end());
            current.insert(ids);
          }
          if (current.size() != before || !after || after > SU2Native3D::MaximumReplacementCells)
            throw std::runtime_error("Unexpected cavity size");
          for (size_t i = 0; i < before; ++i) {
            Key ids = read();
            std::sort(ids.begin(),ids.end());
            if (!current.erase(ids)) throw std::runtime_error("Unexpected old cell");
          }
          double sum = 0;
          for (size_t i = 0; i < after; ++i) {
            const Key ids = read();
            Cell cell;
            cell.id = before + i;
            for (unsigned j = 0; j < 4; ++j) cell.v[j] = {ids[j],star_pts.at(ids[j])};
            const auto &p = cell.v[0].p, &q = cell.v[1].p, &r = cell.v[2].p, &s = cell.v[3].p;
            if (SU2Native3D::Orientation(p,q,r,s) <= 0 || CADTetRatio(p,q,r,s) < min_tet_ratio)
              throw std::runtime_error("Unexpected nonpositive or thin trial");
            sum += tet_vol6(p,q,r,s);
            best_cells.push_back(cell);
          }
          if (std::abs(sum / 6.0 - shell_vol) > 1e-6 * std::max(1.0, shell_vol))
            throw std::runtime_error("Wrong cavity volume");
          for (const auto& sf : new_shell)
            if (sf.is_phys) best_surf.push_back({sf.out,sf.facet});
          // Sentinel only. The existing proposal path consumes best_cells and best_surf below.
          best_apex = a;
          std::cout << "PRIVATE_LINK trial cells=" << before << " to " << after << std::endl;
        }
      }
