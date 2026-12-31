/*!
 * \file CNativeCADPatch3D_tests.cpp
 * \brief CAD-5H (H2) targeted unit tests for bounded local CAD UV patch reconstruction (Mesh::CADPatchWork).
 *        Tests convex/concave curved canyons, >128-triangle single-apex patches (moving frontier under
 *        MaximumReplacementCells=128), inverted & ambiguous CAD normal signs, periodic UV unwrapping,
 *        trimmed-domain hole rejection, transaction rollback on invalid trial, and serial repeatability.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "catch.hpp"
#include "native_local_fixture_access.hpp"
#include "../../../Common/include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../Common/include/adaptation/CNativeCavity3D.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

using namespace SU2NativeLocal3D;
using SU2Native3D::Cell;
using SU2Native3D::Id;
using SU2Native3D::Node;
using SU2Native3D::OwnedCell;
using SU2Native3D::Point;
using SU2Native3D::SurfaceFace;
using SU2Native3D::Tensor;
using SU2Native3D::BoundaryPoint;

namespace {

constexpr double kPi = 3.14159265358979323846;

/*! Analytical cylindrical CAD surface geometry (R, z) for deterministic H2 tests.
 *  Parametrization: (u, v) = (theta in [0, 2*pi), z), P(u,v) = (R cos u, R sin u, v).
 *  Supports periodic u-unwrapping, configurable normal sign (+1/-1/0), optional circular trim hole,
 *  and forced Trial failure for rollback verification. */
class AnalyticalCylinderCADGeometry final : public SurfaceGeometry {
 public:
  double radius = 10.0;
  bool spherical_cap = false;
  double tol = 0.05;
  double normal_sign = 1.0;        // +1 outward radial, -1 inward radial, 0 ambiguous
  bool flip_cad_normal = false;    // simulates reversed OCCT TopoDS_Face parameterization
  bool periodic_u = true;
  bool has_trim_hole = false;
  double hole_u = 0.0, hole_v = 0.0, hole_r = 0.0;
  bool force_reject_entity = false;
  bool force_proj_fail = false;
  bool half_chart = false, paired = false, reverse_neighbor = false;
  std::set<SurfaceEdge> feature_edges;
  bool disable_single_splits = true;  // isolates CADPatchWork from ordinary SplitSurface
  SurfaceRefusal forced_place_refusal = SurfaceRefusal::Walk;
  mutable size_t proj_calls = 0;
  mutable size_t uv_reuse_hits = 0;

  std::map<Id, BoundaryPoint> points;
  std::vector<Id> trial_journal;
  bool in_trial = false;
  size_t skin_edits = 0;

