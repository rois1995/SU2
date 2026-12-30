struct Feasibility {
  std::vector<Variable> variables;
  std::vector<Bound> bounds;

  // Minimize the negative parts of the signed clearance constraints. Rescale
  // once at the original position, so a change of scale cannot reduce the cost.
  bool Solve(std::vector<Point>& x) {
    using Matrix = Eigen::SparseMatrix<double>;
    using Vector = Eigen::VectorXd;
    const auto n = variables.size();
    std::vector<std::vector<size_t>> star(n);
    std::vector<size_t> active;
    for (size_t t = 0; t < bounds.size(); ++t) {
      auto& b = bounds[t];
      const auto c = b.Evaluate(x);
      b.margin = c.roundoff;
      double squared = 0.;
      for (unsigned j = 0; j < 4; ++j) {
        const auto v = b.site[j];
        if (variables[v].scale == 0.) continue;
        star[v].push_back(t);
        const auto g = variables[v].Project(c.gradient[j]);
        squared += Dot(g, g);
      }
      b.norm = std::max(b.margin, std::sqrt(squared));
      if (!(b.norm > 0. && std::isfinite(c.value))) return false;
      if (c.value < b.margin) active.push_back(t);
    }

    // Only sites of active constraints have a nonzero step. The union of
    // their complete stars contains every inequality that can change.
    Field displacement(n);
    auto trial = x;
    std::vector<int> index(n, -1);
    std::vector<uint8_t> marked(bounds.size());
    std::vector<size_t> sites, affected, next;
    for (size_t it = 0; it < PatchOptimizerWork; ++it) {
      std::vector<Eigen::Triplet<double>> coefficients;
      Vector gap(active.size());
      size_t invalid = 0;
      for (size_t i = 0; i < active.size(); ++i) {
        const auto& b = bounds[active[i]];
        const auto c = b.Evaluate(x);
        invalid += c.value <= 0.;
        gap[i] = (b.margin - c.value) / b.norm;
        for (unsigned j = 0; j < 4; ++j) {
          const auto v = b.site[j];
          if (variables[v].scale == 0.) continue;
          if (index[v] < 0) {
            index[v] = int(3 * sites.size());
            sites.push_back(v);
            for (auto k : star[v])
              if (!marked[k]) {
                affected.push_back(k);
                marked[k] = 1;
              }
          }
          const auto g = variables[v].Project(c.gradient[j]);
          for (int k = 0; k < 3; ++k)
            if (g[k] != 0.) coefficients.emplace_back(i, index[v] + k, g[k] / b.norm);
        }
      }
      if (!invalid) return true;
      if (sites.empty() || !gap.allFinite()) return false;
      // Solve the damped linearized least-squares problem in constraint
      // space. The regularizer tends to zero with the dimensionless gap.
      Matrix jacobian(active.size(), 3 * sites.size());
      jacobian.setFromTriplets(coefficients.begin(), coefficients.end());
      Matrix system = jacobian * jacobian.transpose();
      // Regularize the singular values on the scale of the normalized
      // residual. The Gram matrix contains their squares.
      const double scale = std::min(1., gap.maxCoeff());
      const double damping = std::max(std::numeric_limits<double>::epsilon(), scale * scale);
      for (int i = 0; i < system.rows(); ++i) system.coeffRef(i, i) += damping;
      Eigen::SimplicialLDLT<Matrix> factor(system);
      if (factor.info() != Eigen::Success || !(factor.vectorD().minCoeff() > 0.)) return false;
      const Vector step = jacobian.transpose() * factor.solve(gap);
      const double descent = gap.dot(jacobian * step);
      if (!(descent > 0. && step.allFinite())) return false;

      // Include even a stationary constraint in the next working set.
      for (auto i : active)
        if (!marked[i]) {
          affected.push_back(i);
          marked[i] = 1;
        }
      const auto position = [&](size_t v, double alpha) {
        const auto i = index[v];
        return Add(displacement[v], Scale({step[i], step[i+1], step[i+2]}, alpha));
      };
      double alpha = 1.;
      const double initial = gap.squaredNorm();
      for (;;) {
        bool moved = false;
        for (auto v : sites) {
          const auto& var = variables[v];
          trial[v] = Add(var.start, var.Project(position(v, alpha)));
          moved |= trial[v].x != x[v].x || trial[v].y != x[v].y || trial[v].z != x[v].z;
        }
        if (!moved) return false;
        next.clear();
        double cost = 0.;
        for (auto t : affected) {
          const auto& b = bounds[t];
          const auto c = b.Evaluate(trial);
          if (!std::isfinite(c.value)) return false;
          if (c.value >= b.margin) continue;
          next.push_back(t);
          const double deficit = (b.margin - c.value) / b.norm;
          cost += deficit * deficit;
        }
        if (cost < initial && cost <= initial - 2.e-4 * alpha * descent) break;
        alpha *= .5;
      }
      for (auto v : sites) {
        displacement[v] = position(v, alpha);
        x[v] = trial[v];
        index[v] = -1;
      }
      for (auto i : affected) marked[i] = 0;
      sites.clear();
      affected.clear();
      active.swap(next);
      std::sort(active.begin(), active.end());
    }
    return false;
  }
};
