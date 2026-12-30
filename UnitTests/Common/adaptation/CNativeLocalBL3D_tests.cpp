/*!
 * \file CNativeLocalBL3D_tests.cpp
 * \brief BL-1 unit tests: H0 validation, H1b geometric wall frame (curvature, concave corner, facing gap),
 *        H1 tangent surface target (column projection, MPI invariance, 2D gradation), joint BL complexity budget.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativeLocalBL3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalSurface3D.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace SU2NativeLocal3D;

namespace {

/*! Helper: build a flat rectangular wall patch on z = z0, normal pointing in +z (if flip=false) or -z (flip=true). */
void AppendPlate(WallSurfaceMesh& wall, int nx, int ny, double x0, double x1, double y0, double y1, double z0,
                 bool flip, uint32_t spec_idx) {
  const uint32_t base = uint32_t(wall.coords.size());
  for (int j = 0; j <= ny; ++j) {
    for (int i = 0; i <= nx; ++i) {
      const double x = x0 + (x1 - x0) * double(i) / double(nx);
      const double y = y0 + (y1 - y0) * double(j) / double(ny);
      wall.vertex_ids.push_back(Id(wall.coords.size() + 1));
      wall.coords.push_back({x, y, z0});
    }
  }
  const auto vid = [&](int i, int j) { return base + uint32_t(j * (nx + 1) + i); };
  for (int j = 0; j < ny; ++j) {
    for (int i = 0; i < nx; ++i) {
      const uint32_t a = vid(i, j), b = vid(i + 1, j), c = vid(i + 1, j + 1), d = vid(i, j + 1);
      if (!flip) {
        wall.triangles.push_back({a, b, c});
        wall.triangles.push_back({a, c, d});
      } else {
        wall.triangles.push_back({a, c, b});
        wall.triangles.push_back({a, d, c});
      }
      wall.tri_spec.push_back(spec_idx);
      wall.tri_spec.push_back(spec_idx);
    }
  }
  wall.BuildIndex();
}

/*! Helper: build an inner concave cylinder wall of radius R (normals point inward toward z-axis, k = -1/R). */
WallSurfaceMesh MakeConcaveCylinder(int ntheta, int nz, double radius, double length) {
  WallSurfaceMesh wall;
  constexpr double pi = 3.14159265358979323846;
  for (int j = 0; j <= nz; ++j) {
    const double z = length * double(j) / double(nz);
    for (int i = 0; i < ntheta; ++i) {
      const double th = 2.0 * pi * double(i) / double(ntheta);
      wall.vertex_ids.push_back(Id(wall.coords.size() + 1));
      wall.coords.push_back({radius * std::cos(th), radius * std::sin(th), z});
    }
  }
  const auto vid = [&](int i, int j) { return uint32_t(j * ntheta + (i % ntheta)); };
  for (int j = 0; j < nz; ++j) {
    for (int i = 0; i < ntheta; ++i) {
      const uint32_t a = vid(i, j), b = vid(i + 1, j), c = vid(i + 1, j + 1), d = vid(i, j + 1);
      // CCW viewed from inside (normals point inward toward fluid at r < R).
      wall.triangles.push_back({a, c, b});
      wall.triangles.push_back({a, d, c});
      wall.tri_spec.push_back(0);
      wall.tri_spec.push_back(0);
    }
  }
  wall.BuildIndex();
  return wall;
}

/*! Helper: build an L-shaped 90-degree concave corner (x=0 plane with normal +x, y=0 plane with normal +y). */
WallSurfaceMesh MakeConcaveCorner(int n, double len) {
  WallSurfaceMesh wall;
  // Shared crease vertices along (0, 0, z) for k = 0..n
  const auto add_v = [&](Point p) {
    const uint32_t id = uint32_t(wall.coords.size());
    wall.vertex_ids.push_back(Id(id + 1));
    wall.coords.push_back(p);
    return id;
  };
  std::vector<std::vector<uint32_t>> xwall(n + 1, std::vector<uint32_t>(n + 1));
  std::vector<std::vector<uint32_t>> ywall(n + 1, std::vector<uint32_t>(n + 1));
  for (int k = 0; k <= n; ++k) {
    const double z = len * double(k) / double(n);
    const uint32_t c_id = add_v({0.0, 0.0, z});
    xwall[0][k] = c_id;
    ywall[0][k] = c_id;
    for (int i = 1; i <= n; ++i) {
      const double s = len * double(i) / double(n);
      xwall[i][k] = add_v({0.0, s, z});  // x = 0 plane, normal +x
      ywall[i][k] = add_v({s, 0.0, z});  // y = 0 plane, normal +y
    }
  }
  for (int k = 0; k < n; ++k) {
    for (int i = 0; i < n; ++i) {
      // x = 0 wall: +y x +z = +x (into fluid x>0, y>0)
      wall.triangles.push_back({xwall[i][k], xwall[i + 1][k], xwall[i + 1][k + 1]});
      wall.triangles.push_back({xwall[i][k], xwall[i + 1][k + 1], xwall[i][k + 1]});
      wall.tri_spec.push_back(0);
      wall.tri_spec.push_back(0);
      // y = 0 wall: +z x +x = +y (into fluid x>0, y>0)
      wall.triangles.push_back({ywall[i][k], ywall[i][k + 1], ywall[i + 1][k + 1]});
      wall.triangles.push_back({ywall[i][k], ywall[i + 1][k + 1], ywall[i + 1][k]});
      wall.tri_spec.push_back(0);
      wall.tri_spec.push_back(0);
    }
  }
  wall.BuildIndex();
  return wall;
}

}  // namespace

TEST_CASE("BL-1 H0 validation and analytic BL row counts match BL1-P0", "[NativeLocalBL3D]") {
  std::string reason;
  BLWallSpec ok{"WING3D", 6.4e-5, 1.2, 0.01, 1.3, 60.0, 1e-6, 100.0};
  CHECK(ValidateBLWallSpecs({ok}, reason));
  CHECK(reason.empty());

  BLWallSpec bad = ok;
  bad.h0 = 0.0;
  CHECK_FALSE(ValidateBLWallSpecs({bad}, reason));
  CHECK_FALSE(reason.empty());

  // BL1-P0 reference values: stage-0 h0=6.4e-5 -> ~19.08 rows; final h0=2e-6 -> ~37.89 rows.
  CHECK(AnalyticBLRows(6.4e-5, 1.2, 0.01) == Approx(19.08).margin(0.05));
  CHECK(AnalyticBLRows(2.0e-6, 1.2, 0.01) == Approx(37.89).margin(0.05));
}

TEST_CASE("BL fits the same curvatures on rotated two-triangle symmetry fans", "[NativeLocalBL3D][MixedCADFrame]") {
  const std::vector<BLWallSpec> specs{{"WALL", 1e-4, 1.2, .15, 1.3, 60., 1e-6, 100.}};
  for (const double angle : {0., 1.e-7, .3, 1.1}) {
    CAPTURE(angle);
    const double c = std::cos(angle), s = std::sin(angle);
    WallSurfaceMesh wall;
    wall.vertex_ids = {1, 2, 3, 4};
    wall.triangles = {{0, 1, 2}, {0, 2, 3}};
    wall.tri_spec = {0, 0};
    wall.plane_normal.resize(4);
    wall.plane_normal[0] = {-s, c, 0.};
    wall.cad_has_diff = {0, 1, 1, 1};
    wall.cad_k1.assign(4, 2.);
    wall.cad_k2.assign(4, -4.);
    // The projected normal differences equal diag(2, -4) times the unrotated edge.
    for (const Point p : std::array<Point, 4>{{{}, {.025, 0., 0.}, {1.e-8, .025, 0.}, {-.025, 0., 0.}}}) {
      wall.coords.push_back({c * p.x - s * p.y, s * p.x + c * p.y, 0.});
      const double u = 2 * p.x, v = -4 * p.y;
      wall.cad_normal.push_back({c * u - s * v, s * u + c * v, std::sqrt(1. - u * u - v * v)});
    }
    wall.BuildIndex();
    const auto frame = BuildBLWallFrame(wall, specs);
    CHECK(frame.k1[0] == Approx(2.).epsilon(1e-12));
    CHECK(frame.k2[0] == Approx(-4.).epsilon(1e-12));
    CHECK(frame.t_raw[0] == Approx(.125).epsilon(1e-12));
    CHECK(frame.t_loc[0] == Approx(.125).epsilon(1e-12));
  }
}

TEST_CASE("Wall thickness and sampled first height propagate along the entire strip in either numbering",
          "[NativeLocalBL3D][WallGradation]") {
  WallSurfaceMesh wall;
  AppendPlate(wall, 48, 1, 0., 48., 0., 1., 0., false, 0);
  const std::vector<BLWallSpec> specs{{"PLATE", 1.e-5, 1.1, 16., 1.6, 60., 1.e-6, 100.}};
  std::vector<WallH0Sample> local, equivalent;
  for (const auto& p : wall.coords) {
    wall.cad_has_diff.push_back(1);
    wall.cad_normal.push_back({0., 0., 1.});
    wall.cad_k1.push_back(p.x == 48. ? -5. : 0.);
    wall.cad_k2.push_back(0.);
    local.push_back({p, p.x >= 46. ? specs[0].h0 : .02});
    equivalent.push_back({p, specs[0].h0});
  }
  const auto fixed = BuildBLWallFrame(wall, specs);
  const auto sampled = BuildBLWallFrame(wall, specs, &equivalent);
  CHECK(fixed.h0_loc == sampled.h0_loc);
  CHECK(fixed.t_loc == sampled.t_loc);
  const auto forward = BuildBLWallFrame(wall, specs, &local);
  const auto n = wall.coords.size();
  std::reverse(wall.vertex_ids.begin(), wall.vertex_ids.end());
  std::reverse(wall.coords.begin(), wall.coords.end());
  std::reverse(wall.cad_k1.begin(), wall.cad_k1.end());
  for (auto& tri : wall.triangles)
    for (auto& v : tri) v = uint32_t(n - 1 - v);
  wall.BuildIndex();
  const auto reverse = BuildBLWallFrame(wall, specs, &local);
  for (size_t j = 0; j < n; ++j) {
    const auto i = n - 1 - j;
    const double x = wall.coords[j].x;
    CAPTURE(x, i, j);
    CHECK(forward.h0_loc[i] == reverse.h0_loc[j]);
    CHECK(forward.t_loc[i] == reverse.t_loc[j]);
    CHECK(forward.h0_loc[i] == Approx(1.e-5 * std::pow(1.14, std::max(0., 46. - x))).epsilon(1.e-12));
    CHECK(forward.t_loc[i] == Approx(std::min(15., .1 + .4 * (48. - x))).epsilon(1.e-12));
    CHECK(forward.t_loc[i] == fixed.t_loc[i]);
  }
}

TEST_CASE("BL fits at mesh vertices use the same adjacent CAD normals after reindexing",
          "[NativeLocalBL3D][MixedCADFrame]") {
  constexpr double radius = .02;
  auto wall = MakeConcaveCylinder(16, 3, radius, .1);
  const std::vector<BLWallSpec> specs{{"CYL", 1e-4, 1.2, .03, 1.3, 60., 1e-6, 100.}};
  // Keep the cylinder exact but use uneven arc lengths so the mesh normals differ from the radial ones.
  for (size_t i = 0; i < wall.coords.size(); ++i) {
    auto& p = wall.coords[i];
    if (i % 2) {
      const auto x = p.x;
      p.x = x * std::cos(.1) - p.y * std::sin(.1);
      p.y = x * std::sin(.1) + p.y * std::cos(.1);
    }
    wall.cad_has_diff.push_back(i % 3 == 0);
    wall.cad_normal.push_back({-p.x / radius, -p.y / radius, 0.});
    wall.cad_k1.push_back(0.);
    wall.cad_k2.push_back(-1. / radius);
  }
  const auto original = BuildBLWallFrame(wall, specs);
  const size_t n = wall.coords.size();
  auto reverse = [](auto& v) { std::reverse(v.begin(), v.end()); };
  reverse(wall.vertex_ids);
  reverse(wall.coords);
  reverse(wall.cad_has_diff);
  reverse(wall.cad_normal);
  reverse(wall.cad_k1);
  reverse(wall.cad_k2);
  for (auto& tri : wall.triangles)
    for (auto& v : tri) v = uint32_t(n - 1 - v);
  wall.BuildIndex();
  const auto reversed = BuildBLWallFrame(wall, specs);
  wall.cad_has_diff.assign(n, 0);
  const auto mesh_only = BuildBLWallFrame(wall, specs);
  size_t changed_fits = 0;
  for (size_t i = 0; i < n; ++i) {
    const size_t j = wall.id_to_index.at(i + 1);
    CAPTURE(i, j);
    CHECK(original.k1[i] == Approx(reversed.k1[j]).epsilon(1e-12).margin(1e-12));
    CHECK(original.k2[i] == Approx(reversed.k2[j]).epsilon(1e-12).margin(1e-12));
    CHECK(original.t_loc[i] == Approx(reversed.t_loc[j]).epsilon(1e-12).margin(1e-14));
    if (i % 3 == 0) {
      CHECK(original.k2[i] == -1. / radius);
    } else if (std::abs(reversed.k2[j] - mesh_only.k2[j]) > 1e-6) {
      ++changed_fits;
    }
  }
  CHECK(changed_fits > 0);
}

TEST_CASE("BL wall frames are local to the incident geometry", "[NativeLocalBL3D][FrameLocality]") {
  const std::vector<BLWallSpec> specs{{"WALL", 1.e-4, 1.2, .01, 1.3, 60., 1.e-6, 100.}};
  SECTION("A disconnected corner cannot switch smoothing on a cylinder") {
    auto wall = MakeConcaveCylinder(16, 3, .05, .1);
    const auto single = BuildBLWallFrame(wall, specs);
    const auto corner = MakeConcaveCorner(2, .1);
    const auto offset = uint32_t(wall.coords.size());
    for (auto p : corner.coords) {
      p.x += .5;
      wall.coords.push_back(p);
      wall.vertex_ids.push_back(Id(wall.coords.size()));
    }
    for (auto t : corner.triangles) {
      for (auto& i : t) i += offset;
      wall.triangles.push_back(t);
      wall.tri_spec.push_back(0);
    }
    wall.BuildIndex();
    const auto both = BuildBLWallFrame(wall, specs);
    REQUIRE(single.concave_crease_vertices == 0);
    REQUIRE(both.concave_crease_vertices > 0);
    for (unsigned i = 0; i < offset; ++i) {
      CHECK(single.growth_dir[i] == both.growth_dir[i]);
      CHECK(single.miter_scale[i] == both.miter_scale[i]);
    }
  }
  SECTION("The active clearance is independent of the spatial grid origin") {
    WallSurfaceMesh wall;
    AppendPlate(wall, 2, 2, 0., .1, 0., .1, 0., false, 0);
    AppendPlate(wall, 2, 2, 0., .1, 0., .1, .028, true, 0);
    const auto channel = BuildBLWallFrame(wall, specs);
    AppendPlate(wall, 1, 1, .5, .6, 0., .1, -.004, false, 0);
    const auto shifted = BuildBLWallFrame(wall, specs);
    for (size_t i = 0; i < channel.t_raw.size(); ++i) {
      CHECK(channel.t_raw[i] == Approx(.325 * .028));
      CHECK(shifted.t_raw[i] == channel.t_raw[i]);
    }
  }
  SECTION("Three sharp edges have a common choice independent of hash insertion order") {
    WallSurfaceMesh wall;
    wall.vertex_ids = {0, 1, 2, 3};
    wall.coords = {{0., 0., 0.}, {.1, 0., 0.}, {0., .1, 0.}, {0., 0., .1}};
    wall.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 1}};
    wall.tri_spec = {0, 0, 0};
    wall.BuildIndex();
    const auto first = BuildBLWallFrame(wall, specs);
    REQUIRE(first.crease_kind[0] == 2);
    std::reverse(wall.triangles.begin(), wall.triangles.end());
    wall.BuildIndex();
    const auto second = BuildBLWallFrame(wall, specs);
    CHECK(first.crease_dir[0] == second.crease_dir[0]);
    CHECK(first.growth_dir[0] == second.growth_dir[0]);
  }
}

