// Read the front before the accepted step replaces it. No geometry proposal reads these values.
if (world.rank == 0) {
  std::ofstream out("growth.txt", std::ios::app);
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out.precision(17);
  size_t moved = 0, clipped = 0, stopped = 0;
  double ratio_min = 1e30, ratio_max = -1e30, worst_full = 0, worst_vector_error = 0, min_full_ratio = 1e30;
  Id worst_id = 0;
  for (size_t v = 0; v < nv; ++v) {
    if (!step_active[v]) {
      if (layer == 1 || res.vertex_layers[v] == layer - 1) ++stopped;
      continue;
    }
    const auto& spec = specs.at(frame.vertex_spec.at(v));
    const double h0 = frame.h0_loc.size() == nv ? frame.h0_loc[v] : spec.h0;
    const double requested = h0 * std::pow(spec.growth, double(layer - 1));
    const double remaining = frame.t_loc[v] - height_so_far[v];
    const double m = frame.miter_scale.size() > v ? frame.miter_scale[v] : 1.0;
    const double multiplier = layer == 1 ? m : std::min(m, 2.85);
    const auto delta = Sub(cand_top[v], front.coords[v]);
    const double geometric_ratio = Dot(delta, frame.normal[v]) / requested;
    const double h = std::min(requested, remaining);
    const auto goal = Scale(frame.growth_dir[v], h * multiplier);
    const double error = Norm(Sub(delta, goal)) / h;
    if (res.vertex_layers[v] + 1 != layer || !std::isfinite(error) || !std::isfinite(geometric_ratio) || h <= 0)
      throw std::runtime_error("Invalid accepted column step");
    ++moved;
    worst_vector_error = std::max(worst_vector_error, error);
    ratio_min = std::min(ratio_min, geometric_ratio);
    ratio_max = std::max(ratio_max, geometric_ratio);
    if (actual_step[v] < next_step[v]) ++clipped;
    else {
      min_full_ratio = std::min(min_full_ratio, geometric_ratio);
      if (std::abs(geometric_ratio - 1) > worst_full) {
        worst_full = std::abs(geometric_ratio - 1);
        worst_id = wall.vertex_ids[v];
      }
    }
  }
  out << layer << ' ' << moved << ' ' << clipped << ' ' << stopped << ' ' << ratio_min << ' ' << ratio_max
      << ' ' << min_full_ratio << ' ' << worst_full << ' ' << worst_id << ' ' << worst_vector_error << '\n';
  out.close();
}
