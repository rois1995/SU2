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

FaceKey Opposite(const Corners& v, unsigned j) {
  return MakeFaceKey(v[(j + 1) % 4], v[(j + 2) % 4], v[(j + 3) % 4]);
}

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

  void Propose(const std::vector<VolCellRef>& mesh, const std::vector<Point>& points,
               const std::vector<Vec3>& motion, double clearance, std::vector<size_t>& rejected) {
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
}  // namespace front
}  // namespace
