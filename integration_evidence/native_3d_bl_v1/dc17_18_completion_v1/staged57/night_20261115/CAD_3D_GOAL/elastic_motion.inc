  // Linear elasticity on the current tetrahedra. Equal energy per unit strain per element
  // makes a displacement across a thin altitude expensive before the element inverts.
  using Matrix = std::array<Vec3, 3>;
  std::vector<Matrix> gradients(vol_cells.size());
  std::vector<Vec3> residual(n_local), direction(n_local);
  std::vector<double> diagonal(n_local), local_weight(n_local);
  const auto strain = [](const Matrix& g, const std::array<uint32_t, 4>& t, const std::vector<Vec3>& field) {
    Matrix f{};
    for (unsigned j = 0; j < 3; ++j) {
      const auto dx = Sub(field[t[j + 1]], field[t[0]]);
      for (unsigned r = 0; r < 3; ++r) f[r] = Add(f[r], Scale(g[j], dx[r]));
    }
    const double trace = f[0][0] + f[1][1] + f[2][2];
    Matrix stress{};
    double work = trace * trace;
    for (unsigned r = 0; r < 3; ++r) {
      for (unsigned c = 0; c < 3; ++c) {
        const double s = f[r][c] + f[c][r];
        work += .5 * s * s;
        stress[r][c] = s + (r == c ? trace : 0.);
      }
    }
    return std::make_pair(stress, work);
  };
  if (bl_diag_on) {
    const Matrix unit{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
    const std::array<uint32_t, 4> t{0, 1, 2, 3};
    std::vector<Vec3> check(4, Vec3{1, -2, 3});
    if (strain(unit, t, check).second != 0.) throw std::logic_error("Rigid translation");
    for (unsigned i = 0; i < 3; ++i) check[i + 1][i] += 1.;
    if (strain(unit, t, check).second != 15.) throw std::logic_error("Uniform dilation");
    check.assign(4, Vec3{});
    check[1][1] = 1.;
    check[2][0] = -1.;
    if (strain(unit, t, check).second != 0.) throw std::logic_error("Infinitesimal rotation");
  }
  const auto global_sum = [&](double value) {
    return world.size == 1 ? value : CPassiveComm::Allreduce(value, CPassiveComm::Op::SUM, world.comm);
  };
  const auto tangent = [&](size_t i, Vec3 v) -> Vec3 {
    if (local_to_wall[i] != UINT32_MAX || is_fixed[i]) return {};
    return has_slip[i] ? Sub(v, Scale(slip_n[i], Dot(slip_n[i], v))) : v;
  };
  const auto stiffness = [&](const std::vector<Vec3>& field) {
    std::fill(acc_sum.begin(), acc_sum.end(), Vec3{});
    double energy = 0.;
    for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
      const auto& t = vol_cells[ci].pts;
      const auto& g = gradients[ci];
      const auto [stress, work] = strain(g, t, field);
      energy += work;
      for (unsigned j = 0; j < 3; ++j) {
        const Vec3 force{Dot(stress[0], g[j]), Dot(stress[1], g[j]), Dot(stress[2], g[j])};
        acc_sum[t[j + 1]] = Add(acc_sum[t[j + 1]], force);
        acc_sum[t[0]] = Sub(acc_sum[t[0]], force);
      }
    }
    sync_motion();
    return global_sum(energy);
  };

  unsigned assembled_layer = 0;
  const auto extend_front = [&](const std::vector<Vec3>& dx, unsigned limit, unsigned layer, int retry) {
    if (assembled_layer != layer) {
      assembled_layer = layer;
      std::fill(local_weight.begin(), local_weight.end(), 0.);
      for (size_t ci = 0; ci < vol_cells.size(); ++ci) {
        const auto& t = vol_cells[ci].pts;
        const Point p = cur_pos[t[0]];
        const Vec3 a = Sub(cur_pos[t[1]], p), b = Sub(cur_pos[t[2]], p), c = Sub(cur_pos[t[3]], p);
        auto& g = gradients[ci];
        g = {Cross(b, c), Cross(c, a), Cross(a, b)};
        const double det = Dot(a, g[0]);
        if (!(det > 0.)) throw std::runtime_error("Unrepresentable positive motion element");
        Vec3 sum{};
        for (unsigned j = 0; j < 3; ++j) {
          g[j] = Scale(g[j], 1. / det);
          sum = Add(sum, g[j]);
          local_weight[t[j + 1]] += Dot(g[j], g[j]);
        }
        local_weight[t[0]] += Dot(sum, sum);
      }
    }
    for (size_t i = 0; i < n_local; ++i)
      du[i] = local_to_wall[i] == UINT32_MAX ? Vec3{} : dx[local_to_wall[i]];
    acc_cnt = local_weight;
    const double initial = stiffness(du);
    diagonal = acc_cnt;
    std::fill(acc_cnt.begin(), acc_cnt.end(), 0.);
    // At a shared vertex each rank contributes its own fraction of the assembled diagonal.
    const auto product = [&]() {
      double value = 0.;
      for (size_t i = 0; i < n_local; ++i) {
        const auto z = Scale(residual[i], 1. / diagonal[i]);
        value += local_weight[i] * Dot(z, z);
      }
      return global_sum(value);
    };
    for (size_t i = 0; i < n_local; ++i) {
      if (!(diagonal[i] > 0.)) throw std::logic_error("Empty elastic diagonal");
      residual[i] = tangent(i, Scale(acc_sum[i], -1.));
      direction[i] = Scale(residual[i], 1. / diagonal[i]);
    }
    const double before = product();
    double rho = before;
    unsigned it = 0;
    for (; it < limit && rho > 0.; ++it) {
      const double denom = stiffness(direction);
      if (!(denom > 0.) || !std::isfinite(denom)) throw std::runtime_error("Invalid elastic energy");
      const double alpha = rho / denom;
      for (size_t i = 0; i < n_local; ++i) {
        du[i] = Add(du[i], Scale(direction[i], alpha));
        residual[i] = tangent(i, Sub(residual[i], Scale(acc_sum[i], alpha)));
      }
      const double next = product();
      for (size_t i = 0; i < n_local; ++i)
        direction[i] = Add(Scale(residual[i], 1. / diagonal[i]), Scale(direction[i], next / rho));
      rho = next;
    }
    if (!std::isfinite(rho)) throw std::runtime_error("Invalid elastic residual");
    for (size_t i = 0; i < n_local; ++i) {
      if (local_to_wall[i] != UINT32_MAX) {
        if (dx[local_to_wall[i]] != du[i]) throw std::logic_error("Moving wall constraint");
      } else if (is_fixed[i]) {
        if (du[i] != Vec3{}) throw std::logic_error("Fixed constraint");
      } else {
        du[i] = tangent(i, du[i]);
      }
    }
    if (bl_diag_on && !world.rank)
      std::cout << "ELASTIC layer=" << layer << " retry=" << retry << " steps=" << it << " initial=" << initial
                << " residual2=" << rho << " start2=" << before << std::endl;
  };
