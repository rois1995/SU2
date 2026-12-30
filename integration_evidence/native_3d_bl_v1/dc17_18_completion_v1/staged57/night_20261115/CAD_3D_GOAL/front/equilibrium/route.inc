  struct Recipe {
    Id id;
    std::array<Tensor,4> measured;
    uint32_t panel;
    uint8_t level, middle;
    Corners corner;
    Vec3 axis;
    std::array<double,4> step;
  };
  enum Mode { Seed, Route, Verify };
  Mode phase = Seed;
  std::vector<Recipe> added;
  equilibrium::Stars stars;
  March stations;

  void Support(const OwnedCell& row, uint8_t k, uint32_t panel, const Corners& corner,
               const std::array<double,4>& step, bool strip) {
    const auto& nodes = row.cell.v;
    if (std::none_of(nodes.begin(), nodes.end(), [&](const Node& v) { return stars.index.count(v.id); })) return;
    unsigned fixed = k == 1 ? 15 : 0;
    bool terminal = false, partial = false;
    std::array<Vec3,4> axes{};
    for (unsigned j = 0; j < 4; ++j) {
      const auto id = nodes[j].id;
      terminal |= extrusion->outer_skin.id_to_index.count(id) != 0;
      if (!k) continue;
      const auto& t = wall->triangles.at(panel);
      const auto col = corner[j];
      if (col == 3) { fixed |= Bit(j); continue; }
      const uint32_t v = t.at(col % 3);
      partial |= extrusion->vertex_layers.at(v) < k;
      const auto release = [&](uint32_t x) {
        return extrusion->released.empty() ? 0u : unsigned(extrusion->released[x]);
      };
      if (col >= 6) {
        const auto w = t.at(Next(col % 3));
        if (release(v) || release(w)) fixed |= Bit(j);
        axes[j] = Normalize(Add(frame->growth_dir.at(v), frame->growth_dir.at(w)));
      } else {
        const auto ray = study::rays.find(id);
        axes[j] = ray == study::rays.end() ? frame->growth_dir.at(v) : ray->second.axis;
        if (release(v) && (id <= study::first ||
                          study::level.at(id-study::first)+1u == release(v))) fixed |= Bit(j);
      }
    }
    const auto group = !k ? (terminal ? 4 : 5) : strip ? 1 : partial ? 2 : terminal ? 3 : 0;
    stars.Route(row,group,k ? *std::min_element(step.begin(),step.end()) : std::numeric_limits<double>::infinity(),
                axes,fixed);
  }
