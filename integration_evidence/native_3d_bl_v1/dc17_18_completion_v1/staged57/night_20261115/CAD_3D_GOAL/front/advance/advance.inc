// The exterior and the upper section use a shared point ID in the
// elasticity problem. Include both in the same clearance inequalities.
const auto sheet = [&](uint32_t v, Vec3 z) -> Vec3 {
  if (layer == 1 || !step_active[v] || anchored[v]) return {};
  const auto axis = frame.growth_dir[v];
  return Scale(Sub(z, Scale(axis, Dot(axis, z) / Dot(axis, axis))), actual_step[v]);
};
const auto correction_dof = [&](uint32_t i, Vec3 g) {
  const auto v = local_to_wall[i];
  return v == UINT32_MAX ? Scale(tangent(i, g), 1. / std::sqrt(diagonal[i])) : sheet(v, g);
};
const auto fits = [&](uint32_t v) {
  if (collides(v, cand_top[v])) return false;
  for (auto f : v_tris[v]) {
    const auto& t = front.triangles[f];
    std::array<Node, 3> bot, top;
    std::array<bool, 3> act;
    for (unsigned j = 0; j < 3; ++j) {
      const auto u = t[j];
      bot[j] = {front.vertex_ids[u], front.coords[u]};
      top[j] = {new_ids[u], cand_top[u]};
      act[j] = step_active[u] != 0;
    }
    std::array<std::array<Node, 4>, 3> proposal;
    int count = 0;
    if (!AdvanceTriangle(t, layer, order, height_so_far, actual_step, bot, top, act, proposal, count)) return false;
  }
  return true;
};
const auto adjust = [&](const clearance::Field& correction) {
  std::vector<uint32_t> upper;
  for (const auto& [id, z] : correction) {
    const auto wall_slot = wall.id_to_index.find(id);
    if (wall_slot != wall.id_to_index.end()) {
      upper.push_back(wall_slot->second);
      continue;
    }
    const auto pos = pid_to_local.find(id);
    if (pos == pid_to_local.end()) continue;
    const auto i = pos->second;
    if (is_fixed[i]) throw std::logic_error("Moving a constrained point");
    du[i] = Add(du[i], correction_dof(i, z));
  }
  // Every rank visits the same candidate vertices, including nonlocal
  // ones. Test the entire new slab incident to a vertex before moving on.
  std::sort(upper.begin(), upper.end());
  for (const auto v : upper) {
    const auto id = wall.vertex_ids[v];
    const auto dz = sheet(v, correction.at(id));
    const auto old = wall_dx[v];
    const auto trial = Sub(Add(old, dz), prescribed[v]);
    const auto extent = Norm(trial);
    if (!std::isfinite(extent)) throw std::logic_error("Non-finite BL displacement");
    const auto target = Add(prescribed[v], extent > actual_step[v] ? Scale(trial, actual_step[v] / extent) : trial);
    const auto step = Sub(target, old);
    const auto original = cand_top[v];
    for (double alpha = 1.; alpha > 0.; alpha *= .5) {
      const auto dx = Add(old, Scale(step, alpha));
      const auto x = Add(front.coords[v], dx);
      if (x.x == original.x && x.y == original.y && x.z == original.z) break;
      cand_top[v] = x;
      if (fits(v)) {
        wall_dx[v] = dx;
        const auto pos = pid_to_local.find(id);
        if (pos != pid_to_local.end()) du[pos->second] = dx;
        break;
      }
      cand_top[v] = original;
    }
  }
};