TEST_CASE("BL-1 H1b geometric wall frame limits concave curvature, concave corner, and facing gap", "[NativeLocalBL3D]") {
  // 1. Concave cylinder of radius R = 0.02 (k = -50), requested T = 0.03 -> T_loc <= 0.5 / 50 = 0.01.
  {
    const auto cyl = MakeConcaveCylinder(32, 6, 0.02, 0.1);
    const std::vector<BLWallSpec> specs{{"CYL", 1e-4, 1.2, 0.03, 1.3, 60.0, 1e-6, 100.0}};
    const auto frame = BuildBLWallFrame(cyl, specs);
    REQUIRE(frame.t_loc.size() == cyl.coords.size());
    CHECK(frame.curvature_limited_vertices > 0);
    for (size_t v = 0; v < cyl.coords.size(); ++v) {
      CHECK(frame.t_loc[v] <= 0.012);  // Well below R = 0.02 so normals never cross.
      CHECK(frame.t_loc[v] >= specs[0].h0);
    }
  }

  // 2. Two facing parallel plates separated by gap = 0.01, requested T = 0.02 -> T_loc <= 0.65 * 0.005 = 0.00325.
  {
    WallSurfaceMesh channel;
    AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.0, false, 0);   // bottom, normal +z
    AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.01, true, 0);   // top, normal -z
    const std::vector<BLWallSpec> specs{{"CHAN", 1e-4, 1.2, 0.02, 1.3, 60.0, 1e-6, 100.0}};
    const auto frame = BuildBLWallFrame(channel, specs);
    CHECK(frame.gap_limited_vertices == channel.coords.size());
    for (size_t v = 0; v < channel.coords.size(); ++v) {
      CHECK(frame.t_loc[v] <= 0.0033);  // Strictly less than half-gap 0.005 -> zero front collision.
    }
  }

  // 3. 90-degree concave corner: bisector growth direction and tapered T_loc near corner.
  {
    const auto corner = MakeConcaveCorner(8, 0.1);
    const std::vector<BLWallSpec> specs{{"CORNER", 1e-4, 1.2, 0.05, 1.3, 60.0, 1e-6, 100.0}};
    const auto frame = BuildBLWallFrame(corner, specs);
    CHECK(frame.concave_crease_vertices == 9);
    CHECK(frame.corner_limited_vertices > 9);
    // Check a crease vertex has bisector direction (1/sqrt(2), 1/sqrt(2), 0).
    for (size_t v = 0; v < corner.coords.size(); ++v) {
      if (frame.crease_kind[v] == 2) {
        CHECK(frame.growth_dir[v][0] == Approx(std::sqrt(0.5)).margin(0.05));
        CHECK(frame.growth_dir[v][1] == Approx(std::sqrt(0.5)).margin(0.05));
        CHECK(frame.t_loc[v] < 0.01);
      }
    }
  }
}

TEST_CASE("BL-1 H1 column projection, MPI invariance, 2D gradation, and joint complexity budget", "[NativeLocalBL3D]") {
  World world;
  WallSurfaceMesh plate;
  AppendPlate(plate, 10, 10, 0.0, 1.0, 0.0, 1.0, 0.0, false, 0);
  const std::vector<BLWallSpec> specs{{"WALL", 1e-4, 1.2, 0.05, 1.4, 60.0, 1e-6, 100.0}};
  const auto frame = BuildBLWallFrame(plate, specs);

  // Create volume sensor samples: coarse background (h=0.2) + anisotropic shock strip at x in [0.45, 0.55] inside T.
  std::vector<VolumeSensorSample> all_samples;
  const Tensor coarse{25.0, 0.0, 0.0, 25.0, 0.0, 25.0};  // h = 0.2
  // Shock: fine in x (h_x = 0.01 -> m00 = 10000), coarse in y (h_y = 0.2 -> m11 = 25), ultra-fine in z (no leak!).
  const Tensor shock{10000.0, 0.0, 0.0, 25.0, 0.0, 1e8};
  for (int j = 0; j <= 10; ++j) {
    for (int i = 0; i <= 10; ++i) {
      const double x = double(i) / 10.0, y = double(j) / 10.0;
      const bool in_shock = (x >= 0.45 && x <= 0.55);
      all_samples.push_back({{x, y, 0.02}, in_shock ? shock : coarse});
    }
  }
  // Distribute samples across ranks (round-robin) to test MPI partition invariance.
  std::vector<VolumeSensorSample> local_samples;
  for (size_t i = 0; i < all_samples.size(); ++i)
    if (int(i % size_t(world.size)) == world.rank) local_samples.push_back(all_samples[i]);

  auto h1 = BuildBLSurfaceTarget(world, plate, frame, specs, local_samples, 1e-4);
  REQUIRE(h1.column_hits_global == all_samples.size());
  CHECK(h1.surface_complexity > 0.0);
  CHECK(h1.expected_bl_points > 0.0);
  CHECK(h1.expected_bl_tets > h1.expected_bl_points);
  // 2D gradation keeps edge ratio close to 1.0.
  CHECK(h1.max_edge_gradation_ratio <= 1.25);

  // Verify no h0/sin normal leak: at a shock vertex (x=0.5, y=0.5), h_small ~= 0.01 (not 1e-4 from z-component 1e8!).
  for (size_t v = 0; v < plate.coords.size(); ++v) {
    if (std::abs(plate.coords[v].x - 0.5) < 1e-6 && std::abs(plate.coords[v].y - 0.5) < 1e-6) {
      const auto sz = h1.metric[v].Sizes();
      CHECK(sz[0] == Approx(0.01).margin(0.002));
      CHECK(sz[1] > 0.05);  // Anisotropic along y preserved!
    }
  }

  // Verify MPI agreement across all ranks (every rank has identical surface_complexity and expected_bl_points).
  if (world.size > 1) {
    const double c_min = CPassiveComm::Allreduce(h1.surface_complexity, CPassiveComm::Op::MIN, world.comm);
    const double c_max = CPassiveComm::Allreduce(h1.surface_complexity, CPassiveComm::Op::MAX, world.comm);
    CHECK(c_min == Approx(c_max).margin(1e-12));
  }

  // Joint complexity budget: feasible target matches accurately.
  auto h1_copy = h1;
  const double target_c = 50000.0;
  const auto b_ok = SolveBLComplexityBudget(plate, frame, specs, h1_copy, 20000.0, target_c);
  CHECK_FALSE(b_ok.overshoot);
  CHECK(b_ok.total_complexity == Approx(target_c).epsilon(0.05));

  // Joint complexity budget: infeasible target below mandatory floor reports overshoot without breaking h0/floor.
  auto h1_tight = h1;
  const auto b_over = SolveBLComplexityBudget(plate, frame, specs, h1_tight, 20000.0, 1e-3);
  CHECK(b_over.overshoot);
  CHECK(b_over.bl_min_complexity > 1e-3);
}

namespace {

/*! Build a conforming 3D tetrahedral mesh of [0,1]^3 with n x n x n cubes (6 tets/cube), distributed across world,
 *  plus the exact z=0 WallSurfaceMesh with matching global vertex IDs and fluid-pointing (+z) winding. */
void MakeUnitCubeWithBottomWall(World& world, int n, Owned& working, WallSurfaceMesh& wall,
                                Id& max_vid, Id& max_cid, bool share_diagonal = false) {
  working.clear();
  wall = {};
  const auto vid = [&](int i, int j, int k) -> Id {
    return Id((k * (n + 1) + j) * (n + 1) + i + 1);
  };
  const auto pt = [&](int i, int j, int k) -> Point {
    return {double(i) / n, double(j) / n, double(k) / n};
  };
  max_vid = vid(n, n, n);

  // Build wall mesh on z = 0 (normal +z into fluid).
  for (int j = 0; j <= n; ++j) {
    for (int i = 0; i <= n; ++i) {
      wall.vertex_ids.push_back(vid(i, j, 0));
      wall.coords.push_back(pt(i, j, 0));
    }
  }
  wall.BuildIndex();

  // Kuhn 6-tet decomposition of each cube (consistent across all shared faces!).
  const int perm[6][4][3] = {
      {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}},
      {{0, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 1, 1}},
      {{0, 0, 0}, {0, 1, 0}, {0, 1, 1}, {1, 1, 1}},
      {{0, 0, 0}, {0, 1, 1}, {0, 0, 1}, {1, 1, 1}},
      {{0, 0, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}},
      {{0, 0, 0}, {1, 0, 1}, {1, 0, 0}, {1, 1, 1}},
  };

  Id cid = 0;
  for (int k = 0; k < n; ++k) {
    for (int j = 0; j < n; ++j) {
      for (int i = 0; i < n; ++i) {
        if (k == 0) {
          // Exact z=0 faces of tets 0 and 1: (0,0,0)-(1,0,0)-(1,1,0) and (0,0,0)-(1,1,0)-(0,1,0).
          const uint32_t a = wall.id_to_index.at(vid(i, j, 0));
          const uint32_t b = wall.id_to_index.at(vid(i + 1, j, 0));
          const uint32_t c = wall.id_to_index.at(vid(i + 1, j + 1, 0));
          const uint32_t d = wall.id_to_index.at(vid(i, j + 1, 0));
          wall.triangles.push_back({a, b, c});
          wall.triangles.push_back({a, c, d});
          wall.tri_spec.push_back(0);
          wall.tri_spec.push_back(0);
        }
        for (int t = 0; t < 6; ++t) {
          ++cid;
          // Optionally separate the two triangles incident to each bottom diagonal.
          if ((i + j + k + int(share_diagonal && t == 1)) % world.size != world.rank) continue;
          SU2Native3D::OwnedCell oc;
          oc.cell.id = cid;
          oc.sensor_present = true;
          for (int m = 0; m < 4; ++m) {
            const int xi = i + perm[t][m][0], yj = j + perm[t][m][1], zk = k + perm[t][m][2];
            oc.cell.v[m] = {vid(xi, yj, zk), pt(xi, yj, zk)};
            oc.sensor[m] = {100.0, 0.0, 0.0, 100.0, 0.0, 100.0};
          }
          // Ensure positive orientation (swap v[1], v[2] if needed).
          if (!(SU2Native3D::Orientation(oc.cell.v[0].p, oc.cell.v[1].p, oc.cell.v[2].p, oc.cell.v[3].p) > 0)) {
            std::swap(oc.cell.v[1], oc.cell.v[2]);
          }
          if (k == 0 && (t == 0 || t == 1)) {
            // Mark z=0 face as physical wall (opposite vertex 3 = (1,1,1)).
            oc.physical[3].present = true;
            oc.physical[3].facet = cid;
          }
          working.emplace(cid, std::move(oc));
        }
      }
    }
  }
  max_cid = cid;
}

}  // namespace

TEST_CASE("BL-2 H5 first-row extrusion, volume stitching, H7 protection, and H9 height gate (MPI)", "[NativeLocalBL3D]") {
  World world;
  Owned working;
  WallSurfaceMesh wall;
  Id max_vid = 0, max_cid = 0;
  MakeUnitCubeWithBottomWall(world, 6, working, wall, max_vid, max_cid);
  const size_t initial_local_cells = working.size();

  const std::vector<BLWallSpec> specs{{"WALL", 5e-3, 1.2, 0.1, 1.3, 60.0, 1e-6, 100.0}};
  const auto frame = BuildBLWallFrame(wall, specs);

  // 1. Extrude first structured row (H5): 72 wall triangles -> 72 prisms -> 216 conforming tets.
  const auto ext = ExtrudeBLFirstRow(wall, frame, specs, max_vid, max_cid);
  REQUIRE(ext.valid);
  CHECK(ext.prisms_built == wall.triangles.size());
  CHECK(ext.tets.size() == 3 * wall.triangles.size());
  CHECK(ext.outer_skin.triangles.size() == wall.triangles.size());

  // 2. Stitch into distributed volume mesh (H5 -> H7 -> H8).
  const auto stitch = StitchBLIntoVolume(world, working, wall, frame, specs, ext);
  REQUIRE(stitch.valid);
  CHECK(stitch.non_positive_volume_cells == 0);
  const uint64_t total_inserted =
      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(stitch.inserted_bl_tets), CPassiveComm::Op::SUM, world.comm)
                       : uint64_t(stitch.inserted_bl_tets);
  CHECK(total_inserted == 3 * wall.triangles.size());

  // Every cell (BL + outer volume) must be strictly positive.
  for (const auto& [cid, row] : working) {
    CHECK(SU2Native3D::Orientation(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p) > 0);
  }

  // 3. Distributed topological conformity check via SU2Native3D::Directory::Build!
  SU2Native3D::Directory dir(world);
  std::string reason;
  REQUIRE(dir.Build(working, reason));
  CHECK(reason.empty());

  // 4. H7 protection marks: BL cells protected, outer volume cells free, wall & outer_skin vertices frozen.
  size_t local_protected = 0, local_free = 0;
  for (const auto& [cid, row] : working) {
    if (stitch.protection.IsProtectedCell(cid)) ++local_protected;
    else ++local_free;
  }
  CHECK(local_protected == stitch.inserted_bl_tets);
  CHECK(local_free == initial_local_cells);
  for (Id vid : wall.vertex_ids) CHECK(stitch.protection.IsFrozenVertex(vid));
  for (Id vid : ext.outer_skin.vertex_ids) CHECK(stitch.protection.IsFrozenVertex(vid));

  // 5. H9 mesh-face first-row height audit (Decision 8, 10% tolerance): exact h0 on every wall face!
  const auto audit = VerifyBLFirstHeights(world, working, wall, specs, stitch.protection, 0.10);
  CHECK(audit.passed);
  CHECK(audit.total_wall_faces == wall.triangles.size());
  CHECK(audit.failed_faces == 0);
  CHECK(audit.min_ratio == Approx(1.0).margin(1e-6));
  CHECK(audit.max_ratio == Approx(1.0).margin(1e-6));

  // 6. Validity-first atomic rollback: impossibly large h0 that inverts volume cells leaves working untouched!
  Owned backup = working;
  const std::vector<BLWallSpec> bad_specs{{"WALL", 0.95, 1.2, 1.0, 1.3, 60.0, 1e-6, 100.0}};
  const auto bad_frame = BuildBLWallFrame(wall, bad_specs);
  const auto bad_ext = ExtrudeBLFirstRow(wall, bad_frame, bad_specs, max_vid + 100000, max_cid + 100000);
  REQUIRE(bad_ext.valid);
  Owned cube_copy;
  WallSurfaceMesh wall_copy;
  Id mvid2 = 0, mcid2 = 0;
  MakeUnitCubeWithBottomWall(world, 6, cube_copy, wall_copy, mvid2, mcid2);
  const size_t before_count = cube_copy.size();
  const auto bad_stitch = StitchBLIntoVolume(world, cube_copy, wall_copy, bad_frame, bad_specs, bad_ext, 1.0);
  CHECK_FALSE(bad_stitch.valid);
  CHECK(bad_stitch.non_positive_volume_cells > 0);
  CHECK(cube_copy.size() == before_count);
}

