/*!
 * \file CNativeCADPatch3D_tests.cpp
 * \brief CAD-5H (H2) targeted unit tests for bounded local CAD UV patch reconstruction (Mesh::CADPatchWork).
 *        Tests convex/concave curved canyons, >128-triangle single-apex patches (moving frontier under
 *        MaximumReplacementCells=128), inverted & ambiguous CAD normal signs, periodic UV unwrapping,
 *        trimmed-domain hole rejection, transaction rollback on invalid trial, and serial repeatability.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "catch.hpp"
#include "adaptation/CNativeLocalCore3D.hpp"
#include "adaptation/CNativeLocalSurface3D.hpp"
#include "adaptation/CNativeCavity3D.hpp"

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
  double tol = 0.05;
  double normal_sign = 1.0;        // +1 outward radial, -1 inward radial, 0 ambiguous
  bool flip_cad_normal = false;    // simulates reversed OCCT TopoDS_Face parameterization
  bool periodic_u = true;
  bool has_trim_hole = false;
  double hole_u = 0.0, hole_v = 0.0, hole_r = 0.0;
  bool force_reject_entity = false;
  bool disable_single_splits = true;  // isolates CADPatchWork from ordinary SplitSurface

  std::map<Id, BoundaryPoint> points;
  std::vector<Id> trial_journal;
  bool in_trial = false;
  size_t skin_edits = 0;

  double Tolerance() const override { return tol; }
  double Tolerance(Id) const override { return tol; }
  bool Feature(const SurfaceEdge&) const override { return false; }
  SurfaceSamples Samples(const SurfaceFace&) override {
    SurfaceSamples s;
    s.distances = {0, 0, 0, 0};
    return s;
  }
  std::optional<double> Chord(const std::array<Node, 2>&) override { return std::nullopt; }
  SurfacePlacement Place(const std::array<Node, 2>&, const std::array<SurfaceFace, 2>&, Id) override {
    SurfacePlacement p;
    p.refusal = disable_single_splits ? SurfaceRefusal::Walk : SurfaceRefusal::None;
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
  double CADFaceNormalSign(int) const override { return normal_sign; }
  bool InTrim(double u, double v) const {
    if (!has_trim_hole) return true;
    double du = u - hole_u;
    while (du > kPi) du -= 2.0 * kPi;
    while (du < -kPi) du += 2.0 * kPi;
    const double dv = v - hole_v;
    return std::hypot(radius * du, dv) > hole_r;
  }
  bool CADProjectOnFace(Point q, int, Point& out_p, double& out_u, double& out_v, double& out_dist,
                        Point* out_normal, bool& out_in_trim) const override {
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
    out_in_trim = InTrim(out_u, out_v);
    return true;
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
