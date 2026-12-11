/*!
 * \file CNativeLocalBL3D_tests.cpp
 * \brief BL-1 unit tests: H0 validation, H1b geometric wall frame (curvature, concave corner, facing gap),
 *        H1 tangent surface target (column projection, MPI invariance, 2D gradation), joint BL complexity budget.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativeLocalBL3D.hpp"
#include <cmath>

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