TEST_CASE("BL-2 H5 extrusion on curved concave cylinder and facing-wall channel", "[NativeLocalBL3D]") {
  // Concave cylinder R = 0.02, h0 = 1e-4 -> all extruded tets strictly positive.
  const auto cyl = MakeConcaveCylinder(32, 6, 0.02, 0.1);
  const std::vector<BLWallSpec> cyl_specs{{"CYL", 1e-4, 1.2, 0.03, 1.3, 60.0, 1e-6, 100.0}};
  const auto cyl_frame = BuildBLWallFrame(cyl, cyl_specs);
  const auto cyl_ext = ExtrudeBLFirstRow(cyl, cyl_frame, cyl_specs, 100000, 200000);
  REQUIRE(cyl_ext.valid);
  CHECK(cyl_ext.tets.size() == 3 * cyl.triangles.size());

  // Facing parallel plates separated by gap = 0.01, h0 = 1e-4 -> both walls extrude cleanly with no collision.
  WallSurfaceMesh channel;
  AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.0, false, 0);
  AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.01, true, 0);
  const std::vector<BLWallSpec> ch_specs{{"CHAN", 1e-4, 1.2, 0.02, 1.3, 60.0, 1e-6, 100.0}};
  const auto ch_frame = BuildBLWallFrame(channel, ch_specs);
  const auto ch_ext = ExtrudeBLFirstRow(channel, ch_frame, ch_specs, 100000, 200000);
  REQUIRE(ch_ext.valid);
  CHECK(ch_ext.tets.size() == 3 * channel.triangles.size());
}

TEST_CASE("BL-3 H6 multi-layer extrusion stitched into distributed 3D cube (MPI)", "[NativeLocalBL3D]") {
  World world;
  Owned working;
  WallSurfaceMesh wall;
  Id max_vid = 0, max_cid = 0;
  MakeUnitCubeWithBottomWall(world, 6, working, wall, max_vid, max_cid);

  // h0=1e-3, g=1.2, T=0.017 -> ~8 structured geometric layers.
  const std::vector<BLWallSpec> specs{{"WALL", 1e-3, 1.2, 0.017, 1.3, 60.0, 1e-6, 100.0}};
  const auto frame = BuildBLWallFrame(wall, specs);
  const auto ext = ExtrudeBLMultiLayer(wall, frame, specs, max_vid, max_cid);
  REQUIRE(ext.valid);
  CHECK(ext.layers_built >= 8);
  CHECK(ext.prisms_built == ext.layers_built * wall.triangles.size());
  CHECK(ext.tets.size() == 3 * ext.prisms_built);

  const auto stitch = StitchBLIntoVolume(world, working, wall, frame, specs, ext, 6.0);
  REQUIRE(stitch.valid);
  CHECK(stitch.non_positive_volume_cells == 0);

  // Every cell strictly positive and distributed Directory::Build 100% conforming across 1/2/4 ranks!
  for (const auto& [cid, row] : working) {
    CHECK(SU2Native3D::Orientation(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p) > 0);
  }
  SU2Native3D::Directory dir(world);
  std::string reason;
  REQUIRE(dir.Build(working, reason));
  CHECK(reason.empty());

  // H9 first-row height audit passes on the multi-layer stack!
  const auto audit = VerifyBLFirstHeights(world, working, wall, specs, stitch.protection, 0.10);
  CHECK(audit.passed);
  CHECK(audit.min_ratio == Approx(1.0).margin(1e-6));
  CHECK(audit.max_ratio == Approx(1.0).margin(1e-6));
}

TEST_CASE("BL stream and retained extrusion give identical owned cells and protection", "[BLMemory]") {
  World world;
  Owned retained;
  WallSurfaceMesh wall;
  Id max_vid = 0, max_cid = 0;
  MakeUnitCubeWithBottomWall(world, 4, retained, wall, max_vid, max_cid);
  for (auto& [id, row] : retained)
    for (unsigned k = 0; k < 4; ++k) row.sensor[k].xx += double(row.cell.v[k].id);
  Owned streamed = retained;
  wall.plane_normal.resize(wall.coords.size());
  for (size_t i = 0; i < wall.coords.size(); ++i)
    if (wall.coords[i].x == 0) wall.plane_normal[i] = {1, 0, 0};
  const std::vector<BLWallSpec> specs{{"WALL", 1e-3, 1.2, 0.017, 1.3, 60.0, 1e-6, 100.0}};
  auto frame = BuildBLWallFrame(wall, specs);
  frame.miter_scale.assign(wall.coords.size(), 1.2);  // Force the additional interior H9 point.
  BLMultiStitchOptions options;
  options.max_layers = 3;
  options.slip_plane_binding = {true, max_cid + 1};
  const auto full = ExtrudeAndStitchBLMultiLayer(world, retained, wall, frame, specs, max_vid, max_cid, options);
  REQUIRE(full.valid);
  options.retain_tets = false;
  const auto local = ExtrudeAndStitchBLMultiLayer(world, streamed, wall, frame, specs, max_vid, max_cid, options);
  REQUIRE(local.valid);
  CHECK(local.extrusion.tets.empty());
  CHECK(full.extrusion.tets.size() == local.generated_tets);
  CHECK(local.generated_tets > 3 * full.extrusion.prisms_built);
  CHECK(local.stitch.protection.cell_layer == full.stitch.protection.cell_layer);
  CHECK(local.stitch.protection.outer_skin_vertices == full.stitch.protection.outer_skin_vertices);
  CHECK(local.extrusion.vertex_layers == full.extrusion.vertex_layers);
  const auto bytes = [](Owned& rows) {
    std::vector<char> data;
    SU2Native3D::RecordStream encode(data);
    for (auto& entry : rows) encode(entry.second);
    return data;
  };
  CHECK(bytes(retained) == bytes(streamed));
  uint64_t slip = 0;
  for (const auto& entry : streamed)
    for (const auto& binding : entry.second.physical)
      slip += binding.present && binding.facet == options.slip_plane_binding.facet;
  CHECK(world.reduce(slip, CPassiveComm::Op::SUM) == 2 * 4 * options.max_layers);
  const auto count = world.reduce(uint64_t(local.stitch.inserted_bl_tets), CPassiveComm::Op::SUM);
  CHECK(count == local.generated_tets);
  CHECK(VerifyBLFirstHeights(world, streamed, wall, specs, local.stitch.protection, 0.10, &frame).passed);
}

TEST_CASE("One-time ownership audit agrees with the full directory on invalid inputs", "[BLMemory]") {
  World world;
  Owned clean;
  WallSurfaceMesh wall;
  Id max_vid = 0, max_cid = 0;
  MakeUnitCubeWithBottomWall(world, 4, clean, wall, max_vid, max_cid);
  auto compare = [&](const Owned& volume, bool expected) {
    std::string reason;
    SU2Native3D::Directory full(world), once(world);
    const bool built = full.Build(volume, reason);
    const bool valid = once.CheckOwnership(volume, reason);
    CHECK(built == expected);
    CHECK(valid == built);
    CHECK(reason.empty() == expected);
  };
  compare(clean, true);
  std::string reason;
  CHECK_FALSE(SU2Native3D::Directory(world).CheckOwnership(clean, reason, 1));
  for (int defect = 0; defect < 4; ++defect) {
    auto volume = clean;
    if (world.rank == 0) {
      auto& c = volume.begin()->second.cell;
      if (defect == 0) ++c.id;
      if (defect == 1) std::swap(c.v[0], c.v[1]);
      if (defect == 2) c.v[1] = c.v[0];
      if (defect == 3) c.v[0].p.x += 1.e-9;
    }
    compare(volume, false);
  }
  if (world.size > 1) {
    auto volume = clean;
    if (world.rank == 1) {
      auto row = volume.begin()->second;
      row.cell.id = 1;  // Cube (0,0,0) belongs to rank 0.
      volume.emplace(row.cell.id, row);
    }
    compare(volume, false);
    volume = clean;
    if (world.rank == 0)
      for (auto& entry : volume)
        for (auto& v : entry.second.cell.v)
          if (v.p.x == .5 && v.p.y == .5 && v.p.z == .5) v.p.x += 1.e-9;
    compare(volume, false);
  }
}

TEST_CASE("BL-3 H6 conforming pinch-out on concave corner and front-collision stop in narrow channel", "[NativeLocalBL3D]") {
  World world;
  // 1. 90-degree concave corner with spatially varying T_loc -> exercises prisms, pyramids, and single tets!
  {
    const auto corner = MakeConcaveCorner(8, 0.1);
    const std::vector<BLWallSpec> specs{{"CORNER", 5e-4, 1.2, 0.03, 1.3, 60.0, 1e-6, 100.0}};
    const auto frame = BuildBLWallFrame(corner, specs);
    const auto ext = ExtrudeBLMultiLayer(corner, frame, specs, 100000, 200000);
    REQUIRE(ext.valid);
    CHECK(ext.layers_built >= 6);
    CHECK(ext.prisms_built > 0);
    CHECK(ext.pyramids_built > 0);
    CHECK(ext.single_tets_built > 0);

    // Put extruded tets into distributed Owned and certify 100% topological conformity via Directory::Build!
    Owned stack;
    for (size_t i = 0; i < ext.tets.size(); ++i) {
      if (int(i % size_t(world.size)) != world.rank) continue;
      SU2Native3D::OwnedCell oc;
      oc.cell = ext.tets[i].cell;
      oc.sensor_present = true;
      stack.emplace(oc.cell.id, std::move(oc));
    }
    SU2Native3D::Directory dir(world);
    std::string reason;
    REQUIRE(dir.Build(stack, reason));
    CHECK(reason.empty());
  }

  // 2. Narrow facing-wall channel (gap = 0.01, requested T = 0.02, h0 = 2e-4, g = 1.2):
  //    both opposing fronts advance multiple layers and stop cleanly before colliding!
  {
    WallSurfaceMesh channel;
    AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.0, false, 0);   // bottom, z = 0, normal +z
    AppendPlate(channel, 6, 6, 0.0, 0.1, 0.0, 0.1, 0.01, true, 0);   // top, z = 0.01, normal -z
    const size_t half_nv = channel.coords.size() / 2;
    const std::vector<BLWallSpec> specs{{"CHAN", 2e-4, 1.2, 0.02, 1.3, 60.0, 1e-6, 100.0}};
    const auto frame = BuildBLWallFrame(channel, specs);
    const auto ext = ExtrudeBLMultiLayer(channel, frame, specs, 100000, 200000);
    REQUIRE(ext.valid);
    CHECK(ext.layers_built >= 5);

    double max_z_bot = 0.0, min_z_top = 1.0;
    for (size_t v = 0; v < half_nv; ++v) max_z_bot = std::max(max_z_bot, ext.outer_skin.coords[v].z);
    for (size_t v = half_nv; v < channel.coords.size(); ++v) min_z_top = std::min(min_z_top, ext.outer_skin.coords[v].z);
    CHECK(max_z_bot > 0.0015);
    CHECK(min_z_top < 0.0085);
    CHECK(max_z_bot < min_z_top);  // Zero front collision; clean gap left for H8 outer volume!
  }
}

