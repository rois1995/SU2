/*!
 * \file CNativeLocalCore3DCollapse.cpp
 * \brief Fixed-keeper surface contraction.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeCurvedReference.hpp"
#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <iostream>
#include <sstream>
#include <unordered_set>

namespace SU2NativeLocal3D {
namespace {
using Reason = SurfaceCollapseRefusal;

// Metric-space cosine of angle at vertex a in triangle (a, b, c) under 3D SPD tensor M = (M_a+M_b+M_c)/3.
double MinTriangleCosMetric(const PointRow& pa, const PointRow& pb, const PointRow& pc) {
  const double mxx = (pa.tensor.xx + pb.tensor.xx + pc.tensor.xx) / 3.0;
  const double mxy = (pa.tensor.xy + pb.tensor.xy + pc.tensor.xy) / 3.0;
  const double mxz = (pa.tensor.xz + pb.tensor.xz + pc.tensor.xz) / 3.0;
  const double myy = (pa.tensor.yy + pb.tensor.yy + pc.tensor.yy) / 3.0;
  const double myz = (pa.tensor.yz + pb.tensor.yz + pc.tensor.yz) / 3.0;
  const double mzz = (pa.tensor.zz + pb.tensor.zz + pc.tensor.zz) / 3.0;
  auto mdot = [&](const Point& p0, const Point& p1, const Point& q0, const Point& q1) {
    const double ux = p1.x - p0.x, uy = p1.y - p0.y, uz = p1.z - p0.z;
    const double vx = q1.x - q0.x, vy = q1.y - q0.y, vz = q1.z - q0.z;
    return ux * (mxx * vx + mxy * vy + mxz * vz) +
           uy * (mxy * vx + myy * vy + myz * vz) +
           uz * (mxz * vx + myz * vy + mzz * vz);
  };
  auto corner_cos = [&](const Point& v, const Point& p1, const Point& p2) {
    const double uu = mdot(v, p1, v, p1);
    const double vv = mdot(v, p2, v, p2);
    if (uu <= 1e-30 || vv <= 1e-30) return -2.0;
    return mdot(v, p1, v, p2) / std::sqrt(uu * vv);
  };
  return std::min({corner_cos(pa.node.p, pb.node.p, pc.node.p),
                   corner_cos(pb.node.p, pc.node.p, pa.node.p),
                   corner_cos(pc.node.p, pa.node.p, pb.node.p)});
}

// Strictly env-gated (SU2_NATIVE_BL14D_DIAG=1) D0 + D1 counterfactual diagnostic on WING3D.
struct BL14DD0D1Tracker {
  static constexpr size_t kReg = 6;
  static constexpr size_t kReasons = static_cast<size_t>(Reason::Contact) + 1;
  size_t non_wing_tried = 0;
  size_t tried[kReg]{};
  size_t accepted[kReg]{};
  size_t dir_ref[kReg][kReasons]{};
  size_t bl5b_val[kReg]{};
  size_t bl5b_ang[kReg]{};
  double rev_dist_sum[kReg]{};
  size_t rev_dist_n[kReg]{};
  size_t extreme_rev_logged = 0;
  // D1 counterfactual (for directions refused by Euclidean bl5b_ang on WING3D):
  size_t cf_eucl_ang[kReg]{};
  size_t cf_pass_mang[kReg]{};
  size_t cf_pass_rev[kReg]{};
  size_t cf_pass_all[kReg]{};
  size_t cf_next_ref[kReg][kReasons]{};
  // Per-pass unique edge sets for D1 (packed as high/low 32-bit or string key via pair hash)
  std::set<std::pair<Id, Id>> uniq_tried[kReg];
  std::set<std::pair<Id, Id>> uniq_cf_eucl[kReg];
  std::set<std::pair<Id, Id>> uniq_cf_mang[kReg];
  std::set<std::pair<Id, Id>> uniq_cf_rev[kReg];
  std::set<std::pair<Id, Id>> uniq_cf_all[kReg];

  static bool Active() {
    static const bool on = (std::getenv("SU2_NATIVE_BL14D_DIAG") != nullptr);
    return on;
  }
  static int WingMarker() {
    static const int wm = []() {
      const char* e = std::getenv("SU2_NATIVE_BL14D_WING_MARKER");
      return (e && e[0] != '\0') ? std::atoi(e) : 2;
    }();
    return wm;
  }
  static size_t Classify(Point p) {
    const double yb = p.y / 1.1963;
    const double c = 0.8059 + (0.4510 - 0.8059) * std::clamp(yb, 0.0, 1.0);
    const double xc = (p.x - p.y * 0.5773502691896257) / std::max(c, 1e-12);
    if (yb >= 0.96) return 2;
    if (xc <= 0.05) return 0;
    if (xc >= 0.95) return 1;
    if (p.z > 0.0 && yb < 0.60 && xc >= 0.30 && xc <= 0.72) return 3;
    if (p.z > 0.0 && yb >= 0.60 && yb < 0.96 && xc >= 0.12 && xc <= 0.68) return 4;
    return 5;
  }
  void Reset() {
    non_wing_tried = 0;
    extreme_rev_logged = 0;
    for (size_t r = 0; r < kReg; ++r) {
      tried[r] = accepted[r] = bl5b_val[r] = bl5b_ang[r] = rev_dist_n[r] = 0;
      cf_eucl_ang[r] = cf_pass_mang[r] = cf_pass_rev[r] = cf_pass_all[r] = 0;
      rev_dist_sum[r] = 0.0;
      for (size_t k = 0; k < kReasons; ++k) { dir_ref[r][k] = 0; cf_next_ref[r][k] = 0; }
      uniq_tried[r].clear();
      uniq_cf_eucl[r].clear();
      uniq_cf_mang[r].clear();
      uniq_cf_rev[r].clear();
      uniq_cf_all[r].clear();
    }
  }
};
BL14DD0D1Tracker g_bl14d;
thread_local bool g_d1_metric_angle_mode = false;
thread_local int g_d1_last_bl5b_sub = 0;  // 1=val, 2=ang
thread_local bool g_d1_track_wing = false;
thread_local size_t g_d1_cur_reg = 0;
thread_local int g_d1_cur_marker = -1;

unsigned FailureOrder(Reason reason, bool contact) {
  const auto order = static_cast<unsigned>(reason);
  if (!contact) return order;
  if (reason == Reason::ContactRemote) return static_cast<unsigned>(Reason::Validity) + 1;
  if (reason == Reason::Contact) return static_cast<unsigned>(Reason::Validity) + 2;
  return order + (reason >= Reason::Distance ? 2 : 0);
}

bool RemoteDisjoint(ContactContext& contact, const std::vector<Vertices>& caps) {
  // (R) Three tolerances is an empirical screen. A shared point is a hit.
  // A miss separates the cap from grown start-of-pass boxes only. Remote
  // faces may change even at a fixed border point; the end check has authority.
  return !contact.remote || std::none_of(caps.begin(), caps.end(), [&](const auto& cap) {
    return contact.remote->Near(contact.index.Bounds(cap));
  });
}
using Vec = SU2NativeCurved::Vec<3>;
using SU2NativeCurved::Axpy;
using SU2NativeCurved::Cross;
using SU2NativeCurved::Dot;
using SU2NativeCurved::Sub;
using SU2NativeCurved::detail::ClosestOnTriangle;

template <class V, class T>
bool Has(const V& row, T value) {
  return std::find(row.begin(), row.end(), value) != row.end();
}

template <class V>
V Replace(V row, Slot p, Slot k) {
  *std::find(row.begin(), row.end(), p) = k;
  return row;
}

Edge SortedEdge(Slot a, Slot b) { return {std::min(a, b), std::max(a, b)}; }

Vec Coordinates(Point point) { return {point.x, point.y, point.z}; }

struct VertexLink {
  std::set<Slot> points;
  std::set<Edge> edges;
  std::set<Face> faces;

  void Add(Edge edge) {
    points.insert(edge.begin(), edge.end());
    edges.insert(edge);
  }

  void Add(Face face) {
    std::sort(face.begin(), face.end());
    faces.insert(face);
    Add(Edge{face[0], face[1]});
    Add(Edge{face[0], face[2]});
    Add(Edge{face[1], face[2]});
  }
};

VertexLink VolumeLink(const std::vector<CellRow>& cells, const std::vector<Slot>& star, Slot point) {
  VertexLink link;
  for (auto slot : star) {
    const auto vertices = cells[slot].vertices;
    link.Add(OrientedFace(vertices, std::find(vertices.begin(), vertices.end(), point) - vertices.begin()));
  }
  return link;
}

template <class T>
bool CommonEquals(const std::set<T>& a, const std::set<T>& b, const std::set<T>& expected) {
  auto next = expected.begin();
  for (const auto& value : a) {
    if (!b.count(value)) continue;
    if (next == expected.end() || *next != value) return false;
    ++next;
  }
  return next == expected.end();
}

bool VolumeLinkMatches(const std::vector<CellRow>& cells, const std::vector<Slot>& star_p,
                       const std::vector<Slot>& star_k, const std::vector<Slot>& ring, Edge direction) {
  const auto p = VolumeLink(cells, star_p, direction[0]);
  const auto k = VolumeLink(cells, star_k, direction[1]);
  VertexLink edge;
  for (auto slot : ring) {
    Edge opposite{};
    std::copy_if(cells[slot].vertices.begin(), cells[slot].vertices.end(), opposite.begin(),
                 [&](Slot v) { return !Has(direction, v); });
    edge.Add(SortedEdge(opposite[0], opposite[1]));
  }
  return CommonEquals(p.points, k.points, edge.points) && CommonEquals(p.edges, k.edges, edge.edges) &&
         CommonEquals(p.faces, k.faces, edge.faces);
}

VertexLink SkinLink(const std::vector<Face>& faces, Slot point) {
  VertexLink link;
  for (const auto& face : faces) {
    Edge opposite{};
    std::copy_if(face.begin(), face.end(), opposite.begin(), [&](Slot v) { return v != point; });
    link.Add(SortedEdge(opposite[0], opposite[1]));
  }
  return link;
}

std::optional<Vec> InteriorSpokeWitness(const Vec& p, const Vec& x, const Vec& k, const Vec& y) {
  const auto spoke = Sub<3>(x, p);
  const auto diagonal = Sub<3>(y, k);
  const auto normal = Cross(spoke, diagonal);
  const auto denominator = Dot<3>(normal, normal);
  if (denominator == 0.) return {};
  const auto offset = Sub<3>(k, p);
  const double s = Dot<3>(Cross(offset, diagonal), normal) / denominator;
  const double t = Dot<3>(Cross(offset, spoke), normal) / denominator;
  if (s > 0. && s < 1. && t > 0. && t < 1.) return Axpy<3>(p, s, spoke);
  return {};
}

bool ReverseWithin(const std::vector<PointRow>& points, Edge direction, const std::vector<Face>& old,
                   const std::vector<Face>& children, const std::set<Slot>& spokes,
                   const std::set<Slot>& diagonals, double limit, double& maximum) {
  const auto coordinate = [&](Slot slot) { return Coordinates(points[slot].node.p); };
  const auto p = coordinate(direction[0]);
  const auto k = coordinate(direction[1]);
  std::vector<std::array<Vec, 3>> triangles;
  for (const auto& face : children)
    triangles.push_back({coordinate(face[0]), coordinate(face[1]), coordinate(face[2])});
  const auto within = [&](const Vec& witness) {
    double nearest = std::numeric_limits<double>::infinity();
    for (const auto& face : triangles) {
      double u, v;
      const auto q = ClosestOnTriangle(witness, face[0], face[1], face[2], u, v);
      nearest = std::min(nearest, std::hypot(witness[0] - q[0], witness[1] - q[1], witness[2] - q[2]));
    }
    maximum = std::max(maximum, nearest);
    return nearest <= limit;
  };

  // New-face samples miss removed geometry. For two fans that are graphs over a
  // common plane the height difference is linear between old-spoke/new-diagonal
  // intersections. Nearest-child distance can peak where the nearest child
  // changes, so this screen still requires the final surface proof.
  if (!within(p)) return false;
  for (auto x : spokes)
    if (!within(Axpy<3>(p, 0.5, Sub<3>(coordinate(x), p)))) return false;
  for (const auto& face : old) {
    const auto a = coordinate(face[0]), b = coordinate(face[1]), c = coordinate(face[2]);
    if (!within({(a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3}))
      return false;
  }
  for (auto x : spokes) {
    if (x == direction[1]) continue;
    for (auto y : diagonals) {
      if (x == y) continue;
      const auto witness = InteriorSpokeWitness(p, coordinate(x), k, coordinate(y));
      if (witness && !within(*witness)) return false;
    }
  }
  return true;
}
}  // namespace

// Connectivity and valence are fixed. Inherited obtuse angles may improve in stages.
// Do not create a new violation on a panel that already satisfies the angle bound.
bool Mesh::WallPlacementWithin(const std::vector<Face>& before, Slot to, double limit) const {
  if (before.empty()) return false;
  const auto& points = points_;
  const double cosine = options_.surface_collapse_min_cos;
  const Slot from = before.front()[0];
  std::set<Slot> rim;
  std::vector<Face> after;
  double old_min = cosine, new_min = cosine;
  const auto point = [&](Slot v) { return Coordinates(points[v].node.p); };
  for (const auto& t : before) {
    const auto a = t[1], b = t[2];
    const auto u = MinTriangleCosMetric(points[from], points[a], points[b]);
    const auto v = MinTriangleCosMetric(points[to], points[a], points[b]);
    if (u >= cosine && v < cosine) return false;
    old_min = std::min(old_min, u);
    new_min = std::min(new_min, v);
    const auto normal = [&](Slot p) { return Cross(Sub<3>(point(a), point(p)), Sub<3>(point(b), point(p))); };
    const auto n = normal(from), m = normal(to);
    if (!(Dot<3>(n, m) >= 0.7071067811865475 * std::sqrt(Dot<3>(n, n) * Dot<3>(m, m)))) return false;
    rim.insert(a);
    after.push_back({to, a, b});
  }
  if (new_min < old_min || (old_min < cosine && new_min == old_min)) return false;
  double maximum = 0.;
  return ReverseWithin(points, {from, to}, before, after, rim, rim, limit, maximum);
}

bool Mesh::WallFanWithin(Slot center, const std::vector<Face>& old, const std::vector<Face>& wall,
                         double limit) const {
  const auto skin = SkinLink(old, center);
  std::map<Slot, std::set<Slot>> cuts;
  const auto normal = [&](const Face& face) {
    const auto a = Coordinates(points_[face[0]].node.p);
    return Cross(Sub<3>(Coordinates(points_[face[1]].node.p), a),
                 Sub<3>(Coordinates(points_[face[2]].node.p), a));
  };
  for (const auto& face : wall) {
    const auto& a = points_[face[0]];
    const auto& b = points_[face[1]];
    const auto& c = points_[face[2]];
    if (SmallestAltitude(a.node.p, b.node.p, c.node.p) < limit ||
        MinTriangleCosMetric(a, b, c) < options_.surface_collapse_min_cos) return false;
    const auto n = normal(face);
    for (const auto& parent : old) {
      const auto m = normal(parent);
      if (!(Dot<3>(n, m) >= 0.7071067811865475 * std::sqrt(Dot<3>(n, n) * Dot<3>(m, m)))) return false;
    }
    for (int j = 0; j < 3; ++j) {
      const auto edge = SortedEdge(face[j], face[(j + 1) % 3]);
      if (!skin.edges.count(edge)) cuts[edge[0]].insert(edge[1]);
    }
  }
  if (options_.surface_collapse_min_cos > -1.) {
    std::map<Slot, std::set<Slot>> links;
    for (const auto& [a, to] : cuts)
      for (Slot b : to) {
        links[a].insert(b);
        links[b].insert(a);
      }
    for (auto& [v, adjacent] : links) {
      for (Slot sc : Star(v)) {
        const auto& tet = cells_[sc];
        for (unsigned k = 0; k < 4; ++k)
          if (tet.neighbors[k] == Physical && tet.vertices[k] != v)
            for (Slot u : OrientedFace(tet.vertices, k))
              if (u != v && u != center) adjacent.insert(u);
      }
      if (adjacent.size() > 10) return false;
    }
  }
  // With a triangular rim there is no new diagonal. Still test the removed center and its spokes.
  if (cuts.empty()) cuts[*skin.points.begin()] = {};
  double maximum = 0;
  for (const auto& [from, to] : cuts)
    if (!ReverseWithin(points_, {center, from}, old, wall, skin.points, to, limit, maximum)) return false;
  return true;
}

Mesh::SurfaceCollapseTrial Mesh::PrepareSurfaceCollapse(Edge direction, const Ring& ring,
                                                       const std::vector<PhysicalFace>& parents,
                                                       const SurfaceGeometry& geometry) const {
  const auto [p, k] = direction;
  const auto dimension = [&](Slot point) { return geometry.Dimension(points_[point].node.id); };
  const auto refused = [](Reason reason, Reason order = Reason::None) {
    SurfaceCollapseTrial attempt;
    attempt.refusal = reason;
    attempt.failure_order = static_cast<unsigned>(order == Reason::None ? reason : order);
    return attempt;
  };

  // Keep model features and require complete stars on this rank.
  if (dimension(p) != 2) return refused(Reason::Protected);
  if (points_[p].border) return refused(Reason::Border);
  if (parents.size() != 2) return refused(Reason::Ineligible);
  if (points_[k].border) return refused(Reason::BorderKeeper);

  const auto star_p = Star(p);
  const auto star_k = Star(k);
  const auto fan = [&](const std::vector<Slot>& star, Slot point, std::vector<PhysicalFace>* uses) {
    std::vector<Face> faces;
    for (auto cell : star) {
      const auto& row = cells_[cell];
      for (unsigned face = 0; face < 4; ++face) {
        if (row.neighbors[face] != Physical || row.vertices[face] == point) continue;
        faces.push_back(OrientedFace(row.vertices, face));
        if (uses) uses->push_back({cell, face});
      }
    }
    return faces;
  };
  std::vector<PhysicalFace> uses;
  const auto old = fan(star_p, p, &uses);
  const auto skin_p = SkinLink(old, p);
  const auto skin_k = SkinLink(fan(star_k, k, nullptr), k);
  std::vector<PhysicalFace> changed;
  std::vector<Face> children;
  std::set<Slot> diagonals;
  for (size_t i = 0; i < old.size(); ++i) {
    if (Has(old[i], k)) continue;
    changed.push_back(uses[i]);
    children.push_back(Replace(old[i], p, k));
    for (auto y : old[i])
      if (y != p && !skin_k.points.count(y)) diagonals.insert(y);
  }

  // A new chord between two features would have no trace.
  if (dimension(k) < 2 &&
      std::any_of(diagonals.begin(), diagonals.end(), [&](Slot y) { return dimension(y) < 2; }))
    return refused(Reason::FeatureChord);

  // Equal link complexes prevent a duplicate edge, face or cell (Dey et al.,
  // "Topology preserving edge contraction").
  std::set<Slot> skin_edge;
  for (const auto parent : parents)
    for (auto v : OrientedFace(cells_[parent.cell].vertices, parent.face))
      if (!Has(direction, v)) skin_edge.insert(v);
  if (!VolumeLinkMatches(cells_, star_p, star_k, ring.cells, direction) ||
      !CommonEquals(skin_p.points, skin_k.points, skin_edge) ||
      !CommonEquals(skin_p.edges, skin_k.edges, {}) ||
      std::any_of(changed.begin(), changed.end(), [&](PhysicalFace face) { return Has(ring.cells, face.cell); }))
    return refused(Reason::Link);

  // A child thinner than the geometry resolution cannot support its binding.
  const double limit = geometry.Limit();
  for (const auto& face : children) {
    if (!(SmallestAltitude(points_[face[0]].node.p, points_[face[1]].node.p, points_[face[2]].node.p) >= limit))
      return refused(Reason::Near);
  }
  // BL-14d: metric-space 2D surface-triangle angle & valence guard (OFF by default: surface_collapse_min_cos = -2.0).
  g_d1_last_bl5b_sub = 0;
  if (options_.surface_collapse_min_cos > -1.0) {
    if (skin_k.points.size() + diagonals.size() > 10) {
      g_d1_last_bl5b_sub = 1;
      if (g_d1_track_wing) ++g_bl14d.bl5b_val[g_d1_cur_reg];
      return refused(Reason::Shape);
    }
    auto unit_face_normal = [&](const Face& f) -> std::array<double, 3> {
      const Point a = points_[f[0]].node.p, b = points_[f[1]].node.p, c = points_[f[2]].node.p;
      const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
      const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
      const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
      const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
      return (nl > 1e-30) ? std::array<double, 3>{nx / nl, ny / nl, nz / nl} : std::array<double, 3>{0.0, 0.0, 0.0};
    };
    for (size_t ci = 0; ci < children.size(); ++ci) {
      const auto& face = children[ci];
      const double min_c = MinTriangleCosMetric(points_[face[0]], points_[face[1]], points_[face[2]]);
      if (min_c < options_.surface_collapse_min_cos) {
        g_d1_last_bl5b_sub = 2;
        if (g_d1_track_wing) ++g_bl14d.bl5b_ang[g_d1_cur_reg];
        return refused(Reason::Shape);
      }
      // Aspect-ratio-invariant normal-fidelity guard: reject collapses that create obtuse curved slivers
      // whose flat normal tilts > 45 deg away from their parent triangle normal.
      const Face parent_face = OrientedFace(cells_[changed[ci].cell].vertices, changed[ci].face);
      const auto n_old = unit_face_normal(parent_face);
      const auto n_new = unit_face_normal(face);
      const double n_dot = n_old[0] * n_new[0] + n_old[1] * n_new[1] + n_old[2] * n_new[2];
      if (n_dot < 0.7071067811865475) return refused(Reason::Shape);
    }
  }

  // The entry mesh is embedded and conforming. The nonnegative caps and the
  // positive new cells share the old cavity boundary and fill it once by degree.
  // Volumes vary linearly as p approaches k, with no sign reversal. Prepare
  // matches oriented faces, so the new cells only meet kept cells on shared
  // faces. An outward cap would instead require a contact test.
  SurfaceCollapseTrial attempt;
  for (const auto parent : changed) {
    auto cap = Replace(cells_[parent.cell].vertices, p, k);
    cap[parent.face] = p;
    if (Positive(cap)) {
      if (!options_.outward_collapses) return refused(Reason::Outward);
      attempt.outward_caps.push_back(cap);
    }
  }

  const double tan_quarter =
      (options_.surface_geom_angle_deg > 0.0)
          ? (0.5 * std::tan(0.25 * std::min(options_.surface_geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0))
          : 0.0;
  const Point pp = points_[p].node.p, pk = points_[k].node.p;
  const double pk_len = std::hypot(pp.x - pk.x, pp.y - pk.y, pp.z - pk.z);
  const double rev_limit = (tan_quarter > 0.0) ? std::max(limit, pk_len * tan_quarter) : limit;
  if (!ReverseWithin(points_, direction, old, children, skin_p.points, diagonals, rev_limit, attempt.reverse_max)) {
    if (g_d1_track_wing && !g_d1_metric_angle_mode) {
      g_bl14d.rev_dist_sum[g_d1_cur_reg] += attempt.reverse_max;
      ++g_bl14d.rev_dist_n[g_d1_cur_reg];
      if (attempt.reverse_max > 5e-4 && g_bl14d.extreme_rev_logged < 12) {
        ++g_bl14d.extreme_rev_logged;
        std::cout << "BL14D_D0_EXTREME_REV marker=" << g_d1_cur_marker << " reg=" << g_d1_cur_reg
                  << " p=(" << pp.x << "," << pp.y << "," << pp.z << ") pk_mm=" << (pk_len * 1e3)
                  << " rev_mm=" << (attempt.reverse_max * 1e3) << " lim_mm=" << (rev_limit * 1e3) << '\n';
      }
    }
    return refused(Reason::Reverse);
  }

  std::vector<Vertices> fresh;
  std::vector<Slot> incident;
  for (auto cell : star_p) {
    const auto vertices = cells_[cell].vertices;
    if (Has(vertices, k))
      incident.insert(incident.end(), vertices.begin(), vertices.end());
    else
      fresh.push_back(Replace(vertices, p, k));
  }
  std::sort(incident.begin(), incident.end());
  incident.erase(std::unique(incident.begin(), incident.end()), incident.end());
  // Commit must remove only p, even if an opposite ring vertex loses its last old cell.
  for (auto v : incident) {
    if (Has(direction, v) ||
        std::any_of(fresh.begin(), fresh.end(), [&](Vertices cell) { return Has(cell, v); }))
      continue;
    const auto star = Star(v);
    if (std::all_of(star.begin(), star.end(), [&](Slot cell) { return Has(star_p, cell); }))
      return refused(Reason::Topology);
  }
  std::vector<ReplacedFace> edits;
  for (const auto use : uses) edits.push_back({use.cell, use.face, p, NoSlot, k});
  attempt.plan = Prepare(star_p, fresh, edits);
  if (attempt.plan.refusal == Refusal::Validity) return refused(Reason::Validity, Reason::Topology);
  if (!attempt.plan.Accepted()) return refused(Reason::Topology);

  // Keep the volume size/shape rule and also bound inherited surface edges.
  double longest_child = 0.;
  for (const auto& face : children)
    for (unsigned i = 0; i < 3; ++i)
      longest_child = std::max(longest_child, Length({face[i], face[(i + 1) % 3]}));
  MeasureCollapse(attempt.plan, k, incident, longest_child);
  if (attempt.plan.refusal == Refusal::Size) return refused(Reason::Size);
  if (attempt.plan.refusal == Refusal::Shape) return refused(Reason::Shape);

  // The upper size bound also needs a lower bound for new edges at the keeper.
  // By the link test, an existing keeper edge in a new cell is in incident.
  // Step D leaves points close to the floor, and a collapse can connect two of
  // them below it (N6P, build663). Use the strict census limit and Mesh::Length.
  // Existing short edges can survive, and L and V can make them, so the census stays the gate.
  if (options_.outward_collapses && attempt.plan.shortest < HandoverMetricEdge) {
    auto trial = refused(Reason::Size);
    trial.short_metric = true;
    return trial;
  }

  // The floating-point filter cannot certify the edits.
  if (!ExactlyPositive(attempt.plan)) return refused(Reason::Validity);
  for (size_t i = 0; i < changed.size(); ++i) {
    auto child = SurfaceFaceAt(changed[i]);
    for (unsigned v = 0; v < 3; ++v) child.v[v] = points_[children[i][v]].node.id;
    attempt.children.push_back(child);
    std::array<double, 3> elens{};
    for (unsigned v = 0; v < 3; ++v) {
      const Point a = points_[children[i][v]].node.p, b = points_[children[i][(v + 1) % 3]].node.p;
      elens[v] = std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
    }
    attempt.child_edge_lens.push_back(elens);
  }
  return attempt;
}

void Mesh::ReportHandoverSurface(const StateSurfaceGeometry& geometry, int rank, unsigned stage) const noexcept {
  constexpr std::array<const char*, static_cast<size_t>(Reason::Contact) + 1> names{
      "None", "Protected", "Border", "Ineligible", "BorderKeeper", "FeatureChord", "Link", "Near", "Outward",
      "Reverse", "Topology", "Size", "Shape", "Validity", "Distance", "Entity", "Bound", "ContactRemote", "Contact"};
  std::array<size_t, names.size()> refusals{};
  size_t short_edges = 0, prepare_pass = 0, protected_same_curve = 0, unclassified = 0;
  bool incomplete = false;
  try {
    std::map<SurfaceEdge, EdgeUse> seeds;
    for (const auto face : PhysicalFaces()) {
      const auto vertices = OrientedFace(cells_[face.cell].vertices, face.face);
      for (unsigned i = 0; i < 3; ++i) {
        const auto edge = ById({vertices[i], vertices[(i + 1) % 3]});
        const SurfaceEdge ids{points_[edge[0]].node.id, points_[edge[1]].node.id};
        seeds.try_emplace(ids, EdgeUse{edge, face.cell});
      }
    }
    const auto& state = geometry.State();
    const auto& authority = state.Geometry();
    const auto& policy = state.Mobility();
    const auto visit_chains = [&](const auto& binding, const auto& visit) {
      if (SU2NativeGeometry::IsDirectSurfaceBinding(binding)) return;
      const auto bound_edge = [&](const SurfaceEdge& edge) {
        const auto found = policy.features.find(edge);
        if (found != policy.features.end()) visit(found->second);
      };
      if (binding.dimension == 1) {
        bound_edge(authority.OriginalEdge(binding.feature));
      } else if (binding.dimension == 0) {
        authority.ForFacets(binding, [&](Id facet) {
          const auto& vertices = authority.Reference().Get(facet).v;
          for (unsigned i = 0; i < 3; ++i) {
            SurfaceEdge edge{vertices[i].id, vertices[(i + 1) % 3].id};
            if (edge[0] != binding.feature && edge[1] != binding.feature) continue;
            if (edge[1] < edge[0]) std::swap(edge[0], edge[1]);
            bound_edge(edge);
          }
        });
      }
    };
    for (const auto& [ids, use] : seeds) {
      if (!(Length(use.edge) < 0.9)) continue;
      ++short_edges;
      const auto ring = EdgeRing(use.edge, use.cell);
      const auto parents = SurfaceParents(use.edge, ring);
      const auto first = PrepareSurfaceCollapse(use.edge, ring, parents, geometry).refusal;
      const auto second = PrepareSurfaceCollapse({use.edge[1], use.edge[0]}, ring, parents, geometry).refusal;
      if (first == Reason::None || second == Reason::None)
        ++prepare_pass;
      else
        ++refusals[static_cast<size_t>(first)];

      const auto* a = geometry.Find(ids[0]);
      const auto* b = geometry.Find(ids[1]);
      if (!a || !b) {
        ++unclassified;
        continue;
      }
      bool missing_chain = false;
      const auto matches = [&](const auto& removed, const auto& keeper) {
        if (SU2NativeGeometry::IsDirectSurfaceBinding(removed) || SU2NativeGeometry::IsDirectSurfaceBinding(keeper)) return false;
        if (authority.MobilityDimension(removed, policy) != 1) return false;
        std::optional<Id> chain;
        bool ambiguous = false;
        visit_chains(removed, [&](Id id) {
          ambiguous |= chain && *chain != id;
          chain = id;
        });
        if (!chain || ambiguous) {
          missing_chain = true;
          return false;
        }
        const auto keeper_dimension = authority.MobilityDimension(keeper, policy);
        if (keeper_dimension > 1) return false;
        bool found_chain = false, same = false;
        visit_chains(keeper, [&](Id id) {
          found_chain = true;
          same |= id == *chain;
        });
        missing_chain |= !found_chain;
        return same;
      };
      const bool lower_removed = matches(a->binding, b->binding);
      const bool upper_removed = matches(b->binding, a->binding);
      protected_same_curve += (lower_removed || upper_removed) && geometry.FindTrace(ids);
      unclassified += missing_chain;
    }
  } catch (...) {
    incomplete = true;
  }
  try {
    std::ostringstream row;
    row << "NATIVE3D_FP3_HANDOVER_SURFACE rank=" << rank << " stage=" << stage << " checkpoint=last_pass_pre_shift"
        << " short_surface_edges=" << short_edges << " prepare_pass=" << prepare_pass;
    for (size_t i = 0; i < names.size(); ++i) row << ' ' << names[i] << '=' << refusals[i];
    row << " protected_same_curve=" << protected_same_curve << " unclassified=" << unclassified
        << " proof=not_evaluated status=" << (incomplete ? "incomplete" : "complete") << '\n';
    std::cout << row.str();
  } catch (...) {}
}

// At the same metric and sample inputs, step C makes no edge marked by step L
// and no face marked by step D's samples. Conformity, feature demand or a
// changed metric can still split the patch.
SurfaceCollapseRefusal Mesh::CollapseSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, uint32_t stamp,
                                            SurfaceCounters& counters, bool report,
                                            const std::function<void(const SurfaceFace&)>& sink, ContactContext* contact) {
  edge = ById(edge);
  const auto ring = EdgeRing(edge, seed);
  const auto parents = SurfaceParents(edge, ring);
  const bool d0_on = BL14DD0D1Tracker::Active();
  int d0_marker = -1;
  bool d0_is_wing = false;
  size_t d0_reg = 0;
  std::pair<Id, Id> d0_eid{0, 0};
  if (d0_on) {
    if (!parents.empty()) {
      if (const auto* sg = dynamic_cast<const StateSurfaceGeometry*>(&geometry)) {
        const Id fid = Bindings(parents[0].cell)[parents[0].face].facet;
        d0_marker = sg->State().Geometry().Reference().Get(fid).marker;
      }
    }
    d0_is_wing = (d0_marker == BL14DD0D1Tracker::WingMarker());
    if (d0_is_wing) {
      const Point mp{0.5 * (points_[edge[0]].node.p.x + points_[edge[1]].node.p.x),
                     0.5 * (points_[edge[0]].node.p.y + points_[edge[1]].node.p.y),
                     0.5 * (points_[edge[0]].node.p.z + points_[edge[1]].node.p.z)};
      d0_reg = BL14DD0D1Tracker::Classify(mp);
      const Id a = points_[edge[0]].node.id, b = points_[edge[1]].node.id;
      d0_eid = {std::min(a, b), std::max(a, b)};
      ++g_bl14d.tried[d0_reg];
      g_bl14d.uniq_tried[d0_reg].insert(d0_eid);
    } else {
      ++g_bl14d.non_wing_tried;
    }
  }
  g_d1_track_wing = d0_is_wing;
  g_d1_cur_reg = d0_reg;
  g_d1_cur_marker = d0_marker;
  g_d1_metric_angle_mode = false;
  std::array<int, 2> bl5b_sub{0, 0};
  std::array<SurfaceCollapseTrial, 2> trials;
  trials[0] = PrepareSurfaceCollapse(edge, ring, parents, geometry);
  bl5b_sub[0] = g_d1_last_bl5b_sub;
  trials[1] = PrepareSurfaceCollapse({edge[1], edge[0]}, ring, parents, geometry);
  bl5b_sub[1] = g_d1_last_bl5b_sub;
  g_d1_track_wing = false;
  const auto count = [&](Reason reason) {
    if (report && reason != Reason::None) ++counters.c_refusals[static_cast<unsigned>(reason)];
    if (d0_is_wing && reason != Reason::None) ++g_bl14d.dir_ref[d0_reg][static_cast<unsigned>(reason)];
  };
  if (report)
    for (const auto& trial : trials) {
      count(trial.refusal);
      counters.c_refused_metric += trial.short_metric;
    }
  const auto clock = [&] { return report ? SU2_MPI::Wtime() : 0.; };
  const auto test_contact = [&](const SurfaceCollapseTrial& trial) {
    if (!contact) return Reason::Contact;
    // Changes are confined to new/new and new/kept pairs. Exact contact tests
    // against the current mesh preserve embedding across commits, also when
    // an inside direction has zero-volume contact outside the shared simplex.
    // Outside Star(p), new volume lies in outward caps by the signed cap sum.
    // L and D may have introduced contact already; the pass-end check covers
    // them, remote contacts and directions with no outward cap.
    if (!RemoteDisjoint(*contact, trial.outward_caps)) return Reason::ContactRemote;
    std::vector<Vertices> fresh;
    fresh.reserve(trial.plan.fresh.size());
    for (const auto& cell : trial.plan.fresh) fresh.push_back(cell.vertices);
    if (!contact->index.NewCellsDisjoint(fresh, counters, report) ||
        !contact->index.KeptCellsDisjoint(fresh, trial.plan.old, counters, report)) return Reason::Contact;
    return Reason::None;
  };
  const auto test_geometry = [&](const SurfaceCollapseTrial& trial) {
    if (options_.outward_collapses) {
      const auto start = clock();
      if (report) {
        ++counters.c_contact_directions;
        if (!trial.outward_caps.empty()) ++counters.c_outward_tried;
      }
      const auto failure = test_contact(trial);
      if (report) counters.seconds_c_contact += clock() - start;
      if (failure != Reason::None) return failure;
    }
    const auto& children = trial.children;
    const double tan_quarter =
        (options_.surface_geom_angle_deg > 0.0)
            ? (0.5 * std::tan(0.25 * std::min(options_.surface_geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0))
            : 0.0;
    // Forward samples screen the whole child fan in the model tolerance.
    const double first = clock();
    bool sampled = true;
    for (size_t ci = 0; ci < children.size() && sampled; ++ci) {
      const auto& face = children[ci];
      const auto samples = geometry.Samples(face);
      const auto allowed = geometry.Limit(face);
      if (tan_quarter <= 0.0) {
        sampled = std::all_of(samples.distances.begin(), samples.distances.end(), [&](double distance) {
          return std::isfinite(distance) && distance <= allowed;
        });
      } else {
        const auto& el = trial.child_edge_lens[ci];
        const double min_el = std::min({el[0], el[1], el[2]});
        if (!(std::isfinite(samples.distances[0]) && samples.distances[0] <= std::max(allowed, min_el * tan_quarter)))
          sampled = false;
        for (size_t k = 0; k < 3 && sampled; ++k) {
          if (!(std::isfinite(samples.distances[k + 1]) &&
                samples.distances[k + 1] <= std::max(allowed, el[k] * tan_quarter)))
            sampled = false;
        }
      }
    }
    if (report) counters.seconds_c_samples += clock() - first;
    if (!sampled) return Reason::Distance;
    // The inherited facet must satisfy the same binding test as state build.
    const double second = clock();
    const bool entity = std::all_of(children.begin(), children.end(),
                                    [&](const auto& face) { return geometry.OnEntityFace(face); });
    if (report) counters.seconds_c_entity += clock() - second;
    if (!entity) return Reason::Entity;
    // When ADAP_GEOM_ANGLE is active, the angular turning floor replaces the strict scalar Hausdorff bound.
    if (tan_quarter > 0.0) return Reason::None;
    // The four samples screen points. The final classifier bounds the whole face.
    // The model-to-mesh side stays with the final proof.
    const double third = clock();
    const bool bounded = std::all_of(children.begin(), children.end(), [&](const auto& face) {
      if (report) ++counters.c_bound_queries;
      return geometry.WithinTolerance(face);
    });
    if (report) counters.seconds_c_bound += clock() - third;
    return bounded ? Reason::None : Reason::Bound;
  };
  const unsigned first = trials[0].plan.score < trials[1].plan.score ? 0 : 1;
  for (unsigned i : {first, 1 - first}) {
    auto& trial = trials[i];
    if (trial.refusal != Reason::None) continue;
    auto* certificates = SU2Native3D::geometry_certificates::active;
    const auto certificate_start = certificates ? certificates->core.size() : 0;
    const auto reason = test_geometry(trial);
    if (reason != Reason::None) {
      if (certificates) certificates->core.resize(certificate_start);
      count(reason);
      trial.refusal = reason;
      trial.failure_order = FailureOrder(reason, options_.outward_collapses);
      continue;
    }
    const auto removed = points_[edge[i]].node.id;
    const auto kept = points_[edge[1 - i]].node.id;
    RememberWorkPoints(trial.plan);
    if (d0_is_wing) ++g_bl14d.accepted[d0_reg];
    const auto slots = Commit(trial.plan, stamp);
    if (options_.outward_collapses) contact->index.Committed(slots, counters, report);
    frozen_.erase(std::remove_if(frozen_.begin(), frozen_.end(), [&](const auto& row) {
      return row.slot == edge[i];
    }), frozen_.end());
    geometry.Remove(removed);
    if (report) {
      ++counters.collapses_surface;
      if (!trial.outward_caps.empty()) ++counters.collapses_outward;
      counters.c_reverse_max = std::max(counters.c_reverse_max, trial.reverse_max);
      if (sink)
        for (auto face : trial.children) {
          std::rotate(face.v.begin(), std::find(face.v.begin(), face.v.end(), kept), face.v.end());
          sink(face);
        }
    }
    return Reason::None;
  }
  return (trials[0].failure_order > trials[1].failure_order ? trials[0] : trials[1]).refusal;
}

void DumpBL14DD0D1CollapseStats(int rank, int pass_idx) {
  static constexpr const char* kRegNames[6] = {"LE", "TE", "Tip", "InnerShock", "OuterShock", "Rest"};
  static constexpr std::array<const char*, static_cast<size_t>(Reason::Contact) + 1> kNames{
      "None", "Protected", "Border", "Ineligible", "BorderKeeper", "FeatureChord", "Link", "Near", "Outward",
      "Reverse", "Topology", "Size", "Shape", "Validity", "Distance", "Entity", "Bound", "ContactRemote", "Contact"};
  std::ostringstream oss;
  oss << "BL14D_D0_NONWING pass=" << pass_idx << " rank=" << rank << " non_wing_tried=" << g_bl14d.non_wing_tried << '\n';
  for (size_t r = 0; r < BL14DD0D1Tracker::kReg; ++r) {
    if (g_bl14d.tried[r] == 0) continue;
    oss << "BL14D_D0_COL pass=" << pass_idx << " rank=" << rank << " reg=" << kRegNames[r]
        << " tried=" << g_bl14d.tried[r] << " uniq=" << g_bl14d.uniq_tried[r].size()
        << " acc=" << g_bl14d.accepted[r]
        << " bl5b_val=" << g_bl14d.bl5b_val[r] << " bl5b_ang=" << g_bl14d.bl5b_ang[r]
        << " rev_n=" << g_bl14d.rev_dist_n[r] << " rev_sum=" << g_bl14d.rev_dist_sum[r];
    for (size_t k = 1; k < kNames.size(); ++k) {
      if (g_bl14d.dir_ref[r][k] > 0) oss << ' ' << kNames[k] << '=' << g_bl14d.dir_ref[r][k];
    }
    oss << '\n';
    if (g_bl14d.cf_eucl_ang[r] > 0) {
      oss << "BL14D_D1_CF pass=" << pass_idx << " rank=" << rank << " reg=" << kRegNames[r]
          << " eucl_dir=" << g_bl14d.cf_eucl_ang[r] << " mang_dir=" << g_bl14d.cf_pass_mang[r]
          << " rev_dir=" << g_bl14d.cf_pass_rev[r] << " all_dir=" << g_bl14d.cf_pass_all[r]
          << " eucl_u=" << g_bl14d.uniq_cf_eucl[r].size() << " mang_u=" << g_bl14d.uniq_cf_mang[r].size()
          << " rev_u=" << g_bl14d.uniq_cf_rev[r].size() << " all_u=" << g_bl14d.uniq_cf_all[r].size();
      for (size_t k = 1; k < kNames.size(); ++k) {
        if (g_bl14d.cf_next_ref[r][k] > 0) oss << " next_" << kNames[k] << '=' << g_bl14d.cf_next_ref[r][k];
      }
      oss << '\n';
    }
  }
  std::cout << oss.str();
  g_bl14d.Reset();
}
}  // namespace SU2NativeLocal3D
