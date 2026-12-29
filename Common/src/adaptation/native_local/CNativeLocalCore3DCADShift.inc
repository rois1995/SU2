/*!
 * \brief Select a common worker for connected stars of unresolved CAD wall diagonals.
 * Included by CNativeLocalCore3DShift.cpp inside namespace SU2NativeLocal3D.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
struct CADWallRequest {
  Id a, b, c;
  int face;
  double ratio;

  template <class Stream>
  void Fields(Stream& stream) {
    stream(a, b, c, face, ratio);
  }
};

struct CADStarLink {
  Id anchor, point;
  int lower, upper;

  template <class Stream>
  void Fields(Stream& stream) {
    stream(anchor, point, lower, upper);
  }
};

// Only the bounded selection is shared. Volume rows still travel once, to their destination.
template <class Row>
std::vector<Row> ShareCADSelection(World& world, MemoryBudget& budget, size_t base, const std::vector<Row>& local) {
  using namespace transfer_memory;
  const auto held = Add(base, Bytes(local));
  budget.Require(world, Add(held, Mul(world.size, Add(sizeof(std::vector<Row>), Mul(local.size(), sizeof(Row))))),
                 "CAD star selection messages exceed storage admission.");
  std::vector<std::vector<Row>> outgoing;
  LocalStep(world, [&] { outgoing.assign(world.size, local); });
  return Exchange(world, outgoing, budget, held, "CAD star selection exchange exceeds storage admission.");
}

struct CADGroup {
  Id parent;
  int lower, upper;
};

bool ShiftCADGroups(World& world, Owned& owned, MemoryBudget& budget, size_t base, std::vector<CADStarLink> links,
                    ShiftStats& stats, bool report) {
  using namespace transfer_memory;
  BorderMeeting chosen;
  {
    const auto all = ShareCADSelection(world, budget, base, links);
    budget.Require(world, Add(base, Bytes(links), Bytes(all), Mul(all.size(), 128)),
                   "CAD star labels exceed storage admission.");
    LocalStep(world, [&] {
      std::map<Id, CADGroup> groups;
      auto root = [&](Id id) {
        while (id != groups.at(id).parent) {
          auto& parent = groups.at(id).parent;
          parent = groups.at(parent).parent;
          id = parent;
        }
        return id;
      };
      for (const auto& e : all) groups.emplace(e.point, CADGroup{e.point, world.size, -1});
      for (const auto& e : all) {
        const Id a = root(e.anchor), b = root(e.point);
        if (a != b) groups.at(std::max(a, b)).parent = std::min(a, b);
      }
      for (const auto& e : all) {
        auto& component = groups.at(root(e.point));
        component.lower = std::min(component.lower, e.lower);
        component.upper = std::max(component.upper, e.upper);
      }
      chosen.points.reserve(groups.size());
      for (const auto& point : groups) {
        const auto& component = groups.at(root(point.first));
        if (component.upper > component.lower)
          chosen.points.push_back({point.first, component.lower, component.upper, false, false});
      }
    });
  }
  if (chosen.points.empty()) return false;
  std::vector<CADStarLink>().swap(links);
  stats = ShiftBorders(world, owned, chosen, Direction::Lower, budget, nullptr, report);
  return true;
}
}  // namespace

bool FocusCADChords(World& world, Owned& owned, MemoryBudget& budget, const std::vector<SurfaceEdge>& border,
                    ShiftStats& stats, bool report) {
  if (world.size == 1) return false;
  using namespace transfer_memory;
  const FocusAllocationGuard guard;
  const auto base = Add(budget.caller_bytes, budget.OwnedBytes(owned.size()), Bytes(border));
  constexpr size_t limit = 4 * SU2Native3D::MaximumCavityCells * PatchAttemptsPerPass;
  std::vector<CADStarLink> links;
  {
    budget.Require(world, Add(base, Mul(border.size(), sizeof(CADStarLink))), "CAD chord requests exceed admission.");
    std::vector<CADStarLink> local;
    LocalStep(world, [&] {
      local.reserve(border.size());
      for (const auto& e : border) local.push_back({e[0], e[1], world.rank, world.rank});
    });
    const auto requests = ShareCADSelection(world, budget, base, local);
    if (requests.empty()) return false;
    budget.Require(world, Add(base, Bytes(local), Bytes(requests), Mul(requests.size(), 128),
                              Mul(limit, sizeof(CADStarLink))), "CAD chord endpoints exceed admission.");
    bool full = false;
    LocalStep(world, [&] {
      links.reserve(limit);
      std::set<Id> points;
      for (const auto& e : requests) {
        points.insert(e.anchor);
        points.insert(e.point);
      }
      // A cell touching several requested endpoints must have a single destination.
      for (const auto& entry : owned) {
        Id anchor = UINT64_MAX;
        for (const auto& v : entry.second.cell.v) {
          if (!points.count(v.id)) continue;
          if (links.size() == limit) {
            full = true;
            return;
          }
          if (anchor == UINT64_MAX) anchor = v.id;
          links.push_back({anchor, v.id, world.rank, world.rank});
        }
      }
    });
    if (world.sum(int(full))) return false;
  }
  return ShiftCADGroups(world, owned, budget, base, std::move(links), stats, report);
}

bool FocusCADPatches(World& world, Owned& owned, MemoryBudget& budget, SurfaceGeometry& geometry, ShiftStats& stats,
                     bool report) {
  if (world.size == 1) return false;
  using transfer_memory::Add;
  using transfer_memory::Bytes;
  using transfer_memory::Mul;
  const FocusAllocationGuard guard;
  const auto base = Add(budget.caller_bytes, budget.OwnedBytes(owned.size()));
  constexpr size_t face_limit = PatchAttemptsPerPass * 16;
  constexpr size_t link_limit = 4 * SU2Native3D::MaximumCavityCells * PatchAttemptsPerPass;
  std::vector<CADStarLink> links;
  {
    std::vector<CADWallRequest> requests;
    budget.Require(world, Add(base, Mul(face_limit, sizeof(CADWallRequest))),
                   "CAD wall requests exceed storage admission.");
    LocalStep(world, [&] {
      requests.reserve(face_limit);
      const auto higher = [](const CADWallRequest& a, const CADWallRequest& b) {
        if (a.ratio != b.ratio) return a.ratio > b.ratio;
        return std::tie(a.a, a.b, a.c) < std::tie(b.a, b.b, b.c);
      };
      for (const auto& entry : owned) {
        const auto& row = entry.second;
        for (unsigned k = 0; k < 4; ++k) {
          if (!row.physical[k].present) continue;
          const Id facet = row.physical[k].facet;
          const int fid = geometry.CADFaceForFacet(facet);
          if (fid < 0) continue;
          const auto order = OrientedFace({0, 1, 2, 3}, k);
          SurfaceFace wall{{row.cell.v[order[0]].id, row.cell.v[order[1]].id, row.cell.v[order[2]].id}, facet};
          const auto samples = geometry.Samples(wall);
          const double error = *std::max_element(samples.distances.begin(), samples.distances.end());
          const double tolerance = geometry.Tolerance(facet);
          if (!(tolerance > 0 && error > tolerance && std::isfinite(error))) continue;
          std::sort(wall.v.begin(), wall.v.end());
          CADWallRequest candidate{wall.v[0], wall.v[1], wall.v[2], fid, error / tolerance};
          if (requests.size() == face_limit) {
            if (!higher(candidate, requests.front())) continue;
            std::pop_heap(requests.begin(), requests.end(), higher);
            requests.pop_back();
          }
          requests.push_back(candidate);
          std::push_heap(requests.begin(), requests.end(), higher);
        }
      }
    });
    const auto walls = ShareCADSelection(world, budget, base, requests);
    if (walls.empty()) return false;
    const auto selection = Add(Bytes(requests), Bytes(walls), Mul(walls.size(), 3 * 128));
    budget.Require(world, Add(base, selection), "CAD diagonal index exceeds storage admission.");
    std::map<SurfaceEdge, int> first;
    std::set<SurfaceEdge> diagonals;
    LocalStep(world, [&] {
      const auto mark = [&](Id a, Id b, int fid) {
        const SurfaceEdge e{a, b};
        const auto inserted = first.emplace(e, fid);
        if (!inserted.second && inserted.first->second == fid && !geometry.Feature(e) &&
            !geometry.FrozenSeamEdge(e) && !geometry.FindTrace(e))
          diagonals.insert(e);
      };
      for (const auto& f : walls) {
        mark(f.a, f.b, f.face);
        mark(f.b, f.c, f.face);
        mark(f.a, f.c, f.face);
      }
    });
    if (world.sum(diagonals.empty() ? 0 : 1) == 0) return false;
    using Corners = std::array<Id, 4>;
    constexpr size_t core_limit = link_limit / 4;
    std::vector<Corners> local;
    budget.Require(world, Add(base, selection, Mul(core_limit, sizeof(Corners))),
                   "CAD diagonal stars exceed storage admission.");
    const auto corners = [](const auto& points) {
      Corners ids{points[0].id, points[1].id, points[2].id, points[3].id};
      std::sort(ids.begin(), ids.end());
      return ids;
    };
    bool full = false;
    LocalStep(world, [&] {
      local.reserve(core_limit);
      for (const auto& entry : owned) {
        const auto ids = corners(entry.second.cell.v);
        bool incident = false;
        for (unsigned a = 0; a < 4 && !incident; ++a)
          for (unsigned b = a + 1; b < 4; ++b)
            if (diagonals.count({ids[a], ids[b]})) {
              incident = true;
              break;
            }
        if (!incident) continue;
        if (local.size() == core_limit) {
          full = true;
          return;
        }
        local.push_back(ids);
      }
    });
    if (world.sum(int(full))) return false;
    const auto core = ShareCADSelection(world, budget, Add(base, selection), local);
    if (core.empty()) return false;
    // RecoverCADDisk also needs the complete stars of the opposite points of face neighbours.
    const auto retained = Add(selection, Bytes(local), Bytes(core), Mul(core.size(), 4 * 96));
    budget.Require(world, Add(base, retained), "CAD cavity faces exceed storage admission.");
    const auto face = [](const Corners& ids, unsigned k) {
      SurfaceFaceKey key;
      unsigned j = 0;
      for (unsigned i = 0; i < 4; ++i)
        if (i != k) key[j++] = ids[i];
      return key;
    };
    std::set<SurfaceFaceKey> sides;
    LocalStep(world, [&] {
      for (const auto& ids : core)
        for (unsigned k = 0; k < 4; ++k) sides.insert(face(ids, k));
    });
    const auto meeting = MeetBorderPoints(world, owned, budget, retained, report);
    budget.Require(world, Add(base, retained, meeting.Bytes(), Mul(link_limit, sizeof(CADStarLink))),
                   "CAD cavity point links exceed storage admission.");
    LocalStep(world, [&] {
      links.reserve(link_limit);
      for (const auto& entry : owned) {
        const auto ids = corners(entry.second.cell.v);
        for (unsigned k = 0; k < 4; ++k) {
          if (!sides.count(face(ids, k))) continue;
          if (links.size() + 4 > link_limit) {
            full = true;
            return;
          }
          for (const auto id : ids) {
            const auto* mark = meeting.Find(id);
            links.push_back({ids.front(), id, mark ? mark->lower : world.rank, mark ? mark->upper : world.rank});
          }
          break;
        }
      }
    });
    // Retain the ordinary shifts when a rank could publish only part of its incidence.
    if (world.sum(int(full))) return false;
  }
  return ShiftCADGroups(world, owned, budget, base, std::move(links), stats, report);
}