TEST_CASE("BL-4 ONERA M6 WING3D real-geometry H1b/H6/H5/stitch/H9/Directory validation", "[.][NativeLocalBL3DM6]") {
  World world;
  const std::string mesh_path =
      "/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/"
      "dc17_18_completion_v1/staged57/m6_inputs/euler_original_force_seed_v1/m6.su2";
  std::ifstream in(mesh_path);
  REQUIRE(in.good());

  // 1. Parse m6.su2 (303,359 tets, 61,330 points, WING3D 38,800 triangles, SYMMETRY 8,094 triangles).
  std::vector<std::array<uint64_t, 4>> all_tets;
  std::vector<Point> all_pts;
  std::vector<std::array<uint64_t, 3>> wing_tris;
  std::unordered_set<uint64_t> sym_pts;
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("NELEM=", 0) == 0) {
      const size_t ne = std::stoull(line.substr(6));
      all_tets.resize(ne);
      for (size_t i = 0; i < ne; ++i) {
        int vtk = 0;
        uint64_t a, b, c, d, idx;
        in >> vtk >> a >> b >> c >> d >> idx;
        all_tets[i] = {a, b, c, d};
      }
    } else if (line.rfind("NPOIN=", 0) == 0) {
      const size_t np = std::stoull(line.substr(6));
      all_pts.resize(np);
      for (size_t i = 0; i < np; ++i) {
        double x, y, z;
        uint64_t idx;
        in >> x >> y >> z >> idx;
        all_pts[i] = {x, y, z};
      }
    } else if (line.rfind("MARKER_TAG=", 0) == 0) {
      std::string tag = line.substr(11);
      tag.erase(0, tag.find_first_not_of(" \t\r\n"));
      tag.erase(tag.find_last_not_of(" \t\r\n") + 1);
      std::string eline;
      std::getline(in, eline);
      const size_t me = std::stoull(eline.substr(eline.find('=') + 1));
      for (size_t i = 0; i < me; ++i) {
        int vtk = 0;
        uint64_t a, b, c;
        in >> vtk >> a >> b >> c;
        if (tag == "WING3D") wing_tris.push_back({a, b, c});
        else if (tag == "SYMMETRY") { sym_pts.insert(a); sym_pts.insert(b); sym_pts.insert(c); }
      }
    }
  }
  REQUIRE(all_pts.size() == 61330);
  REQUIRE(all_tets.size() == 303359);
  REQUIRE(wing_tris.size() == 38800);

  // 2. Build replicated WallSurfaceMesh for WING3D with fluid-pointing normals (verified against adjacent volume tet).
  //    Map each WING3D face to its opposite interior tet vertex so orientation is guaranteed into fluid!
  struct FKey3 {
    std::array<uint64_t, 3> v;
    bool operator==(const FKey3& o) const { return v == o.v; }
  };
  struct FKey3H {
    size_t operator()(const FKey3& k) const {
      uint64_t h = 14695981039346656037ULL;
      for (auto x : k.v) h = (h ^ x) * 1099511628211ULL;
      return size_t(h);
    }
  };
  auto mk3 = [](uint64_t a, uint64_t b, uint64_t c) {
    std::array<uint64_t, 3> k{a, b, c};
    std::sort(k.begin(), k.end());
    return FKey3{k};
  };
  std::unordered_map<FKey3, size_t, FKey3H> wing_map;
  wing_map.reserve(wing_tris.size() * 2);
  for (size_t i = 0; i < wing_tris.size(); ++i) wing_map.emplace(mk3(wing_tris[i][0], wing_tris[i][1], wing_tris[i][2]), i);

  std::vector<uint64_t> opp_vertex(wing_tris.size(), UINT64_MAX);
  for (size_t ti = 0; ti < all_tets.size(); ++ti) {
    const auto& t = all_tets[ti];
    const std::array<std::array<int, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    for (int f = 0; f < 4; ++f) {
      const auto it = wing_map.find(mk3(t[fidx[f][0]], t[fidx[f][1]], t[fidx[f][2]]));
      if (it != wing_map.end()) opp_vertex[it->second] = t[f];
    }
  }

  WallSurfaceMesh wall;
  for (size_t i = 0; i < wing_tris.size(); ++i) {
    REQUIRE(opp_vertex[i] != UINT64_MAX);
    auto tri = wing_tris[i];
    // Orient tri CCW as viewed from opp_vertex (so Orientation(a, b, c, opp) > 0 => normal points into fluid!).
    if (!(SU2Native3D::Orientation(all_pts[tri[0]], all_pts[tri[1]], all_pts[tri[2]], all_pts[opp_vertex[i]]) > 0)) {
      std::swap(tri[1], tri[2]);
    }
    std::array<uint32_t, 3> ltri{};
    for (int k = 0; k < 3; ++k) {
      const Id gid = Id(tri[k] + 1);
      auto it = wall.id_to_index.find(gid);
      if (it == wall.id_to_index.end()) {
        const uint32_t idx = uint32_t(wall.vertex_ids.size());
        wall.id_to_index.emplace(gid, idx);
        wall.vertex_ids.push_back(gid);
        wall.coords.push_back(all_pts[tri[k]]);
        // Pin wing-root vertices on SYMMETRY (y=0) to stay in the y=0 plane.
        wall.plane_normal.push_back(sym_pts.count(tri[k]) ? std::array<double, 3>{0.0, 1.0, 0.0}
                                                          : std::array<double, 3>{0.0, 0.0, 0.0});
        ltri[k] = idx;
      } else {
        ltri[k] = it->second;
      }
    }
    wall.triangles.push_back(ltri);
    wall.tri_spec.push_back(0);
  }
  REQUIRE(wall.coords.size() == 19506);

  // 3. Build distributed Owned volume mesh across all MPI ranks.
  Owned working;
  for (size_t ti = 0; ti < all_tets.size(); ++ti) {
    if (int(ti % size_t(world.size)) != world.rank) continue;
    const auto& t = all_tets[ti];
    SU2Native3D::OwnedCell oc;
    oc.cell.id = Id(ti + 1);
    oc.sensor_present = true;
    for (int k = 0; k < 4; ++k) {
      oc.cell.v[k] = {Id(t[k] + 1), all_pts[t[k]]};
      oc.sensor[k] = {100.0, 0.0, 0.0, 100.0, 0.0, 100.0};
    }
    if (!(SU2Native3D::Orientation(oc.cell.v[0].p, oc.cell.v[1].p, oc.cell.v[2].p, oc.cell.v[3].p) > 0)) {
      std::swap(oc.cell.v[1], oc.cell.v[2]);
    }
    const std::array<std::array<int, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
    for (int f = 0; f < 4; ++f) {
      const auto it = wing_map.find(mk3(oc.cell.v[fidx[f][0]].id - 1, oc.cell.v[fidx[f][1]].id - 1,
                                        oc.cell.v[fidx[f][2]].id - 1));
      if (it != wing_map.end()) {
        oc.physical[f].present = true;
        oc.physical[f].facet = Id(it->second + 1);
      }
    }
    working.emplace(oc.cell.id, std::move(oc));
  }

  // 4. H1b geometric wall frame on ONERA M6 WING3D (stage-0: h0=6.4e-5, g=1.2, T=0.01).
  const std::vector<BLWallSpec> stage0_specs{{"WING3D", 6.4e-5, 1.2, 0.01, 1.3, 60.0, 1e-6, 100.0}};
  const auto frame0 = BuildBLWallFrame(wall, stage0_specs);
  if (world.rank == 0) {
    const auto [tmin, tmax] = std::minmax_element(frame0.t_loc.begin(), frame0.t_loc.end());
    std::cout << "BL4_M6_FRAME convex_crease=" << frame0.convex_crease_vertices
              << " concave_crease=" << frame0.concave_crease_vertices
              << " curv_lim=" << frame0.curvature_limited_vertices
              << " corner_lim=" << frame0.corner_limited_vertices
              << " gap_lim=" << frame0.gap_limited_vertices
              << " t_loc=[" << *tmin << ", " << *tmax << "]" << std::endl;
  }

  // 5. H5 first-row extrusion (h0=6.4e-5) + StitchBLIntoVolume + Directory::Build + H9 height audit on M6!
  const Id p_base = Id(all_pts.size() + 10);
  const Id c_base = Id(all_tets.size() + 10);
  const auto ext_r1 = ExtrudeBLFirstRow(wall, frame0, stage0_specs, p_base, c_base);
  REQUIRE(ext_r1.valid);
  CHECK(ext_r1.tets.size() == 3 * wall.triangles.size());

  Owned working_r1 = working;
  const auto stitch_r1 = StitchBLIntoVolume(world, working_r1, wall, frame0, stage0_specs, ext_r1, 8.0);
  if (world.rank == 0) {
    std::cout << "BL4_M6_H5_STITCH valid=" << stitch_r1.valid
              << " non_pos_vol=" << stitch_r1.non_positive_volume_cells
              << " inserted_r0=" << stitch_r1.inserted_bl_tets
              << " reason=" << stitch_r1.reason << std::endl;
  }
  REQUIRE(stitch_r1.valid);
  SU2Native3D::Directory dir_r1(world);
  std::string reason;
  REQUIRE(dir_r1.Build(working_r1, reason));
  const auto audit_r1 = VerifyBLFirstHeights(world, working_r1, wall, stage0_specs, stitch_r1.protection, 0.10);
  if (world.rank == 0) {
    std::cout << "BL4_M6_H9_R1 passed=" << audit_r1.passed << " faces=" << audit_r1.total_wall_faces
              << " failed=" << audit_r1.failed_faces << " ratio=[" << audit_r1.min_ratio << ", "
              << audit_r1.max_ratio << "]" << std::endl;
  }
  CHECK(audit_r1.passed);
  CHECK(audit_r1.total_wall_faces == wall.triangles.size());
  CHECK(audit_r1.failed_faces == 0);

  // 6. H6 multi-layer extrusion on M6: stage-0 (h0=6.4e-5, ~19 layers) AND final RANS (h0=2e-6, ~38 layers)!
  const auto ext_s0 = ExtrudeBLMultiLayer(wall, frame0, stage0_specs, p_base, c_base, 32);
  REQUIRE(ext_s0.valid);
  if (world.rank == 0) {
    std::cout << "BL4_M6_H6_STAGE0 layers=" << ext_s0.layers_built << " tets=" << ext_s0.tets.size()
              << " prisms=" << ext_s0.prisms_built << " pyramids=" << ext_s0.pyramids_built
              << " single=" << ext_s0.single_tets_built
              << " stop_T=" << ext_s0.stopped_by_thickness
              << " stop_coll=" << ext_s0.stopped_by_collision
              << " stop_val=" << ext_s0.stopped_by_validity << std::endl;
  }
  // Certify 100% topological conformity of the full ~19-layer M6 BL stack across all 6 ranks via Directory::Build!
  {
    Owned stack_s0;
    for (size_t i = 0; i < ext_s0.tets.size(); ++i) {
      if (int(i % size_t(world.size)) != world.rank) continue;
      SU2Native3D::OwnedCell oc;
      oc.cell = ext_s0.tets[i].cell;
      oc.sensor_present = true;
      stack_s0.emplace(oc.cell.id, std::move(oc));
    }
    SU2Native3D::Directory dir_s0(world);
    REQUIRE(dir_s0.Build(stack_s0, reason));
  }

  // Final RANS h0=2e-6, g=1.2, T=0.01 (~38 layers)
  const std::vector<BLWallSpec> final_specs{{"WING3D", 2.0e-6, 1.2, 0.01, 1.3, 60.0, 1e-6, 100.0}};
  const auto frame_fin = BuildBLWallFrame(wall, final_specs);
  const auto ext_fin = ExtrudeBLMultiLayer(wall, frame_fin, final_specs, p_base, c_base, 48);
  REQUIRE(ext_fin.valid);
  if (world.rank == 0) {
    std::cout << "BL4_M6_H6_FINAL_2E6 layers=" << ext_fin.layers_built << " tets=" << ext_fin.tets.size()
              << " prisms=" << ext_fin.prisms_built << " pyramids=" << ext_fin.pyramids_built
              << " single=" << ext_fin.single_tets_built
              << " stop_T=" << ext_fin.stopped_by_thickness
              << " stop_coll=" << ext_fin.stopped_by_collision
              << " stop_val=" << ext_fin.stopped_by_validity << std::endl;
  }

  // 7. BL-5: Coupled multi-layer ExtrudeAndStitchBLMultiLayer (full 19-layer stage-0 stack stitched into real 303k-tet
  //    m6.su2 volume!) + Directory::Build + H9 + H7-protected H8 (CNativeLocalCore3D) outer volume pass!
  {
    BLMultiStitchOptions mopts;
    mopts.max_layers = 32;
    for (uint64_t sid : sym_pts) mopts.slip_plane_normals.emplace(Id(sid + 1), std::array<double, 3>{0.0, 1.0, 0.0});
    // Pin farfield vertices (distance > 5.0 from origin) to fixed displacement = 0.
    for (size_t i = 0; i < all_pts.size(); ++i) {
      const auto& p = all_pts[i];
      if (p.x * p.x + p.y * p.y + p.z * p.z > 25.0) mopts.fixed_boundary_ids.insert(Id(i + 1));
    }

    Owned working_multi = working;
    const auto ms = ExtrudeAndStitchBLMultiLayer(world, working_multi, wall, frame0, stage0_specs, p_base, c_base, mopts);
    if (world.rank == 0) {
      double max_h = 0.0;
      for (size_t v = 0; v < wall.coords.size(); ++v) {
        const auto& a = wall.coords[v];
        const auto& b = ms.extrusion.outer_skin.coords[v];
        max_h = std::max(max_h, std::hypot(b.x - a.x, b.y - a.y, b.z - a.z));
      }
      std::cout << "BL5_M6_MULTI_STITCH valid=" << ms.valid << " layers=" << ms.extrusion.layers_built
                << " bl_tets=" << ms.extrusion.tets.size() << " max_T=" << max_h
                << " non_pos_vol=" << ms.stitch.non_positive_volume_cells
                << " stop_T=" << ms.extrusion.stopped_by_thickness
                << " stop_coll=" << ms.extrusion.stopped_by_collision
                << " stop_val=" << ms.extrusion.stopped_by_validity
                << " reason=" << ms.reason << std::endl;
    }
    REQUIRE(ms.valid);
    REQUIRE(ms.stitch.non_positive_volume_cells == 0);
    SU2Native3D::Directory dir_multi(world);
    REQUIRE(dir_multi.Build(working_multi, reason));
    const auto audit_multi = VerifyBLFirstHeights(world, working_multi, wall, stage0_specs, ms.stitch.protection, 0.10);
    if (world.rank == 0) {
      std::cout << "BL5_M6_MULTI_H9 passed=" << audit_multi.passed << " faces=" << audit_multi.total_wall_faces
                << " failed=" << audit_multi.failed_faces << " ratio=[" << audit_multi.min_ratio << ", "
                << audit_multi.max_ratio << "]" << std::endl;
    }
    CHECK(audit_multi.passed);
    CHECK(audit_multi.failed_faces == 0);

    // H7 protection + H8 outer volume pass using CNativeLocalCore3D::Mesh!
    Owned bl_cells, outer_cells;
    for (auto& [cid, row] : working_multi) {
      if (ms.stitch.protection.IsProtectedCell(cid)) bl_cells.emplace(cid, std::move(row));
      else outer_cells.emplace(cid, std::move(row));
    }
    Id max_p = 0, max_c = 0;
    for (const auto& [cid, row] : working_multi) {
      max_c = std::max(max_c, cid);
      for (const auto& v : row.cell.v) max_p = std::max(max_p, v.id);
    }
    max_p = world.reduce<uint64_t>(max_p, CPassiveComm::Op::MAX);
    max_c = world.reduce<uint64_t>(max_c, CPassiveComm::Op::MAX);
    IdSequence pids(max_p, world.rank, world.size), cids(max_c, world.rank, world.size);
    Mesh outer_mesh(outer_cells, /*allow_border=*/true);
    const auto pstats = outer_mesh.RunPass(pids, outer_cells.size() * 4 + 1000, /*report=*/false);
    outer_mesh.WriteBack(outer_cells, cids);
    // Merge H7-protected BL cells back into adapted outer volume and verify 100% conformity + H9!
    for (auto& [cid, row] : bl_cells) outer_cells.emplace(cid, std::move(row));
    SU2Native3D::Directory dir_h8(world);
    REQUIRE(dir_h8.Build(outer_cells, reason));
    const auto audit_h8 = VerifyBLFirstHeights(world, outer_cells, wall, stage0_specs, ms.stitch.protection, 0.10);
    if (world.rank == 0) {
      std::cout << "BL5_M6_H8_OUTER splits=" << pstats.splits << " collapses=" << pstats.collapses
                << " swaps=" << pstats.face_swaps << " moves=" << pstats.moves
                << " h9_passed=" << audit_h8.passed << " h9_failed=" << audit_h8.failed_faces << std::endl;
    }
    CHECK(audit_h8.passed);
    CHECK(audit_h8.failed_faces == 0);
  }
}

