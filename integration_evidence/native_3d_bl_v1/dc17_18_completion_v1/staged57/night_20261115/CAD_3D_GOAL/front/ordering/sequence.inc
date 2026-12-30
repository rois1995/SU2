// The same diagonal must survive growth, elastic correction, emission and opening of the ridge.
struct AdvanceSchedule {
  const std::vector<unsigned>& first;
  std::vector<std::vector<unsigned>> revised{};

  std::pair<double, unsigned> Key(unsigned k, uint32_t v, double middle) const {
    if (k < revised.size() && !revised[k].empty()) return {0., revised[k][v]};
    return {k == 1 ? 0. : middle, first[v]};
  }

  // Free at most three sites. All other active neighbours retain their relative order.
  std::array<bool, 3> Recover(unsigned k, const std::array<uint32_t, 3>& seed, const WallSurfaceMesh& front,
                              const std::vector<std::vector<uint32_t>>& incidents, const std::vector<uint8_t>& active,
                              const std::vector<double>& depth, const std::vector<double>& step,
                              const std::vector<Point>& top) {
    std::array<bool, 3> keep{};
    if (k <= 1) return keep;
    const auto earlier = [&](uint32_t a, uint32_t b) {
      return Key(k, a, depth[a] + .5 * step[a]) < Key(k, b, depth[b] + .5 * step[b]);
    };
    std::set<uint32_t> faces, neighbours;
    for (auto v : seed)
      if (active[v]) faces.insert(incidents[v].begin(), incidents[v].end());
    for (auto f : faces)
      for (auto v : front.triangles[f])
        if (active[v] && std::find(seed.begin(), seed.end(), v) == seed.end()) neighbours.insert(v);
    std::vector<uint32_t> fixed(neighbours.begin(), neighbours.end());
    std::sort(fixed.begin(), fixed.end(), earlier);

    // Every prefix with the same mask and neighbour count exposes the same section.
    struct State {
      size_t changes = SIZE_MAX;
      unsigned last = 0;
    };
    std::vector<std::array<State, 8>> best(fixed.size() + 1);
    best[0][0].changes = 0;
    for (size_t i = 0; i <= fixed.size(); ++i) {
      for (unsigned mask = 0; mask < 8; ++mask) {
        const auto cost = best[i][mask].changes;
        if (cost == SIZE_MAX) continue;
        const auto done = [&](uint32_t v) {
          if (!active[v]) return false;
          for (unsigned j = 0; j < 3; ++j)
            if (seed[j] == v) return (mask & (1u << j)) != 0;
          return i && !earlier(fixed[i - 1], v);
        };
        const auto advance = [&](unsigned which, State& next) {
          const auto v = which == 3 ? fixed[i] : seed[which];
          size_t changes = cost;
          for (size_t j = 0; j < i; ++j) changes += earlier(v, fixed[j]);
          for (unsigned j = 0; j < 3; ++j) changes += (mask & (1u << j)) && earlier(v, seed[j]);
          if (changes >= next.changes) return;
          const auto site = [&](uint32_t u) { return done(u) ? top[u] : front.coords[u]; };
          for (auto f : faces) {
            const auto& t = front.triangles[f];
            if (std::find(t.begin(), t.end(), v) == t.end()) continue;
            if (!IsPositiveTet(site(t[0]), site(t[1]), site(t[2]), top[v])) return;
          }
          next = {changes, which};
        };
        if (i < fixed.size()) advance(3, best[i + 1][mask]);
        for (unsigned j = 0; j < 3; ++j)
          if (active[seed[j]] && !(mask & (1u << j))) advance(j, best[i][mask | (1u << j)]);
      }
    }

    unsigned mask = 0, count = 0;
    for (unsigned m = 1; m < 8; ++m) {
      const auto cost = best.back()[m].changes;
      const unsigned n = (m & 1u) + ((m >> 1) & 1u) + (m >> 2);
      if (cost != SIZE_MAX && (n > count || (n == count && cost < best.back()[mask].changes))) {
        mask = m;
        count = n;
      }
    }
    if (!mask) return keep;
    for (unsigned j = 0; j < 3; ++j) keep[j] = (mask & (1u << j)) != 0;
    if (!best.back()[mask].changes) return keep;

    std::vector<uint32_t> path;
    for (size_t i = fixed.size(); i || mask;) {
      const auto j = best[i][mask].last;
      if (j == 3) {
        path.push_back(fixed[--i]);
      } else {
        path.push_back(seed[j]);
        mask ^= 1u << j;
      }
    }
    std::reverse(path.begin(), path.end());

    // Splice the recovered sites into the complete order without permuting any unrelated edge.
    if (revised.size() <= k) revised.resize(k + 1);
    auto& rank = revised[k];
    std::vector<uint32_t> sequence(first.size());
    if (rank.empty()) {
      std::iota(sequence.begin(), sequence.end(), 0u);
      std::sort(sequence.begin(), sequence.end(), earlier);
      rank.resize(sequence.size());
    } else {
      for (uint32_t v = 0; v < sequence.size(); ++v) sequence[rank[v]] = v;
    }
    unsigned position = 0;
    size_t cursor = 0;
    for (auto v : sequence) {
      const auto position_in_seed = std::find(seed.begin(), seed.end(), v);
      if (position_in_seed != seed.end() && keep[position_in_seed - seed.begin()]) continue;
      if (neighbours.count(v)) {
        while (path.at(cursor) != v) rank[path[cursor++]] = position++;
        ++cursor;
      }
      rank[v] = position++;
    }
    while (cursor < path.size()) rank[path[cursor++]] = position++;
    if (position != rank.size()) throw std::logic_error("Invalid BL section permutation.");
    return keep;
  }
};
