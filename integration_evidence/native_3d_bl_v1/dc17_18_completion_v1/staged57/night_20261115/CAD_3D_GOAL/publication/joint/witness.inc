// The solver discards the original ids on publication. Require a bijection on
// recorded points, followed by unique incidence of each recorded tetrahedron.
void verify(const std::vector<Point>& points, const std::vector<Tet>& tets, char** reports,
            std::vector<unsigned>& tag) {
  using Position = std::array<double, 3>;
  struct Node {
    uint64_t id;
    uint32_t index = UINT32_MAX;
    unsigned mask = 0;
  };
  std::map<Position, Node> positions;
  std::map<uint64_t, const Node*> vertices;
  std::set<uint64_t> cells;
  std::vector<std::array<const Node*,4>> rows;
  for (int rank = 0; rank < 6; ++rank) {
    std::ifstream input(reports[rank], std::ios::binary);
    require(input.is_open(), "missing failure ledger");
    Failure row;
    while (input.read(reinterpret_cast<char*>(&row), sizeof(row))) {
      require(cells.insert(row.id).second, "duplicate failure record");
      std::array<const Node*,4> nodes;
      const auto mask = gradient::flags(row);
      for (unsigned j = 0; j < 4; ++j) {
        const auto p = row.p[j];
        require(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "invalid observation");
        auto& v = positions.try_emplace(Position{p.x,p.y,p.z}, Node{row.v[j]}).first->second;
        require(v.id == row.v[j] && vertices.emplace(v.id, &v).first->second == &v, "inconsistent recorded point");
        v.mask |= mask[j];
        nodes[j] = &v;
      }
      rows.push_back(nodes);
    }
    require(input.eof() && !input.bad() && input.gcount() == 0, "partial failure record");
  }
  for (uint32_t i = 0; i < points.size(); ++i) {
    const auto& p = points[i];
    const auto it = positions.find({p.x,p.y,p.z});
    if (it == positions.end()) continue;
    require(it->second.index == UINT32_MAX, "ambiguous published point");
    it->second.index = i;
    tag[i] |= it->second.mask;
  }
  std::map<Tet, bool> required;
  for (const auto& nodes : rows) {
    Tet t;
    for (unsigned j = 0; j < 4; ++j) {
      t[j] = nodes[j]->index;
      require(t[j] != UINT32_MAX, "missing recorded coordinate");
    }
    std::sort(t.begin(), t.end());
    require(required.emplace(t, false).second, "duplicate recorded incidence");
  }
  size_t found = 0;
  for (auto t : tets) {
    std::sort(t.begin(), t.end());
    const auto it = required.find(t);
    if (it == required.end()) continue;
    require(!it->second, "duplicate published incidence");
    it->second = true;
    ++found;
  }
  require(found == rows.size(), "missing recorded incidence");
  std::cout << "verified rejected=" << found << " positions=" << positions.size() << std::endl;
}