  double Tolerance() const override { return tol; }
  double Tolerance(Id) const override { return tol; }
  bool Feature(const SurfaceEdge& e) const override { return feature_edges.count(e) > 0; }
  SurfaceSamples Samples(const SurfaceFace& face) override {
    SurfaceSamples s;
    s.distances = {0, 0, 0, 0};
    if (CADFaceForFacet(face.facet) < 0) return s;
    auto it0 = points.find(face.v[0]);
    auto it1 = points.find(face.v[1]);
    auto it2 = points.find(face.v[2]);
    if (it0 == points.end() || it1 == points.end() || it2 == points.end()) return s;
    const Point& p0 = it0->second.node.p;
    const Point& p1 = it1->second.node.p;
    const Point& p2 = it2->second.node.p;
    const Point pts[4] = {
        {(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0},
        {0.5 * (p0.x + p1.x), 0.5 * (p0.y + p1.y), 0.5 * (p0.z + p1.z)},
        {0.5 * (p1.x + p2.x), 0.5 * (p1.y + p2.y), 0.5 * (p1.z + p2.z)},
        {0.5 * (p2.x + p0.x), 0.5 * (p2.y + p0.y), 0.5 * (p2.z + p0.z)},
    };
    for (int i = 0; i < 4; ++i) {
      const double r = spherical_cap ? std::hypot(pts[i].x, pts[i].y, pts[i].z) : std::hypot(pts[i].x, pts[i].y);
      s.distances[i] = std::abs(r - radius);
    }
    return s;
  }
  std::optional<double> Chord(const std::array<Node, 2>&) override { return std::nullopt; }
  SurfacePlacement Place(const std::array<Node, 2>&, const std::array<SurfaceFace, 2>&, Id) override {
    SurfacePlacement p;
    p.refusal = disable_single_splits ? forced_place_refusal : SurfaceRefusal::None;
    return p;
  }
  bool OnEntity(const SurfaceFace&, const BoundaryPoint&) override { return !force_reject_entity; }
  void Accept(SurfacePlacement&& pl) override {
    points[pl.point.node.id] = pl.point;
    if (in_trial) trial_journal.push_back(pl.point.node.id);
  }
  unsigned Dimension(Id) const override { return 2; }
  void Remove(Id id) override { points.erase(id); }
  bool OnEntityFace(const SurfaceFace&) const override { return !force_reject_entity; }
  bool WithinTolerance(const SurfaceFace&) override { return true; }
  const BoundaryPoint* Find(Id id) const override {
    auto it = points.find(id);
    return it == points.end() ? nullptr : &it->second;
  }
  void ReserveTrial(size_t n) override { trial_journal.reserve(n); }
  void BeginTrial() override {
    trial_journal.clear();
    in_trial = true;
  }
  void EndTrial(bool keep) override {
    if (!keep) {
      for (Id id : trial_journal) points.erase(id);
    }
    trial_journal.clear();
    in_trial = false;
  }
  void MarkSkinChanged() override { ++skin_edits; }

  // CAD-5 accessors
  bool HasCAD() const override { return true; }
  int CADFaceForFacet(Id facet) const override { return (facet == 100) ? 0 : -1; }
  std::vector<int> CADPatchFaces(Id facet) const override {
    return paired && facet == 100 ? std::vector<int>{1} : std::vector<int>{};
  }
  double CADFaceNormalSign(int face) const override {
    return reverse_neighbor && face == 1 ? -normal_sign : normal_sign;
  }
  bool InTrim(double u, double v) const {
    if (!has_trim_hole) return true;
    double du = u - hole_u;
    while (du > kPi) du -= 2.0 * kPi;
    while (du < -kPi) du += 2.0 * kPi;
    const double dv = v - hole_v;
    return std::hypot(radius * du, dv) > hole_r;
  }
  bool CADProjectOnFace(Point q, int face, Point& out_p, double& out_u, double& out_v, double& out_dist,
                        Point* out_normal, bool& out_in_trim) const override {
    ++proj_calls;
    if (force_proj_fail) return false;
    if (spherical_cap) {
      const auto length = std::hypot(q.x, q.y, q.z);
      if (!(length > 0)) return false;
      const Point normal{q.x / length, q.y / length, q.z / length};
      if (out_normal) *out_normal = normal;
      out_p = {radius * normal.x, radius * normal.y, radius * normal.z};
      out_u = out_p.y;
      out_v = out_p.z;
      out_in_trim = q.x > 0;
      out_dist = std::abs(radius - length);
      return true;
    }
    double theta = std::atan2(q.y, q.x);
    if (theta < 0.0) theta += 2.0 * kPi;
    out_u = theta;
    out_v = q.z;
    out_p = {radius * std::cos(theta), radius * std::sin(theta), q.z};
    out_dist = std::hypot(q.x - out_p.x, q.y - out_p.y, q.z - out_p.z);
    if (out_normal) {
      const double s = flip_cad_normal ? -1.0 : 1.0;
      out_normal->x = s * std::cos(theta);
      out_normal->y = s * std::sin(theta);
      out_normal->z = 0.0;
    }
    out_in_trim = InTrim(out_u, out_v) && (!half_chart || (face == 0 ? q.y <= 0 : q.y >= 0));
    return true;
  }
  bool CADVertexUV(Id id, int cad_face, double& out_u, double& out_v) const override {
    auto it = points.find(id);
    if (it == points.end()) return false;
    const auto& b = it->second.binding;
    if (SU2NativeGeometry::IsCADBinding(b) && b.dimension == 2 && int(b.feature) == cad_face &&
        std::isfinite(b.u) && std::isfinite(b.v)) {
      out_u = b.u;
      out_v = b.v;
      ++uv_reuse_hits;
      return true;
    }
    return false;
  }
  bool CADEvaluateFace(int, double u, double v, Point& out_p, Point* out_normal, bool& out_in_trim) const override {
    out_p = {radius * std::cos(u), radius * std::sin(u), v};
    if (out_normal) {
      const double s = flip_cad_normal ? -1.0 : 1.0;
      out_normal->x = s * std::cos(u);
      out_normal->y = s * std::sin(u);
      out_normal->z = 0.0;
    }
    out_in_trim = InTrim(u, v);
    return true;
  }
  bool CADFacePeriodicity(int, bool& u_per, double& u_period, bool& v_per, double& v_period) const override {
    u_per = periodic_u;
    u_period = periodic_u ? (2.0 * kPi) : 0.0;
    v_per = false;
    v_period = 0.0;
    return true;
  }
};

// Build a structured single-apex cylindrical patch (nu x nv grid -> 2*nu*nv triangles, all sharing 1 apex).
// `convex_fluid = true` puts apex outside (R_apex = 2*R); `false` puts apex inside (R_apex = 0.2*R).
Owned BuildCylinderSingleApexMesh(int nu, int nv, double u0, double u1, double z0, double z1,
                                  double R, bool convex_fluid, AnalyticalCylinderCADGeometry& geom) {
  Owned owned;
  const double u_mid = 0.5 * (u0 + u1);
  const double z_mid = 0.5 * (z0 + z1);
  const double R_apex = convex_fluid ? (2.0 * R) : (0.2 * R);
  const double R_back = convex_fluid ? (3.5 * R) : (0.05 * R);
  const Id apex_id = 1;
  const Id back_id = 2;
  const Point p_apex{R_apex * std::cos(u_mid), R_apex * std::sin(u_mid), z_mid};
  const Point p_back{R_back * std::cos(u_mid), R_back * std::sin(u_mid), z_mid};

  auto vid = [&](int i, int j) -> Id { return 3 + Id(j) * Id(nu + 1) + Id(i); };
  std::map<Id, Point> pts;
  pts[apex_id] = p_apex;
  pts[back_id] = p_back;
  {
    BoundaryPoint bp;
    bp.node = {back_id, p_back};
    geom.points[back_id] = bp;
  }
  for (int j = 0; j <= nv; ++j) {
    const double z = z0 + (z1 - z0) * double(j) / double(nv);
    for (int i = 0; i <= nu; ++i) {
      const double u = u0 + (u1 - u0) * double(i) / double(nu);
      const Id id = vid(i, j);
      const Point p{R * std::cos(u), R * std::sin(u), z};
      pts[id] = p;
      double uw = u;
      while (uw < 0.0) uw += 2.0 * kPi;
      while (uw >= 2.0 * kPi) uw -= 2.0 * kPi;
      BoundaryPoint bp;
      bp.node = {id, p};
      bp.binding = {0, SU2NativeGeometry::kCADBindingVersion, 2, uw, z};
      geom.points[id] = bp;
    }
  }

  // Identity metric tensor (so metric lengths are Euclidean)
  Tensor eye{1, 0, 0, 1, 0, 1};
  Id cid = 1;
  auto add_tri = [&](Id a, Id b, Id c) {
    Point pa = pts[a], pb = pts[b], pc = pts[c];
    // Orient (a, c, b, apex) so Orientation(a, c, b, apex) > 0 and OrientedFace(..., 3) == (a, b, c)
    if (SU2Native3D::Orientation(pa, pc, pb, p_apex) < 0) {
      std::swap(b, c);
      std::swap(pb, pc);
    }
    REQUIRE(SU2Native3D::Orientation(pa, pc, pb, p_apex) > 0);
    OwnedCell row;
    row.cell.id = cid++;
    row.cell.v = {Node{a, pa}, Node{c, pc}, Node{b, pb}, Node{apex_id, p_apex}};
    row.sensor = {eye, eye, eye, eye};
    row.sensor_present = true;
    row.physical[3] = {true, 100};
    owned.emplace(row.cell.id, row);
  };

  for (int j = 0; j < nv; ++j) {
    for (int i = 0; i < nu; ++i) {
      Id v00 = vid(i, j), v10 = vid(i + 1, j), v01 = vid(i, j + 1), v11 = vid(i + 1, j + 1);
      add_tri(v00, v10, v11);
      add_tri(v00, v11, v01);
    }
  }
  // Close the outer perimeter around `apex_id` using `back_id` so `apex_id` is strictly interior (!surface && !border)
  // and the closed tetrahedral ball has zero unpaired faces!
  std::vector<std::pair<Id, Id>> perim;
  for (int i = 0; i < nu; ++i) perim.push_back({vid(i, 0), vid(i + 1, 0)});
  for (int j = 0; j < nv; ++j) perim.push_back({vid(nu, j), vid(nu, j + 1)});
  for (int i = nu; i > 0; --i) perim.push_back({vid(i, nv), vid(i - 1, nv)});
  for (int j = nv; j > 0; --j) perim.push_back({vid(0, j), vid(0, j - 1)});
  for (auto [ea, eb] : perim) {
    Point pa = pts[ea], pb = pts[eb];
    Id v0 = ea, v1 = eb;
    Point p0 = pa, p1 = pb;
    if (SU2Native3D::Orientation(p0, p1, p_apex, p_back) < 0) {
      std::swap(v0, v1);
      std::swap(p0, p1);
    }
    REQUIRE(SU2Native3D::Orientation(p0, p1, p_apex, p_back) > 0);
    OwnedCell row;
    row.cell.id = cid++;
    row.cell.v = {Node{v0, p0}, Node{v1, p1}, Node{apex_id, p_apex}, Node{back_id, p_back}};
    row.sensor = {eye, eye, eye, eye};
    row.sensor_present = true;
    // Outer non-CAD cap face is opposite `apex_id` (index 2)
    row.physical[2] = {true, 999};
    owned.emplace(row.cell.id, row);
  }
  return owned;
}

// Max midpoint chord error over strictly INTERIOR edges of the CAD cylinder (excluding frozen outer perimeter edges
// that touch the non-CAD back-cap facet 999).
double MaxSurfaceMidErr(const Mesh& mesh, const AnalyticalCylinderCADGeometry& geom) {
  std::map<std::pair<Id, Id>, int> cad_edge_cnt;
  for (size_t c = 0; c < mesh.Cells().size(); ++c) {
    const auto& row = mesh.Cells()[c];
    if (!row.live) continue;
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical) continue;
      if (mesh.Bindings(c)[k].facet != 100) continue;
      auto f = OrientedFace(row.vertices, k);
      for (unsigned e = 0; e < 3; ++e) {
        Id a = mesh.Points()[f[e]].node.id, b = mesh.Points()[f[(e + 1) % 3]].node.id;
        if (a > b) std::swap(a, b);
        cad_edge_cnt[{a, b}]++;
      }
    }
  }
  double mx = 0.0;
  for (size_t c = 0; c < mesh.Cells().size(); ++c) {
    const auto& row = mesh.Cells()[c];
    if (!row.live) continue;
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical) continue;
      if (mesh.Bindings(c)[k].facet != 100) continue;
      auto f = OrientedFace(row.vertices, k);
      for (unsigned e = 0; e < 3; ++e) {
        Id ia = mesh.Points()[f[e]].node.id, ib = mesh.Points()[f[(e + 1) % 3]].node.id;
        if (ia > ib) std::swap(ia, ib);
        if (cad_edge_cnt[{ia, ib}] != 2) continue;  // skip frozen outer perimeter
        Point a = mesh.Points()[f[e]].node.p, b = mesh.Points()[f[(e + 1) % 3]].node.p;
        Point m{0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)};
        Point pr{};
        double pu, pv, pd;
        bool tr;
        geom.CADProjectOnFace(m, 0, pr, pu, pv, pd, nullptr, tr);
        mx = std::max(mx, pd);
      }
    }
  }
  return mx;
}

