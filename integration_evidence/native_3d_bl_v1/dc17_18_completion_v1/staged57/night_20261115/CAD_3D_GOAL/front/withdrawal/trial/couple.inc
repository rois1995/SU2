
// Add only violated constraints. Tentative retiled cells participate instead of locking their vertices.
template <class PanelFits>
bool CoordinateMotion(World& world, const std::vector<VolCellRef>& volume, const Retiling& patch,
                      const std::vector<size_t>& rejected, const std::vector<Id>& ids,
                      const std::vector<Point>& points, const std::vector<Vec3>& motion,
                      const std::vector<double>& floors, double clearance, const WallSurfaceMesh& wall,
                      const std::vector<uint8_t>& active, PanelFits fits, std::set<Id>& held) {
  std::vector<MotionChoices> constraints;
  std::vector<uint8_t> removed, stopped;
  std::set<Id> columns;
  for (size_t pass = 0; pass < PatchOptimizerWork; ++pass) {
    std::vector<MotionChoices> local;
    rows::Local(world, [&] {
      const auto inspect = [&](const Corners& v, double floor, unsigned selected) {
        const auto valid = [&](unsigned mask) {
          const auto at = [&](unsigned j) {
            const auto i = v[j];
            return (mask & (1u << j)) ? points[i] : Add(points[i], motion[i]);
          };
          const auto a = at(0), b = at(1), c = at(2), d = at(3);
          return IsPositiveTet(a, b, c, d) && TetHeightRatio(a, b, c, d) >= floor;
        };
        if (valid(selected)) return;
        std::array<Id, 4> site;
        unsigned moving = 0;
        for (unsigned j = 0; j < 4; ++j) {
          site[j] = ids[v[j]];
          if (motion[v[j]] != Vec3{}) moving |= 1u << j;
        }
        local.push_back(MotionChoices::Build(site, moving, valid));
      };
      if (!pass) {
        for (auto i : rejected) inspect(volume[i].pts, floors[i], 0);
        return;
      }
      if (pass == 1) {
        removed.assign(volume.size(), 0);
        for (auto i : patch.old) removed[i] = 1;
        stopped.resize(ids.size());
      }
      for (size_t i = 0; i < ids.size(); ++i) stopped[i] = held.count(ids[i]);
      const auto mask = [&](const Corners& v) {
        return stopped[v[0]] | (stopped[v[1]] << 1) | (stopped[v[2]] << 2) | (stopped[v[3]] << 3);
      };
      for (size_t i = 0; i < volume.size(); ++i) {
        const auto& v = volume[i].pts;
        const auto m = mask(v);
        if (m && !removed[i]) inspect(v, floors[i], m);
      }
      for (const auto& v : patch.fresh)
        if (const auto m = mask(v)) inspect(v, clearance, m);
      if (world.rank) return;
      for (const auto& t : wall.triangles) {
        std::array<Id, 3> site;
        unsigned moving = 0, selected = 0;
        for (unsigned j = 0; j < 3; ++j) {
          site[j] = wall.vertex_ids[t[j]];
          if (active[t[j]]) moving |= 1u << j;
          if (held.count(site[j])) selected |= 1u << j;
        }
        if (selected && !fits(t, selected))
          local.push_back(MotionChoices::Build(site, moving, [&](unsigned m) { return fits(t, m); }));
      }
    });
    auto added = world.size > 1 ? CPassiveComm::Allgatherv(local, nullptr, world.comm) : std::move(local);
    if (added.empty()) return true;
    bool ok = false;
    rows::Local(world, [&] {
      for (const auto& row : added)
        for (unsigned j = 0; j < row.count; ++j)
          if (wall.id_to_index.count(row.site[j])) columns.insert(row.site[j]);
      constraints.insert(constraints.end(), added.begin(), added.end());
      ok = MotionSearch::Solve(constraints, columns, held);
    });
    if (!ok) break;
  }
  held.clear();
  return false;
}