namespace {

/*! Helper: build a fully physical-bound unit cube [0,1]^3 with marker 0 = bottom WALL (z=0), marker 1 = other 5 sides,
 *  distributed across world ranks, plus a real mapped PlanarReference / BoundaryParameterState. */
void MakeMappedCubeWithBottomWall(World& world, int n, Owned& working, WallSurfaceMesh& wall,
                                  std::shared_ptr<const SU2Native3D::PlanarReference>& reference,
                                  Id& max_vid, Id& max_cid,
                                  std::function<Point(int, int, int)> custom_pt = nullptr) {
  working.clear();
  wall = WallSurfaceMesh{};
  const auto vid_of = [&](int i, int j, int k) -> Id {
    return Id(1 + (k * (n + 1) + j) * (n + 1) + i);
  };
  const auto pt_of = [&](int i, int j, int k) -> Point {
    if (custom_pt) return custom_pt(i, j, k);
    return {double(i) / double(n), double(j) / double(n), double(k) / double(n)};
  };
  std::map<Id, SU2Native3D::Node> all_nodes;
  for (int k = 0; k <= n; ++k)
    for (int j = 0; j <= n; ++j)
      for (int i = 0; i <= n; ++i) all_nodes.emplace(vid_of(i, j, k), SU2Native3D::Node{vid_of(i, j, k), pt_of(i, j, k)});

  // Build all cells deterministically on every rank first so facets and BoundaryParameterState match globally.
  const std::array<std::array<int, 4>, 6> split6{{{0, 1, 3, 7}, {0, 1, 5, 7}, {0, 2, 3, 7},
                                                  {0, 2, 6, 7}, {0, 4, 5, 7}, {0, 4, 6, 7}}};
  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
  struct FullCell {
    SU2Native3D::OwnedCell oc;
    int owner;
  };
  std::vector<FullCell> all_cells;
  std::vector<SU2Native3D::Facet> facets;
  std::vector<SU2Native3D::SurfaceFace> surf_faces;
  std::map<Id, double> facet_errors;
  Id next_cid = 1, next_fid = 1;

  for (int k = 0; k < n; ++k) {
    for (int j = 0; j < n; ++j) {
      for (int i = 0; i < n; ++i) {
        const Id c[8]{vid_of(i, j, k),     vid_of(i + 1, j, k),     vid_of(i, j + 1, k),     vid_of(i + 1, j + 1, k),
                      vid_of(i, j, k + 1), vid_of(i + 1, j, k + 1), vid_of(i, j + 1, k + 1), vid_of(i + 1, j + 1, k + 1)};
        const Point p[8]{pt_of(i, j, k),     pt_of(i + 1, j, k),     pt_of(i, j + 1, k),     pt_of(i + 1, j + 1, k),
                         pt_of(i, j, k + 1), pt_of(i + 1, j, k + 1), pt_of(i, j + 1, k + 1), pt_of(i + 1, j + 1, k + 1)};
        const int owner = (i * world.size) / n;
        for (int s = 0; s < 6; ++s) {
          SU2Native3D::OwnedCell oc;
          oc.cell.id = next_cid++;
          oc.sensor_present = true;
          for (int q = 0; q < 4; ++q) {
            oc.cell.v[q] = {c[split6[s][q]], p[split6[s][q]]};
            oc.sensor[q] = {16.0, 0.0, 0.0, 16.0, 0.0, 16.0};  // h = 0.25 isotropic
          }
          if (!(SU2Native3D::Orientation(oc.cell.v[0].p, oc.cell.v[1].p, oc.cell.v[2].p, oc.cell.v[3].p) > 0))
            std::swap(oc.cell.v[2], oc.cell.v[3]);
          // Detect boundary faces of the cube [0,1]^3.
          for (unsigned f = 0; f < 4; ++f) {
            unsigned a = fidx[f][0], b = fidx[f][1], d = fidx[f][2];
            const Point& pa = oc.cell.v[a].p;
            const Point& pb = oc.cell.v[b].p;
            const Point& pd = oc.cell.v[d].p;
            const bool on_z0 = (pa.z == 0.0 && pb.z == 0.0 && pd.z == 0.0);
            const bool on_z1 = (pa.z == 1.0 && pb.z == 1.0 && pd.z == 1.0);
            const bool on_x0 = (pa.x == 0.0 && pb.x == 0.0 && pd.x == 0.0);
            const bool on_x1 = (pa.x == 1.0 && pb.x == 1.0 && pd.x == 1.0);
            const bool on_y0 = (pa.y == 0.0 && pb.y == 0.0 && pd.y == 0.0);
            const bool on_y1 = (pa.y == 1.0 && pb.y == 1.0 && pd.y == 1.0);
            if (!(on_z0 || on_z1 || on_x0 || on_x1 || on_y0 || on_y1)) continue;
            // Outward orientation: Orientation(a, b, d, opp) < 0.
            if (!(SU2Native3D::Orientation(oc.cell.v[a].p, oc.cell.v[b].p, oc.cell.v[d].p, oc.cell.v[f].p) < 0))
              std::swap(b, d);
            const Id fid = next_fid++;
            const int marker = on_z0 ? 0 : 1;
            oc.physical[f].present = true;
            oc.physical[f].facet = fid;
            facets.push_back({fid, marker, {oc.cell.v[a], oc.cell.v[b], oc.cell.v[d]}});
            surf_faces.push_back({{oc.cell.v[a].id, oc.cell.v[b].id, oc.cell.v[d].id}, fid});
            facet_errors.emplace(fid, 1e-12);
          }
          all_cells.push_back({std::move(oc), owner});
        }
      }
    }
  }

  for (auto& fc : all_cells) {
    if (fc.owner == world.rank) working.emplace(fc.oc.cell.id, std::move(fc.oc));
  }
  max_vid = vid_of(n, n, n);
  max_cid = next_cid;

  // Build WallSurfaceMesh for bottom wall (z = 0, marker 0) with fluid-pointing normals (+z).
  for (const auto& fac : facets) {
    if (fac.marker != 0) continue;
    // Outward normal of z=0 is -z; swap (1,2) so wall normal points into fluid (+z).
    const SU2Native3D::Node tri[3]{fac.v[0], fac.v[2], fac.v[1]};
    std::array<uint32_t, 3> ltri{};
    for (int q = 0; q < 3; ++q) {
      auto it = wall.id_to_index.find(tri[q].id);
      if (it == wall.id_to_index.end()) {
        const uint32_t idx = uint32_t(wall.vertex_ids.size());
        wall.id_to_index.emplace(tri[q].id, idx);
        wall.vertex_ids.push_back(tri[q].id);
        wall.coords.push_back(tri[q].p);
        wall.plane_normal.push_back({0.0, 0.0, 0.0});
        ltri[q] = idx;
      } else {
        ltri[q] = it->second;
      }
    }
    wall.triangles.push_back(ltri);
    wall.tri_spec.push_back(0);
  }

  // Build real mapped PlanarReference + BoundaryParameterState with EntityGeometry.
  auto def = std::make_shared<SU2Native3D::PlanarReference>(facets);
  auto mapped = std::make_shared<SU2NativeGeometry::MappedFacetReference>(def, facet_errors, 71, SIZE_MAX, false);
  SU2NativeGeometry::AtlasBudget budget;
  budget.maximum_bytes = 512ULL * 1024ULL * 1024ULL;
  budget.maximum_work = SIZE_MAX / 4;
  budget.maximum_integer_bits = SIZE_MAX / 4;
  SU2NativeGeometry::MobilityPolicy policy;
  std::string reason;
  REQUIRE(mapped->BuildMobilityPolicy(45.0, {{0, 2}, {1, 2}}, policy, budget, reason));
  SU2Native3D::BoundaryPoints bpts;
  for (const auto& sf : surf_faces) {
    for (Id pid : sf.v) {
      if (!bpts.count(pid)) bpts.emplace(pid, SU2Native3D::BoundaryPoint{all_nodes.at(pid), mapped->Vertex(pid)});
    }
  }
  const SU2Native3D::BoundaryParameterState initial(mapped, bpts, surf_faces, 1, budget.maximum_bytes, 0, {}, policy,
                                                    &budget);
  const auto entity = initial.WithEntityGeometry(1e-4, budget, budget.maximum_bytes);
  reference = SU2Native3D::PlanarReference::WithParameters(def, entity);
}

WallSurfaceMesh CollectWallFaces(World& world, const Owned& working, const SU2Native3D::PlanarReference& ref,
                                 int wall_marker) {
  const std::array<std::array<unsigned, 3>, 4> fidx{{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}}};
  struct PT { uint64_t ids[3]; double c[9]; };
  std::vector<PT> loc;
  for (const auto& [cid, row] : working) {
    const auto& v = row.cell.v;
    for (unsigned f = 0; f < 4; ++f) {
      if (!row.physical[f].present || ref.Get(row.physical[f].facet).marker != wall_marker) continue;
      unsigned a = fidx[f][0], b = fidx[f][1], c = fidx[f][2];
      if (!(SU2Native3D::Orientation(v[a].p, v[b].p, v[c].p, v[f].p) > 0)) std::swap(b, c);
      loc.push_back({{v[a].id, v[b].id, v[c].id},
                     {v[a].p.x, v[a].p.y, v[a].p.z, v[b].p.x, v[b].p.y, v[b].p.z, v[c].p.x, v[c].p.y, v[c].p.z}});
    }
  }
  std::vector<PT> all = loc;
  if (world.size > 1) {
#ifdef HAVE_MPI
    int lb = int(loc.size() * sizeof(PT));
    std::vector<int> cnt(world.size, 0), dsp(world.size, 0);
    MPI_Allgather(&lb, 1, MPI_INT, cnt.data(), 1, MPI_INT, world.comm);
    int tb = 0;
    for (int r = 0; r < world.size; ++r) { dsp[r] = tb; tb += cnt[r]; }
    all.resize(size_t(tb) / sizeof(PT));
    MPI_Allgatherv(loc.data(), lb, MPI_BYTE, all.data(), cnt.data(), dsp.data(), MPI_BYTE, world.comm);
#endif
  }
  std::sort(all.begin(), all.end(), [](const PT& a, const PT& b) {
    return std::tie(a.ids[0], a.ids[1], a.ids[2]) < std::tie(b.ids[0], b.ids[1], b.ids[2]);
  });
  WallSurfaceMesh wall;
  for (const auto& pt : all) {
    std::array<uint32_t, 3> ltri{};
    for (int q = 0; q < 3; ++q) {
      const Id gid = Id(pt.ids[q]);
      auto it = wall.id_to_index.find(gid);
      if (it == wall.id_to_index.end()) {
        const uint32_t idx = uint32_t(wall.vertex_ids.size());
        wall.id_to_index.emplace(gid, idx);
        wall.vertex_ids.push_back(gid);
        wall.coords.push_back({pt.c[3 * q], pt.c[3 * q + 1], pt.c[3 * q + 2]});
        wall.plane_normal.push_back({0.0, 0.0, 0.0});
        ltri[q] = idx;
      } else {
        ltri[q] = it->second;
      }
    }
    wall.triangles.push_back(ltri);
    wall.tri_spec.push_back(0);
  }
  return wall;
}

}  // namespace

TEST_CASE("BL first height uses the nearest sample even outside the first voxel ring", "[NativeLocalBL3D]") {
  WallSurfaceMesh wall;
  AppendPlate(wall, 1, 1, 0, 1, 0, 1, 0, false, 0);
  std::vector<BLWallSpec> specs{{"WALL", 0.002, 1.35, 0.015}};
  specs.front().h0_max = 0.01;
  // The farther corner is in the searched ring of width sqrt(2). The nearer sample is two voxels away.
  const std::vector<WallH0Sample> samples{{{2.8, 2.8, 2.8}, 0.002}, {{0.5, 0.5, 2.85}, 0.004}};
  const std::vector<double> altitude(wall.coords.size(), 0.01);
  const auto free = BuildBLWallFrame(wall, specs, &samples);
  const auto capped = BuildBLWallFrame(wall, specs, &samples, &altitude);
  for (size_t i = 0; i < wall.coords.size(); ++i) {
    CHECK(free.h0_loc[i] == 0.004);
    CHECK(capped.h0_loc[i] == 0.35 * altitude[i]);
    CHECK(capped.rows[i] > free.rows[i]);
  }
}