size_t LiveCellCount(const Mesh& mesh) {
  size_t n = 0;
  for (const auto& c : mesh.Cells()) if (c.live) ++n;
  return n;
}

}  // namespace

TEST_CASE("CAD-5H H2.1: Convex and concave curved cylinder patches refine cleanly via CADPatchWork", "[CAD-5]") {
  for (bool convex : {true, false}) {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = convex ? -1.0 : 1.0;  // matches OrientedFace outward normal vs radial CAD normal
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, convex, geom);

    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    opts.min_euclidean_tet_ratio = 1e-4;

    Mesh mesh(owned, false, opts);
    const double err_before = MaxSurfaceMidErr(mesh, geom);
    REQUIRE(err_before > geom.tol);

    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();

    const double err_after = MaxSurfaceMidErr(mesh, geom);
    REQUIRE(err_after < err_before);
    REQUIRE(LiveCellCount(mesh) > owned.size());
  }
}

TEST_CASE("CAD-5H H2.2: >128-triangle single-apex patch uses moving-frontier bounded subpatches (<=128)", "[CAD-5]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 0.05;
  geom.normal_sign = -1.0;
  // 4 x 20 = 160 CAD surface triangles (> MaximumReplacementCells = 128) all sharing 1 apex!
  Owned owned = BuildCylinderSingleApexMesh(4, 20, -0.6, 0.6, -10.0, 10.0, geom.radius, true, geom);
  REQUIRE(owned.size() > 160);
  REQUIRE(owned.size() > SU2Native3D::MaximumReplacementCells);

  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  opts.min_euclidean_tet_ratio = 1e-4;

  Mesh mesh(owned, false, opts);
  const double err_before = MaxSurfaceMidErr(mesh, geom);
  REQUIRE(err_before > geom.tol);

  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.RunPass(ids, 20000, stats, opts, &geom);
  mesh.Check();

  const double err_after = MaxSurfaceMidErr(mesh, geom);
  REQUIRE(err_after < err_before);
  REQUIRE(LiveCellCount(mesh) > owned.size());
}

TEST_CASE("CAD-5H H2.3: Inverted CAD parameterization succeeds; ambiguous sign refuses cleanly", "[CAD-5]") {
  // Reversed CAD normal (flip_cad_normal = true -> normal_sign = +1.0 for convex)
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.flip_cad_normal = true;
    geom.normal_sign = 1.0;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    opts.min_euclidean_tet_ratio = 1e-4;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(LiveCellCount(mesh) > owned.size());
  }
  // Ambiguous normal_sign == 0.0 -> must refuse without modifying mesh
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = 0.0;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(LiveCellCount(mesh) == owned.size());
  }
}

TEST_CASE("CAD-5H H2.4: Periodic UV seam unwrapping across theta = 0 / 2*pi", "[CAD-5]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 0.05;
  geom.normal_sign = -1.0;
  geom.periodic_u = true;
  // Straddles theta = 0 (u from -0.55 -> 2*pi-0.55 to +0.55) with odd nu=3 so cells cross the periodic seam!
  Owned owned = BuildCylinderSingleApexMesh(3, 3, -0.55, 0.55, -2.5, 2.5, geom.radius, true, geom);
  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  opts.min_euclidean_tet_ratio = 1e-4;
  Mesh mesh(owned, false, opts);
  const double err_before = MaxSurfaceMidErr(mesh, geom);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.RunPass(ids, 10000, stats, opts, &geom);
  mesh.Check();
  REQUIRE(MaxSurfaceMidErr(mesh, geom) < err_before);
}

TEST_CASE("CAD-5H H2.5 & H2.6: Trimmed hole rejection and full rollback on invalid trial", "[CAD-5]") {
  // H2.5: Trim hole covering patch center prevents splitting into the hole
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    geom.has_trim_hole = true;
    geom.hole_u = 0.0;
    geom.hole_v = 0.0;
    geom.hole_r = 1.5;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.4, 0.4, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    // Verify NO vertex was placed inside the trim hole!
    for (const auto& pt : mesh.Points()) {
      if (pt.removed || !pt.surface) continue;
      Point pr{}; double pu, pv, pd; bool tr;
      geom.CADProjectOnFace(pt.node.p, 0, pr, pu, pv, pd, nullptr, tr);
      if (pt.node.id >= 10000) REQUIRE(tr);
    }
  }
  // H2.6: Rollback on invalid Trial (OnEntityFace returns false) leaves mesh 100% unchanged!
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    geom.force_reject_entity = true;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    const size_t n_pts_before = geom.points.size();
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(LiveCellCount(mesh) == owned.size());
    REQUIRE(geom.points.size() == n_pts_before);
  }
}

