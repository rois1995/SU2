      // The front is prescribed. Correct only the free part of an inadmissible displacement.
      size_t trials = 0, constrained = 0;
      for (int it = 0; it < 12; ++it) {
        std::fill(acc_sum.begin(), acc_sum.end(), Vec3{});
        std::fill(acc_cnt.begin(), acc_cnt.end(), 0.);
        int changed = 0;
        for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
          const auto& v = vol_cells[ci].pts;
          const Point a = Add(cur_pos[v[0]], du[v[0]]), b = Add(cur_pos[v[1]], du[v[1]]);
          const Point c = Add(cur_pos[v[2]], du[v[2]]), d = Add(cur_pos[v[3]], du[v[3]]);
          if (is_valid_pushed_tet(ci, a, b, c, d)) continue;
          ++trials;
          const auto ab = Sub(b, a), ac = Sub(c, a), ad = Sub(d, a);
          std::array<Vec3, 4> grad{Vec3{}, Cross(ac, ad), Cross(ad, ab), Cross(ab, ac)};
          grad[0] = Scale(Add(grad[1], Add(grad[2], grad[3])), -1.);
          double norm2 = 0.;
          for (int j = 0; j < 4; ++j) {
            const auto p = v[j];
            if (local_to_wall[p] != UINT32_MAX || is_fixed[p])
              grad[j] = {};
            else if (has_slip[p])
              grad[j] = Sub(grad[j], Scale(slip_n[p], Dot(grad[j], slip_n[p])));
            norm2 += Dot(grad[j], grad[j]);
          }
          if (!(norm2 > 0.)) {
            ++constrained;
            continue;
          }
          // Minimum squared motion restoring the previous determinant in the linearization.
          const auto origin = cur_pos[v[0]];
          const double old = Dot(Sub(cur_pos[v[1]], origin), Cross(Sub(cur_pos[v[2]], origin), Sub(cur_pos[v[3]], origin)));
          const double correction = (old - Dot(ab, Cross(ac, ad))) / norm2;
          if (!std::isfinite(correction)) throw std::runtime_error("Unrepresentable front correction");
          for (int j = 0; j < 4; ++j) {
            if (!(Dot(grad[j], grad[j]) > 0.)) continue;
            const auto p = v[j];
            acc_sum[p] = Add(acc_sum[p], Scale(grad[j], correction));
            acc_cnt[p] += 1.;
          }
          changed = 1;
        }
        if (!world.maximum(changed)) break;
        // Match the harmonic extension's shared-node reduction before moving any point.
        sync_motion();
        for (size_t i = 0; i < n_local; ++i) {
          if (!acc_cnt[i]) continue;
          if (local_to_wall[i] != UINT32_MAX || is_fixed[i]) throw std::logic_error("Prescribed node correction");
          Vec3 next = Add(du[i], Scale(acc_sum[i], 1. / acc_cnt[i]));
          if (has_slip[i]) next = Sub(next, Scale(slip_n[i], Dot(next, slip_n[i])));
          if (!std::isfinite(Norm(next))) throw std::runtime_error("Invalid motion");
          // Stay within the displacement of the fastest prescribed column, as in the harmonic extension.
          const double length = Norm(next);
          du[i] = length > max_step ? Scale(next, max_step / length) : next;
        }
      }
      if (trials && bl_diag_on) {
        std::ostringstream line;
        line << "FRONT_CORRECTION rank=" << world.rank << " layer=" << layer << " retry=" << retry
             << " requests=" << trials << " fixed=" << constrained;
        std::cout << line.str() << std::endl;
      }
