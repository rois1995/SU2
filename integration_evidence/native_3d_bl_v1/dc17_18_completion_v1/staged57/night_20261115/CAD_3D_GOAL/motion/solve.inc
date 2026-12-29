      // Reduce the linearized violations together in the assembled elastic norm.
      struct ActiveRow {
        size_t cell;
        std::array<Vec3,4> gradient;
        double deficit, inverse;
      };
      std::vector<size_t> rejected;
      std::vector<ActiveRow> constraints;
      for (unsigned sweep = 0; ; ++sweep) {
        rejected.clear();
        for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
          const auto& t = vol_cells[ci].pts;
          const auto point = [&](unsigned j) { return Add(cur_pos[t[j]],du[t[j]]); };
          if (!is_valid_pushed_tet(ci,point(0),point(1),point(2),point(3))) rejected.push_back(ci);
        }
        const auto bad = world.reduce<uint64_t>(rejected.size(),CPassiveComm::Op::SUM);
        if (bl_diag_on && !world.rank && (bad || sweep))
          std::cout << "MOTION layer=" << layer << " retry=" << retry << " sweep=" << sweep << " bad=" << bad << std::endl;
        if (!bad || sweep == 12) break;

        std::fill(acc_sum.begin(),acc_sum.end(),Vec3{});
        constraints.clear();
        for (const size_t ci : rejected) {
          const auto& t = vol_cells[ci].pts;
          std::array<Point,4> p;
          for (unsigned j = 0; j < 4; ++j) p[j] = Add(cur_pos[t[j]],du[t[j]]);
          auto row = OuterClearance(p,layer == 1 ? 0. : min_vol_ratio[ci]);
          double squared = 0.;
          for (unsigned j = 0; j < 4; ++j) {
            auto& g = row.gradient[j];
            g = tangent(t[j],g);
            squared += Dot(g,g)/diagonal[t[j]];
          }
          if (!(squared > 0.)) continue;
          const double deficit = std::max(0.,-row.value)+row.roundoff;
          constraints.push_back({ci,row.gradient,deficit,1./squared});
          for (unsigned j = 0; j < 4; ++j) {
            auto& correction = acc_sum[t[j]];
            correction = Add(correction,Scale(row.gradient[j],deficit/squared));
          }
        }
        sync_motion();
        for (size_t i = 0; i < n_local; ++i) direction[i] = Scale(tangent(i,acc_sum[i]),1./diagonal[i]);

        // Exact line step for the active linearized rows, with each equation counted only by its owner.
        double numerator = 0., denominator = 0.;
        for (const auto& row : constraints) {
          const auto& t = vol_cells[row.cell].pts;
          double change = 0.;
          for (unsigned j = 0; j < 4; ++j) change += Dot(row.gradient[j],direction[t[j]]);
          numerator += row.inverse*row.deficit*change;
          denominator += row.inverse*change*change;
        }
        numerator = global_sum(numerator);
        denominator = global_sum(denominator);
        if (!(numerator > 0. && denominator > 0.)) break;
        const double alpha = numerator/denominator;
        if (!std::isfinite(alpha)) throw std::runtime_error("Non-finite constrained displacement");
        for (size_t i = 0; i < n_local; ++i)
          if (local_to_wall[i] == UINT32_MAX && !is_fixed[i])
            du[i] = Add(du[i],Scale(direction[i],alpha));
      }