TEST_CASE("CAD-5H H2.7: Serial repeatability of CADPatchWork", "[CAD-5]") {
  auto run_once = []() {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    Owned owned = BuildCylinderSingleApexMesh(3, 3, -0.5, 0.5, -3.0, 3.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    opts.min_euclidean_tet_ratio = 1e-4;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    std::vector<std::array<double, 3>> coords;
    for (const auto& pt : mesh.Points())
      if (!pt.removed) coords.push_back({pt.node.p.x, pt.node.p.y, pt.node.p.z});
    std::sort(coords.begin(), coords.end());
    return std::make_pair(LiveCellCount(mesh), coords);
  };
  auto r1 = run_once();
  auto r2 = run_once();
  REQUIRE(r1.first == r2.first);
  REQUIRE(r1.second == r2.second);
}

TEST_CASE("Pre-BL surface distance remains binding when angular sizing admits the chord", "[CAD-9]") {
  AnalyticalCylinderCADGeometry geom;
  geom.tol = 0.01;
  geom.normal_sign = -1.0;
  // The circumferential edges have sagitta 0.0125 but a 10 degree angular allowance of 0.0218.
  Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.1, 0.1, -1.0, 1.0, geom.radius, true, geom);
  CoreOptions opts;
  opts.surface_splits = true;
  opts.surface_geom_angle_deg = 10.0;
  opts.cad_wall = CADWallStage::Adapt;
  Mesh mesh(owned, true, opts);
  IdSequence ids(0, 1, 10000);
  const auto stats = mesh.RunPass(ids, 10000, true, opts, &geom);
  mesh.Check();
  REQUIRE(stats.surface.left_distance >= 8);
}

TEST_CASE("CAD-6G.1: Already-conforming CAD region performs zero edits and zero CADPatch projections", "[CAD-6]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 5.0;  // huge tolerance -> mesh already strictly within tolerance
  geom.normal_sign = -1.0;
  Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);

  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  Mesh mesh(owned, /*allow_border=*/true, opts);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  geom.proj_calls = 0;
  mesh.RunPass(ids, 10000, stats, opts, &geom);
  mesh.Check();
  REQUIRE(LiveCellCount(mesh) == owned.size());
  REQUIRE(geom.proj_calls == 0);
}

TEST_CASE("CAD-6G.2: Persistent CADVertexUV reuse and clean refusal on OCCT projection failure", "[CAD-6]") {
  // Part A: Persistent UV bindings are reused directly without inverse projection for initial vertices
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    opts.min_euclidean_tet_ratio = 1e-4;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    geom.uv_reuse_hits = 0;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(geom.uv_reuse_hits >= 9);
    REQUIRE(LiveCellCount(mesh) > owned.size());
  }
  // Part B: Projection failure returns clean refusal with zero mesh corruption
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    geom.force_proj_fail = true;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(LiveCellCount(mesh) == owned.size());
  }
}

TEST_CASE("CAD-6G.3: Deterministic refusal on large unfixable patch terminates cleanly with rollback", "[CAD-6]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 0.05;
  geom.normal_sign = -1.0;
  geom.force_reject_entity = true;  // deterministic Geometry refusal -> memoized!
  Owned owned = BuildCylinderSingleApexMesh(4, 20, -0.6, 0.6, -10.0, 10.0, geom.radius, true, geom);
  const size_t n_pts_before = geom.points.size();
  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  Mesh mesh(owned, /*allow_border=*/true, opts);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.RunPass(ids, 20000, stats, opts, &geom);
  mesh.Check();
  REQUIRE(LiveCellCount(mesh) == owned.size());
  REQUIRE(geom.points.size() == n_pts_before);
}

TEST_CASE("CAD-6G.4: Excluded Near/Outward refusals do not trigger CADPatchWork", "[CAD-6]") {
  for (SurfaceRefusal excl : {SurfaceRefusal::Near, SurfaceRefusal::Outward}) {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0;
    geom.tol = 0.05;
    geom.normal_sign = -1.0;
    geom.forced_place_refusal = excl;
    Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
    CoreOptions opts;
    opts.surface_splits = true;
    opts.outward_collapses = false;
    Mesh mesh(owned, false, opts);
    IdSequence ids(0, 1, 10000);
    PassStats stats;
    geom.proj_calls = 0;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    REQUIRE(LiveCellCount(mesh) == owned.size());
    REQUIRE(geom.proj_calls == 0);
  }
}

TEST_CASE("CAD-6G.5: Border/MPI-partitioned apex is safely excluded without corrupting mesh", "[CAD-6]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 0.05;
  geom.normal_sign = -1.0;
  Owned owned = BuildCylinderSingleApexMesh(2, 2, -0.5, 0.5, -2.0, 2.0, geom.radius, true, geom);
  // Mark one back-cap cell as remote (MPI partition boundary touching apex_id=1) by removing one back-cap cell!
  for (auto it = owned.begin(); it != owned.end(); ++it) {
    if (it->second.physical[2].present && it->second.physical[2].facet == 999) {
      owned.erase(it);
      break;
    }
  }
  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  Mesh mesh(owned, /*allow_border=*/true, opts);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  geom.proj_calls = 0;
  mesh.RunPass(ids, 10000, stats, opts, &geom);
  mesh.Check();
  // Apex is now on an MPI border -> safely excluded, zero corruption!
  REQUIRE(LiveCellCount(mesh) == owned.size());
  REQUIRE(geom.proj_calls == 0);
}

