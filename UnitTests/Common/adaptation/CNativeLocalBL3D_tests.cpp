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

namespace {

/*! Build a conforming 3D tetrahedral mesh of [0,1]^3 with n x n x n cubes (6 tets/cube), distributed across world,
 *  plus the exact z=0 WallSurfaceMesh with matching global vertex IDs and fluid-pointing (+z) winding. */
void MakeUnitCubeWithBottomWall(World& world, int n, Owned& working, WallSurfaceMesh& wall,
                                Id& max_vid, Id& max_cid) {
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
          // Distribute cells by cube column (i + j) % world.size so multiple ranks share wall & interior faces.
          if (int((i + j + k) % world.size) != world.rank) continue;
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
