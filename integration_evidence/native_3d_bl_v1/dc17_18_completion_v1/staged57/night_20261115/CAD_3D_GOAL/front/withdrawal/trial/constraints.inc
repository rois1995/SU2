// A bit holds one displacement at the preceding section. A cell has at most 16 admissible assignments.
struct MotionChoices {
  std::array<Id, 4> site{};
  uint16_t valid = 0;
  uint8_t count = 0;

  template <size_t N, class Test>
  static MotionChoices Build(const std::array<Id, N>& ids, unsigned moving, Test fits) {
    static_assert(N == 3 || N == 4);
    MotionChoices result;
    std::array<unsigned, N> slot{};
    for (unsigned j = 0; j < N; ++j) {
      if (!(moving & (1u << j))) continue;
      slot[result.count] = j;
      result.site[result.count++] = ids[j];
    }
    for (unsigned assignment = 0; assignment < (1u << result.count); ++assignment) {
      unsigned held = 0;
      for (unsigned j = 0; j < result.count; ++j)
        if (assignment & (1u << j)) held |= 1u << slot[j];
      if (fits(held)) result.valid |= uint16_t(1u << assignment);
    }
    return result;
  }

  unsigned Mask(const std::set<Id>& held) const {
    unsigned mask = 0;
    for (unsigned j = 0; j < count; ++j)
      if (held.count(site[j])) mask |= 1u << j;
    return mask;
  }
};

// Add only holds forced by an unsatisfied cell. Supersets can be reached later through another cell.
struct MotionSearch {
  using Held = std::set<Id>;
  using Cost = std::pair<size_t, size_t>;
  const std::set<Id>& wall;
  std::vector<const MotionChoices*> group;
  std::set<Held> visited;
  std::optional<Held> best;

  Cost Rank(const Held& held) const {
    return {std::count_if(held.begin(), held.end(), [&](Id v) { return wall.count(v); }), held.size()};
  }

  bool Better(const Held& a, const Held& b) const {
    const auto x = Rank(a), y = Rank(b);
    return x == y ? a < b : x < y;
  }

  void Visit(const Held& held) {
    if (visited.size() >= PatchOptimizerWork || !visited.insert(held).second) return;
    if (best && !Better(held, *best)) return;
    std::vector<Held> branch;
    for (const auto* row : group) {
      const auto current = row->Mask(held);
      if (row->valid & (1u << current)) continue;
      std::vector<Held> moves;
      for (unsigned m = current; m < (1u << row->count); ++m) {
        if ((current & m) != current || !(row->valid & (1u << m))) continue;
        Held next = held;
        for (unsigned j = 0; j < row->count; ++j)
          if (m & (1u << j)) next.insert(row->site[j]);
        if (std::none_of(moves.begin(), moves.end(), [&](const Held& other) {
              return std::includes(next.begin(), next.end(), other.begin(), other.end());
            }))
          moves.push_back(std::move(next));
      }
      if (moves.empty()) return;
      if (branch.empty() || moves.size() < branch.size()) branch = std::move(moves);
    }
    if (branch.empty()) {
      best = held;
      return;
    }
    std::sort(branch.begin(), branch.end(), [&](const Held& a, const Held& b) { return Better(a, b); });
    for (const auto& next : branch) Visit(next);
  }

  static bool Solve(const std::vector<MotionChoices>& rows, const Held& wall, Held& held) {
    std::unordered_map<Id, std::vector<size_t>> support;
    for (size_t i = 0; i < rows.size(); ++i)
      for (unsigned j = 0; j < rows[i].count; ++j) support[rows[i].site[j]].push_back(i);
    std::vector<uint8_t> seen(rows.size());
    Held result;
    for (size_t i = 0; i < rows.size(); ++i) {
      if (seen[i] || (rows[i].valid & 1u)) continue;
      MotionSearch search{wall, {&rows[i]}, {}, {}};
      seen[i] = 1;
      for (size_t k = 0; k < search.group.size(); ++k) {
        const auto& row = *search.group[k];
        for (unsigned j = 0; j < row.count; ++j) {
          auto& star = support.at(row.site[j]);
          for (auto index : star) {
            if (!seen[index]) search.group.push_back(&rows[index]);
            seen[index] = 1;
          }
          star.clear();
        }
      }
      search.Visit({});
      if (!search.best) return false;
      result.insert(search.best->begin(), search.best->end());
    }
    held.swap(result);
    return true;
  }
};