namespace {

// Builds a closed 3-tet multi-apex curved cylindrical wedge around bad diagonal (u=1, v=2) on cylinder R=10:
//   Surface quad on cylinder (R=10):
//     u=1: (theta=-0.5, z=-1.0), v=2: (theta=+0.5, z=+1.0)  [long diagonal with large chord error ~1.22!]
//     w0=3: (theta=0.0, z=+1.0), w1=4: (theta=0.0, z=-1.0)  [short axial diagonal with ZERO chord error!]
//   Two distinct interior apexes:
//     A1=5: (R=5.0, theta=-0.1, z=+0.5), A2=6: (R=5.0, theta=+0.1, z=-0.5)
//   3 tets sharing edge (1, 2):
//     T1 = (1, 3, 2, 5) [phys face (1, 2, 3) -> apex 5]
//     T2 = (2, 4, 1, 6) [phys face (2, 1, 4) -> apex 6]
//     T3 = (1, 2, 5, 6) [interior bridge tet between apexes 5 and 6]
//   Back-cap physical facets (facet=999, fid=-1) close the non-CAD boundary so the mesh is manifold (allow_border=false)
//   unless `open_border` is true (to simulate an MPI partition boundary on the star).
Owned BuildMultiApexStar3(AnalyticalCylinderCADGeometry& geom, bool open_border = false,
                          bool add_existing_diag = false, bool wrap = true) {
  const double R = geom.radius;
  auto cyl = [&](double th, double z) -> Point { return {R * std::cos(th), R * std::sin(th), z}; };
  std::map<Id, Point> pts = {
      {1, cyl(-0.5, -1.0)},
      {2, cyl(+0.5, +1.0)},
      {3, cyl(0.0, +1.0)},
      {4, cyl(0.0, -1.0)},
      {5, {7.2, -0.4, +0.5}},
      {6, {7.2, +0.4, -0.5}},
  };
  if (geom.spherical_cap) {
    auto cap = [R](double y, double z) -> Point { return {std::sqrt(R * R - y * y - z * z), y, z}; };
    pts[1] = cap(-2, 0);
    pts[2] = cap(2, 0);
    pts[3] = cap(0, 2.6);
    pts[4] = cap(0, -0.7);
  }
  for (Id id : {Id(1), Id(2), Id(3), Id(4)}) {
    const double th = std::atan2(pts[id].y, pts[id].x);
    geom.points[id] = BoundaryPoint{{id, pts[id]}, {Id(7), SU2NativeGeometry::kCADBindingVersion, 2, th, pts[id].z}};
  }
  geom.forced_place_refusal = SurfaceRefusal::Walk;  // force ordinary SplitSurface to refuse so B4.1 handles it!

  auto make_tet = [&](Id cid, Id a, Id b, Id c, Id d) {
    OwnedCell row;
    row.cell.id = cid;
    if (SU2Native3D::Orientation(pts[a], pts[b], pts[c], pts[d]) < 0) std::swap(b, c);
    row.cell.v = {{{a, pts[a]}, {b, pts[b]}, {c, pts[c]}, {d, pts[d]}}};
    row.sensor_present = true;
    for (int k = 0; k < 4; ++k) row.sensor[k] = {1.0, 0.0, 0.0, 1.0, 0.0, 1.0};
    return row;
  };

  Owned owned;
  if (add_existing_diag && !wrap) {
    // The opposite chord is inside the fluid. Its middle tet shares no face with the old diagonal's star.
    pts[5] = {11, -3, 0};
    pts[6] = {11, 3, 0};
    owned.emplace(1, make_tet(1, 1, 2, 3, 4));
    owned.emplace(2, make_tet(2, 1, 3, 4, 5));
    owned.emplace(3, make_tet(3, 5, 3, 4, 6));
    owned.emplace(4, make_tet(4, 6, 3, 4, 2));
  } else {
    owned.emplace(1, make_tet(1, 1, 3, 2, 5));
    owned.emplace(2, make_tet(2, 2, 4, 1, 6));
    owned.emplace(3, make_tet(3, 1, 2, 5, 6));
  }

  // Wrap every non-CAD exposed face of the 3-tet star with a back vertex 8=(0,0,0) so apexes 5 and 6
  // are genuine interior volume vertices (not on physical back-cap facets), matching real 3D meshes!
  auto fkey = [](Id a, Id b, Id c) {
    std::array<Id, 3> k{a, b, c};
    std::sort(k.begin(), k.end());
    return k;
  };
  const auto cad_f0 = fkey(1, 2, 3);
  const auto cad_f1 = fkey(1, 2, 4);
  if (!wrap) {
    for (Id id : {Id(5), Id(6)})
      geom.points.emplace(id, BoundaryPoint{{id, pts[id]}, {Id(999), SU2NativeGeometry::kCADBindingVersion, 2, 0, 0}});
  } else if (!open_border) {
    pts[8] = {1.0, 0.0, 0.0};
    std::map<std::array<Id, 3>, int> sfcnt;
    std::map<std::array<Id, 3>, std::pair<std::array<Id, 3>, Id>> sfv;
    for (const auto& [cid, row] : owned) {
      for (unsigned f = 0; f < 4; ++f) {
        auto of = OrientedFace({0, 1, 2, 3}, f);
        std::array<Id, 3> fv{row.cell.v[of[0]].id, row.cell.v[of[1]].id, row.cell.v[of[2]].id};
        auto fk = fkey(fv[0], fv[1], fv[2]);
        sfcnt[fk]++;
        sfv[fk] = {fv, row.cell.v[f].id};
      }
    }
    Id next_c = 10;
    for (const auto& [fk, cnt] : sfcnt) {
      if (cnt != 1 || fk == cad_f0 || fk == cad_f1) continue;
      auto [fv, opp] = sfv[fk];
      // Only attach back tet if 8 is strictly on the opposite side of fv from opp!
      if (SU2Native3D::Orientation(pts[fv[0]], pts[fv[1]], pts[fv[2]], pts[opp]) *
              SU2Native3D::Orientation(pts[fv[0]], pts[fv[1]], pts[fv[2]], pts[8]) < 0) {
        owned.emplace(next_c, make_tet(next_c, fv[0], fv[1], fv[2], 8));
        ++next_c;
      }
    }
  }
  if (add_existing_diag && wrap) {
    // Face-adjacent tet outside the star of (1,2) sharing (1,3,8) & (1,4,8) that already contains edge (3, 4)!
    owned.emplace(90, make_tet(90, 1, 3, 4, 8));
  }

  // Mark exposed outer faces as physical (facet=100 on the two CAD triangles; facet=999 on outer box caps)
  // unless open_border is true (leave exposed faces as Border!).
  std::map<std::array<Id, 3>, int> fcnt;
  for (const auto& [cid, row] : owned) {
    for (unsigned f = 0; f < 4; ++f) {
      auto of = OrientedFace({0, 1, 2, 3}, f);
      fcnt[fkey(row.cell.v[of[0]].id, row.cell.v[of[1]].id, row.cell.v[of[2]].id)]++;
    }
  }
  for (auto& [cid, row] : owned) {
    for (unsigned f = 0; f < 4; ++f) {
      auto of = OrientedFace({0, 1, 2, 3}, f);
      auto fk = fkey(row.cell.v[of[0]].id, row.cell.v[of[1]].id, row.cell.v[of[2]].id);
      if (fcnt[fk] != 1) continue;
      if (fk == cad_f0 || fk == cad_f1) {
        row.physical[f] = {true, 100};
      } else if (!open_border) {
        row.physical[f] = {true, 999};
      }
    }
  }
  return owned;
}

bool HasEdge(const Mesh& mesh, Id u, Id v) {
  for (const auto& c : mesh.Cells()) {
    if (!c.live) continue;
    bool hu = false, hv = false;
    for (unsigned k = 0; k < 4; ++k) {
      const Id id = mesh.Points()[c.vertices[k]].node.id;
      if (id == u) hu = true;
      if (id == v) hv = true;
    }
    if (hu && hv) return true;
  }
  return false;
}

}  // namespace

