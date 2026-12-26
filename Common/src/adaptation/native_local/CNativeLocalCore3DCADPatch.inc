/*!
 * \file CNativeLocalCore3DCADPatch.inc
 * \brief CAD-5B/5C/5D/5E: Bounded single-apex CAD UV surface+volume patch reconstruction in a private transaction.
 *        Reuses PatchRepair's scope, Transaction/Undo, Copy, Relabel, ValidatePrescribedInterface, StageSurfaceCells,
 *        Screen (ExactlyPositive + FreshCellsTouch local/remote), Trial (Accept + OnEntityFace), and Install.
 *        Strictly enforces MaximumReplacementCells = 128 via moving-frontier connected subpatches (<= 64 initial cells),
 *        UV periodicity unwrapping, trim verification, signed fluid-oriented CAD normals (no std::abs, no vertex
 *        permutation), and pure geometric defect progress (E_max, E_exc; no angle-quality flip criterion).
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

// Fast 1-point + 3-midpoint pre-screen for triangle defect (4 projections max, early-exit on vertices=0 for CAD nodes)
double CADTriQuickDefect(const SurfaceGeometry& geometry, int fid, Point p0, Point p1, Point p2) {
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
    if (!geometry.CADProjectOnFace(q, fid, proj, pu, pv, pd, nullptr, in_trim)) continue;
    mx = std::max(mx, pd);
  }
  return mx;
}

double CADTriDefect7Pt(const SurfaceGeometry& geometry, int fid, Point p0, Point p1, Point p2, bool& all_in_trim) {
  static constexpr double w[7][3] = {
      {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0},
      {0.5, 0.5, 0.0}, {0.0, 0.5, 0.5}, {0.5, 0.0, 0.5},
      {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0},
  };
  double mx = 0.0;
  all_in_trim = true;
  for (int i = 0; i < 7; ++i) {
    const Point q{w[i][0] * p0.x + w[i][1] * p1.x + w[i][2] * p2.x,
                  w[i][0] * p0.y + w[i][1] * p1.y + w[i][2] * p2.y,
                  w[i][0] * p0.z + w[i][1] * p1.z + w[i][2] * p2.z};
    Point proj{};
    double pu = 0.0, pv = 0.0, pd = 0.0;
    bool in_trim = false;
    if (!geometry.CADProjectOnFace(q, fid, proj, pu, pv, pd, nullptr, in_trim)) {
      all_in_trim = false;
      return std::numeric_limits<double>::infinity();
    }
    if (i >= 3 && !in_trim) all_in_trim = false;
    mx = std::max(mx, pd);
  }
  return mx;
}

double CADTriSignedDot(const SurfaceGeometry& geometry, int fid, double cad_sign, Point p0, Point p1, Point p2,
                       bool& in_trim_out) {
  in_trim_out = false;
  Point nt{};
  if (!CADUnitNormal(p0, p1, p2, nt)) return -2.0;
  const Point cen{(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0};
  Point proj{}, cn{};
  double pu = 0.0, pv = 0.0, pd = 0.0;
  if (!geometry.CADProjectOnFace(cen, fid, proj, pu, pv, pd, &cn, in_trim_out) || !in_trim_out) return -2.0;
  const double cnl = std::hypot(cn.x, cn.y, cn.z);
  if (!(cnl > 0.5)) return -2.0;
  return cad_sign * (nt.x * cn.x + nt.y * cn.y + nt.z * cn.z) / cnl;
}

}  // namespace

void PatchRepair::RunCADPatches() {
  if (!geometry_.HasCAD()) return;
  ++mesh_.sweep_;
  if (mesh_.options_.outward_collapses) {
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
  }

  // Group single-physical-face CAD surface cells by (cad_face, apex_node_id) deterministically.
  struct GroupKey {
    int cad_face = -1;
    Id apex_id = 0;
    bool operator<(const GroupKey& o) const {
      return std::tie(cad_face, apex_id) < std::tie(o.cad_face, o.apex_id);
    }
  };
  std::map<GroupKey, Slot> group_apex_slot;
  std::map<GroupKey, std::vector<Slot>> groups;
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    const auto& row = mesh_.cells_[cell];
    if (!row.live) continue;
    unsigned phys_cnt = 0, phys_k = 0;
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] == Physical) {
        ++phys_cnt;
        phys_k = k;
      }
    }
    if (phys_cnt != 1) continue;
    const Id facet = mesh_.SurfaceFaceAt({cell, phys_k}).facet;
    const int fid = geometry_.CADFaceForFacet(facet);
    if (fid < 0) continue;
    const Slot apex_slot = row.vertices[phys_k];
    const auto& apex_pt = mesh_.points_[apex_slot];
    if (apex_pt.surface || apex_pt.border || apex_pt.unresolved) continue;
    const GroupKey gk{fid, apex_pt.node.id};
    group_apex_slot[gk] = apex_slot;
    groups[gk].push_back(cell);
  }

  constexpr size_t kMaxInitSubpatch = 64;  // leaves 64-cell headroom for splits under MaximumReplacementCells=128
  constexpr int kMaxSubRounds = 4;
  constexpr size_t kMaxCADPatchTxPerPass = 64;  // deterministic per-pass transaction cap (like PatchAttemptsPerPass)
  const double base_min_tet_ratio = mesh_.options_.min_euclidean_tet_ratio;

  size_t tx_attempted = 0, tx_accepted = 0, total_flips = 0, total_splits = 0;
  size_t max_in = 0, max_out = 0;
  std::map<std::string, size_t> ref_counts;

  for (const auto& [gk, _initial_slots] : groups) {
    if (_initial_slots.size() < 2) continue;
    if (tx_attempted >= kMaxCADPatchTxPerPass) break;
    const int fid = gk.cad_face;
    const double cad_sign = geometry_.CADFaceNormalSign(fid);
    if (cad_sign == 0.0) {
      ref_counts["AmbiguousSign"]++;
      continue;
    }
    bool u_per = false, v_per = false;
    double u_period = 0.0, v_period = 0.0;
    geometry_.CADFacePeriodicity(fid, u_per, u_period, v_per, v_period);

    const Slot apex_slot = group_apex_slot.at(gk);
    std::set<std::array<Id, 4>> visited_seeds;

    for (int sub_round = 0; sub_round < kMaxSubRounds; ++sub_round) {
      if (tx_attempted >= kMaxCADPatchTxPerPass) break;
      if (mesh_.points_[apex_slot].removed) break;
      // Re-collect live single-physical-face cells of this (fid, apex_slot) from the apex's star
      std::vector<Slot> all_cells;
      std::map<Slot, double> cell_rt;
      std::map<Slot, Id> cell_facet;
      std::map<Slot, unsigned> cell_phys;
      const Slot start_cell = mesh_.points_[apex_slot].incident;
      if (start_cell == NoSlot) break;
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
        const auto fslots = OrientedFace(row.vertices, phys_k);
        const Point p0 = mesh_.points_[fslots[0]].node.p;
        const Point p1 = mesh_.points_[fslots[1]].node.p;
        const Point p2 = mesh_.points_[fslots[2]].node.p;
        const double tol = geometry_.Tolerance(sf.facet);
        if (!(tol > 0.0)) continue;
        // Fast quick-screen: skip triangles whose 3 edges + centroid are already well within tolerance!
        const double err = CADTriQuickDefect(geometry_, fid, p0, p1, p2);
        all_cells.push_back(sc);
        cell_facet[sc] = sf.facet;
        cell_phys[sc] = phys_k;
        if (std::isfinite(err) && err > tol) cell_rt[sc] = err / tol;
      }
      if (all_cells.size() < 2 || cell_rt.empty()) break;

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
      if (seed == NoSlot) break;
      visited_seeds.insert(seed_key);

      // ALWAYS extract a SINGLE edge-connected component via BFS from `seed` (up to kMaxInitSubpatch <= 64)
      // so ValidatePrescribedInterface always receives a single face-connected topological ball!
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
      if (region.size() < 2) break;

      // Compute exact Mesh::Prepare req_ratio = min(min_euclidean_tet_ratio, old_min) for this subpatch!
      double min_tet_ratio = 0.0;
      if (base_min_tet_ratio > 0.0) {
        double old_min = std::numeric_limits<double>::infinity();
        for (Slot sc : region) old_min = std::min(old_min, mesh_.EuclideanTetRatio(mesh_.cells_[sc].vertices));
        min_tet_ratio = std::min(base_min_tet_ratio, old_min);
      }

      ++tx_attempted;
      Attempt patch;
      patch.region = region;

      // Private transaction using PatchRepair's scope + Transaction/Undo!
      const auto scope = geometry_.OpenPatchScope(LiveBytes());
      Transaction transaction(mesh_, geometry_);
      auto refusal = Copy(patch);

      double e_max_before = 0.0, e_exc_before = 0.0;
      double e_max_after = 0.0, e_exc_after = 0.0;
      size_t local_flips = 0, local_splits = 0;

      if (refusal == PatchRefusal::None) {
        // Build private 2D UV triangulation of the subpatch, unwrapping periodicity continuously from seed.
        struct PTri {
          std::array<Id, 3> v{};  // outward/fluid winding (same as OrientedFace)
          Id facet = 0;
          bool alive = true;
        };
        std::vector<PTri> tris;
        std::map<Id, Point> p3;
        std::map<Id, CADUV2> uv;
        std::map<Id, Slot> id_to_slot;
        std::set<SurfaceEdge> constrained;

        for (Slot sc : region) {
          const auto& row = mesh_.cells_[sc];
          const unsigned pk = cell_phys.at(sc);
          const auto fslots = OrientedFace(row.vertices, pk);
          std::array<Id, 3> tv{};
          for (unsigned k = 0; k < 3; ++k) {
            tv[k] = mesh_.points_[fslots[k]].node.id;
            p3[tv[k]] = mesh_.points_[fslots[k]].node.p;
            id_to_slot[tv[k]] = fslots[k];
          }
          tris.push_back({tv, cell_facet.at(sc), true});
        }

        // Project all subpatch vertices onto CAD face and unwrap periodicity along surface edges (BFS)
        bool uv_ok = true;
        std::map<Id, std::vector<Id>> v_adj;
        std::map<SurfaceEdge, int> p_ecnt;
        for (const auto& t : tris) {
          for (unsigned k = 0; k < 3; ++k) {
            const Id a = t.v[k], b = t.v[(k + 1) % 3];
            v_adj[a].push_back(b);
            v_adj[b].push_back(a);
            p_ecnt[EdgeOf(a, b)]++;
          }
        }
        std::map<Id, CADUV2> raw_uv;
        for (const auto& [vid, pt] : p3) {
          Point proj{};
          double pu = 0.0, pv = 0.0, pd = 0.0;
          bool in_trim = false;
          if (!geometry_.CADProjectOnFace(pt, fid, proj, pu, pv, pd, nullptr, in_trim)) {
            uv_ok = false;
            break;
          }
          raw_uv[vid] = {pu, pv};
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

        if (!uv_ok) {
          refusal = PatchRefusal::Geometry;
          ref_counts["UVProjFail"]++;
        } else {
          // Determine consistent 2D UV orientation from majority of subpatch triangles
          double uv_area_sum = 0.0;
          for (const auto& t : tris) uv_area_sum += CADCross2(uv.at(t.v[0]), uv.at(t.v[1]), uv.at(t.v[2]));
          const double uv_orient = (uv_area_sum >= 0.0) ? 1.0 : -1.0;

          // Freeze outer boundary edges, feature edges, frozen seam edges, MPI-border edges, and edges with star != 2!
          const std::set<Slot> region_set(region.begin(), region.end());
          for (const auto& [ek, cnt] : p_ecnt) {
            if (cnt != 2 || geometry_.Feature(ek) || geometry_.FrozenSeamEdge(ek)) {
              constrained.insert(ek);
              continue;
            }
            const Slot sa = id_to_slot.at(ek[0]), sb = id_to_slot.at(ek[1]);
            // Find a cell in region containing (sa, sb)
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
            }
          }

          const Point p_apex = mesh_.points_[apex_slot].node.p;
          const Id apex_id = gk.apex_id;
          const Id template_facet = cell_facet.at(region[0]);
          const double tol = geometry_.Tolerance(template_facet);

          // Strict validity predicate: NO index permutation, NO std::abs!
          auto valid_tri = [&](Id v0, Id v1, Id v2) -> bool {
            if (CADCross2(uv.at(v0), uv.at(v1), uv.at(v2)) * uv_orient <= 1e-12) return false;
            const Point a = p3.at(v0), b = p3.at(v1), c = p3.at(v2);
            // OrientedFace({a, c, b, apex}, 3) == {a, b, c}; exact positive orientation requires Orientation(a,c,b,apex)>0
            if (SU2Native3D::Orientation(a, c, b, p_apex) <= 0) return false;
            if (min_tet_ratio > 0.0 && CADTetRatio(a, c, b, p_apex) < min_tet_ratio) return false;
            bool in_trim = false;
            const double dc = CADTriSignedDot(geometry_, fid, cad_sign, a, b, c, in_trim);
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
              const double e = CADTriDefect7Pt(geometry_, fid, p3.at(t.v[0]), p3.at(t.v[1]), p3.at(t.v[2]), in_trim);
              const double rt = std::isfinite(e) ? (e / tol) : 1e6;
              emax = std::max(emax, rt);
              if (rt > 1.0) eexc += CADTriArea(p3.at(t.v[0]), p3.at(t.v[1]), p3.at(t.v[2])) * (rt - 1.0);
            }
          };

          size_t live_cells = region.size();
          patch_defect(e_max_before, e_exc_before, live_cells);

          // Pure geometric UV flip pass (untangle canyons + reduce chord error; NO better_ang!)
          auto uv_flip_pass = [&]() {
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
                // Check against existing mesh edges outside the subpatch when both a, b are original vertices
                if (id_to_slot.count(a) && id_to_slot.count(b)) {
                  if (mesh_.FlipEdgeRefusal(id_to_slot.at(a), id_to_slot.at(b), PatchMaximumCells) !=
                      Mesh::FlipNewEdge::Free)
                    continue;
                }
                if (!valid_tri(a, u0, b) || !valid_tri(b, u1, a)) continue;

                bool it0 = false, it1 = false, nit0 = false, nit1 = false;
                const double old_dc =
                    std::min(CADTriSignedDot(geometry_, fid, cad_sign, p3.at(t0.v[0]), p3.at(t0.v[1]), p3.at(t0.v[2]), it0),
                             CADTriSignedDot(geometry_, fid, cad_sign, p3.at(t1.v[0]), p3.at(t1.v[1]), p3.at(t1.v[2]), it1));
                const double new_dc =
                    std::min(CADTriSignedDot(geometry_, fid, cad_sign, p3.at(a), p3.at(u0), p3.at(b), nit0),
                             CADTriSignedDot(geometry_, fid, cad_sign, p3.at(b), p3.at(u1), p3.at(a), nit1));
                Point pm0{}, pm1{};
                double u_d = 0, v_d = 0, old_me = 0, new_me = 0;
                bool tr0 = false, tr1 = false;
                const Point mid_old{0.5 * (p3.at(u0).x + p3.at(u1).x), 0.5 * (p3.at(u0).y + p3.at(u1).y),
                                    0.5 * (p3.at(u0).z + p3.at(u1).z)};
                const Point mid_new{0.5 * (p3.at(a).x + p3.at(b).x), 0.5 * (p3.at(a).y + p3.at(b).y),
                                    0.5 * (p3.at(a).z + p3.at(b).z)};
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
          };

          uv_flip_pass();

          // Bounded UV midpoint splits inside the subpatch (strictly enforcing live_cells + 2 <= 128)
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
          uv_flip_pass();

          size_t fin_live = 0;
          patch_defect(e_max_after, e_exc_after, fin_live);
          if (local_flips == 0 && local_splits == 0) {
            refusal = PatchRefusal::NoChange;
          } else if (fin_live > SU2Native3D::MaximumReplacementCells) {
            refusal = PatchRefusal::TooBig;
          } else if (!(e_exc_after < e_exc_before - 1e-6 * std::max(1.0, e_exc_before) ||
                       e_max_after < e_max_before - 1e-4) ||
                     e_max_after > e_max_before + 1e-4) {
            refusal = PatchRefusal::NoGain;
          } else {
            // Populate patch.proposal for PatchRepair's Relabel / Interface / StageSurfaceCells / Screen / Trial / Install
            auto& prop = patch.proposal;
            prop.parameters = patch.input.parameters;
            for (const auto& [tid, bp] : new_cad_params) prop.parameters.emplace(tid, bp);
            Id cid_seq = region.size();
            for (const auto& t : tris) {
              if (!t.alive) continue;
              Cell cell;
              cell.id = cid_seq++;
              // Exact outward winding match: OrientedFace({v0, v2, v1, apex}, 3) == {v0, v1, v2}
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

      if (refusal == PatchRefusal::None) refusal = Relabel(patch);
      if (refusal == PatchRefusal::None) refusal = Interface(patch);
      if (refusal == PatchRefusal::None) {
        transaction.OpenPoints();
        StageSurfaceCells(patch, transaction);
        // Screen: same safety checks as PatchRepair::Screen (RemovesFixedPoint, Fits, Prepare, ExactlyPositive,
        // FreshCellsTouch local+remote), without AddsLongEdge veto on validity-first CAD canyon untangling.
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
      if (refusal == PatchRefusal::None) {
        // Trial: publish new CAD points + verify OnEntityFace on every new surface face (no BadMargin quality veto!)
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
      }
      if (refusal == PatchRefusal::None) {
        Install(patch, transaction);
        ++tx_accepted;
        total_flips += local_flips;
        total_splits += local_splits;
        max_in = std::max(max_in, patch.region.size());
        max_out = std::max(max_out, patch.fresh.size());
      } else {
        ref_counts[std::to_string(static_cast<int>(refusal))]++;
      }
      transaction.Undo();
      if (region.size() == all_cells.size()) break;  // whole apex fit in 1 connected subpatch
      if (refusal == PatchRefusal::NoChange) break;
    }
  }

  if (report_ && tx_attempted > 0) {
    std::cout << "NATIVE3D_CAD_PATCH attempted=" << tx_attempted << " accepted=" << tx_accepted
              << " flips=" << total_flips << " splits=" << total_splits
              << " max_in=" << max_in << " max_out=" << max_out;
    for (const auto& [k, v] : ref_counts) std::cout << " ref_" << k << "=" << v;
    std::cout << std::endl;
  }
}

bool Mesh::CADPatchWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                        RemoteSurface* remote) {
  if (!geometry.HasCAD()) return false;
  const AllocationGuard guard;
  try {
    PatchRepair(*this, geometry, point_ids, cell_limit, stats, remote).RunCADPatches();
  } catch (const std::bad_alloc&) {
    PatchAllocationFailure();
  }
  return true;
}
