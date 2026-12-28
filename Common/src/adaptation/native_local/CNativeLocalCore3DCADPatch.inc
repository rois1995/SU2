/*!
 * \file CNativeLocalCore3DCADPatch.inc
 * \brief CAD-5B/5C/5D/5E + CAD-6A/6B/6C/6D/6F: Selective, priority-ordered, bounded single-apex CAD UV
 *        surface+volume patch reconstruction in a private transaction.
 *        Reuses PatchRepair's scope, Transaction/Undo, Copy, Relabel, ValidatePrescribedInterface, StageSurfaceCells,
 *        Screen (ExactlyPositive + FreshCellsTouch local/remote), Trial (Accept + OnEntityFace), and Install.
 *        Strictly enforces MaximumReplacementCells = 128 via moving-frontier connected subpatches (<= 64 initial cells),
 *        UV periodicity unwrapping, persistent UV binding reuse, per-pass cavity memoization, trim verification,
 *        signed fluid-oriented CAD normals (no std::abs, no vertex permutation), and pure geometric defect progress
 *        (E_max, E_exc; no angle-quality flip criterion).
 *        Included by CNativeLocalCore3DPatch.cpp inside namespace SU2NativeLocal3D.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

namespace {

struct CADUV2 {
  double u = 0.0;
  double v = 0.0;
};

double CADCross2(CADUV2 a, CADUV2 b, CADUV2 c) {
  return (b.u - a.u) * (c.v - a.v) - (b.v - a.v) * (c.u - a.u);
}

double CADUnwrapParam(double val, double ref, bool periodic, double period) {
  if (!periodic || !(period > 0.0) || !std::isfinite(period)) return val;
  const double shift = std::round((ref - val) / period) * period;
  return val + shift;
}

bool CADUnitNormal(Point a, Point b, Point c, Point& out) {
  const Point e1{b.x - a.x, b.y - a.y, b.z - a.z};
  const Point e2{c.x - a.x, c.y - a.y, c.z - a.z};
  const Point n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
  const double l = std::hypot(n.x, n.y, n.z);
  if (!(l > 1e-30) || !std::isfinite(l)) return false;
  out = {n.x / l, n.y / l, n.z / l};
  return true;
}

double CADTriArea(Point a, Point b, Point c) {
  const Point e1{b.x - a.x, b.y - a.y, b.z - a.z};
  const Point e2{c.x - a.x, c.y - a.y, c.z - a.z};
  const Point n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
  return 0.5 * std::hypot(n.x, n.y, n.z);
}

// Exact same Euclidean tet ratio as Mesh::EuclideanTetRatio (CNativeLocalCore3DMesh.cpp:166): vol6 / (max_a2 * lmax)
double CADTetRatio(Point a, Point b, Point c, Point d) {
  const auto sub = [](Point u, Point v) { return Point{u.x - v.x, u.y - v.y, u.z - v.z}; };
  const auto cross = [](Point u, Point v) {
    return Point{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
  };
  const auto dot = [](Point u, Point v) { return u.x * v.x + u.y * v.y + u.z * v.z; };
  const auto norm = [&](Point u) { return std::sqrt(dot(u, u)); };
  const Point ab = sub(b, a), ac = sub(c, a), ad = sub(d, a);
  const Point bc = sub(c, b), bd = sub(d, b), cd = sub(d, c);
  const double vol6 = dot(ab, cross(ac, ad));
  if (!(vol6 > 0.0) || !std::isfinite(vol6)) return -1.0;
  const double max_a2 = std::max({norm(cross(bc, bd)), norm(cross(ac, ad)), norm(cross(ab, ad)), norm(cross(ab, ac))});
  const double lmax = std::max({norm(ab), norm(ac), norm(ad), norm(bc), norm(bd), norm(cd)});
  if (!(max_a2 > 0.0 && lmax > 0.0)) return -1.0;
  return vol6 / (max_a2 * lmax);
}

// CAD-6D: 4-point quick defect screen. Projection failure returns +inf (indeterminate, never silently 0).
double CADTriQuickDefect(const SurfaceGeometry& geometry, int fid, Point p0, Point p1, Point p2, size_t* occt_calls) {
  static constexpr double w[4][3] = {
      {0.5, 0.5, 0.0}, {0.0, 0.5, 0.5}, {0.5, 0.0, 0.5}, {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0},
  };
  double mx = 0.0;
  for (int i = 0; i < 4; ++i) {
    const Point q{w[i][0] * p0.x + w[i][1] * p1.x + w[i][2] * p2.x,
                  w[i][0] * p0.y + w[i][1] * p1.y + w[i][2] * p2.y,
                  w[i][0] * p0.z + w[i][1] * p1.z + w[i][2] * p2.z};
    Point proj{};
    double pu = 0.0, pv = 0.0, pd = 0.0;
    bool in_trim = false;
    if (occt_calls) ++(*occt_calls);
    if (!geometry.CADProjectOnFace(q, fid, proj, pu, pv, pd, nullptr, in_trim)) {
      return std::numeric_limits<double>::infinity();
    }
    mx = std::max(mx, pd);
  }
  return mx;
}

// The interpolant 4*(a*y*z + b*z*x + c*x*y) only locates a probe. Its value never proves a defect.
std::optional<Point> CADInteriorProbe(Point p0, Point p1, Point p2, const std::array<double, 3>& mid, double tol) {
  const double peak = std::max({mid[0], mid[1], mid[2]});
  if (!(peak > 0.75 * tol && peak <= tol)) return std::nullopt;  // max(xy + yz + zx) = 1/3
  const double a = mid[1] / peak, b = mid[2] / peak, c = mid[0] / peak;
  const double x = a * (b + c - a), y = b * (c + a - b), z = c * (a + b - c);
  if (!(x > 0 && y > 0 && z > 0)) return std::nullopt;
  const double sum = x + y + z;
  return Point{(x * p0.x + y * p1.x + z * p2.x) / sum, (x * p0.y + y * p1.y + z * p2.y) / sum,
               (x * p0.z + y * p1.z + z * p2.z) / sum};
}

double CADTriDefect(const SurfaceGeometry& geometry, int fid, Point p0, Point p1, Point p2, bool& all_in_trim,
                    size_t* occt_calls, double disk_tol, const std::vector<int>* charts = nullptr,
                    const Point* oriented = nullptr) {
  static constexpr double w[13][3] = {
      {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0},
      {0.5, 0.5, 0.0}, {0.0, 0.5, 0.5}, {0.5, 0.0, 0.5},
      {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0},
      {2. / 3, 1. / 6, 1. / 6}, {1. / 6, 2. / 3, 1. / 6}, {1. / 6, 1. / 6, 2. / 3},
      {0.25, 0.375, 0.375}, {0.375, 0.25, 0.375}, {0.375, 0.375, 0.25},
  };
  double mx = 0.0;
  all_in_trim = true;
  std::array<double, 3> mid{};
  for (int i = 0; i < (disk_tol > 0 ? 14 : 7); ++i) {
    Point q{};
    if (i == 13) {
      const auto probe = CADInteriorProbe(p0, p1, p2, mid, disk_tol);
      if (!probe) break;
      q = *probe;
    } else {
      q = {w[i][0] * p0.x + w[i][1] * p1.x + w[i][2] * p2.x,
           w[i][0] * p0.y + w[i][1] * p1.y + w[i][2] * p2.y,
           w[i][0] * p0.z + w[i][1] * p1.z + w[i][2] * p2.z};
    }
    Point proj{};
    double pu = 0.0, pv = 0.0, pd = 0.0;
    bool in_trim = false;
    if (occt_calls) ++(*occt_calls);
    if (charts) {
      double nearest = std::numeric_limits<double>::infinity(), alignment = 0;
      for (int face : *charts) {
        Point normal{};
        if (occt_calls && face != fid) ++(*occt_calls);
        if (!geometry.CADProjectOnFace(q, face, proj, pu, pv, pd, oriented ? &normal : nullptr, in_trim) ||
            !in_trim || !(pd < nearest)) continue;
        nearest = pd;
        if (oriented)
          alignment = geometry.CADFaceNormalSign(face) *
                      (oriented->x * normal.x + oriented->y * normal.y + oriented->z * normal.z);
      }
      if (!std::isfinite(nearest) || (oriented && !(alignment > 0.05))) {
        all_in_trim = false;
        return std::numeric_limits<double>::infinity();
      }
      pd = nearest;
    } else {
      if (!geometry.CADProjectOnFace(q, fid, proj, pu, pv, pd, nullptr, in_trim)) {
        all_in_trim = false;
        return std::numeric_limits<double>::infinity();
      }
      if (i >= 3 && !in_trim) all_in_trim = false;
    }
    if (i >= 3 && i < 6) mid[i - 3] = pd;
    mx = std::max(mx, pd);
  }
  return mx;
}

double CADTriDefect7Pt(const SurfaceGeometry& geometry, int fid, Point p0, Point p1, Point p2, bool& all_in_trim,
                       size_t* occt_calls) {
  return CADTriDefect(geometry, fid, p0, p1, p2, all_in_trim, occt_calls, 0);
}

#include "CNativeLocalCore3DCADFill.inc"

double CADTriSignedDot(const SurfaceGeometry& geometry, int fid, double cad_sign, Point p0, Point p1, Point p2,
                       bool& in_trim_out, size_t* occt_calls) {
  in_trim_out = false;
  Point nt{};
  if (!CADUnitNormal(p0, p1, p2, nt)) return -2.0;
  const Point cen{(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0};
  Point proj{}, cn{};
  double pu = 0.0, pv = 0.0, pd = 0.0;
  if (occt_calls) ++(*occt_calls);
  if (!geometry.CADProjectOnFace(cen, fid, proj, pu, pv, pd, &cn, in_trim_out) || !in_trim_out) return -2.0;
  const double cnl = std::hypot(cn.x, cn.y, cn.z);
  if (!(cnl > 0.5)) return -2.0;
  return cad_sign * (nt.x * cn.x + nt.y * cn.y + nt.z * cn.z) / cnl;
}

void CADHashMix(uint64_t& h, uint64_t v) {
  h ^= v;
  h *= 1099511628211ULL;
}

uint64_t CADQuantize(double x) {
  if (!std::isfinite(x)) return 0x7fffffffffffffffULL;
  return static_cast<uint64_t>(static_cast<int64_t>(std::llround(x * 1e9)));
}

double CADClock(bool on) {
  return on ? SU2_MPI::Wtime() : 0.0;
}

}  // namespace

size_t PatchRepair::RunCADPatches() {
  if (!geometry_.HasCAD()) return 0;

  // Fast O(1) exit in selective mode when SurfaceDistance found zero unresolved CAD defects.
  if (mesh_.cad_candidates_populated_ && mesh_.cad_defect_candidates_.empty()) return 0;

  const double t_total_start = CADClock(report_);
  ++mesh_.sweep_;
  if (mesh_.options_.outward_collapses) {
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
  }

  // CAD-6A timing & diagnostic counters (print-only under report_).
  double t_groups = 0.0, t_stars = 0.0, t_uv = 0.0, t_flips = 0.0, t_splits = 0.0;
  double t_verify = 0.0, t_publish = 0.0, t_nochange = 0.0;
  size_t uv_hits = 0, uv_misses = 0, occt_projs = 0;
  size_t memo_skips = 0, no_free_skips = 0;
  size_t excl_surface = 0, excl_border = 0, excl_unresolved = 0;
  const size_t cands_in = mesh_.cad_defect_candidates_.size();

  struct GroupKey {
    int cad_face = -1;
    Id apex_id = 0;
    bool operator<(const GroupKey& o) const {
      return std::tie(cad_face, apex_id) < std::tie(o.cad_face, o.apex_id);
    }
  };
  struct GroupData {
    GroupKey key;
    Slot apex_slot = NoSlot;
    double r_max = 0.0;
    double e_exc = 0.0;
    std::map<Slot, double> defect_cells;  // cell -> r_T from SurfaceDistance (or fallback scan)
  };

  const double tg0 = CADClock(report_);
  std::map<GroupKey, GroupData> group_map;
  std::vector<Slot> standalone_defect_cells;

  if (mesh_.cad_candidates_populated_) {
    // CAD-6B: Selective mode consuming unresolved defects already recorded by SurfaceDistance.
    for (const auto& cand : mesh_.cad_defect_candidates_) {
      if (cand.cell >= mesh_.cells_.size()) continue;
      const auto& row = mesh_.cells_[cand.cell];
      if (!row.live) continue;
      unsigned phys_cnt = 0;
      for (unsigned k = 0; k < 4; ++k)
        if (row.neighbors[k] == Physical) ++phys_cnt;
      if (phys_cnt != 1 || row.neighbors[cand.face] != Physical) continue;
      const Slot apex_slot = row.vertices[cand.face];
      const auto& apex_pt = mesh_.points_[apex_slot];
      if (apex_pt.surface) {
        ++excl_surface;
        continue;
      }
      if (apex_pt.border) {
        ++excl_border;
        continue;
      }
      if (apex_pt.unresolved) {
        ++excl_unresolved;
        continue;
      }
      const double rt = (std::isfinite(cand.err) && cand.tol > 0.0) ? (cand.err / cand.tol) : 1e6;
      const GroupKey gk{cand.fid, apex_pt.node.id};
      auto& gd = group_map[gk];
      gd.key = gk;
      gd.apex_slot = apex_slot;
      gd.r_max = std::max(gd.r_max, rt);
      if (rt > 1.0) gd.e_exc += cand.area * (rt - 1.0);
      auto [it, ins] = gd.defect_cells.emplace(cand.cell, rt);
      if (!ins) it->second = std::max(it->second, rt);
    }
  } else {
    // Standalone fallback (only when CADPatchWork is invoked directly in unit tests without SurfaceDistance).
    for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
      const auto& row = mesh_.cells_[cell];
      if (!row.live) continue;
      unsigned phys_cnt = 0, phys_k = 0;
      bool cell_has_defect = false, probe_interior = false;
      for (unsigned k = 0; k < 4; ++k) {
        if (row.neighbors[k] != Physical) continue;
        ++phys_cnt;
        phys_k = k;
        const auto sf_k = mesh_.SurfaceFaceAt({cell, k});
        const int fid_k = geometry_.CADFaceForFacet(sf_k.facet);
        if (fid_k < 0) continue;
        const double tol_k = geometry_.Tolerance(sf_k.facet);
        if (!(tol_k > 0.0)) continue;
        const auto fslots_k = OrientedFace(row.vertices, k);
        const double err_k = CADTriQuickDefect(geometry_, fid_k, mesh_.points_[fslots_k[0]].node.p,
                                               mesh_.points_[fslots_k[1]].node.p, mesh_.points_[fslots_k[2]].node.p,
                                               report_ ? &occt_projs : nullptr);
        if (!std::isfinite(err_k) || err_k > tol_k) cell_has_defect = true;
        if (err_k > 0.75 * tol_k) probe_interior = true;
      }
      if (cell_has_defect || probe_interior) standalone_defect_cells.push_back(cell);
      if (phys_cnt != 1 || !cell_has_defect) continue;
      const auto sf = mesh_.SurfaceFaceAt({cell, phys_k});
      const int fid = geometry_.CADFaceForFacet(sf.facet);
      if (fid < 0) continue;
      const Slot apex_slot = row.vertices[phys_k];
      const auto& apex_pt = mesh_.points_[apex_slot];
      if (apex_pt.surface) {
        ++excl_surface;
        continue;
      }
      if (apex_pt.border) {
        ++excl_border;
        continue;
      }
      if (apex_pt.unresolved) {
        ++excl_unresolved;
        continue;
      }
      const double tol = geometry_.Tolerance(sf.facet);
      if (!(tol > 0.0)) continue;
      const auto fslots = OrientedFace(row.vertices, phys_k);
      const Point p0 = mesh_.points_[fslots[0]].node.p;
      const Point p1 = mesh_.points_[fslots[1]].node.p;
      const Point p2 = mesh_.points_[fslots[2]].node.p;
      const double err = CADTriQuickDefect(geometry_, fid, p0, p1, p2, report_ ? &occt_projs : nullptr);
      const double rt = std::isfinite(err) ? (err / tol) : 1e6;
      if (!(rt > 1.0)) continue;
      const GroupKey gk{fid, apex_pt.node.id};
      auto& gd = group_map[gk];
      gd.key = gk;
      gd.apex_slot = apex_slot;
      gd.r_max = std::max(gd.r_max, rt);
      gd.e_exc += CADTriArea(p0, p1, p2) * (rt - 1.0);
      gd.defect_cells[cell] = rt;
    }
  }

  // CAD-6B 4.3: Deterministic geometric priority ordering: (R_P desc, E_P desc, fid asc, apex_id asc).
  std::vector<GroupData> ordered_groups;
  ordered_groups.reserve(group_map.size());
  for (auto& [gk, gd] : group_map) ordered_groups.push_back(std::move(gd));
  std::sort(ordered_groups.begin(), ordered_groups.end(), [](const GroupData& a, const GroupData& b) {
    if (a.r_max != b.r_max) return a.r_max > b.r_max;
    if (a.e_exc != b.e_exc) return a.e_exc > b.e_exc;
    return a.key < b.key;
  });
  t_groups += CADClock(report_) - tg0;

  constexpr size_t kMaxInitSubpatch = 64;  // leaves 64-cell headroom for splits under MaximumReplacementCells=128
  constexpr int kMaxSubRounds = 4;
  constexpr size_t kMaxCADPatchTxPerPass = 128;
  constexpr size_t kMaxMemoEntries = 4096;
  const double base_min_tet_ratio = mesh_.options_.min_euclidean_tet_ratio;

  size_t tx_attempted = 0, tx_accepted = 0, total_flips = 0, total_splits = 0;
  size_t max_in = 0, max_out = 0;
  std::map<std::string, size_t> ref_counts;

  for (const auto& gd : ordered_groups) {
    if (tx_attempted >= kMaxCADPatchTxPerPass) break;
    const int fid = gd.key.cad_face;
    const double cad_sign = geometry_.CADFaceNormalSign(fid);
    if (cad_sign == 0.0) {
      ref_counts["AmbiguousSign"]++;
      continue;
    }
    bool u_per = false, v_per = false;
    double u_period = 0.0, v_period = 0.0;
    geometry_.CADFacePeriodicity(fid, u_per, u_period, v_per, v_period);

    const Slot apex_slot = gd.apex_slot;
    std::set<std::array<Id, 4>> visited_seeds;

    for (int sub_round = 0; sub_round < kMaxSubRounds; ++sub_round) {
      if (tx_attempted >= kMaxCADPatchTxPerPass) break;
      if (mesh_.points_[apex_slot].removed) break;

      const double ts0 = CADClock(report_);
      // Re-collect live single-physical-face cells of this (fid, apex_slot) from the apex's star
      std::vector<Slot> all_cells;
      std::map<Slot, double> cell_rt;
      std::map<Slot, Id> cell_facet;
      std::map<Slot, unsigned> cell_phys;
      const Slot start_cell = mesh_.points_[apex_slot].incident;
      if (start_cell == NoSlot) {
        t_stars += CADClock(report_) - ts0;
        break;
      }
      std::vector<Slot> star_bfs{start_cell};
      std::set<Slot> seen_star{start_cell};
      for (size_t i = 0; i < star_bfs.size(); ++i) {
        const Slot sc = star_bfs[i];
        const auto& row = mesh_.cells_[sc];
        if (!row.live) continue;
        unsigned phys_cnt = 0, phys_k = 0;
        for (unsigned k = 0; k < 4; ++k) {
          if (row.neighbors[k] == Physical) {
            ++phys_cnt;
            phys_k = k;
          }
          const int nb = row.neighbors[k];
          if (row.vertices[k] != apex_slot && nb >= 0 && seen_star.insert(static_cast<Slot>(nb)).second)
            star_bfs.push_back(static_cast<Slot>(nb));
        }
        if (phys_cnt != 1 || row.vertices[phys_k] != apex_slot) continue;
        const auto sf = mesh_.SurfaceFaceAt({sc, phys_k});
        if (geometry_.CADFaceForFacet(sf.facet) != fid) continue;
        const double tol = geometry_.Tolerance(sf.facet);
        if (!(tol > 0.0)) continue;
        all_cells.push_back(sc);
        cell_facet[sc] = sf.facet;
        cell_phys[sc] = phys_k;
        // On sub_round == 0, reuse defect ratio already measured by SurfaceDistance (ZERO extra OCCT calls!).
        // On subsequent sub_rounds (after a commit modified this apex), quick-screen newly formed cells.
        const auto dit = gd.defect_cells.find(sc);
        if (sub_round == 0) {
          if (dit != gd.defect_cells.end() && dit->second > 1.0) cell_rt[sc] = dit->second;
        } else {
          const auto fslots = OrientedFace(row.vertices, phys_k);
          const Point p0 = mesh_.points_[fslots[0]].node.p;
          const Point p1 = mesh_.points_[fslots[1]].node.p;
          const Point p2 = mesh_.points_[fslots[2]].node.p;
          const double err = CADTriQuickDefect(geometry_, fid, p0, p1, p2, report_ ? &occt_projs : nullptr);
          const double rt = std::isfinite(err) ? (err / tol) : 1e6;
          if (rt > 1.0) cell_rt[sc] = rt;
        }
      }
      if (all_cells.size() < 2 || cell_rt.empty()) {
        t_stars += CADClock(report_) - ts0;
        break;
      }

      // Pick worst unvisited failing cell deterministically
      Slot seed = NoSlot;
      double best_rt = 1.0;
      std::array<Id, 4> seed_key{};
      for (const auto& [sc, rt] : cell_rt) {
        const auto key = mesh_.Key(mesh_.cells_[sc].vertices);
        if (visited_seeds.count(key)) continue;
        if (seed == NoSlot || rt > best_rt || (rt == best_rt && key < seed_key)) {
          seed = sc;
          best_rt = rt;
          seed_key = key;
        }
      }
      if (seed == NoSlot) {
        t_stars += CADClock(report_) - ts0;
        break;
      }
      visited_seeds.insert(seed_key);

      // Extract a SINGLE edge-connected component via BFS from `seed` (up to kMaxInitSubpatch <= 64)
      std::vector<Slot> region;
      {
        std::map<SurfaceEdge, std::vector<Slot>> e2c;
        for (Slot sc : all_cells) {
          const auto fslots = OrientedFace(mesh_.cells_[sc].vertices, cell_phys.at(sc));
          for (unsigned k = 0; k < 3; ++k) {
            const Id a = mesh_.points_[fslots[k]].node.id;
            const Id b = mesh_.points_[fslots[(k + 1) % 3]].node.id;
            e2c[EdgeOf(a, b)].push_back(sc);
          }
        }
        std::set<Slot> chosen{seed};
        using PQItem = std::pair<double, Slot>;
        std::priority_queue<PQItem> pq;
        pq.push({best_rt, seed});
        while (!pq.empty() && chosen.size() < kMaxInitSubpatch) {
          const Slot cur = pq.top().second;
          pq.pop();
          const auto fslots = OrientedFace(mesh_.cells_[cur].vertices, cell_phys.at(cur));
          for (unsigned k = 0; k < 3; ++k) {
            const Id a = mesh_.points_[fslots[k]].node.id;
            const Id b = mesh_.points_[fslots[(k + 1) % 3]].node.id;
            const auto ek = EdgeOf(a, b);
            if (geometry_.Feature(ek) || geometry_.FrozenSeamEdge(ek)) continue;
            for (Slot nb : e2c[ek]) {
              if (chosen.size() >= kMaxInitSubpatch) break;
              if (chosen.insert(nb).second) {
                const double nrt = cell_rt.count(nb) ? cell_rt.at(nb) : 0.0;
                pq.push({nrt, nb});
              }
            }
          }
        }
        region.assign(chosen.begin(), chosen.end());
      }
      std::sort(region.begin(), region.end());
      if (region.size() < 2) {
        t_stars += CADClock(report_) - ts0;
        break;
      }

      // CAD-6B 4.2: Cheap pre-check of constrained edges BEFORE opening transaction or calling OCCT.
      std::map<Id, Slot> pre_id_to_slot;
      std::map<SurfaceEdge, int> pre_ecnt;
      for (Slot sc : region) {
        const auto fslots = OrientedFace(mesh_.cells_[sc].vertices, cell_phys.at(sc));
        for (unsigned k = 0; k < 3; ++k) {
          const Id a = mesh_.points_[fslots[k]].node.id;
          const Id b = mesh_.points_[fslots[(k + 1) % 3]].node.id;
          pre_id_to_slot[a] = fslots[k];
          pre_ecnt[EdgeOf(a, b)]++;
        }
      }
      std::set<SurfaceEdge> constrained;
      size_t free_interior_edges = 0;
      const std::set<Slot> region_set(region.begin(), region.end());
      for (const auto& [ek, cnt] : pre_ecnt) {
        if (cnt != 2 || geometry_.Feature(ek) || geometry_.FrozenSeamEdge(ek)) {
          constrained.insert(ek);
          continue;
        }
        const Slot sa = pre_id_to_slot.at(ek[0]), sb = pre_id_to_slot.at(ek[1]);
        Slot e_seed = NoSlot;
        for (Slot sc : region) {
          const auto& cv = mesh_.cells_[sc].vertices;
          if (std::find(cv.begin(), cv.end(), sa) != cv.end() &&
              std::find(cv.begin(), cv.end(), sb) != cv.end()) {
            e_seed = sc;
            break;
          }
        }
        if (e_seed == NoSlot) {
          constrained.insert(ek);
          continue;
        }
        const auto ring = mesh_.EdgeRing(Edge{sa, sb}, e_seed);
        if (ring.border || ring.cells.size() != 2 || !region_set.count(ring.cells[0]) ||
            !region_set.count(ring.cells[1])) {
          constrained.insert(ek);
        } else {
          ++free_interior_edges;
        }
      }
      t_stars += CADClock(report_) - ts0;

      if (free_interior_edges == 0) {
        ++no_free_skips;
        if (region.size() == all_cells.size()) break;
        continue;
      }

      // Compute exact Mesh::Prepare req_ratio = min(min_euclidean_tet_ratio, old_min) for this subpatch
      double min_tet_ratio = 0.0;
      if (base_min_tet_ratio > 0.0) {
        double old_min = std::numeric_limits<double>::infinity();
        for (Slot sc : region) old_min = std::min(old_min, mesh_.EuclideanTetRatio(mesh_.cells_[sc].vertices));
        min_tet_ratio = std::min(base_min_tet_ratio, old_min);
      }
      const Id template_facet = cell_facet.at(region[0]);
      const double tol = geometry_.Tolerance(template_facet);

      // CAD-6C: Compute canonical cavity hash (connectivity + coords + constrained edges + tol/ratio).
      uint64_t cavity_hash = 14695981039346656037ULL;
      CADHashMix(cavity_hash, static_cast<uint64_t>(fid));
      CADHashMix(cavity_hash, gd.key.apex_id);
      const Point p_apex = mesh_.points_[apex_slot].node.p;
      CADHashMix(cavity_hash, CADQuantize(p_apex.x));
      CADHashMix(cavity_hash, CADQuantize(p_apex.y));
      CADHashMix(cavity_hash, CADQuantize(p_apex.z));
      CADHashMix(cavity_hash, CADQuantize(tol));
      CADHashMix(cavity_hash, CADQuantize(min_tet_ratio));
      std::vector<std::array<Id, 4>> sorted_cell_keys;
      sorted_cell_keys.reserve(region.size());
      for (Slot sc : region) sorted_cell_keys.push_back(mesh_.Key(mesh_.cells_[sc].vertices));
      std::sort(sorted_cell_keys.begin(), sorted_cell_keys.end());
      for (const auto& ck : sorted_cell_keys)
        for (Id vid : ck) CADHashMix(cavity_hash, vid);
      for (const auto& [vid, sl] : pre_id_to_slot) {
        const Point& pt = mesh_.points_[sl].node.p;
        CADHashMix(cavity_hash, vid);
        CADHashMix(cavity_hash, CADQuantize(pt.x));
        CADHashMix(cavity_hash, CADQuantize(pt.y));
        CADHashMix(cavity_hash, CADQuantize(pt.z));
      }
      for (const auto& ek : constrained) {
        CADHashMix(cavity_hash, ek[0]);
        CADHashMix(cavity_hash, ek[1]);
      }

      if (mesh_.cad_patch_memo_.count(cavity_hash)) {
        ++memo_skips;
        if (region.size() == all_cells.size()) break;
        continue;
      }

      const double t_att_start = CADClock(report_);
      ++tx_attempted;
      Attempt patch;
      patch.region = region;

      // Private transaction using PatchRepair's scope + Transaction/Undo!
      const auto scope = geometry_.OpenPatchScope(LiveBytes());
      Transaction transaction(mesh_, geometry_);
      auto refusal = Copy(patch);
      bool uv_proj_failed = false;

      double e_max_before = 0.0, e_exc_before = 0.0;
      double e_max_after = 0.0, e_exc_after = 0.0;
      size_t local_flips = 0, local_splits = 0;

      if (refusal == PatchRefusal::None) {
        struct PTri {
          std::array<Id, 3> v{};  // outward/fluid winding (same as OrientedFace)
          Id facet = 0;
          bool alive = true;
        };
        std::vector<PTri> tris;
        std::map<Id, Point> p3;
        std::map<Id, CADUV2> uv;
        const auto& id_to_slot = pre_id_to_slot;

        for (Slot sc : region) {
          const auto& row = mesh_.cells_[sc];
          const unsigned pk = cell_phys.at(sc);
          const auto fslots = OrientedFace(row.vertices, pk);
          std::array<Id, 3> tv{};
          for (unsigned k = 0; k < 3; ++k) {
            tv[k] = mesh_.points_[fslots[k]].node.id;
            p3[tv[k]] = mesh_.points_[fslots[k]].node.p;
          }
          tris.push_back({tv, cell_facet.at(sc), true});
        }

        // CAD-6D: Reuse persistent (u, v) CAD bindings via CADVertexUV before falling back to OCCT inverse projection.
        const double tuv0 = CADClock(report_);
        bool uv_ok = true;
        std::map<Id, std::vector<Id>> v_adj;
        for (const auto& t : tris) {
          for (unsigned k = 0; k < 3; ++k) {
            const Id a = t.v[k], b = t.v[(k + 1) % 3];
            v_adj[a].push_back(b);
            v_adj[b].push_back(a);
          }
        }
        std::map<Id, CADUV2> raw_uv;
        for (const auto& [vid, pt] : p3) {
          double pu = 0.0, pv = 0.0;
          if (geometry_.CADVertexUV(vid, fid, pu, pv)) {
            ++uv_hits;
            raw_uv[vid] = {pu, pv};
          } else {
            ++uv_misses;
            Point proj{};
            double pd = 0.0;
            bool in_trim = false;
            if (report_) ++occt_projs;
            if (!geometry_.CADProjectOnFace(pt, fid, proj, pu, pv, pd, nullptr, in_trim)) {
              uv_ok = false;
              break;
            }
            raw_uv[vid] = {pu, pv};
          }
        }
        if (uv_ok && !tris.empty()) {
          const Id root_v = tris[0].v[0];
          uv[root_v] = raw_uv.at(root_v);
          std::queue<Id> q;
          q.push(root_v);
          while (!q.empty()) {
            const Id u_id = q.front();
            q.pop();
            const CADUV2 ref_uv = uv.at(u_id);
            for (Id nb : v_adj[u_id]) {
              if (uv.count(nb)) continue;
              const CADUV2 r = raw_uv.at(nb);
              uv[nb] = {CADUnwrapParam(r.u, ref_uv.u, u_per, u_period),
                        CADUnwrapParam(r.v, ref_uv.v, v_per, v_period)};
              q.push(nb);
            }
          }
          if (uv.size() != p3.size()) uv_ok = false;
        }
        t_uv += CADClock(report_) - tuv0;

        if (!uv_ok) {
          refusal = PatchRefusal::Geometry;
          uv_proj_failed = true;
        } else {
          // Determine consistent 2D UV orientation from majority of subpatch triangles
          double uv_area_sum = 0.0;
          for (const auto& t : tris) uv_area_sum += CADCross2(uv.at(t.v[0]), uv.at(t.v[1]), uv.at(t.v[2]));
          const double uv_orient = (uv_area_sum >= 0.0) ? 1.0 : -1.0;

          const Id apex_id = gd.key.apex_id;
          size_t* proj_cnt = report_ ? &occt_projs : nullptr;

          // Strict validity predicate: NO index permutation, NO std::abs!
          auto valid_tri = [&](Id v0, Id v1, Id v2) -> bool {
            if (CADCross2(uv.at(v0), uv.at(v1), uv.at(v2)) * uv_orient <= 1e-12) return false;
            const Point a = p3.at(v0), b = p3.at(v1), c = p3.at(v2);
            if (SU2Native3D::Orientation(a, c, b, p_apex) <= 0) return false;
            if (min_tet_ratio > 0.0 && CADTetRatio(a, c, b, p_apex) < min_tet_ratio) return false;
            bool in_trim = false;
            const double dc = CADTriSignedDot(geometry_, fid, cad_sign, a, b, c, in_trim, proj_cnt);
            if (!in_trim || !(dc > 0.05)) return false;
            return true;
          };

          auto patch_defect = [&](double& emax, double& eexc, size_t& live_cnt) {
            emax = 0.0;
            eexc = 0.0;
            live_cnt = 0;
            for (const auto& t : tris) {
              if (!t.alive) continue;
              ++live_cnt;
              bool in_trim = true;
              const double e =
                  CADTriDefect7Pt(geometry_, fid, p3.at(t.v[0]), p3.at(t.v[1]), p3.at(t.v[2]), in_trim, proj_cnt);
              const double rt = std::isfinite(e) ? (e / tol) : 1e6;
              emax = std::max(emax, rt);
              if (rt > 1.0) eexc += CADTriArea(p3.at(t.v[0]), p3.at(t.v[1]), p3.at(t.v[2])) * (rt - 1.0);
            }
          };

          // Pure geometric UV flip pass (untangle canyons + reduce chord error; NO better_ang!)
          auto uv_flip_pass = [&]() {
            const double tf0 = CADClock(report_);
            for (int pass = 0; pass < 8; ++pass) {
              bool changed = false;
              std::map<SurfaceEdge, std::vector<size_t>> e2t;
              for (size_t i = 0; i < tris.size(); ++i) {
                if (!tris[i].alive) continue;
                for (unsigned k = 0; k < 3; ++k) e2t[EdgeOf(tris[i].v[k], tris[i].v[(k + 1) % 3])].push_back(i);
              }
              std::set<size_t> touched;
              for (const auto& [ek, ts] : e2t) {
                if (ts.size() != 2 || constrained.count(ek)) continue;
                if (!tris[ts[0]].alive || !tris[ts[1]].alive) continue;
                if (touched.count(ts[0]) || touched.count(ts[1])) continue;
                auto& t0 = tris[ts[0]];
                auto& t1 = tris[ts[1]];
                int pos_a = -1, pos_b = -1;
                for (int k = 0; k < 3; ++k) {
                  if (t0.v[k] != ek[0] && t0.v[k] != ek[1]) pos_a = k;
                  if (t1.v[k] != ek[0] && t1.v[k] != ek[1]) pos_b = k;
                }
                if (pos_a < 0 || pos_b < 0) continue;
                const Id a = t0.v[pos_a], u0 = t0.v[(pos_a + 1) % 3], u1 = t0.v[(pos_a + 2) % 3];
                const Id b = t1.v[pos_b];
                if (a == b || e2t.count(EdgeOf(a, b))) continue;
                if (id_to_slot.count(a) && id_to_slot.count(b)) {
                  if (mesh_.FlipEdgeRefusal(id_to_slot.at(a), id_to_slot.at(b), PatchMaximumCells) !=
                      Mesh::FlipNewEdge::Free)
                    continue;
                }
                if (!valid_tri(a, u0, b) || !valid_tri(b, u1, a)) continue;

                bool it0 = false, it1 = false, nit0 = false, nit1 = false;
                const double old_dc =
                    std::min(CADTriSignedDot(geometry_, fid, cad_sign, p3.at(t0.v[0]), p3.at(t0.v[1]), p3.at(t0.v[2]),
                                             it0, proj_cnt),
                             CADTriSignedDot(geometry_, fid, cad_sign, p3.at(t1.v[0]), p3.at(t1.v[1]), p3.at(t1.v[2]),
                                             it1, proj_cnt));
                const double new_dc =
                    std::min(CADTriSignedDot(geometry_, fid, cad_sign, p3.at(a), p3.at(u0), p3.at(b), nit0, proj_cnt),
                             CADTriSignedDot(geometry_, fid, cad_sign, p3.at(b), p3.at(u1), p3.at(a), nit1, proj_cnt));
                Point pm0{}, pm1{};
                double u_d = 0, v_d = 0, old_me = 0, new_me = 0;
                bool tr0 = false, tr1 = false;
                const Point mid_old{0.5 * (p3.at(u0).x + p3.at(u1).x), 0.5 * (p3.at(u0).y + p3.at(u1).y),
                                    0.5 * (p3.at(u0).z + p3.at(u1).z)};
                const Point mid_new{0.5 * (p3.at(a).x + p3.at(b).x), 0.5 * (p3.at(a).y + p3.at(b).y),
                                    0.5 * (p3.at(a).z + p3.at(b).z)};
                if (proj_cnt) *proj_cnt += 2;
                if (!geometry_.CADProjectOnFace(mid_old, fid, pm0, u_d, v_d, old_me, nullptr, tr0)) continue;
                if (!geometry_.CADProjectOnFace(mid_new, fid, pm1, u_d, v_d, new_me, nullptr, tr1) || !tr1) continue;

                const bool untangle = (old_dc < 0.70 && new_dc > old_dc + 0.05);
                const bool err_drop = (old_me > tol && new_me < old_me - 1e-3 * tol && new_dc >= old_dc);
                if (untangle || err_drop) {
                  t0.v = {a, u0, b};
                  t1.v = {b, u1, a};
                  touched.insert(ts[0]);
                  touched.insert(ts[1]);
                  ++local_flips;
                  changed = true;
                }
              }
              if (!changed) break;
            }
            t_flips += CADClock(report_) - tf0;
          };

          size_t live_cells = region.size();
          // Defer 7-pt patch_defect(before) until at least 1 flip/split actually happens (saves 7*N OCCT calls on NoChange!)
          const std::vector<PTri> orig_tris = tris;

          uv_flip_pass();

          // Bounded UV midpoint splits inside the subpatch (strictly enforcing live_cells + 2 <= 128)
          const double tsp0 = CADClock(report_);
          Id next_temp_id = PatchTemporaryIds;
          std::map<Id, BoundaryPoint> new_cad_params;
          std::set<SurfaceEdge> dead_local;
          for (int iter = 0; iter < 64; ++iter) {
            if (live_cells + 2 > SU2Native3D::MaximumReplacementCells) break;
            std::map<SurfaceEdge, std::vector<size_t>> e2t;
            for (size_t i = 0; i < tris.size(); ++i) {
              if (!tris[i].alive) continue;
              for (unsigned k = 0; k < 3; ++k) e2t[EdgeOf(tris[i].v[k], tris[i].v[(k + 1) % 3])].push_back(i);
            }
            SurfaceEdge best_e{0, 0};
            double best_err = tol;
            for (const auto& [ek, ts] : e2t) {
              if (ts.size() != 2 || constrained.count(ek) || dead_local.count(ek)) continue;
              const Point mid{0.5 * (p3.at(ek[0]).x + p3.at(ek[1]).x), 0.5 * (p3.at(ek[0]).y + p3.at(ek[1]).y),
                              0.5 * (p3.at(ek[0]).z + p3.at(ek[1]).z)};
              Point pm{};
              double u_d = 0, v_d = 0, d = 0;
              bool tr = false;
              if (proj_cnt) ++(*proj_cnt);
              if (geometry_.CADProjectOnFace(mid, fid, pm, u_d, v_d, d, nullptr, tr) && tr && d > best_err) {
                best_err = d;
                best_e = ek;
              }
            }
            if (best_e[0] == 0 && best_e[1] == 0) break;

            const double um = 0.5 * (uv.at(best_e[0]).u + uv.at(best_e[1]).u);
            const double vm = 0.5 * (uv.at(best_e[0]).v + uv.at(best_e[1]).v);
            Point ev_p{};
            bool ev_trim = false;
            if (!geometry_.CADEvaluateFace(fid, um, vm, ev_p, nullptr, ev_trim) || !ev_trim) {
              dead_local.insert(best_e);
              continue;
            }
            Point proj_p{};
            double pu = 0, pv = 0, pd = 0;
            bool pr_trim = false;
            if (proj_cnt) ++(*proj_cnt);
            if (!geometry_.CADProjectOnFace(ev_p, fid, proj_p, pu, pv, pd, nullptr, pr_trim) || !pr_trim) {
              dead_local.insert(best_e);
              continue;
            }
            const Id mid_id = next_temp_id++;
            p3[mid_id] = proj_p;
            uv[mid_id] = {CADUnwrapParam(pu, um, u_per, u_period), CADUnwrapParam(pv, vm, v_per, v_period)};

            const auto ts = e2t.at(best_e);
            std::array<PTri, 4> ch;
            bool ok = true;
            for (int pi = 0; pi < 2; ++pi) {
              const auto& pt = tris[ts[pi]];
              int p0 = -1, p1 = -1;
              for (int k = 0; k < 3; ++k) {
                if (pt.v[k] == best_e[0]) p0 = k;
                if (pt.v[k] == best_e[1]) p1 = k;
              }
              ch[2 * pi] = pt;
              ch[2 * pi].v[p1] = mid_id;
              ch[2 * pi + 1] = pt;
              ch[2 * pi + 1].v[p0] = mid_id;
              if (!valid_tri(ch[2 * pi].v[0], ch[2 * pi].v[1], ch[2 * pi].v[2]) ||
                  !valid_tri(ch[2 * pi + 1].v[0], ch[2 * pi + 1].v[1], ch[2 * pi + 1].v[2])) {
                ok = false;
                break;
              }
            }
            if (!ok) {
              p3.erase(mid_id);
              uv.erase(mid_id);
              dead_local.insert(best_e);
              continue;
            }
            BoundaryPoint bp;
            bp.node = {mid_id, proj_p};
            bp.binding = {Id(fid), SU2NativeGeometry::kCADBindingVersion, 2, pu, pv};
            new_cad_params.emplace(mid_id, bp);

            tris[ts[0]].alive = false;
            tris[ts[1]].alive = false;
            for (int k = 0; k < 4; ++k) tris.push_back(ch[k]);
            live_cells += 2;
            ++local_splits;
            if (local_splits % 4 == 0) uv_flip_pass();
          }
          t_splits += CADClock(report_) - tsp0;
          if (local_splits > 0) uv_flip_pass();

          if (local_flips == 0 && local_splits == 0) {
            refusal = PatchRefusal::NoChange;
          } else {
            // Compute exact 7-pt defect before and after ONLY when the patch actually changed!
            size_t fin_live = 0;
            patch_defect(e_max_after, e_exc_after, fin_live);
            std::vector<PTri> saved_after = std::move(tris);
            tris = orig_tris;
            size_t init_live = 0;
            patch_defect(e_max_before, e_exc_before, init_live);
            tris = std::move(saved_after);

            if (fin_live > SU2Native3D::MaximumReplacementCells) {
              refusal = PatchRefusal::TooBig;
            } else if (!(e_exc_after < e_exc_before - 1e-6 * std::max(1.0, e_exc_before) ||
                         e_max_after < e_max_before - 1e-4) ||
                       e_max_after > e_max_before + 1e-4) {
              refusal = PatchRefusal::NoGain;
            } else {
              auto& prop = patch.proposal;
              prop.parameters = patch.input.parameters;
              for (const auto& [tid, bp] : new_cad_params) prop.parameters.emplace(tid, bp);
              Id cid_seq = region.size();
              for (const auto& t : tris) {
                if (!t.alive) continue;
                Cell cell;
                cell.id = cid_seq++;
                cell.v[0] = {t.v[0], p3.at(t.v[0])};
                cell.v[1] = {t.v[2], p3.at(t.v[2])};
                cell.v[2] = {t.v[1], p3.at(t.v[1])};
                cell.v[3] = {apex_id, p_apex};
                prop.cells.push_back(cell);
                prop.surface.push_back({{t.v[0], t.v[1], t.v[2]}, t.facet});
              }
            }
          }
        }
      }

      if (refusal == PatchRefusal::None) {
        const double tv0 = CADClock(report_);
        refusal = Relabel(patch);
        if (refusal == PatchRefusal::None) refusal = Interface(patch);
        if (refusal == PatchRefusal::None) {
          transaction.OpenPoints();
          StageSurfaceCells(patch, transaction);
          if (RemovesFixedPoint(patch)) refusal = PatchRefusal::RemovedFixed;
          else if (!mesh_.Fits(patch.region.size(), patch.fresh.size(), cell_limit_)) refusal = PatchRefusal::Memory;
          else {
            patch.plan = mesh_.Prepare(patch.region, patch.fresh, {}, &patch.physical);
            if (!patch.plan.Accepted()) refusal = PatchRefusal::Prepare;
            else if (!mesh_.ExactlyPositive(patch.plan)) refusal = PatchRefusal::Exact;
            else {
              auto* exchange_contacts = report_ ? &stats_.surface_flips.exchange_contacts : nullptr;
              if (mesh_.FreshCellsTouch(patch.fresh, patch.region, index_ ? &*index_ : nullptr, remote_, stats_.surface,
                                        report_, exchange_contacts))
                refusal = PatchRefusal::Contact;
            }
          }
        }
        t_verify += CADClock(report_) - tv0;
      }

      if (refusal == PatchRefusal::None) {
        const double tp0 = CADClock(report_);
        transaction.OpenTrial(patch.publish.size());
        bool inside = true;
        if (!CandidateCall([&] {
              for (const auto& point : patch.publish) {
                SurfacePlacement placement;
                placement.point = point;
                geometry_.Accept(std::move(placement));
              }
              for (const auto& face : patch.final_faces) {
                const bool old = std::any_of(patch.old_faces.begin(), patch.old_faces.end(),
                                             [&](const SkinFace& other) { return face.Same(other); });
                if (old) continue;
                if (!geometry_.OnEntityFace(SurfaceFace{face.ids, face.binding.facet})) {
                  inside = false;
                  return;
                }
              }
            }))
          refusal = PatchRefusal::SubError;
        else if (!inside)
          refusal = PatchRefusal::Geometry;
        if (refusal == PatchRefusal::None) {
          Install(patch, transaction);
          ++tx_accepted;
          total_flips += local_flips;
          total_splits += local_splits;
          max_in = std::max(max_in, patch.region.size());
          max_out = std::max(max_out, patch.fresh.size());
          // CAD-6D: Record all vertices of committed patch cells for conditional local SurfaceDistance re-evaluation.
          for (const auto& fv : patch.fresh)
            for (Slot s : fv) mesh_.cad_modified_verts_.insert(s);
        }
        t_publish += CADClock(report_) - tp0;
      }

      if (refusal != PatchRefusal::None) {
        if (refusal == PatchRefusal::NoChange) t_nochange += CADClock(report_) - t_att_start;
        // CAD-6A: Mutually exclusive refusal counters (sum of ref_* + accepted == attempted).
        if (uv_proj_failed) {
          ref_counts["UVProjFail"]++;
        } else {
          ref_counts[std::to_string(static_cast<int>(refusal))]++;
        }
        // CAD-6C: Memoize ONLY deterministic cavity refusals (never Memory, Contact, TooBig, SubError).
        if ((refusal == PatchRefusal::NoChange || refusal == PatchRefusal::NoGain ||
             refusal == PatchRefusal::Interface || refusal == PatchRefusal::Geometry) &&
            mesh_.cad_patch_memo_.size() < kMaxMemoEntries) {
          mesh_.cad_patch_memo_.insert(cavity_hash);
        }
      }
      transaction.Undo();
      if (region.size() == all_cells.size()) break;  // whole apex fit in 1 connected subpatch
      if (refusal == PatchRefusal::NoChange) break;
    }
  }

  if (report_ && (tx_attempted > 0 || memo_skips > 0 || no_free_skips > 0 || cands_in > 0)) {
    const double t_total = CADClock(true) - t_total_start;
    std::cout << "NATIVE3D_CAD_PATCH rank=" << SU2_MPI::GetRank()
              << " cands_in=" << cands_in << " groups=" << ordered_groups.size()
              << " excl_surf=" << excl_surface << " excl_border=" << excl_border << " excl_unres=" << excl_unresolved
              << " attempted=" << tx_attempted << " accepted=" << tx_accepted
              << " flips=" << total_flips << " splits=" << total_splits
              << " max_in=" << max_in << " max_out=" << max_out
              << " memo_skips=" << memo_skips << " no_free_skips=" << no_free_skips
              << " uv_hits=" << uv_hits << " uv_misses=" << uv_misses << " occt_projs=" << occt_projs
              << " t_total=" << t_total << " t_groups=" << t_groups << " t_stars=" << t_stars
              << " t_uv=" << t_uv << " t_flips=" << t_flips << " t_splits=" << t_splits
              << " t_verify=" << t_verify << " t_publish=" << t_publish << " t_nochange=" << t_nochange;
    for (const auto& [k, v] : ref_counts) std::cout << " ref_" << k << "=" << v;
    std::cout << std::endl;
  }
  const size_t ma_accepted = RunCADMultiApexReconnection(standalone_defect_cells);
  return tx_accepted + ma_accepted;
}

PatchRefusal PatchRepair::CommitCADReconnection(const std::vector<Slot>& region, std::vector<Cell> cells,
                                                std::vector<SurfaceFace> surface) {
  Attempt patch;
  patch.region = region;
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  auto refusal = Copy(patch);
  if (refusal == PatchRefusal::None) {
    patch.proposal.parameters = patch.input.parameters;
    patch.proposal.cells = std::move(cells);
    patch.proposal.surface = std::move(surface);
    refusal = Relabel(patch);
    if (refusal == PatchRefusal::None) refusal = Interface(patch);
    if (refusal == PatchRefusal::None) {
      transaction.OpenPoints();
      StageSurfaceCells(patch, transaction);
      if (RemovesFixedPoint(patch)) refusal = PatchRefusal::RemovedFixed;
      else if (!mesh_.Fits(patch.region.size(), patch.fresh.size(), cell_limit_)) refusal = PatchRefusal::Memory;
      else {
        patch.plan = mesh_.Prepare(patch.region, patch.fresh, {}, &patch.physical);
        if (!patch.plan.Accepted()) refusal = PatchRefusal::Prepare;
        else if (!mesh_.ExactlyPositive(patch.plan)) refusal = PatchRefusal::Exact;
        else {
          auto* exchange_contacts = report_ ? &stats_.surface_flips.exchange_contacts : nullptr;
          if (mesh_.FreshCellsTouch(patch.fresh, patch.region, index_ ? &*index_ : nullptr, remote_, stats_.surface,
                                    report_, exchange_contacts))
            refusal = PatchRefusal::Contact;
        }
      }
    }
  }
  if (refusal == PatchRefusal::None) {
    transaction.OpenTrial(0);
    bool inside = true;
    if (!CandidateCall([&] {
          for (const auto& face : patch.final_faces) {
            const bool old = std::any_of(patch.old_faces.begin(), patch.old_faces.end(),
                                         [&](const SkinFace& other) { return face.Same(other); });
            if (old) continue;
            if (!geometry_.OnEntityFace(SurfaceFace{face.ids, face.binding.facet})) {
              inside = false;
              return;
            }
          }
        }))
      refusal = PatchRefusal::SubError;
    else if (!inside)
      refusal = PatchRefusal::Geometry;
    if (refusal == PatchRefusal::None) {
      Install(patch, transaction);
      for (const auto& fv : patch.fresh)
        for (Slot s : fv) mesh_.cad_modified_verts_.insert(s);
    }
  }
  return refusal;
}

#include "CNativeLocalCore3DCADDisk.inc"

size_t PatchRepair::RunCADMultiApexReconnection(const std::vector<Slot>& standalone_defect_cells) {
  if (!geometry_.HasCAD()) return 0;

  const double t_start = CADClock(report_);
  size_t cands_total = 0, attempted = 0, accepted = 0, disk_attempts = 0, disks = 0;
  size_t max_in = 0, max_out = 0, occt_projs = 0;
  size_t excl_border = 0, excl_unres = 0, excl_feature = 0, excl_diag_exists = 0, memo_skips = 0;
  std::map<std::string, size_t> ref_counts;
  size_t* proj_cnt = report_ ? &occt_projs : nullptr;
  constexpr size_t kMaxMemoEntries = 65536;

  auto face_key3 = [](Id a, Id b, Id c) {
    std::array<Id, 3> k{a, b, c};
    std::sort(k.begin(), k.end());
    return k;
  };
  auto tet_vol6 = [](Point a, Point b, Point c, Point d) {
    const Point ab{b.x - a.x, b.y - a.y, b.z - a.z};
    const Point ac{c.x - a.x, c.y - a.y, c.z - a.z};
    const Point ad{d.x - a.x, d.y - a.y, d.z - a.z};
    const Point cr{ac.y * ad.z - ac.z * ad.y, ac.z * ad.x - ac.x * ad.z, ac.x * ad.y - ac.y * ad.x};
    return ab.x * cr.x + ab.y * cr.y + ab.z * cr.z;
  };

  struct EdgeCand {
    SurfaceEdge key{};
    Slot u_slot = NoSlot;
    Slot v_slot = NoSlot;
    int fid = -1;
    Id facet = 0;
    double tol = 0.0;
    double err = 0.0;
    double ratio = 0.0;
  };

  // Up to 3 selective rounds; stops immediately once a round accepts zero reconnections.
  for (int round = 0; round < 3; ++round) {
    // 1. Collect candidate live cells strictly from selective CAD-6 defects + locally modified vertices (no global scan).
    std::set<Slot> seed_cells;
    if (mesh_.cad_candidates_populated_) {
      for (const auto& cand : mesh_.cad_defect_candidates_) {
        if (cand.cell < mesh_.cells_.size() && mesh_.cells_[cand.cell].live) seed_cells.insert(cand.cell);
      }
    } else {
      for (Slot sc : standalone_defect_cells) {
        if (sc < mesh_.cells_.size() && mesh_.cells_[sc].live) seed_cells.insert(sc);
      }
    }
    for (Slot mv : mesh_.cad_modified_verts_) {
      if (mv >= mesh_.points_.size() || mesh_.points_[mv].removed) continue;
      for (Slot sc : mesh_.Star(mv)) {
        if (mesh_.cells_[sc].live) seed_cells.insert(sc);
      }
    }
    if (seed_cells.empty()) break;

    // 2. Gather unique candidate CAD surface edges from seed_cells and screen for active midpoint defect.
    std::map<SurfaceEdge, EdgeCand> cand_map;
    for (Slot sc : seed_cells) {
      const auto& row = mesh_.cells_[sc];
      if (!row.live) continue;
      for (unsigned k = 0; k < 4; ++k) {
        if (row.neighbors[k] != Physical) continue;
        const auto sf = mesh_.SurfaceFaceAt({sc, k});
        const int fid = geometry_.CADFaceForFacet(sf.facet);
        if (fid < 0) continue;
        const double tol = geometry_.Tolerance(sf.facet);
        if (!(tol > 0.0)) continue;
        const auto fslots = OrientedFace(row.vertices, k);
        for (unsigned ei = 0; ei < 3; ++ei) {
          const Slot s0 = fslots[ei];
          const Slot s1 = fslots[(ei + 1) % 3];
          const SurfaceEdge ek = EdgeOf(mesh_.points_[s0].node.id, mesh_.points_[s1].node.id);
          if (cand_map.count(ek)) continue;
          cand_map.emplace(ek, EdgeCand{ek, s0, s1, fid, sf.facet, tol, 0.0, 0.0});
        }
      }
    }

    std::vector<EdgeCand> ordered_edges;
    ordered_edges.reserve(cand_map.size());
    for (auto& [ek, ec] : cand_map) {
      if (geometry_.Feature(ek) || geometry_.FindTrace(ek) != nullptr) {
        if (round == 0) ++excl_feature;
        continue;
      }
      // Fast O(1) MPI-border check BEFORE any OCCT projection (avoids wasted queries on border stars).
      bool pre_border = mesh_.points_[ec.u_slot].border || mesh_.points_[ec.v_slot].border;
      if (!pre_border) {
        for (Slot sc : mesh_.Star(ec.u_slot)) {
          const auto& srow = mesh_.cells_[sc];
          if (!srow.live) continue;
          bool has_v = false, has_b = false;
          for (unsigned k = 0; k < 4; ++k) {
            if (srow.vertices[k] == ec.v_slot) has_v = true;
            if (srow.neighbors[k] == Border ||
                (!mesh_.points_[srow.vertices[k]].surface && mesh_.points_[srow.vertices[k]].border))
              has_b = true;
          }
          if (has_v && has_b) {
            pre_border = true;
            break;
          }
        }
      }
      if (pre_border) {
        if (round == 0) ++excl_border;
        continue;
      }
      const Point& pu = mesh_.points_[ec.u_slot].node.p;
      const Point& pv = mesh_.points_[ec.v_slot].node.p;
      const Point mid{0.5 * (pu.x + pv.x), 0.5 * (pu.y + pv.y), 0.5 * (pu.z + pv.z)};
      Point pm{};
      double u_d = 0.0, v_d = 0.0, d = 0.0;
      bool in_trim = false;
      if (proj_cnt) ++(*proj_cnt);
      if (!geometry_.CADProjectOnFace(mid, ec.fid, pm, u_d, v_d, d, nullptr, in_trim) || !in_trim) continue;
      ec.err = d;
      if (!(d > ec.tol)) continue;
      ec.ratio = d / ec.tol;
      ordered_edges.push_back(ec);
    }
    if (round == 0) cands_total = ordered_edges.size();


    // Deterministic priority ordering: (normalized error desc, canonical edge id asc).
    std::sort(ordered_edges.begin(), ordered_edges.end(), [](const EdgeCand& a, const EdgeCand& b) {
      if (a.ratio != b.ratio) return a.ratio > b.ratio;
      return a.key < b.key;
    });

    size_t round_accepted = 0;
    for (const auto& ec : ordered_edges) {
      if (ec.u_slot >= mesh_.points_.size() || ec.v_slot >= mesh_.points_.size()) continue;
      if (mesh_.points_[ec.u_slot].removed || mesh_.points_[ec.v_slot].removed) continue;
      if (mesh_.points_[ec.u_slot].node.id != ec.key[0] && mesh_.points_[ec.u_slot].node.id != ec.key[1]) continue;

      const double cad_sign = geometry_.CADFaceNormalSign(ec.fid);
      if (cad_sign == 0.0) {
        ref_counts["AmbiguousSign"]++;
        continue;
      }

      // Extract complete volumetric star of edge (u_slot, v_slot).
      std::vector<Slot> star;
      for (Slot sc : mesh_.Star(ec.u_slot)) {
        const auto& row = mesh_.cells_[sc];
        if (!row.live) continue;
        bool has_v = false;
        for (unsigned k = 0; k < 4; ++k)
          if (row.vertices[k] == ec.v_slot) has_v = true;
        if (has_v) star.push_back(sc);
      }
      if (star.empty()) continue;

      // MPI border protection (never touch incomplete distributed stars; note B4.1 keeps all vertex coords fixed,
      // so surface `unresolved` flags from SurfaceDistance do NOT invalidate existing-vertex reconnection).
      bool has_border = mesh_.points_[ec.u_slot].border || mesh_.points_[ec.v_slot].border;
      for (Slot sc : star) {
        const auto& row = mesh_.cells_[sc];
        for (unsigned k = 0; k < 4; ++k) {
          if (row.neighbors[k] == Border) has_border = true;
        }
      }
      if (has_border) {
        ++excl_border;
        if (report_ && ec.ratio >= 10.0) {
          std::cout << "NATIVE3D_CAD_MA_SEVERE rank=" << SU2_MPI::GetRank() << " edge=(" << ec.key[0] << ","
                    << ec.key[1] << ") fid=" << ec.fid << " star=" << star.size() << " err=" << ec.err
                    << " tol=" << ec.tol << " reason=MPIBorder" << std::endl;
        }
        continue;
      }
      if (star.size() > SU2Native3D::MaximumReplacementCells) {
        ref_counts["TooBig"]++;
        continue;
      }

      // Identify the 2 physical faces in star containing edge (u, v) and verify same CAD face & tolerance.
      struct PhysInc {
        Slot cell = NoSlot;
        unsigned face = 0;
        std::array<Slot, 3> out_slots{};
        std::array<Id, 3> out_ids{};
        Id facet = 0;
        int fid = -1;
        double tol = 0.0;
      };
      std::vector<PhysInc> edge_phys;
      for (Slot sc : star) {
        const auto& row = mesh_.cells_[sc];
        for (unsigned k = 0; k < 4; ++k) {
          if (row.neighbors[k] != Physical) continue;
          const auto fslots = OrientedFace(row.vertices, k);
          bool hu = false, hv = false;
          for (unsigned i = 0; i < 3; ++i) {
            if (fslots[i] == ec.u_slot) hu = true;
            if (fslots[i] == ec.v_slot) hv = true;
          }
          if (!hu || !hv) continue;
          const auto sf = mesh_.SurfaceFaceAt({sc, k});
          const int ffid = geometry_.CADFaceForFacet(sf.facet);
          const double ftol = geometry_.Tolerance(sf.facet);
          edge_phys.push_back({sc, k, fslots,
                               {mesh_.points_[fslots[0]].node.id, mesh_.points_[fslots[1]].node.id,
                                mesh_.points_[fslots[2]].node.id},
                               sf.facet, ffid, ftol});
        }
      }
      if (edge_phys.size() != 2 || edge_phys[0].fid != ec.fid || edge_phys[1].fid != ec.fid ||
          std::abs(edge_phys[0].tol - edge_phys[1].tol) > 1e-12) {
        ++excl_feature;
        continue;
      }

      // Rotate each outward physical face so its opposite vertex (w0, w1) is at index 0: (w0, e0, e1) and (w1, f0, f1).
      auto rotate_opp = [&](const PhysInc& pi, Slot& w_slot, Id& w_id, Id& a_id, Id& b_id) -> bool {
        for (unsigned i = 0; i < 3; ++i) {
          if (pi.out_slots[i] != ec.u_slot && pi.out_slots[i] != ec.v_slot) {
            w_slot = pi.out_slots[i];
            w_id = pi.out_ids[i];
            a_id = pi.out_ids[(i + 1) % 3];
            b_id = pi.out_ids[(i + 2) % 3];
            return true;
          }
        }
        return false;
      };
      Slot w0_slot = NoSlot, w1_slot = NoSlot;
      Id w0 = 0, w1 = 0, e0 = 0, e1 = 0, f0 = 0, f1 = 0;
      if (!rotate_opp(edge_phys[0], w0_slot, w0, e0, e1) || !rotate_opp(edge_phys[1], w1_slot, w1, f0, f1) ||
          w0 == w1 || e0 != f1 || e1 != f0) {
        ref_counts["NonManifoldSurf"]++;
        continue;
      }

      // Check that the alternative diagonal (w0, w1) does not already exist in the mesh.
      if (mesh_.FlipEdgeRefusal(w0_slot, w1_slot, PatchMaximumCells) != Mesh::FlipNewEdge::Free) {
        ++excl_diag_exists;
        continue;
      }

      // Compute min_tet_ratio consistently with mono-apex CAD-6.
      const double base_min_r = mesh_.options_.min_euclidean_tet_ratio;
      double min_tet_ratio = base_min_r;
      if (base_min_r > 0.0) {
        double old_min = std::numeric_limits<double>::infinity();
        for (Slot sc : star) old_min = std::min(old_min, mesh_.EuclideanTetRatio(mesh_.cells_[sc].vertices));
        min_tet_ratio = std::min(base_min_r, old_min);
      }

      // Memoization check (canonical hash of star + coords + tol + min_tet_ratio + B4.1 tag).
      uint64_t cav_hash = 14695981039346656037ULL;
      CADHashMix(cav_hash, 0xB41ULL);
      CADHashMix(cav_hash, static_cast<uint64_t>(ec.fid));
      CADHashMix(cav_hash, ec.key[0]);
      CADHashMix(cav_hash, ec.key[1]);
      CADHashMix(cav_hash, CADQuantize(ec.tol));
      CADHashMix(cav_hash, CADQuantize(min_tet_ratio));
      std::vector<std::array<Id, 4>> sorted_keys;
      sorted_keys.reserve(star.size());
      std::map<Id, Point> star_pts;
      for (Slot sc : star) {
        sorted_keys.push_back(mesh_.Key(mesh_.cells_[sc].vertices));
        for (unsigned k = 0; k < 4; ++k) {
          const auto& pt = mesh_.points_[mesh_.cells_[sc].vertices[k]].node;
          star_pts[pt.id] = pt.p;
        }
      }
      std::sort(sorted_keys.begin(), sorted_keys.end());
      for (const auto& ck : sorted_keys)
        for (Id vid : ck) CADHashMix(cav_hash, vid);
      for (const auto& [vid, pt] : star_pts) {
        CADHashMix(cav_hash, vid);
        CADHashMix(cav_hash, CADQuantize(pt.x));
        CADHashMix(cav_hash, CADQuantize(pt.y));
        CADHashMix(cav_hash, CADQuantize(pt.z));
      }
      if (mesh_.cad_patch_memo_.count(cav_hash)) {
        ++memo_skips;
        continue;
      }

      ++attempted;

      // Exact topologically derived outward windings of the 2 flipped surface triangles (NO index permutation!).
      const std::array<Id, 3> new_out0{w0, e0, w1};
      const std::array<Id, 3> new_out1{w1, e1, w0};

      // Quick midpoint improvement screen + signed fluid-oriented CAD normal + trimming check on BOTH flipped tris.
      const Point& pw0 = star_pts.at(w0);
      const Point& pw1 = star_pts.at(w1);
      const Point& pe0 = star_pts.at(e0);
      const Point& pe1 = star_pts.at(e1);
      const Point mid_new{0.5 * (pw0.x + pw1.x), 0.5 * (pw0.y + pw1.y), 0.5 * (pw0.z + pw1.z)};
      Point pm_new{};
      double un = 0.0, vn = 0.0, d_new = 0.0;
      bool tr_new = false;
      if (proj_cnt) ++(*proj_cnt);
      if (!geometry_.CADProjectOnFace(mid_new, ec.fid, pm_new, un, vn, d_new, nullptr, tr_new) || !tr_new ||
          !(d_new < ec.err - 1e-3 * ec.tol)) {
        ref_counts["NoGainFlip"]++;
        if (mesh_.cad_patch_memo_.size() < kMaxMemoEntries) mesh_.cad_patch_memo_.insert(cav_hash);
        continue;
      }
      bool it_n0 = false, it_n1 = false;
      const double dc0 = CADTriSignedDot(geometry_, ec.fid, cad_sign, pw0, pe0, pw1, it_n0, proj_cnt);
      const double dc1 = CADTriSignedDot(geometry_, ec.fid, cad_sign, pw1, pe1, pw0, it_n1, proj_cnt);
      if (!it_n0 || !it_n1 || !(dc0 > 0.05) || !(dc1 > 0.05)) {
        ref_counts["SurfOrientFail"]++;
        if (mesh_.cad_patch_memo_.size() < kMaxMemoEntries) mesh_.cad_patch_memo_.insert(cav_hash);
        continue;
      }

      // Region 7-pt defect verification (ensures defect is genuinely reduced, not transferred to adjacent triangles).
      bool trim_b0 = true, trim_b1 = true, trim_a0 = true, trim_a1 = true;
      const double eb0 = CADTriDefect7Pt(geometry_, ec.fid, pw0, pe0, pe1, trim_b0, proj_cnt);
      const double eb1 = CADTriDefect7Pt(geometry_, ec.fid, pw1, pe1, pe0, trim_b1, proj_cnt);
      const double ea0 = CADTriDefect7Pt(geometry_, ec.fid, pw0, pe0, pw1, trim_a0, proj_cnt);
      const double ea1 = CADTriDefect7Pt(geometry_, ec.fid, pw1, pe1, pw0, trim_a1, proj_cnt);
      if (!trim_a0 || !trim_a1 || !std::isfinite(ea0) || !std::isfinite(ea1)) {
        ref_counts["TrimFail"]++;
        if (mesh_.cad_patch_memo_.size() < kMaxMemoEntries) mesh_.cad_patch_memo_.insert(cav_hash);
        continue;
      }
      const double rb0 = std::isfinite(eb0) ? (eb0 / ec.tol) : 1e6;
      const double rb1 = std::isfinite(eb1) ? (eb1 / ec.tol) : 1e6;
      const double ra0 = ea0 / ec.tol;
      const double ra1 = ea1 / ec.tol;
      const double emax_b = std::max(rb0, rb1), emax_a = std::max(ra0, ra1);
      const double eexc_b = (rb0 > 1.0 ? CADTriArea(pw0, pe0, pe1) * (rb0 - 1.0) : 0.0) +
                            (rb1 > 1.0 ? CADTriArea(pw1, pe1, pe0) * (rb1 - 1.0) : 0.0);
      const double eexc_a = (ra0 > 1.0 ? CADTriArea(pw0, pe0, pw1) * (ra0 - 1.0) : 0.0) +
                            (ra1 > 1.0 ? CADTriArea(pw1, pe1, pw0) * (ra1 - 1.0) : 0.0);
      if (!(eexc_a < eexc_b - 1e-6 * std::max(1.0, eexc_b) || emax_a < emax_b - 1e-4) ||
          emax_a > emax_b + 1e-4) {
        ref_counts["NoGain"]++;
        if (mesh_.cad_patch_memo_.size() < kMaxMemoEntries) mesh_.cad_patch_memo_.insert(cav_hash);
        continue;
      }

      // Extract closed inward-oriented shell of star.
      struct ShellF {
        std::array<Id, 3> inw{};  // Orientation(inw[0], inw[1], inw[2], p_inside) > 0
        std::array<Id, 3> out{};
        bool is_phys = false;
        Id facet = 0;
      };
      std::map<std::array<Id, 3>, int> fcnt;
      std::map<std::array<Id, 3>, ShellF> fdata;
      for (Slot sc : star) {
        const auto& row = mesh_.cells_[sc];
        for (unsigned k = 0; k < 4; ++k) {
          const auto fslots = OrientedFace(row.vertices, k);
          const Id a = mesh_.points_[fslots[0]].node.id;
          const Id b = mesh_.points_[fslots[1]].node.id;
          const Id c = mesh_.points_[fslots[2]].node.id;
          const Id opp = mesh_.points_[row.vertices[k]].node.id;
          std::array<Id, 3> inw{a, c, b};
          if (SU2Native3D::Orientation(star_pts.at(inw[0]), star_pts.at(inw[1]), star_pts.at(inw[2]),
                                       star_pts.at(opp)) < 0)
            std::swap(inw[1], inw[2]);
          const auto fk = face_key3(a, b, c);
          fcnt[fk]++;
          if (fcnt[fk] == 1) {
            const bool is_p = (row.neighbors[k] == Physical);
            const Id fac = is_p ? mesh_.SurfaceFaceAt({sc, k}).facet : 0;
            fdata[fk] = {inw, {a, b, c}, is_p, fac};
          }
        }
      }

      const auto old_fk0 = face_key3(edge_phys[0].out_ids[0], edge_phys[0].out_ids[1], edge_phys[0].out_ids[2]);
      const auto old_fk1 = face_key3(edge_phys[1].out_ids[0], edge_phys[1].out_ids[1], edge_phys[1].out_ids[2]);
      std::vector<ShellF> new_shell;
      new_shell.reserve(fcnt.size());
      bool shell_ok = true;
      for (const auto& [fk, cnt] : fcnt) {
        if (cnt > 2) {
          shell_ok = false;
          break;
        }
        if (cnt == 1) {
          if (fk == old_fk0 || fk == old_fk1) continue;
          new_shell.push_back(fdata.at(fk));
        }
      }
      // Insert the 2 flipped physical faces with exact topological inward winding: {out[0], out[2], out[1]}.
      new_shell.push_back({{new_out0[0], new_out0[2], new_out0[1]}, new_out0, true, edge_phys[0].facet});
      new_shell.push_back({{new_out1[0], new_out1[2], new_out1[1]}, new_out1, true, edge_phys[1].facet});

      // Verify closed manifold shell (every directed edge matches its reverse exactly once).
      if (shell_ok) {
        std::map<std::pair<Id, Id>, int> dir_e;
        for (const auto& sf : new_shell) {
          for (int k = 0; k < 3; ++k) dir_e[{sf.inw[k], sf.inw[(k + 1) % 3]}]++;
        }
        for (const auto& [de, c] : dir_e) {
          if (c != 1 || dir_e[{de.second, de.first}] != 1) {
            shell_ok = false;
            break;
          }
        }
      }
      if (!shell_ok || new_shell.empty()) {
        ref_counts["ShellInvalid"]++;
        continue;
      }

      // Compute oriented closed-shell volume: V = -(1/6) sum (a-ref) . ((b-a) x (c-a)) for inward faces.
      const Point vref = star_pts.at(new_shell[0].inw[0]);
      double shell_vol6 = 0.0;
      std::set<Id> phys_verts, cand_apexes;
      for (const auto& sf : new_shell) {
        const Point a = star_pts.at(sf.inw[0]), b = star_pts.at(sf.inw[1]), c = star_pts.at(sf.inw[2]);
        const Point ar{a.x - vref.x, a.y - vref.y, a.z - vref.z};
        const Point ba{b.x - a.x, b.y - a.y, b.z - a.z};
        const Point ca{c.x - a.x, c.y - a.y, c.z - a.z};
        const Point cr{ba.y * ca.z - ba.z * ca.y, ba.z * ca.x - ba.x * ca.z, ba.x * ca.y - ba.y * ca.x};
        shell_vol6 += -(ar.x * cr.x + ar.y * cr.y + ar.z * cr.z);
        for (Id vid : sf.inw) {
          cand_apexes.insert(vid);
          if (sf.is_phys) phys_verts.insert(vid);
        }
      }
      const double shell_vol = shell_vol6 / 6.0;
      if (!(shell_vol > 0.0) || !std::isfinite(shell_vol)) {
        ref_counts["ShellVolInvalid"]++;
        continue;
      }

      // Deterministic search over all existing non-physical vertices of the cavity (sorted by Id asc).
      Id best_apex = 0;
      double best_min_r = -1.0;
      std::vector<Cell> best_cells;
      std::vector<SurfaceFace> best_surf;
      for (Id apex_id : cand_apexes) {
        if (phys_verts.count(apex_id)) continue;  // Never drop any physical face from the shell!
        const Point& pa = star_pts.at(apex_id);
        std::vector<Cell> cand_cells;
        std::vector<SurfaceFace> cand_surf;
        cand_cells.reserve(new_shell.size());
        double cur_min_r = std::numeric_limits<double>::infinity();
        double sum_vol6 = 0.0;
        bool ok = true;
        Id cid_seq = star.size();
        for (const auto& sf : new_shell) {
          if (sf.inw[0] == apex_id || sf.inw[1] == apex_id || sf.inw[2] == apex_id) continue;
          const Point& p0 = star_pts.at(sf.inw[0]);
          const Point& p1 = star_pts.at(sf.inw[1]);
          const Point& p2 = star_pts.at(sf.inw[2]);
          if (SU2Native3D::Orientation(p0, p1, p2, pa) <= 0) {
            ok = false;
            break;
          }
          const double r = CADTetRatio(p0, p1, p2, pa);
          if (min_tet_ratio > 0.0 && r < min_tet_ratio) {
            ok = false;
            break;
          }
          cur_min_r = std::min(cur_min_r, r);
          sum_vol6 += tet_vol6(p0, p1, p2, pa);
          Cell cell;
          cell.id = cid_seq++;
          cell.v[0] = {sf.inw[0], p0};
          cell.v[1] = {sf.inw[1], p1};
          cell.v[2] = {sf.inw[2], p2};
          cell.v[3] = {apex_id, pa};
          cand_cells.push_back(cell);
          if (sf.is_phys) cand_surf.push_back({sf.out, sf.facet});
        }
        if (!ok || cand_cells.empty() || cand_cells.size() > SU2Native3D::MaximumReplacementCells) continue;
        // Closed-shell signed volume consistency check (proves zero internal overlaps).
        const double sum_vol = sum_vol6 / 6.0;
        if (std::abs(sum_vol - shell_vol) > 1e-6 * std::max(1.0, shell_vol)) continue;
        if (cur_min_r > best_min_r + 1e-12) {
          best_min_r = cur_min_r;
          best_apex = apex_id;
          best_cells = std::move(cand_cells);
          best_surf = std::move(cand_surf);
        }
      }

      if (best_apex == 0) {
        ref_counts["NoExistingReconn"]++;
        if (report_ && ec.ratio >= 10.0) {
          std::cout << "NATIVE3D_CAD_MA_SEVERE rank=" << SU2_MPI::GetRank() << " edge=(" << ec.key[0] << ","
                    << ec.key[1] << ") fid=" << ec.fid << " star=" << star.size() << " err=" << ec.err
                    << " tol=" << ec.tol << " reason=NoExistingReconn" << std::endl;
        }
        if (mesh_.cad_patch_memo_.size() < kMaxMemoEntries) mesh_.cad_patch_memo_.insert(cav_hash);
        continue;
      }

      const auto nnew = best_cells.size();
      const auto refusal = CommitCADReconnection(star, std::move(best_cells), std::move(best_surf));
      if (refusal == PatchRefusal::None) {
        ++accepted;
        ++round_accepted;
        max_in = std::max(max_in, star.size());
        max_out = std::max(max_out, nnew);
      }
      if (refusal != PatchRefusal::None) {
        ref_counts[std::to_string(static_cast<int>(refusal))]++;
        if ((refusal == PatchRefusal::Interface || refusal == PatchRefusal::Geometry ||
             refusal == PatchRefusal::Prepare) &&
            mesh_.cad_patch_memo_.size() < kMaxMemoEntries) {
          mesh_.cad_patch_memo_.insert(cav_hash);
        }
      }
    }
    if (round_accepted == 0 || round == 2) {
      // Work only from live residuals after exhausting single-diagonal reconnections.
      std::set<SurfaceEdge> visited;
      for (const auto& ec : ordered_edges) {
        if (disk_attempts == PatchAttemptsPerPass) break;
        if (visited.count(ec.key)) continue;
        ++disk_attempts;
        if (RecoverCADDisk(ec.u_slot, ec.v_slot, ec.facet, ec.tol, visited, proj_cnt, max_in, max_out)) ++disks;
      }
      // An isolated peak can leave all three midpoints in tolerance. Try its neighbours one at a time.
      for (Slot sc : seed_cells) {
        if (disk_attempts == PatchAttemptsPerPass) break;
        if (!mesh_.cells_[sc].live) continue;
        for (unsigned k = 0; k < 4; ++k) {
          if (mesh_.cells_[sc].neighbors[k] != Physical) continue;
          const auto face = mesh_.SurfaceFaceAt({sc, k});
          const int fid = geometry_.CADFaceForFacet(face.facet);
          if (fid < 0) continue;
          const double tol = geometry_.Tolerance(face.facet);
          const auto s = OrientedFace(mesh_.cells_[sc].vertices, k);
          std::array<double, 3> mid{};
          for (unsigned i = 0; i < 3; ++i) {
            const auto it = cand_map.find(EdgeOf(face.v[i], face.v[(i + 1) % 3]));
            if (it != cand_map.end()) mid[i] = it->second.err;
          }
          const auto probe = CADInteriorProbe(mesh_.points_[s[0]].node.p, mesh_.points_[s[1]].node.p,
                                              mesh_.points_[s[2]].node.p, mid, tol);
          if (!probe) continue;
          Point projected{};
          double u = 0, v = 0, distance = 0;
          bool inside = false;
          if (proj_cnt) ++*proj_cnt;
          if (!geometry_.CADProjectOnFace(*probe, fid, projected, u, v, distance, nullptr, inside) ||
              !inside || !(distance > tol)) continue;
          const auto isolated = DiskKey(face.v);
          std::array<unsigned, 3> order{0, 1, 2};
          std::sort(order.begin(), order.end(), [&](unsigned i, unsigned j) {
            if (mid[i] != mid[j]) return mid[i] > mid[j];
            return face.v[(i + 2) % 3] < face.v[(j + 2) % 3];
          });
          for (unsigned i : order) {
            if (disk_attempts == PatchAttemptsPerPass) break;
            ++disk_attempts;
            std::set<SurfaceEdge> pair;
            if (RecoverCADDisk(s[i], s[(i + 1) % 3], face.facet, tol, pair, proj_cnt, max_in, max_out, &isolated)) {
              ++disks;
              break;
            }
          }
          if (!mesh_.cells_[sc].live) break;
        }
      }
      accepted += disks;
      break;
    }
  }

  if (report_ && (attempted > 0 || excl_border > 0 || memo_skips > 0 || cands_total > 0)) {
    const double t_total = CADClock(true) - t_start;
    std::cout << "NATIVE3D_CAD_MULTIAPEX rank=" << SU2_MPI::GetRank()
              << " disk_attempts=" << disk_attempts << " disks=" << disks
              << " cands=" << cands_total << " attempted=" << attempted << " accepted=" << accepted
              << " max_in=" << max_in << " max_out=" << max_out
              << " excl_border=" << excl_border << " excl_unres=" << excl_unres
              << " excl_feature=" << excl_feature << " excl_diag_exists=" << excl_diag_exists
              << " memo_skips=" << memo_skips << " occt_projs=" << occt_projs << " t_total=" << t_total;
    for (const auto& [k, v] : ref_counts) std::cout << " ref_" << k << "=" << v;
    std::cout << std::endl;
  }
  return accepted;
}

size_t Mesh::CADPatchWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                          RemoteSurface* remote) {
  if (!geometry.HasCAD()) return 0;
  const AllocationGuard guard;
  try {
    return PatchRepair(*this, geometry, point_ids, cell_limit, stats, remote).RunCADPatches();
  } catch (const std::bad_alloc&) {
    PatchAllocationFailure();
  }
  return 0;
}