TEST_CASE("CAD-7D.1: B4.1 multi-apex 3-tet star reconnection eliminates bad diagonal with 0 new vertices", "[CAD-7D]") {
  AnalyticalCylinderCADGeometry geom;
  geom.radius = 10.0;
  geom.tol = 0.05;
  geom.normal_sign = +1.0;
  Owned owned = BuildMultiApexStar3(geom, /*open_border=*/false);
  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  opts.min_euclidean_tet_ratio = 1e-4;

  Mesh mesh(owned, /*allow_border=*/false, opts);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  const size_t n_pts_before = mesh.Points().size();
  mesh.RunPass(ids, 10000, stats, opts, &geom);
  mesh.Check();

  CHECK_FALSE(HasEdge(mesh, 1, 2));  // bad curved diagonal eliminated by B4.1!
  CHECK(HasEdge(mesh, 3, 4));        // short zero-error axial diagonal created!
  CHECK(mesh.Points().size() == n_pts_before);  // zero new vertices!

  // Serial repeatability: second identical run produces identical live cell count & diagonal.
  AnalyticalCylinderCADGeometry geom2;
  geom2.radius = 10.0;
  geom2.tol = 0.05;
  geom2.normal_sign = +1.0;
  Owned owned2 = BuildMultiApexStar3(geom2, /*open_border=*/false);
  Mesh mesh2(owned2, /*allow_border=*/false, opts);
  IdSequence ids2(0, 1, 10000);
  PassStats stats2;
  mesh2.RunPass(ids2, 10000, stats2, opts, &geom2);
  mesh2.Check();
  CHECK_FALSE(HasEdge(mesh2, 1, 2));
  CHECK(HasEdge(mesh2, 3, 4));
  REQUIRE(LiveCellCount(mesh2) == LiveCellCount(mesh));
}

TEST_CASE("CAD-7D.2: B4.1 respects MPI border, existing diagonal, conforming region, and Trial rollback", "[CAD-7D]") {
  CoreOptions opts;
  opts.surface_splits = true;
  opts.outward_collapses = false;
  opts.min_euclidean_tet_ratio = 1e-4;

  // (a) MPI border star -> safely excluded, 0 edits
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0; geom.tol = 0.05; geom.normal_sign = +1.0;
    Owned owned = BuildMultiApexStar3(geom, /*open_border=*/true);
    Mesh mesh(owned, /*allow_border=*/true, opts);
    IdSequence ids(0, 1, 10000); PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    CHECK(HasEdge(mesh, 1, 2));
  }

  // (b) Protected CAD feature edge (1, 2) -> cleanly excluded, 0 edits
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0; geom.tol = 0.05; geom.normal_sign = +1.0;
    geom.feature_edges.insert(SurfaceEdge{1, 2});
    Owned owned = BuildMultiApexStar3(geom, /*open_border=*/false);
    Mesh mesh(owned, /*allow_border=*/false, opts);
    IdSequence ids(0, 1, 10000); PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    CHECK(HasEdge(mesh, 1, 2));
  }

  // (c) Already conforming (tol = 10.0) -> 0 edits
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0; geom.tol = 10.0; geom.normal_sign = +1.0;
    Owned owned = BuildMultiApexStar3(geom, /*open_border=*/false);
    Mesh mesh(owned, /*allow_border=*/false, opts);
    IdSequence ids(0, 1, 10000); PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    CHECK(HasEdge(mesh, 1, 2));
  }

  // (d) Trial rollback (OnEntityFace rejects) -> 0 edits, mesh intact
  {
    AnalyticalCylinderCADGeometry geom;
    geom.radius = 10.0; geom.tol = 0.05; geom.normal_sign = +1.0;
    geom.force_reject_entity = true;
    Owned owned = BuildMultiApexStar3(geom, /*open_border=*/false);
    Mesh mesh(owned, /*allow_border=*/false, opts);
    IdSequence ids(0, 1, 10000); PassStats stats;
    mesh.RunPass(ids, 10000, stats, opts, &geom);
    mesh.Check();
    CHECK(HasEdge(mesh, 1, 2));
  }
}