TEST_CASE("BL-6 Option 1 Strip & Re-extrude: Event 1 -> RANS metric change -> Event 2 surface re-adapt & H9 (MPI)",
          "[NativeLocalBL3D]") {
  World world;
  ClearBLFreeBaseCache();

  const double tiny = std::nextafter(0.0, -1.0);
  const auto p = CanonicalBLPoint({tiny, -tiny, -1e-300});
  REQUIRE(p.x == 0.0);
  REQUIRE_FALSE(std::signbit(p.x));
  REQUIRE(p.y == 0.0);
  REQUIRE(p.z == -1e-300);

  // 1. Event 1: build mapped distributed unit cube (n=3 -> 162 tets, 18 WALL faces) & snapshot BLFreeBase.
  Owned working_e1;
  WallSurfaceMesh wall_e1;
  std::shared_ptr<const SU2Native3D::PlanarReference> ref_e1;
  Id max_vid = 0, max_cid = 0;
  MakeMappedCubeWithBottomWall(world, 3, working_e1, wall_e1, ref_e1, max_vid, max_cid);
  REQUIRE(wall_e1.triangles.size() == 18);
  REQUIRE(ref_e1->Mapped());

  const std::vector<BLWallSpec> specs{{"WALL", 2.0e-3, 1.35, 0.015, 1.4, 60.0, 1e-4, 10.0}};
  const std::unordered_map<int, uint32_t> marker_to_spec{{0, 0}};

  // Save BLFreeBase both in-memory and to a disk sidecar to verify isolated-restart round-trip!
  BLFreeBase snap;
  snap.working = working_e1;
  snap.reference = ref_e1;
  snap.wall_faces = wall_e1.triangles.size();
  StoreBLFreeBase(*ref_e1, world.size, world.rank, snap);

  const std::string sidecar = "/tmp/su2_bl6_unit_test_base_" + std::to_string(world.size) + ".native_bl_base";
  std::string io_reason;
  REQUIRE(WriteBLFreeBase(world, sidecar, snap, io_reason));

  // Extrude Event 1 multi-layer BL and verify Directory::Build + H9 100%.
  const auto frame_e1 = BuildBLWallFrame(wall_e1, specs);
  BLMultiStitchOptions mopts;
  mopts.max_layers = 10;
  const auto ms_e1 = ExtrudeAndStitchBLMultiLayer(world, working_e1, wall_e1, frame_e1, specs,
                                                  max_vid + 10, max_cid + 10, mopts);
  REQUIRE(ms_e1.valid);
  REQUIRE(ms_e1.stitch.non_positive_volume_cells == 0);
  REQUIRE(ms_e1.extrusion.layers_built >= 4);
  {
    SU2Native3D::Directory dir1(world);
    std::string reason;
    REQUIRE(dir1.Build(working_e1, reason));
    const auto audit1 = VerifyBLFirstHeights(world, working_e1, wall_e1, specs, ms_e1.stitch.protection, 0.10);
    CHECK(audit1.passed);
    CHECK(audit1.failed_faces == 0);
    CHECK(audit1.total_wall_faces == 18);
  }

  // 2. Inject Cycle 1 RANS metric onto Event 1 BL mesh:
  //    - Huge wall-normal shear eigenvalue lambda_z = 1e6 inside z <= T (must be stripped, NOT leaked!)
  //    - ~2.2x finer tangential metric on WALL (h_tan = 0.145 -> lambda_x = lambda_y = 48.0 vs initial 9.0)
  for (auto& [cid, row] : working_e1) {
    row.sensor_present = true;
    for (unsigned k = 0; k < 4; ++k) {
      const double z = row.cell.v[k].p.z;
      if (z <= 0.025) {
        row.sensor[k] = {48.0, 0.0, 0.0, 48.0, 0.0, 1.0e6};
      } else {
        row.sensor[k] = {9.0, 0.0, 0.0, 9.0, 0.0, 9.0};
      }
    }
  }

  // 3. Event 2 (Approach 1B via disk sidecar reload): read BLFreeBase from disk, project Cycle 1 RANS metric,
  //    adapt WALL surface + volume with StateSurfaceGeometry, rebuild BoundaryParameterState, re-extrude BL + H8!
  BLFreeBase reloaded;
  REQUIRE(ReadBLFreeBase(world, sidecar, ref_e1, 512ULL * 1024ULL * 1024ULL, reloaded, io_reason));
  REQUIRE(reloaded.Valid());
  {
    const auto same_partition = [](const Owned& a, const Owned& b) {
      return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const auto& x, const auto& y) {
               return x.first == y.first;
             });
    };
    CHECK(same_partition(snap.working, reloaded.working));
    constexpr size_t ceiling = 512ULL * 1024 * 1024;
    BLFreeBase legacy, changed;
    // Both formats have a 48-byte header and 80-byte records. Only the reader root opens the file.
    auto header = [&](uint32_t version, uint32_t ranks) {
      if (world.rank != 0) return;
      std::fstream f(sidecar, std::ios::in | std::ios::out | std::ios::binary);
      f.seekp(8);
      f.write(reinterpret_cast<const char*>(&version), sizeof(version));
      f.write(reinterpret_cast<const char*>(&ranks), sizeof(ranks));
      CHECK(f.good());
    };
    header(1, 0);
    REQUIRE(ReadBLFreeBase(world, sidecar, ref_e1, ceiling, legacy, io_reason));
    header(2, uint32_t(world.size + 1));
    REQUIRE(ReadBLFreeBase(world, sidecar, ref_e1, ceiling, changed, io_reason));
    CHECK(same_partition(legacy.working, changed.working));
    SU2Native3D::Directory dir(world);
    REQUIRE(dir.Build(changed.working, io_reason));

    header(2, uint32_t(world.size));
    if (world.rank == 0) {
      std::fstream f(sidecar, std::ios::in | std::ios::out | std::ios::binary);
      uint64_t vertices = 0;
      f.seekg(24);
      f.read(reinterpret_cast<char*>(&vertices), sizeof(vertices));
      const uint32_t invalid = uint32_t(world.size);
      f.seekp(48 + vertices * 80 + 76);
      f.write(reinterpret_cast<const char*>(&invalid), sizeof(invalid));
      CHECK(f.good());
    }
    CHECK_FALSE(ReadBLFreeBase(world, sidecar, ref_e1, ceiling, changed, io_reason));
    CHECK_FALSE(io_reason.empty());
    CHECK(same_partition(legacy.working, changed.working));
    REQUIRE(WriteCachedBLFreeBase(world, *ref_e1, sidecar, io_reason));
    REQUIRE(ReadBLFreeBase(world, sidecar, ref_e1, ceiling, changed, io_reason));
    CHECK(same_partition(snap.working, changed.working));
    CHECK_FALSE(ReadBLFreeBase(world, sidecar, ref_e1, 47, changed, io_reason));
    CHECK_FALSE(io_reason.empty());
    CHECK(same_partition(snap.working, changed.working));
  }
  {
    SU2Native3D::Directory dir_reload(world);
    std::string reason;
    REQUIRE(dir_reload.Build(reloaded.working, reason));
  }

  // Compare the normalization with the same base and donors, including cells owned by other ranks.
  {
    const auto altitudes = WallVertexAltitudes(world, reloaded.working, wall_e1);
    REQUIRE(altitudes.size() == wall_e1.vertex_ids.size());
    CHECK(*std::min_element(altitudes.begin(), altitudes.end()) > 0.15);
    CHECK(*std::max_element(altitudes.begin(), altitudes.end()) < 0.34);
    auto limits = specs;
    limits.front().h0_max = 0.01;
    std::vector<WallH0Sample> samples;
    for (const auto& p : wall_e1.coords) samples.push_back({p, limits.front().h0});
    constexpr double target = 200.0;
    auto project = [&](Owned& cells, const std::vector<WallH0Sample>* heights) {
      return ProjectMetricOntoBLFreeBase(world, working_e1, cells, *reloaded.reference, marker_to_spec, limits,
                                         target, 0.0, false, 0.0, heights);
    };
    auto nominal = reloaded.working, sampled = nominal;
    const auto fixed = project(nominal, nullptr);
    const auto equivalent = project(sampled, &samples);
    REQUIRE(fixed.valid);
    REQUIRE(equivalent.valid);
    CHECK(fixed.sensor_scale_alpha == equivalent.sensor_scale_alpha);
    CHECK(fixed.predicted_total_points == equivalent.predicted_total_points);
    bool same = true;
    for (const auto& [id, row] : nominal) {
      const auto& other = sampled.at(id);
      for (unsigned k = 0; k < 4; ++k) {
        const auto& a = row.sensor[k];
        const auto& b = other.sensor[k];
        same &= std::tie(a.xx, a.xy, a.xz, a.yy, a.yz, a.zz) == std::tie(b.xx, b.xy, b.xz, b.yy, b.yz, b.zz);
      }
    }
    CHECK(same);
    for (auto& sample : samples) sample.h0 *= 2.0;
    sampled = reloaded.working;
    const auto taller = project(sampled, &samples);
    REQUIRE(taller.valid);
    CHECK(taller.sensor_scale_alpha > fixed.sensor_scale_alpha);
    CHECK(std::abs(fixed.predicted_total_points - target) <= 1e-3 * target);
    CHECK(std::abs(taller.predicted_total_points - target) <= 1e-3 * target);
  }

  const auto proj = ProjectMetricOntoBLFreeBase(world, working_e1, reloaded.working, *reloaded.reference,
                                                marker_to_spec, specs, /*target_points=*/0.0);
  REQUIRE(proj.valid);
  CHECK(proj.p1_hits > 0);
  CHECK(proj.column_hits > 0);

  // Verify normal eigenvalue leak (1e6) was stripped while tangential shock metric (~156) was preserved!
  double max_wall_lzz = 0.0, max_wall_lxx = 0.0;
  for (const auto& [cid, row] : reloaded.working) {
    for (unsigned k = 0; k < 4; ++k) {
      if (row.cell.v[k].p.z == 0.0) {
        max_wall_lzz = std::max(max_wall_lzz, row.sensor[k].zz);
        max_wall_lxx = std::max(max_wall_lxx, row.sensor[k].xx);
      }
    }
  }
  max_wall_lzz = world.reduce<double>(max_wall_lzz, CPassiveComm::Op::MAX);
  max_wall_lxx = world.reduce<double>(max_wall_lxx, CPassiveComm::Op::MAX);
  CHECK(max_wall_lzz < 5000.0);   // 1e6 normal BL eigenvalue stripped!
  CHECK(max_wall_lxx > 40.0);     // 48.0 tangential metric preserved!

  // Real surface + volume adaptation on the reloaded BL-free base using StateSurfaceGeometry!
  SU2NativeGeometry::AtlasBudget sbudget;
  sbudget.maximum_bytes = 512ULL * 1024ULL * 1024ULL;
  sbudget.maximum_work = SIZE_MAX / 4;
  sbudget.maximum_integer_bits = SIZE_MAX / 4;
  StateSurfaceGeometry surf_geom(reloaded.reference, sbudget);
  Id pmax = 0, cmax = 0;
  for (const auto& [cid, row] : reloaded.working) {
    cmax = std::max(cmax, cid);
    for (const auto& v : row.cell.v) pmax = std::max(pmax, v.id);
  }
  pmax = world.reduce<uint64_t>(pmax, CPassiveComm::Op::MAX);
  cmax = world.reduce<uint64_t>(cmax, CPassiveComm::Op::MAX);
  IdSequence pids_s(pmax, world.rank, world.size), cids_s(cmax, world.rank, world.size);

  MemoryBudget mbudget{512ULL * 1024ULL * 1024ULL, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  auto meeting = MeetBorderPoints(world, reloaded.working, mbudget, 0, false);

  CoreOptions copts;
  copts.surface_splits = true;
  copts.wall_collapses = true;
  copts.surface_collapses = true;
  copts.distance_error_cut = true;
  Mesh surf_mesh(reloaded.working, world.size > 1);
  surf_mesh.MarkBorderSurface(meeting);
  const auto sstats = surf_mesh.RunPass(pids_s, reloaded.working.size() * 8 + 1000, /*report=*/false, copts, &surf_geom);
  surf_mesh.WriteBack(reloaded.working, cids_s);
  const uint64_t total_surf_splits = world.reduce<uint64_t>(uint64_t(surf_geom.Splits()), CPassiveComm::Op::SUM);
  CHECK(total_surf_splits > 0);
  if (world.size > 1) surf_geom.Exchange(world, mbudget, 0);

  const auto rebuilt_surf = BuildSurfaceState(world, reloaded.working, surf_geom, mbudget, 0);
  REQUIRE(rebuilt_surf.state != nullptr);
  auto ref_e2 = reloaded.reference->WithParameterState(rebuilt_surf.state);
  REQUIRE(ref_e2->Mapped());

  const WallSurfaceMesh wall_e2 = CollectWallFaces(world, reloaded.working, *ref_e2, 0);
  CHECK(wall_e2.triangles.size() > wall_e1.triangles.size());  // Surface genuinely re-adapted!

  // Re-extrude a fresh multi-layer BL on the re-adapted Event 2 wall surface + H8 outer pass!
  Id pmax2 = 0, cmax2 = 0;
  for (const auto& [cid, row] : reloaded.working) {
    cmax2 = std::max(cmax2, cid);
    for (const auto& v : row.cell.v) pmax2 = std::max(pmax2, v.id);
  }
  pmax2 = world.reduce<uint64_t>(pmax2, CPassiveComm::Op::MAX);
  cmax2 = world.reduce<uint64_t>(cmax2, CPassiveComm::Op::MAX);
  const auto frame_e2 = BuildBLWallFrame(wall_e2, specs);
  const auto ms_e2 = ExtrudeAndStitchBLMultiLayer(world, reloaded.working, wall_e2, frame_e2, specs,
                                                  pmax2 + 10, cmax2 + 10, mopts);
  REQUIRE(ms_e2.valid);
  REQUIRE(ms_e2.stitch.non_positive_volume_cells == 0);
  REQUIRE(ms_e2.extrusion.layers_built >= 4);

  // H7-protected H8 outer volume pass.
  Owned bl2, outer2;
  for (auto& [cid, row] : reloaded.working) {
    if (ms_e2.stitch.protection.IsProtectedCell(cid)) bl2.emplace(cid, std::move(row));
    else outer2.emplace(cid, std::move(row));
  }
  Id pmax3 = 0, cmax3 = 0;
  for (const auto& [cid, row] : reloaded.working) {
    cmax3 = std::max(cmax3, cid);
    for (const auto& v : row.cell.v) pmax3 = std::max(pmax3, v.id);
  }
  pmax3 = world.reduce<uint64_t>(pmax3, CPassiveComm::Op::MAX);
  cmax3 = world.reduce<uint64_t>(cmax3, CPassiveComm::Op::MAX);
  IdSequence pids_h8(pmax3, world.rank, world.size), cids_h8(cmax3, world.rank, world.size);
  Mesh h8_mesh(outer2, /*allow_border=*/true);
  h8_mesh.RunPass(pids_h8, outer2.size() * 4 + 500, /*report=*/false);
  h8_mesh.WriteBack(outer2, cids_h8);
  for (auto& [cid, row] : bl2) outer2.emplace(cid, std::move(row));

  SU2Native3D::Directory dir_e2(world);
  std::string reason_e2;
  REQUIRE(dir_e2.Build(outer2, reason_e2));
  const auto audit_e2 = VerifyBLFirstHeights(world, outer2, wall_e2, specs, ms_e2.stitch.protection, 0.10);
  CHECK(audit_e2.passed);
  CHECK(audit_e2.failed_faces == 0);
  CHECK(audit_e2.total_wall_faces == wall_e2.triangles.size());
  CHECK(audit_e2.min_ratio >= 0.9);
  CHECK(audit_e2.max_ratio <= 1.1);

  // 4. Secondary fallback (Approach 1A): topological StripBLFromVolume on Event 1 BL mesh -> conforming & re-extrudable!
  const auto stripped = StripBLFromVolume(world, working_e1, *ref_e1, marker_to_spec, specs);
  REQUIRE(stripped.valid);
  CHECK(stripped.removed_bl_cells > 0);
  CHECK(stripped.inverted_outer_cells == 0);
  {
    SU2Native3D::Directory dir_strip(world);
    std::string reason_s;
    REQUIRE(dir_strip.Build(working_e1, reason_s));
  }

  if (world.rank == 0) std::remove(sidecar.c_str());
  ClearBLFreeBaseCache();
}

