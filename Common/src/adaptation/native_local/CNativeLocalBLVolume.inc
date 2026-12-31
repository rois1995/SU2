/*!
 * \file CNativeLocalBLVolume.inc
 * \brief Restore exterior connectivity before terminating a layer at an obstructed cell.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
struct VolCellRef {
  Id cid;
  std::array<uint32_t, 4> pts;
};

namespace front {
using Corners = std::array<uint32_t, 4>;

FaceKey Opposite(const Corners& v, unsigned j) { return MakeFaceKey(v[(j + 1) % 4], v[(j + 2) % 4], v[(j + 3) % 4]); }

struct Retiling {
  std::vector<size_t> old;
  std::vector<Corners> fresh;

  bool Conforms(const std::vector<VolCellRef>& mesh) const {
    if (fresh.empty()) return false;
    std::vector<Incidence> entries;
    std::set<uint32_t> before, after;
    const auto visit = [&](const Corners& v, int side) {
      Cell t{};
      for (unsigned j = 0; j < 4; ++j) t.v[j].id = v[j];
      Trace(entries, t, side);
      auto& ids = side < 0 ? before : after;
      ids.insert(v.begin(), v.end());
    };
    for (auto index : old) visit(mesh[index].pts, -1);
    for (const auto& t : fresh) visit(t, 1);
    return before == after && MatchingFaces(entries);
  }

  void Propose(const std::vector<VolCellRef>& mesh, const std::vector<Point>& points, const std::vector<Vec3>& motion,
               double clearance, std::vector<size_t>& rejected) {
    if (rejected.empty()) return;
    std::vector<uint8_t> support(points.size()), used(mesh.size());
    for (auto i : rejected)
      for (auto v : mesh[i].pts) support[v] = 1;

    // Face neighbours in the union of the incident stars, on this owner only.
    std::unordered_map<FaceKey, std::array<size_t, 2>, FaceKeyHash> sides;
    for (size_t i = 0; i < mesh.size(); ++i) {
      const auto& t = mesh[i].pts;
      if (!(support[t[0]] || support[t[1]] || support[t[2]] || support[t[3]])) continue;
      for (unsigned j = 0; j < 4; ++j) {
        auto& pair = sides[Opposite(t, j)];
        if (pair[1]) throw std::logic_error("Nonmanifold volume around the BL front.");
        pair[pair[0] != 0] = i + 1;
      }
    }
    const auto neighbor = [&](size_t i, unsigned j) {
      const auto& pair = sides.at(Opposite(mesh[i].pts, j));
      const size_t other = pair[0] == i + 1 ? pair[1] : pair[0];
      return other ? other - 1 : mesh.size();
    };
    const auto visible = [&](const Corners& v) {
      if (!IsPositiveTet(points[v[0]], points[v[1]], points[v[2]], points[v[3]])) return false;
      const auto at = [&](unsigned j) { return Add(points[v[j]], motion[v[j]]); };
      const auto a = at(0), b = at(1), c = at(2), d = at(3);
      return IsPositiveTet(a, b, c, d) && TetHeightRatio(a, b, c, d) >= clearance;
    };
    // A nonvisible face forces the opposite tetrahedron into the same cavity.
    // Close that implication before emitting any cells or changing a neighbour.
    std::vector<uint8_t> inside(mesh.size());
    const auto close = [&](size_t seed, uint32_t apex, Retiling& patch) {
      patch.old.push_back(seed);
      inside[seed] = 1;
      for (size_t k = 0; k < patch.old.size(); ++k) {
        const auto i = patch.old[k];
        for (unsigned j = 0; j < 4; ++j) {
          const auto other = neighbor(i, j);
          if (other < mesh.size() && inside[other]) continue;
          auto child = mesh[i].pts;
          child[j] = apex;
          if (std::count(child.begin(), child.end(), apex) > 1 || visible(child)) continue;
          if (other == mesh.size() || used[other]) return false;
          inside[other] = 1;
          patch.old.push_back(other);
        }
      }
      for (auto i : patch.old) {
        for (unsigned j = 0; j < 4; ++j) {
          const auto other = neighbor(i, j);
          if (other < mesh.size() && inside[other]) continue;
          auto child = mesh[i].pts;
          child[j] = apex;
          if (std::count(child.begin(), child.end(), apex) == 1) patch.fresh.push_back(child);
        }
      }
      return patch.Conforms(mesh);
    };
    for (auto seed : rejected) {
      if (used[seed]) continue;
      Retiling best;
      for (unsigned j = 0; j < 4; ++j) {
        const auto next = neighbor(seed, j);
        if (next == mesh.size() || used[next]) continue;
        const auto& t = mesh[seed].pts;
        for (auto apex : mesh[next].pts) {
          if (std::find(t.begin(), t.end(), apex) != t.end()) continue;
          Retiling patch;
          const bool ok = close(seed, apex, patch);
          for (auto i : patch.old) inside[i] = 0;
          if (!ok) continue;
          const auto size = [](const Retiling& p) { return std::make_pair(p.old.size(), p.fresh.size()); };
          if (best.old.empty() || size(patch) < size(best)) best = std::move(patch);
        }
      }
      for (auto i : best.old) used[i] = 1;
      old.insert(old.end(), best.old.begin(), best.old.end());
      fresh.insert(fresh.end(), best.fresh.begin(), best.fresh.end());
    }
    if (old.empty()) return;
    if (!Conforms(mesh)) throw std::logic_error("Inconsistent BL cavity batch.");
    rejected.erase(std::remove_if(rejected.begin(), rejected.end(), [&](size_t i) { return used[i]; }), rejected.end());
  }
};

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
    if (added.empty()) {
      // Holding the entire front satisfies the cells but cannot commit a layer. Retry from the original obstructions.
      for (size_t v = 0; v < active.size(); ++v)
        if (active[v] && !held.count(wall.vertex_ids[v])) return true;
      break;
    }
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
}  // namespace front
}  // namespace