TEST_CASE("A CAD wall can remove a free center that prevents a unit normal layer", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  auto cells = BuildCylinderSingleApexMesh(2, 2, -.05, .05, -.5, .5, geom.radius, true, geom);
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  double angle = .0485;
  bool remove = true;
  SECTION("a near-collinear panel with an immutable spoke") {
    // At vertex 3 the two squared lengths round to 0.25, yet the panel has positive area.
    angle = .05 - 1.e-10;
    geom.feature_edges.insert({6, 7});
    remove = false;
  }
  SECTION("a regular single-chart fan") {}
  SECTION("a protected spoke") {
    geom.feature_edges.insert({6, 7});
    remove = false;
  }
  SECTION("a rejected geometry trial") {
    geom.force_reject_entity = true;
    remove = false;
  }
  SECTION("no final pre-BL check") {
    opts.cad_wall = CADWallStage::Adapt;
    remove = false;
  }
  auto& center = geom.points.at(7);
  center.node.p = {geom.radius * std::cos(angle), -geom.radius * std::sin(angle), 0.};
  center.binding.u = 2 * kPi - angle;
  for (auto& [id, row] : cells)
    for (auto& node : row.cell.v)
      if (node.id == 7) node = center.node;
  Mesh mesh(cells, false, opts);
  mesh.Check();
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.ImproveBLWall(geom, ids, 128, stats, nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  CHECK((geom.Find(7) == nullptr) == remove);
  CHECK(HasEdge(mesh, 6, 7) != remove);
  CHECK_FALSE(geom.in_trial);
  CHECK(geom.Find(6) != nullptr);
}

TEST_CASE("Final CAD wall check can expose an interior diagonal without a split request", "[CAD-9]") {
  AnalyticalCylinderCADGeometry geom;
  geom.tol = 0.4;
  geom.normal_sign = -1.;
  bool expect_change = true;
  SECTION("reconnect both stars") {}
  SECTION("keep a protected chord") {
    geom.feature_edges.insert({3, 4});
    expect_change = false;
  }
  SECTION("preserve the input on an entity refusal") {
    geom.force_reject_entity = true;
    expect_change = false;
  }
  const auto owned = BuildMultiApexStar3(geom, false, true, false);
  CoreOptions opts;
  opts.patch_only = true;
  opts.min_euclidean_tet_ratio = 0.004;
  Mesh mesh(owned, false, opts);
  IdSequence ids(0, 1, 10000);
  REQUIRE(HasEdge(mesh, 1, 2));
  REQUIRE(HasEdge(mesh, 3, 4));
  mesh.RunPass(ids, 128, false, opts, &geom);
  REQUIRE(HasEdge(mesh, 1, 2));
  opts.cad_wall = CADWallStage::Close;
  mesh.RunPass(ids, 128, false, opts, &geom);
  mesh.Check();
  CHECK(HasEdge(mesh, 1, 2) != expect_change);
  CHECK(HasEdge(mesh, 3, 4));
  CHECK(mesh.Points().size() == 6);
  CHECK_FALSE(geom.in_trial);
}

TEST_CASE("CAD wall disk preserves fixed caps when no interior apex can span the cavity", "[CAD-9]") {
  AnalyticalCylinderCADGeometry geom;
  // The old diagonal misses the cylinder by 1.224, the two rim chords by 0.311.
  geom.tol = 0.4;
  bool cut = false, expect_change = false, interior = false;
  SECTION("an isolated cap peaks between the thirteen fixed samples") {
    geom.spherical_cap = true;
    geom.tol = 0.2162;
    const auto error = [](double z) {
      return 10 - std::hypot((1 - z) * std::sqrt(96.) + z * std::sqrt(100. - 2.6 * 2.6), 2.6 * z);
    };
    // Symmetry in y gives the maximum on each line of constant third barycentric weight.
    for (double z : {0., 1., 0.5, 1./3, 1./6, 2./3, 0.25, 0.375}) REQUIRE(error(z) < geom.tol);
    REQUIRE(error(0.205) > geom.tol);
    SECTION("flip with a conforming neighbour") { expect_change = true; }
    SECTION("protect the shared chord") { geom.feature_edges.insert({1, 2}); }
    SECTION("leave a conforming cap alone") { geom.tol = 0.217; }
  }
  SECTION("a disk spans two trimmed halves of a cylinder") {
    geom.half_chart = true;
    SECTION("use both supports with compatible orientations") { geom.paired = true; expect_change = true; }
    SECTION("coincidence without an admissible link is insufficient") { geom.paired = false; }
    SECTION("reject the reversed sheet") { geom.paired = true; geom.reverse_neighbor = true; }
  }
  SECTION("the proposed diagonal already lies inside the fluid") {
    geom.normal_sign = -1.;
    interior = true;
    expect_change = true;
    SECTION("include its complete star") {}
    SECTION("refuse if its star crosses a partition") { cut = true; expect_change = false; }
    SECTION("preserve a protected interior chord") { geom.feature_edges.insert({3, 4}); expect_change = false; }
  }
  SECTION("reconnect the complete disk") { expect_change = true; }
  SECTION("refuse a cut star") { cut = true; }
  SECTION("protect the old feature") { geom.feature_edges.insert({1, 2}); }
  SECTION("protect the proposed diagonal") { geom.feature_edges.insert({3, 4}); }
  SECTION("roll back a rejected surface transaction") { geom.force_reject_entity = true; }
  SECTION("skip the conforming star") { geom.tol = 2.; }
  SECTION("respect the trim on the new diagonal") {
    geom.has_trim_hole = true;
    geom.hole_r = 0.1;
  }
  const Owned source = BuildMultiApexStar3(geom, cut, interior, false);
  CoreOptions opts;
  opts.surface_splits = true;
  opts.min_euclidean_tet_ratio = 0.004;
  Mesh mesh(source, cut, opts);
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  const auto skin = [&](Id facet) {
    std::set<std::array<Id, 3>> faces;
    for (Slot c = 0; c < mesh.Cells().size(); ++c) {
      const auto& cell = mesh.Cells()[c];
      if (!cell.live) continue;
      for (unsigned f = 0; f < 4; ++f) {
        if (cell.neighbors[f] != Physical) continue;
        if (mesh.Bindings(c)[f].facet != facet) continue;
        const auto v = OrientedFace(cell.vertices, f);
        std::array<Id, 3> face{mesh.Points()[v[0]].node.id, mesh.Points()[v[1]].node.id, mesh.Points()[v[2]].node.id};
        std::rotate(face.begin(), std::min_element(face.begin(), face.end()), face.end());
        faces.insert(face);
      }
    }
    return faces;
  };
  const auto before = skin(999);
  const auto original = skin(100);
  REQUIRE(original.size() == 2);
  // A former surface diagonal can be a valid interior chord behind the new wall.
  std::set<std::array<Id, 3>> alternate{{1, 4, 3}, {2, 3, 4}};
  if (interior) alternate = {{1, 3, 4}, {2, 4, 3}};
  const auto n = mesh.Points().size();
  REQUIRE(HasEdge(mesh, 1, 2));
  REQUIRE(HasEdge(mesh, 3, 4) == interior);
  for (int pass = 0; pass < 2; ++pass) {
    const auto accepted = SurfaceFixtureAccess::CADPatchWork(mesh, geom, ids, 128, stats);
    mesh.Check();
    CHECK(accepted == size_t(expect_change && pass == 0));
    CHECK(skin(100) == (expect_change ? alternate : original));
    CHECK(skin(999) == before);
    CHECK(HasEdge(mesh, 3, 4) == (interior || expect_change));
    if (interior) CHECK(HasEdge(mesh, 1, 2) != expect_change);
    CHECK(mesh.Points().size() == n);
    CHECK_FALSE(geom.in_trial);
  }
}

TEST_CASE("CAD wall diagonal migration elects a participating owner and fails collectively", "[.][CAD9OwnerMPI]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  const int first = world.size - 2;
  AnalyticalCylinderCADGeometry geom;
  geom.tol = 0.4;
  const auto source = BuildMultiApexStar3(geom, false, false, false);
  Owned owned;
  for (const auto& entry : source)
    if (world.rank == first + int(entry.first == 2)) owned.insert(entry);
  const auto before = owned;
  MemoryBudget budget{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  bool shift = false, reject = false, report = true;
  SECTION("recover the full star including the bridge") { shift = true; }
  SECTION("timing counters cannot change the election") {
    shift = true;
    report = false;
  }
  SECTION("never choose a protected diagonal") { geom.feature_edges.insert({1, 2}); }
  SECTION("skip the conforming star") { geom.tol = 2.; }
  SECTION("one worker refuses storage before migration") {
    if (world.rank == first) budget.ceiling = 1;
    reject = true;
  }
  ShiftStats stats;
  bool refused = false, moved = false;
  try {
    moved = FocusCADPatches(world, owned, budget, geom, stats, report);
  } catch (const CElectedFailure& failure) {
    refused = true;
    CHECK(failure.message.find("CAD wall requests") != std::string::npos);
  }
  CHECK(refused == reject);
  CHECK(moved == shift);
  CHECK(world.sum(int(owned.size())) == int(source.size()));
  const Owned empty;
  const auto& expected = shift ? (world.rank == first ? source : empty) : before;
  REQUIRE(owned.size() == expected.size());
  for (const auto& [id, row] : expected) {
    const auto& actual = owned.at(id);
    for (unsigned i = 0; i < 4; ++i) {
      CHECK(actual.cell.v[i].id == row.cell.v[i].id);
      CHECK(actual.physical[i].present == row.physical[i].present);
      CHECK(actual.physical[i].facet == row.physical[i].facet);
    }
  }
}

TEST_CASE("A CAD wall can keep a constrained center and change its sector", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  bool rim = false, locked = false;
  SECTION("replace the adverse wall chord") {}
  SECTION("lock the chord") { locked = true; }
  SECTION("refuse the new surface during commitment") { geom.force_reject_entity = true; }
  SECTION("unresolved outer cap edges freeze the only possible pivots") { rim = true; }
  const int n = rim ? 2 : 4;
  auto cells = BuildCylinderSingleApexMesh(n, n, -.025 * n, .025 * n, -.25 * n, .25 * n, geom.radius, true, geom);
  const Id c = 3 + n / 2 * (n + 2), a = c - n - 1, b = c + 1, d = a + 1;
  geom.feature_edges.insert({c - 1, c});
  if (!rim) {
    // Isolate the two-panel disk from competing center removals.
    geom.feature_edges.insert({{a, d}, {d, b}, {c, b}, {a, c}});
  }
  if (locked) geom.feature_edges.insert({a, b});
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  auto& center = geom.points.at(c);
  center.node.p = {geom.radius * std::cos(.024), geom.radius * std::sin(.024), -.24};
  center.binding.u = .024;
  center.binding.v = -.24;
  for (auto& [id, row] : cells)
    for (auto& node : row.cell.v)
      if (node.id == c) node = center.node;
  Mesh mesh(cells, false, opts);
  mesh.Check();
  const auto unresolved = UnresolvedSurfacePoints(cells);
  REQUIRE(std::binary_search(unresolved.begin(), unresolved.end(), a) == rim);
  REQUIRE(std::binary_search(unresolved.begin(), unresolved.end(), b) == rim);
  REQUIRE(HasEdge(mesh, a, b));
  REQUIRE_FALSE(HasEdge(mesh, d, c));
  IdSequence ids(0, 1, 10000);
  PassStats stats;
  mesh.ImproveBLWall(geom, ids, 128, stats, nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  const bool pivot = !locked && !rim && !geom.force_reject_entity;
  CHECK(HasEdge(mesh, d, c) == pivot);
  CHECK(HasEdge(mesh, c - 1, c));
  CHECK(geom.Find(c) != nullptr);
  CHECK_FALSE(geom.in_trial);
}

TEST_CASE("A CAD wall can move a free center without admissible new diagonals", "[CAD-9][BLFootprint]") {
  AnalyticalCylinderCADGeometry geom;
  geom.normal_sign = -1.;
  auto cells = BuildCylinderSingleApexMesh(2, 2, -.05, .05, -.5, .5, geom.radius, true, geom);
  CoreOptions opts;
  opts.patch_only = true;
  opts.cad_wall = CADWallStage::Close;
  opts.min_euclidean_tet_ratio = .004;
  opts.outward_collapses = opts.surface_collapses = true;
  opts.surface_collapse_min_cos = -0.70710678;
  // The nonconsecutive chord lengths exceed the metric bound. The only
  // free vertex sits just inside one edge, away from the kernel center.
  const auto set = [&](Id id, double s, double z) {
    auto& bp = geom.points.at(id);
    const double u = s / geom.radius;
    bp.node.p = {geom.radius * std::cos(u), geom.radius * std::sin(u), z};
    bp.binding.u = u < 0 ? 2 * kPi + u : u;
    bp.binding.v = z;
  };
  const std::array<Id, 6> rim{3, 4, 8, 11, 10, 6};
  for (size_t j = 0; j < rim.size(); ++j) {
    const double theta = (j - 2.5) * kPi / 3.;
    set(rim[j], 1.1 * std::cos(theta), 1.1 * std::sin(theta));
    const auto [a, b] = std::minmax(rim[j], rim[(j + 1) % rim.size()]);
    geom.feature_edges.insert({a, b});
  }
  bool move = false, unresolved = false;
  Id other = 0;
  SECTION("only the fixed rim meets another rank") {
    other = 9;
    move = true;
  }
  SECTION("the center itself meets another rank") { other = 1; }
  SECTION("regular closed fan") { move = true; }
  SECTION("protected radius") { geom.feature_edges.insert({6, 7}); }
  SECTION("projection failed") { geom.force_proj_fail = true; }
  SECTION("outside the entity") { geom.force_reject_entity = true; }
  SECTION("no final pre-BL check") { opts.cad_wall = CADWallStage::Adapt; }
  SECTION("unresolved spoke") { unresolved = true; }
  if (unresolved) {
    set(7, .93, 0.);
  } else {
    // All spokes are within the bound, including those opposite the thin panel.
    set(3, -.875, -.35);
    set(4, 0., -1.42);
    set(8, .875, -.81);
    set(11, .875, .81);
    set(10, 0., 1.42);
    set(6, -.875, .35);
    set(7, .85, 0.);
  }
  // Place the two other perimeter points between their incident rim vertices.
  set(5, 1.1, -1.1);
  set(9, -1.1, 1.1);
  for (auto& [id, row] : cells)
    for (unsigned k = 0; k < 4; ++k) {
      auto& node = row.cell.v[k];
      if (node.id > 2) node = geom.points.at(node.id).node;
      row.sensor[k] = {.01, 0., 0., 1., 0., 1.};
    }
  const auto marked = UnresolvedSurfacePoints(cells);
  REQUIRE(std::binary_search(marked.begin(), marked.end(), Id(7)) == unresolved);
  for (size_t j = 0; j < rim.size(); ++j)
    for (size_t k = j + 2; k < rim.size() && k < j + rim.size() - 1; ++k) {
      const auto a = geom.points.at(rim[j]).node.p, b = geom.points.at(rim[k]).node.p;
      REQUIRE(std::hypot(a.y - b.y, a.z - b.z) > LongEdge);
    }
  RemoteSurface remote;
  if (other) {
    const auto& row = cells.at(other);
    const unsigned face = other == 9 ? 2 : 3;
    REQUIRE(row.physical[face].present);
    remote = RemoteSurface::FromFaces({{row.cell, face}}, SurfaceContactMargin(geom.Tolerance()));
    cells.erase(other);
  }
  Mesh mesh(cells, other != 0, opts);
  const auto boundary = [&] {
    using Vertex = std::tuple<Id, double, double, double>;
    std::set<std::array<Vertex, 3>> faces;
    for (const auto& cell : mesh.Cells()) {
      if (!cell.live) continue;
      for (unsigned j = 0; j < 4; ++j) {
        if (cell.neighbors[j] != Border) continue;
        const auto face = OrientedFace(cell.vertices, j);
        std::array<Vertex, 3> signature;
        for (size_t k = 0; k < face.size(); ++k) {
          const auto& p = mesh.Points()[face[k]];
          CHECK(p.border);
          signature[k] = Vertex{p.node.id, p.node.p.x, p.node.p.y, p.node.p.z};
        }
        std::rotate(signature.begin(), std::min_element(signature.begin(), signature.end()), signature.end());
        faces.insert(signature);
      }
    }
    return faces;
  };
  const auto before = boundary();
  REQUIRE(before.size() == (other ? 3 : 0));
  for (const auto& row : mesh.Points())
    if (row.node.id == 7) REQUIRE(row.border == (other == 1));
  mesh.Check();
  for (auto v : rim) REQUIRE(HasEdge(mesh, 7, v));
  IdSequence ids(11);
  PassStats stats;
  const auto old_count = geom.points.size();
  mesh.ImproveBLWall(geom, ids, 128, stats, other ? &remote : nullptr, [](Id f) { return f == 100; });
  mesh.Check();
  CHECK(geom.points.size() == old_count);
  CHECK(before == boundary());
  CHECK_FALSE(geom.in_trial);
  CHECK((geom.Find(7) == nullptr) == move);
  for (auto v : rim) CHECK(geom.Find(v) != nullptr);
  if (move) {
    const auto& center = geom.points.rbegin()->second;
    CHECK(center.node.id > 11);
    CHECK(std::abs(center.node.p.y) < .85);
    CHECK(std::abs(std::hypot(center.node.p.x, center.node.p.y) - geom.radius) < 1.e-12);
    for (auto v : rim) CHECK(HasEdge(mesh, v, center.node.id));
  }
}