TEST_CASE("Mode S opt-in 2D surface edge-swap relieves obtuse angles and aligns anisotropic metric (MPI)",
          "[NativeLocalBL3D]") {
  World world;
  Owned working_base;
  WallSurfaceMesh wall_base;
  std::shared_ptr<const SU2Native3D::PlanarReference> ref_base;
  Id max_vid = 0, max_cid = 0;
  // 6x6x6 mapped unit cube with vertex (i=2, j=1, k=0) shifted strictly inside rank 0 toward the diagonal
  // (1/6, 1/6) -- (2/6, 2/6), creating an obtuse (~164 deg) interior wall triangle while keeping all 3D tets positive
  // and keeping BoundaryParameterState 100% consistent with the perturbed coordinates.
  auto custom_pt = [](int i, int j, int k) -> Point {
    if (k == 0 && i == 2 && j == 1) return {0.262, 0.238, 0.0};
    return {double(i) / 6.0, double(j) / 6.0, double(k) / 6.0};
  };
  MakeMappedCubeWithBottomWall(world, 6, working_base, wall_base, ref_base, max_vid, max_cid, custom_pt);
  REQUIRE(ref_base->Mapped());

  // Set an anisotropic metric stretched along (-1, 1) (AR = 6) so flipping (1,1) -> (-1,1) also improves Q_M.
  for (auto& [cid, row] : working_base) {
    for (unsigned k = 0; k < 4; ++k) {
      row.sensor[k] = {18.5, 17.5, 0.0, 18.5, 0.0, 16.0};
    }
  }

  auto max_wall_angle_deg = [&](const Owned& mesh, const SU2Native3D::PlanarReference& ref) -> double {
    double loc_max = 0.0;
    constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
    for (const auto& [cid, row] : mesh) {
      for (unsigned f = 0; f < 4; ++f) {
        if (!row.physical[f].present || ref.Get(row.physical[f].facet).marker != 0) continue;
        Point tri[3];
        unsigned t = 0;
        for (unsigned k = 0; k < 4; ++k)
          if (k != f) tri[t++] = row.cell.v[k].p;
        for (unsigned k = 0; k < 3; ++k) {
          const auto& a = tri[k];
          const auto& b = tri[(k + 1) % 3];
          const auto& c = tri[(k + 2) % 3];
          const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
          const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
          const double lu = std::sqrt(ux * ux + uy * uy + uz * uz);
          const double lv = std::sqrt(vx * vx + vy * vy + vz * vz);
          if (lu > 0.0 && lv > 0.0) {
            const double cs = std::max(-1.0, std::min(1.0, (ux * vx + uy * vy + uz * vz) / (lu * lv)));
            loc_max = std::max(loc_max, std::acos(cs) * kRadToDeg);
          }
        }
      }
    }
    return world.reduce<double>(loc_max, CPassiveComm::Op::MAX);
  };

  const double initial_max_ang = max_wall_angle_deg(working_base, *ref_base);
  REQUIRE(initial_max_ang > 155.0);

  // Verify every initial tet has positive volume after perturbation.
  for (const auto& [cid, row] : working_base) {
    REQUIRE(SU2Native3D::Orientation(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p) > 0);
  }

  // Case 1: Default (enable_surface_swap = false) -> zero surface skin edits, obtuse angle untouched!
  {
    Owned working_off = working_base;
    SU2NativeGeometry::AtlasBudget sbudget;
    sbudget.maximum_bytes = 256ULL * 1024ULL * 1024ULL;
    sbudget.maximum_work = SIZE_MAX / 4;
    sbudget.maximum_integer_bits = SIZE_MAX / 4;
    StateSurfaceGeometry surf_geom(ref_base, sbudget);
    MemoryBudget mbudget{256ULL * 1024ULL * 1024ULL, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    auto meeting = MeetBorderPoints(world, working_off, mbudget, 0, false);
    IdSequence pids(max_vid, world.rank, world.size), cids(max_cid, world.rank, world.size);
    CoreOptions copts;
    copts.enable_surface_swap = false;
    Mesh mesh_off(working_off, world.size > 1);
    mesh_off.MarkBorderSurface(meeting);
    mesh_off.RunPass(pids, working_off.size() * 4 + 500, /*report=*/false, copts, &surf_geom);
    mesh_off.WriteBack(working_off, cids);
    const uint64_t edits_off = world.reduce<uint64_t>(uint64_t(surf_geom.SkinEdits()), CPassiveComm::Op::SUM);
    CHECK(edits_off == 0);
    CHECK(max_wall_angle_deg(working_off, *ref_base) == Approx(initial_max_ang));
  }

  // Case 2: Opt-in (enable_surface_swap = true) -> flips obtuse/misaligned surface diagonals, preserves conformity & state!
  {
    Owned working_on = working_base;
    SU2NativeGeometry::AtlasBudget sbudget;
    sbudget.maximum_bytes = 256ULL * 1024ULL * 1024ULL;
    sbudget.maximum_work = SIZE_MAX / 4;
    sbudget.maximum_integer_bits = SIZE_MAX / 4;
    StateSurfaceGeometry surf_geom(ref_base, sbudget);
    MemoryBudget mbudget{256ULL * 1024ULL * 1024ULL, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    auto meeting = MeetBorderPoints(world, working_on, mbudget, 0, false);
    IdSequence pids(max_vid, world.rank, world.size), cids(max_cid, world.rank, world.size);
    CoreOptions copts;
    copts.enable_surface_swap = true;
    Mesh mesh_on(working_on, world.size > 1);
    mesh_on.MarkBorderSurface(meeting);
    mesh_on.RunPass(pids, working_on.size() * 4 + 500, /*report=*/false, copts, &surf_geom);
    mesh_on.WriteBack(working_on, cids);

    const uint64_t edits_on = world.reduce<uint64_t>(uint64_t(surf_geom.SkinEdits()), CPassiveComm::Op::SUM);
    CHECK(edits_on > 0);
    const double after_max_ang = max_wall_angle_deg(working_on, *ref_base);
    CHECK(after_max_ang < initial_max_ang - 15.0);

    for (const auto& [cid, row] : working_on) {
      REQUIRE(SU2Native3D::Orientation(row.cell.v[0].p, row.cell.v[1].p, row.cell.v[2].p, row.cell.v[3].p) > 0);
    }
    SU2Native3D::Directory dir(world);
    std::string reason;
    REQUIRE(dir.Build(working_on, reason));

    if (world.size > 1) surf_geom.Exchange(world, mbudget, 0);
    const auto rebuilt = BuildSurfaceState(world, working_on, surf_geom, mbudget, 0, /*report=*/false,
                                           /*skin_edits_reduced=*/true);
    REQUIRE(rebuilt.state != nullptr);
    auto ref_after = ref_base->WithParameterState(rebuilt.state);
    REQUIRE(ref_after->Mapped());
  }
}

TEST_CASE("CAD-2A symmetry-plane normal accumulation: Cartesian, oblique, perturbed, permuted, and multi-plane limit",
          "[NativeLocalBL3D][CAD2A]") {
  struct SymTetFace {
    Point a, b, c, opp;
  };
  auto accumulate_cad2a = [](const std::vector<SymTetFace>& faces) -> std::array<double, 3> {
    std::array<double, 3> acc{0.0, 0.0, 0.0};
    for (const auto& f : faces) {
      Point pa = f.a, pb = f.b, pc = f.c;
      if (!(SU2Native3D::Orientation(pa, pb, pc, f.opp) > 0)) std::swap(pb, pc);
      const double dx1 = pb.x - pa.x, dy1 = pb.y - pa.y, dz1 = pb.z - pa.z;
      const double dx2 = pc.x - pa.x, dy2 = pc.y - pa.y, dz2 = pc.z - pa.z;
      const double nx = dy1 * dz2 - dz1 * dy2;
      const double ny = dz1 * dx2 - dx1 * dz2;
      const double nz = dx1 * dy2 - dy1 * dx2;
      const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (nl > 1e-30) { acc[0] += nx; acc[1] += ny; acc[2] += nz; }
    }
    const double nl = std::sqrt(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
    if (nl > 1e-30) { acc[0] /= nl; acc[1] /= nl; acc[2] /= nl; }
    return acc;
  };
  auto accumulate_legacy = [](const std::vector<SymTetFace>& faces) -> std::array<double, 3> {
    std::array<double, 3> acc{0.0, 0.0, 0.0};
    for (const auto& f : faces) {
      const double dx1 = f.b.x - f.a.x, dy1 = f.b.y - f.a.y, dz1 = f.b.z - f.a.z;
      const double dx2 = f.c.x - f.a.x, dy2 = f.c.y - f.a.y, dz2 = f.c.z - f.a.z;
      double nx = dy1 * dz2 - dz1 * dy2, ny = dz1 * dx2 - dx1 * dz2, nz = dx1 * dy2 - dy1 * dx2;
      const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (nl > 1e-30) {
        nx /= nl; ny /= nl; nz /= nl;
        if (nx < -1e-6 || (std::abs(nx) <= 1e-6 && (ny < -1e-6 || (std::abs(ny) <= 1e-6 && nz < 0.0)))) {
          nx = -nx; ny = -ny; nz = -nz;
        }
        acc[0] += nx; acc[1] += ny; acc[2] += nz;
      }
    }
    const double nl = std::sqrt(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
    if (nl > 1e-30) { acc[0] /= nl; acc[1] /= nl; acc[2] /= nl; }
    return acc;
  };
  auto dot3 = [](const std::array<double, 3>& u, const std::array<double, 3>& v) {
    return u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
  };

  // 1. Cartesian planes (x=0, y=0, z=0) with mixed face orientations.
  {
    const std::vector<SymTetFace> y_plane{
        {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.2, 1.0, 0.2}},
        {{0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {-1.0, 0.0, 0.0}, {-0.2, 1.0, 0.2}},
    };
    const auto ny = accumulate_cad2a(y_plane);
    CHECK(dot3(ny, {0.0, 1.0, 0.0}) > 1.0 - 1e-12);

    const std::vector<SymTetFace> x_plane{
        {{0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 0.2, 0.2}},
        {{0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, -1.0, 0.0}, {1.0, -0.2, 0.2}},
    };
    const auto nx = accumulate_cad2a(x_plane);
    CHECK(dot3(nx, {1.0, 0.0, 0.0}) > 1.0 - 1e-12);

    const std::vector<SymTetFace> z_plane{
        {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.2, 0.2, 1.0}},
        {{0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {-1.0, 0.0, 0.0}, {-0.2, 0.2, 1.0}},
    };
    const auto nz = accumulate_cad2a(z_plane);
    CHECK(dot3(nz, {0.0, 0.0, 1.0}) > 1.0 - 1e-12);
  }

  // 2. Oblique symmetry plane n = (1, 2, -3)/sqrt(14) with all 6 vertex permutations.
  {
    const double inv = 1.0 / std::sqrt(14.0);
    const std::array<double, 3> n_true{1.0 * inv, 2.0 * inv, -3.0 * inv};
    // Tangent basis: u = (2, -1, 0), v = (3, 0, 1) (both orthogonal to n_true).
    const Point p0{0.0, 0.0, 0.0};
    const Point p1{2.0, -1.0, 0.0};
    const Point p2{3.0, 0.0, 1.0};
    const Point opp{p0.x + n_true[0], p0.y + n_true[1], p0.z + n_true[2]};
    std::array<Point, 3> tri{p0, p1, p2};
    std::array<int, 3> perm{0, 1, 2};
    do {
      const auto n = accumulate_cad2a({{tri[perm[0]], tri[perm[1]], tri[perm[2]], opp}});
      CHECK(dot3(n, n_true) > 1.0 - 1e-12);
    } while (std::next_permutation(perm.begin(), perm.end()));
  }

  // 3. Numerical coordinate perturbations on y=0 (reproducing HLPW5 tail-cone cancellation failure!).
  {
    // Two triangles sharing vertex p0 on y=0 with +/- 5e-6 y-jitter so |nx| > 1e-6 with opposite raw ny signs:
    // legacy lexicographic canonicalization cancels ny -> 0, whereas CAD-2A recovers (0, 1, 0) to < 1e-5!
    const Point p0{2560.03, +4.5e-7, 293.383};
    const Point p1{2562.00, -5.0e-6, 293.045};
    const Point p2{2560.50, +3.0e-6, 294.200};
    const Point p3{2558.06, -5.2e-6, 293.732};
    const Point opp1{2560.5, 0.5, 293.5};
    const Point opp2{2559.5, 0.5, 293.6};
    // Choose raw vertex orderings with opposite raw cross-product y signs (both have |nx| > 1e-6).
    const std::vector<SymTetFace> perturbed{
        {p0, p1, p2, opp1},  // raw cross has ny < 0, nx > +1e-6 -> legacy keeps ny < 0
        {p0, p2, p3, opp2},  // raw cross has ny > 0, nx > +1e-6 -> legacy keeps ny > 0
    };
    const auto n_old = accumulate_legacy(perturbed);
    const auto n_new = accumulate_cad2a(perturbed);
    CHECK(std::abs(n_old[1]) < 0.05);              // Legacy suffers catastrophic sign cancellation!
    CHECK(dot3(n_new, {0.0, 1.0, 0.0}) > 0.99999); // CAD-2A recovers true inward normal (0, 1, 0).
  }

  // 4. Multi-plane symmetry intersection limitation check (y=0 and z=0 meeting at the same vertex):
  // A single area-weighted averaged normal yields (0, 1/sqrt(2), 1/sqrt(2)), whose orthogonal complement
  // includes (0, 1, -1)/sqrt(2), NOT only the intersection line (1, 0, 0). Documented limitation!
  {
    const std::vector<SymTetFace> two_planes{
        {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.2, 1.0, 0.2}},  // y=0, area=0.5, n=(0,1,0)
        {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.2, 0.2, 1.0}},  // z=0, area=0.5, n=(0,0,1)
    };
    const auto n_avg = accumulate_cad2a(two_planes);
    const double inv_s2 = 1.0 / std::sqrt(2.0);
    CHECK(dot3(n_avg, {0.0, inv_s2, inv_s2}) > 1.0 - 1e-12);
    // Projecting d = (0, 1, 0) orthogonal to n_avg leaves a nonzero component leaving both planes:
    const double d_dot = dot3({0.0, 1.0, 0.0}, n_avg);
    const std::array<double, 3> proj{-d_dot * n_avg[0], 1.0 - d_dot * n_avg[1], -d_dot * n_avg[2]};
    CHECK(std::abs(proj[1]) > 0.4);
    CHECK(std::abs(proj[2]) > 0.4);
  }
}

TEST_CASE("BL growth distinguishes layer 2 retry exhaustion from a thickness stop", "[LayerAbort]") {
  World world;
  constexpr unsigned nx = 72;
  WallSurfaceMesh wall;
  AppendPlate(wall, nx, 1, 0, nx * .05, 0, .05, 0, false, 0);
  Owned base;
  BLMultiStitchOptions opt;
  opt.max_layers = 2;
  const Id nv = wall.coords.size();
  // Kuhn simplices in a sheared strip. The cap is fixed at .035, two grid spacings downstream.
  constexpr unsigned faces[6][2] = {{1, 2}, {2, 3}, {3, 7}, {7, 4}, {4, 5}, {5, 1}};
  for (unsigned i = 0; i < nx; ++i) {
    if (int(i % world.size) != world.rank) continue;
    const unsigned bottom[4] = {i, i + 1, i + nx + 2, i + nx + 1};
    for (unsigned t = 0; t < 6; ++t) {
      auto& row = base[i * 6 + t + 1];
      row.cell.id = i * 6 + t + 1;
      const unsigned order[4] = {0, faces[t][0], faces[t][1], 6};
      for (unsigned k = 0; k < 4; ++k) {
        const unsigned j = bottom[order[k] % 4];
        auto& node = row.cell.v[k];
        node = {wall.vertex_ids[j], wall.coords[j]};
        if (order[k] >= 4) {
          node.p.x += .10;
          node.p.z = .035;
          node.id += nv;
          opt.fixed_boundary_ids.insert(node.id);
        }
        row.sensor[k] = {100., 0., 0., 100., 0., 100.};
      }
      row.sensor_present = true;
      const auto& v = row.cell.v;
      REQUIRE(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
      if (t < 2) {
        row.physical[3].present = true;
        row.physical[3].facet = row.cell.id;
      }
    }
  }
  const std::vector<BLWallSpec> specs{{"WALL", .01, 1.2, .022, 1.3, 60., 1e-6, 100.}};
  auto frame = BuildBLWallFrame(wall, specs);
  for (unsigned trial = 0; trial < 3; ++trial) {
    auto volume = base;
    frame.t_loc.assign(nv, trial == 1 ? .01 : .022);
    // One stopped column tilts the face into the next cap cell, propagating the stop to the right.
    if (trial == 2) frame.t_loc[0] = frame.t_loc[nx + 1] = .01;
    const auto r = ExtrudeAndStitchBLMultiLayer(world, volume, wall, frame, specs, 2 * nv + 10, 6 * nx + 10, opt);
    CAPTURE(trial, r.reason, r.extrusion.stopped_by_validity, r.extrusion.layers_built);
    if (trial < 2) {
      REQUIRE(r.valid);
      CHECK(r.extrusion.layers_built == 2 - trial);
      CHECK(r.extrusion.stopped_by_validity == 0);
    } else {
      CHECK_FALSE(r.valid);
      CHECK_FALSE(r.extrusion.valid);
      CHECK_FALSE(r.stitch.valid);
      CHECK(r.extrusion.layers_built == 1);
      CHECK(r.reason.find("layer 2") != std::string::npos);
      CHECK(r.reason.find("retry") != std::string::npos);
      CHECK(volume.size() == base.size());
    }
  }
}

TEST_CASE("BL first advance selects a conforming apex using the requested tolerance",
          "[NativeLocalBL3D][ColumnOrder]") {
  World world;
  Owned volume;
  WallSurfaceMesh wall;
  Id point = 0, cell = 0;
  MakeUnitCubeWithBottomWall(world, 3, volume, wall, point, cell);
  const std::vector<BLWallSpec> specs{{"WALL", .001, 1.2, .017, 1.3, 60., 1.e-6, 100.}};
  auto frame = BuildBLWallFrame(wall, specs);
  // The maximum-ID corner would claim both triangles at .9 / ((2 + .9) / 3) < .95.
  frame.h0_loc.back() *= .9;
  BLMultiStitchOptions options;
  options.max_layers = 3;
  options.first_height_tolerance = .05;
  const auto result = ExtrudeAndStitchBLMultiLayer(world, volume, wall, frame, specs, point + 10, cell + 10, options);
  REQUIRE(result.valid);
  const auto audit = VerifyBLFirstHeights(world, volume, wall, specs, result.stitch.protection,
                                          options.first_height_tolerance, &frame);
  CHECK(audit.passed);
  CHECK(audit.max_ratio == Approx(3. / 2.9));
  CHECK(audit.min_ratio == Approx(1.));
  std::string reason;
  CHECK(SU2Native3D::Directory(world).Build(volume, reason));
}

TEST_CASE("BL transition preserves the tangent and follows the prescribed steps across ranks",
          "[NativeLocalBL3D][BLTransition]") {
  World world;
  Owned base;
  WallSurfaceMesh wall;
  Id point = 0, cell = 0;
  MakeUnitCubeWithBottomWall(world, 12, base, wall, point, cell);
  BLExtrusionResult extrusion;
  extrusion.outer_skin = wall;
  extrusion.vertex_layers.assign(wall.coords.size(), 2);
  for (auto& x : wall.coords) x.z = -.022;
  const std::vector<BLWallSpec> specs{{"WALL", .01, 1.2, .022, 1.4, 60., 1.e-6, 100.}};
  auto frame = BuildBLWallFrame(wall, specs);
  const Tensor sensor{4., 0., 1., 9., 0., 5.};
  for (auto& entry : base) entry.second.sensor.fill(sensor);
  for (const bool sampled : {true, false}) {
    if (!sampled) frame.h0_loc.clear();
    auto outer = base;
    Owned inner;
    auto& below = inner[cell + 1];
    below.cell.id = cell + 1;
    const auto face = wall.triangles.front();
    for (unsigned i = 0; i < 3; ++i) {
      auto v = face[i];
      below.cell.v[i] = {wall.vertex_ids[v], extrusion.outer_skin.coords[v]};
    }
    below.cell.v[3] = {point + 1, {0., 0., -.012}};
    below.sensor.fill(sensor);
    below.sensor_present = true;
    ApplyBLTransition(world, wall, frame, specs, extrusion, 2, outer, inner);
    // M_zz - M_xz^2 / M_xx is the inverse squared dual spacing for this shear.
    double error = 0.;
    const auto check = [&](const Tensor& t, double z) {
      const auto h = 2. * .012 + .4 * z;
      error = std::max({error, std::abs(t.xx - 4.), std::abs(t.xy), std::abs(t.xz - 1.), std::abs(t.yy - 9.),
                        std::abs(t.yz), std::abs((t.zz - .25) * h * h - 1.)});
    };
    for (const auto& entry : outer)
      for (unsigned j = 0; j < 4; ++j) check(entry.second.sensor[j], entry.second.cell.v[j].p.z);
    for (unsigned j = 0; j < 3; ++j) check(below.sensor[j], 0.);
    CHECK(error < 1.e-12);
    CHECK(below.sensor[3].zz == sensor.zz);
  }
}

TEST_CASE("BL recombines long diagonals across owners without changing wall or slip faces",
          "[NativeLocalBL3D][BLRows]") {
  World world;
  WallSurfaceMesh wall;
  Owned volume, layers;
  Id point = 0, cell = 0;
  MakeUnitCubeWithBottomWall(world, 4, volume, wall, point, cell, true);
  // One side is 1.6 in the tangential metric. Extrusion gives a diagonal of sqrt(3.56).
  for (auto& entry : volume)
    for (auto& metric : entry.second.sensor) metric = {20.48, 0., 0., 20.48, 0., 1.};
  wall.plane_normal.resize(wall.coords.size());
  for (size_t i = 0; i < wall.coords.size(); ++i)
    if (wall.coords[i].x == 0.) wall.plane_normal[i] = {1., 0., 0.};
  const std::vector<BLWallSpec> specs{{"WALL", .001, 1.2, .017, 1.3, 60., 1.e-6, 100.}};
  const auto frame = BuildBLWallFrame(wall, specs);
  BLMultiStitchOptions options;
  options.slip_plane_binding = {true, cell + 1};
  options.first_height_tolerance = .05;
  options.retain_tets = false;
  SECTION("Two full rows") { options.max_layers = 2; }
  SECTION("One unmatched row") { options.max_layers = 1; }
  auto result = ExtrudeAndStitchBLMultiLayer(world, volume, wall, frame, specs, point, cell, options);
  REQUIRE(result.valid);
  auto& protection = result.stitch.protection;
  for (auto it = volume.begin(); it != volume.end();) {
    auto current = it++;
    if (protection.IsProtectedCell(current->first)) layers.insert(layers.end(), volume.extract(current));
  }
  ApplyBLTransition(world, wall, frame, specs, result.extrusion, options.max_layers, volume, layers);
  const auto physical = [](const Owned& mesh) {
    std::map<std::array<Id, 3>, Id> faces;
    for (const auto& entry : mesh) {
      const auto& row = entry.second;
      for (unsigned j = 0; j < 4; ++j) {
        if (!row.physical[j].present) continue;
        std::array<Id, 3> face{};
        for (unsigned i = 0; i < 3; ++i) face[i] = row.cell.v[(j + 1 + i) % 4].id;
        std::sort(face.begin(), face.end());
        faces[face] = row.physical[j].facet;
      }
    }
    return faces;
  };
  const auto faces = physical(layers);
  IdSequence ids(cell + result.generated_tets, world.rank, world.size);
  const auto high = point + wall.coords.size() * options.max_layers;
  const auto change = RecombineBLRows(world, wall, frame, specs, result.extrusion, options.first_height_tolerance, high,
                                      ids, layers, protection);
  CHECK(change.unmeasured == 0);
  CHECK(change.before > 0);
  if (options.max_layers == 2) {
    CHECK(change.points == 16);
    CHECK(change.removed == 192);
    CHECK(change.inserted == 320);
    CHECK(change.after == 0);
  } else {
    CHECK(change.points == 0);
    CHECK(change.removed == 0);
    CHECK(change.inserted == 0);
    CHECK(change.after == change.before);
  }
  CHECK(layers.size() == protection.cell_layer.size());
  CHECK(physical(layers) == faces);
  CHECK(world.reduce<uint64_t>(faces.size(), CPassiveComm::Op::SUM) == 32 + 8 * options.max_layers);
  for (const auto& entry : layers) {
    CHECK(protection.IsProtectedCell(entry.first));
    const auto& v = entry.second.cell.v;
    CHECK(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
    for (unsigned j = 0; j < 4; ++j)
      if (v[j].id > high) {
        CHECK(v[j].p.z == Approx(.001));
        CHECK(entry.second.sensor[j].zz == 1.);
      }
  }
  volume.merge(layers);
  CHECK(layers.empty());
  const auto bound = physical(volume);
  const auto report = ImproveBLQuality(world, wall, frame, specs, result.extrusion, change, protection, volume,
                                       options.min_outer_tet_ratio, false);
  CHECK(report.cells == world.reduce<uint64_t>(volume.size(), CPassiveComm::Op::SUM));
  CHECK(report.layers == world.reduce<uint64_t>(protection.cell_layer.size(), CPassiveComm::Op::SUM));
  CHECK(report.layer_rejected == change.after);
  CHECK(report.rejected >= report.layer_rejected);
  CHECK(physical(volume) == bound);
  for (const auto& entry : volume) {
    const auto& v = entry.second.cell.v;
    CHECK(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
    if (protection.IsProtectedCell(entry.first))
      for (const auto& node : v) {
        const auto z = node.p.z;
        CHECK((z == 0. || z == Approx(.001) || z == Approx(.0022)));
      }
  }
  const auto audit = VerifyBLFirstHeights(world, volume, wall, specs, protection, options.first_height_tolerance, &frame);
  CHECK(audit.passed);
  CHECK(audit.total_wall_faces == 32);
  std::string reason;
  CHECK(SU2Native3D::Directory(world).Build(volume, reason));
}

TEST_CASE("BL exterior reconnects a bipyramid without crossing its layer interface", "[BLExterior]") {
  World world;
  WallSurfaceMesh skin;
  for (int r = 0; r < world.size; ++r) {
    const Id first = 5 * r + 1;
    const auto i = uint32_t(skin.vertex_ids.size());
    skin.vertex_ids.insert(skin.vertex_ids.end(), {first + 1, first + 2, first + 3});
    skin.triangles.push_back({i, i + 1, i + 2});
  }
  for (const double h : {1.15, .8}) {
    const double x = world.rank * 4.;
    const Point p[] = {{x, 0., -h}, {x, 0., h}, {x + 1., 0., 0.}, {x - .5, .866, 0.}, {x - .5, -.866, 0.}};
    const Id first = 5 * world.rank + 1;
    Owned outer;
    std::map<std::array<Id, 3>, Id> original;
    const auto trace = [](const OwnedCell& row, unsigned k) {
      std::array<Id, 3> face;
      for (unsigned j = 0; j < 3; ++j) face[j] = row.cell.v[(k + j + 1) % 4].id;
      std::sort(face.begin(), face.end());
      return face;
    };
    for (unsigned j = 0; j < 3; ++j) {
      auto& row = outer[first + j];
      row.cell.id = first + j;
      row.sensor_present = true;
      unsigned k = 0;
      for (const auto i : {0u, 1u, j + 2, (j + 1) % 3 + 2}) row.cell.v[k++] = {first + i, p[i]};
      for (unsigned a = 0; a < 2; ++a) {
        if (!j && !a) continue;
        const Id id = 6 * world.rank + 2 * j + a + 1;
        row.physical[a] = {true, id};
        original.emplace(trace(row, a), id);
      }
    }
    MemoryBudget budget{256ULL << 20, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    IdSequence cells(5 * world.size, world.rank, world.size);
    const auto changes = ReconnectBLExterior(world, skin, outer, cells, .004, budget);
    CHECK(changes.cavities == (h > 1. ? 1 : 0));
    CHECK(outer.size() == (h > 1. ? 2 : 3));
    std::map<std::array<Id, 3>, Id> actual;
    unsigned on_skin = 0;
    const std::array<Id, 3> face{first + 1, first + 2, first + 3};
    for (const auto& entry : outer) {
      const auto& row = entry.second;
      const auto& v = row.cell.v;
      CHECK(SU2Native3D::Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
      CHECK(row.sensor_present);
      for (unsigned a = 0; a < 4; ++a) {
        if (row.physical[a].present) actual.emplace(trace(row, a), row.physical[a].facet);
        if (trace(row, a) == face) ++on_skin;
        for (unsigned b = 0; b < a; ++b)
          CHECK(NodalEdgeLength(row, a, b) <= SU2Native3D::MaximumMetricEdge);
      }
    }
    CHECK(on_skin == 1);
    CHECK(actual == original);
  }
}

TEST_CASE("One BL cap counts all its wall normals but only one protected cell", "[BLRows]") {
  World world;
  WallSurfaceMesh wall;
  wall.vertex_ids = {1, 2, 3, 4};
  wall.coords = {{0., 0., 0.}, {1., 0., 0.}, {0., 1., 0.}, {0., 0., .001}};
  wall.triangles = {{0, 1, 2}, {0, 3, 1}};
  const std::vector<BLWallSpec> specs{{"WALL", .001, 1.2, .017}};
  BLWallFrame frame;
  frame.vertex_spec.resize(4);
  frame.growth_dir.assign(4, {0., 0., 1.});
  frame.h0_loc.assign(4, .001);
  frame.miter_scale.assign(4, 1.);
  BLExtrusionResult x;
  x.vertex_layers.resize(4);
  x.wall_sensors.assign(4, {1., 0., 0., 1., 0., 1.});
  Owned mesh;
  BLProtectionState protection;
  if (!world.rank) {
    auto& row = mesh[7];
    row.cell.id = 7;
    row.sensor_present = true;
    for (unsigned j = 0; j < 4; ++j) {
      row.cell.v[j] = {wall.vertex_ids[j], wall.coords[j]};
      row.sensor[j] = x.wall_sensors[j];
    }
    protection.cell_layer.emplace(7, 1);
  }
  for (const std::vector<uint32_t>& panels : {std::vector<uint32_t>{0}, std::vector<uint32_t>{1, 0}}) {
    if (!world.rank) x.caps[7] = panels;
    const auto report = ImproveBLQuality(world, wall, frame, specs, x, {}, protection, mesh, .004, false);
    CHECK(report.cells == 1);
    CHECK(report.layers == 1);
    CHECK(report.moved == 0);
    CHECK(report.rejected == panels.size() - 1);
    CHECK(report.layer_rejected == report.rejected);
    CHECK(report.shape == report.rejected);
    CHECK(report.large == report.rejected);
  }
}
