// Private construction on the actual CAD wall, inside SU2NativeLocal3D.
namespace study {
thread_local double height_tolerance;

struct Translation {
  Id id;
  Vector offset;
};
static thread_local std::vector<Translation> created;
static thread_local std::unordered_map<Id, Vector> shift;

void Share(World& world, MemoryBudget& budget, size_t held) {
  using namespace transfer_memory;
  const auto count = world.reduce<uint64_t>(created.size(), CPassiveComm::Op::SUM);
  if (!count) return;
  const auto copies = Mul(count, 3 * sizeof(Translation));
  const auto table = Mul(shift.size() + count, sizeof(Translation) + 4 * sizeof(void*));
  budget.Require(world, transfer_memory::Add(held, copies, table, Bytes(created)), "CAD front forecast exceeds storage admission.");
  for (const auto& row : CPassiveComm::Allgatherv(created, nullptr, world.comm)) {
    const auto found = shift.emplace(row.id, row.offset);
    if (!found.second && found.first->second != row.offset)
      throw std::runtime_error("Conflicting forecasts on a shared CAD edge");
  }
  created.clear();
}

struct Growth {
  std::vector<unsigned> end;
  std::vector<double> height;

  Growth(const WallSurfaceMesh& wall, const BLWallFrame& frame, const std::vector<BLWallSpec>& specs, unsigned limit)
      : end(wall.coords.size()), height(end.size()) {
    for (size_t v = 0; v < end.size(); ++v) {
      double h = frame.h0_loc.at(v);
      while (end[v] < limit) {
        const double left = frame.t_loc[v] - height[v];
        if (left <= 1e-15 || left < 0.25 * h) break;
        height[v] += std::min(h, left);
        ++end[v];
        h *= specs[frame.vertex_spec[v]].growth;
      }
    }
    // A stopped vertex can close one final pyramid or tetrahedron per incident triangle.
    bool changed = true;
    while (changed) {
      changed = false;
      for (const auto& t : wall.triangles) {
        const unsigned cap = std::min({end[t[0]], end[t[1]], end[t[2]]}) + 1;
        for (auto v : t) {
          if (end[v] <= cap) continue;
          end[v] = cap;
          changed = true;
        }
      }
    }
    for (size_t v = 0; v < end.size(); ++v) {
      double h = frame.h0_loc[v];
      height[v] = 0.;
      for (unsigned k = 0; k < end[v]; ++k) {
        height[v] += std::min(h, frame.t_loc[v] - height[v]);
        h *= specs[frame.vertex_spec[v]].growth;
      }
    }
  }
};

static std::vector<unsigned> FirstOrder(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                        const std::vector<std::vector<uint32_t>>& incidents) {
  const size_t nv = wall.coords.size(), nt = wall.triangles.size();
  std::vector<unsigned> bad(nv), order(nv, unsigned(nv));
  std::vector<uint8_t> live(nt, 1);
  std::vector<std::array<bool, 3>> eligible(nt);
  for (size_t i = 0; i < nt; ++i) {
    const auto t = wall.triangles[i];
    const Point a = wall.coords[t[0]];
    const auto n = Normalize(Cross(Sub(wall.coords[t[1]], a), Sub(wall.coords[t[2]], a)));
    const auto& h = frame.h0_loc;
    const double mean = (h[t[0]] + h[t[1]] + h[t[2]]) / 3.;
    for (int j = 0; j < 3; ++j) {
      const auto v = t[j];
      const double step = std::min(h[v], frame.t_loc[v]) * frame.miter_scale[v];
      const double ratio = Dot(n, frame.growth_dir[v]) * step / mean;
      eligible[i][j] = std::abs(ratio - 1.) <= height_tolerance && ratio <= 1.08;
      bad[v] += !eligible[i][j];
    }
  }

  // The first advance claims that wall face. Remove its constraints from the other two stars.
  const auto key = [&](uint32_t v) { return std::make_tuple(bad[v], ~wall.vertex_ids[v], v); };
  std::set<decltype(key(0))> choices;
  for (uint32_t v = 0; v < nv; ++v) choices.insert(key(v));
  for (unsigned step = 0; step < nv; ++step) {
    const auto v = std::get<2>(*choices.begin());
    choices.erase(choices.begin());
    order[v] = step;
    for (auto i : incidents[v]) {
      if (!live[i]) continue;
      live[i] = 0;
      for (int j = 0; j < 3; ++j) {
        const auto w = wall.triangles[i][j];
        if (eligible[i][j] || order[w] < nv) continue;
        choices.erase(key(w));
        --bad[w];
        choices.insert(key(w));
      }
    }
  }
  return order;
}

static bool Advance(const std::array<uint32_t, 3>& t, unsigned layer, const std::vector<unsigned>& order,
                    const std::vector<double>& height, const std::vector<double>& step,
                    std::array<Node, 3> face, const std::array<Node, 3>& top, const std::array<bool, 3>& active,
                    std::array<std::array<Node, 4>, 3>& cells, int& count) {
  std::array<unsigned, 3> slots{0, 1, 2};
  const auto key = [&](uint32_t v) {
    return std::make_pair(layer == 1 ? 0. : height[v] + 0.5 * step[v], order[v]);
  };
  std::sort(slots.begin(), slots.end(), [&](unsigned a, unsigned b) { return key(t[a]) < key(t[b]); });
  count = 0;
  for (auto j : slots) {
    if (!active[j]) continue;
    if (!IsPositiveTet(face[0].p, face[1].p, face[2].p, top[j].p)) return false;
    cells[count++] = {face[0], face[1], face[2], top[j]};
    face[j] = top[j];
  }
  return true;
}
}  // namespace study
