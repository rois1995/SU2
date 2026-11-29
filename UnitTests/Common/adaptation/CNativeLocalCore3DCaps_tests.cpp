/*!
 * \file CNativeLocalCore3DCaps_tests.cpp
 * \brief Flat boundary cap repair of the native local core (design CAP1, fixtures F1-F6).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../Common/include/adaptation/CNativeEngine3D.hpp"
#include "../../../Common/include/parallelization/mpi_structure.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace {
using namespace SU2Native3D;
using namespace SU2NativeLocal3D;
using FaceKey = std::array<Id, 3>;
using Tet = std::array<size_t, 4>;

constexpr Id PointId(size_t i) { return 100 + i; }
constexpr Id PointBase = 1000;
constexpr double Pi = 3.14159265358979323846;

FaceKey OrientedIds(const Cell& cell, unsigned slot) {
  constexpr unsigned order[4][3] = {{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}};
  return {cell.v[order[slot][0]].id, cell.v[order[slot][1]].id, cell.v[order[slot][2]].id};
}

FaceKey Sorted(FaceKey face) {
  std::sort(face.begin(), face.end());
  return face;
}

/*! Cells from points; an unshared face is physical unless it is listed as a rank-border face. */
Owned BoundMesh(const std::vector<Point>& points, const std::vector<Tet>& cells,
                const std::set<FaceKey>& border = {}) {
  Owned result;
  std::map<FaceKey, std::vector<std::pair<Id, unsigned>>> faces;
  for (const auto& tet : cells) {
    OwnedCell row;
    row.cell.id = 1000 + 7 * result.size();
    row.version = 10 + result.size();
    row.sensor_present = true;
    auto& v = row.cell.v;
    for (unsigned i = 0; i < 4; ++i) v[i] = {PointId(tet[i]), points.at(tet[i])};
    if (Orientation(v[0].p, v[1].p, v[2].p, v[3].p) < 0) std::swap(v[0], v[1]);
    REQUIRE(Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
    for (unsigned i = 0; i < 4; ++i) faces[Sorted(OrientedIds(row.cell, i))].emplace_back(row.cell.id, i);
    result.emplace(row.cell.id, row);
  }
  Id mark = 500;
  for (const auto& face : faces) {
    REQUIRE(face.second.size() <= 2);
    if (face.second.size() != 1 || border.count(face.first)) continue;
    const auto [row, slot] = face.second.front();
    result.at(row).physical[slot] = {true, mark++};
  }
  return result;
}

/*! Points 0 = c (below), 1 = d (above) on the axis, then the rim points in the plane z = 0 at the given angles. */
std::vector<Point> RingPoints(const std::vector<double>& degrees, double radius = .8, double height = .6) {
  std::vector<Point> points{{0, 0, -height}, {0, 0, height}};
  for (auto angle : degrees)
    points.push_back({radius * std::cos(angle * Pi / 180), radius * std::sin(angle * Pi / 180), 0});
  return points;
}

std::vector<Tet> RingCells(size_t rim, bool closed = true) {
  std::vector<Tet> cells;
  for (size_t i = 0; i + (closed ? 0 : 1) < rim; ++i) cells.push_back({0, 1, 2 + i, 2 + (i + 1) % rim});
  return cells;
}

/*! The oriented physical and border faces with their bindings, written by global ids. */
std::vector<std::tuple<FaceKey, int32_t, bool, Id>> Boundary(const Mesh& mesh) {
  std::vector<std::tuple<FaceKey, int32_t, bool, Id>> rows;
  const auto& cells = mesh.Cells();
  const auto& points = mesh.Points();
  for (Slot cell = 0; cell < cells.size(); ++cell) {
    if (!cells[cell].live) continue;
    const auto bindings = mesh.Bindings(cell);
    for (unsigned k = 0; k < 4; ++k) {
      if (cells[cell].neighbors[k] != Physical && cells[cell].neighbors[k] != Border) continue;
      const auto f = OrientedFace(cells[cell].vertices, k);
      FaceKey ids{points[f[0]].node.id, points[f[1]].node.id, points[f[2]].node.id};
      std::rotate(ids.begin(), std::min_element(ids.begin(), ids.end()), ids.end());
      rows.emplace_back(ids, cells[cell].neighbors[k], bindings[k].present, bindings[k].facet);
    }
  }
  std::sort(rows.begin(), rows.end());
  return rows;
}

size_t FlatCaps(const Mesh& mesh) {
  // Counts flat caps below CapMargin with the production predicate's geometry, independently of the core.
  size_t caps = 0;
  const auto& cells = mesh.Cells();
  const auto& points = mesh.Points();
  for (Slot cell = 0; cell < cells.size(); ++cell) {
    const auto& row = cells[cell];
    if (!row.live || std::count(row.neighbors.begin(), row.neighbors.end(), Physical) != 2) continue;
    std::vector<std::array<double, 3>> normals;
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical) continue;
      const auto f = OrientedFace(row.vertices, k);
      const auto p = [&](unsigned i) { return points[f[i]].node.p; };
      const std::array<double, 3> u{p(1).x - p(0).x, p(1).y - p(0).y, p(1).z - p(0).z};
      const std::array<double, 3> v{p(2).x - p(0).x, p(2).y - p(0).y, p(2).z - p(0).z};
      normals.push_back({u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]});
    }
    const auto dot = [](auto a, auto b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const bool flat = dot(normals[0], normals[1]) >
                      CapCosine * std::sqrt(dot(normals[0], normals[0]) * dot(normals[1], normals[1]));
    caps += flat && mesh.Margin(row.vertices) < CapMargin;
  }
  return caps;
}

double WorstMargin(const Mesh& mesh) {
  double worst = 1e300;
  for (const auto& row : mesh.Cells())
    if (row.live) worst = std::min(worst, mesh.Margin(row.vertices));
  return worst;
}

CoreOptions CapOnly() {
  CoreOptions options;
  options.cap_repair = true;
  return options;
}

struct Repaired {
  PassStats stats;
  std::vector<std::tuple<Id, double, double, double>> points;
  std::vector<std::array<Id, 4>> cells;
};

Repaired Repair(const Owned& owned, bool allow_border = false, int rank = 0, int ranks = 1) {
  Mesh mesh(owned, allow_border, CapOnly());
  IdSequence ids(PointBase, rank, ranks);
  Repaired out;
  out.stats.report = true;
  mesh.CapWork(ids, SIZE_MAX, out.stats);
  mesh.Check();
  for (const auto& p : mesh.Points())
    if (!p.removed) out.points.emplace_back(p.node.id, p.node.p.x, p.node.p.y, p.node.p.z);
  for (const auto& row : mesh.Cells()) {
    if (!row.live) continue;
    std::array<Id, 4> ids4{};
    for (unsigned k = 0; k < 4; ++k) ids4[k] = mesh.Points()[row.vertices[k]].node.id;
    out.cells.push_back(ids4);
  }
  std::sort(out.points.begin(), out.points.end());
  std::sort(out.cells.begin(), out.cells.end());
  return out;
}
}  // namespace

TEST_CASE("F1 a flat ring cap is split once at an optimised interior point", "[.][NativeLocalCap3D]") {
  const auto points = RingPoints({0, 176, 240, 300});
  const auto owned = BoundMesh(points, RingCells(4));
  Mesh mesh(owned, false, CapOnly());
  REQUIRE(FlatCaps(mesh) == 1);
  const double old_worst = WorstMargin(mesh);
  REQUIRE(old_worst < 1);
  const auto boundary = Boundary(mesh);
  IdSequence ids(PointBase);
  PassStats stats;
  mesh.CapWork(ids, SIZE_MAX, stats);
  mesh.Check();
  CHECK(stats.caps.caps_in == 1);
  CHECK(stats.caps.splits == 1);
  CHECK(stats.caps.caps_out == 0);
  CHECK(FlatCaps(mesh) == 0);
  CHECK(WorstMargin(mesh) > old_worst);
  CHECK(Boundary(mesh) == boundary);
  // The new point is off the chord line x = y = 0.
  const auto& added = *std::find_if(mesh.Points().begin(), mesh.Points().end(),
                                    [](const PointRow& p) { return !p.removed && p.node.id >= PointBase; });
  CHECK(std::hypot(added.node.p.x, added.node.p.y) > 1e-3);
  REQUIRE(stats.caps.first);
  CHECK(stats.caps.first_point == added.node.id);
  std::cout << "CAP1_FIXTURE F1 old_worst=" << old_worst << " new_worst=" << WorstMargin(mesh)
            << " point=" << added.node.p.x << ',' << added.node.p.y << ',' << added.node.p.z << '\n';
}

TEST_CASE("F1b a cap above the gate and below CapMargin is repaired through RunPass", "[.][NativeLocalCap3D]") {
  const auto points = RingPoints({0, 170, 240, 300});
  const auto owned = BoundMesh(points, RingCells(4));
  Mesh mesh(owned, false, CapOnly());
  const auto& cap = mesh.Cells()[0];
  double cap_margin = 1e300;
  for (const auto& row : mesh.Cells()) cap_margin = std::min(cap_margin, mesh.Margin(row.vertices));
  (void)cap;
  REQUIRE(cap_margin > BadMargin);
  REQUIRE(cap_margin < CapMargin);
  IdSequence ids(PointBase);
  const auto stats = mesh.RunPass(ids, SIZE_MAX, true, CapOnly());
  CHECK(stats.collapses + stats.splits + stats.edge_removals + stats.face_swaps + stats.moves == 0);
  CHECK(stats.caps.splits == 1);
  CHECK(FlatCaps(mesh) == 0);
  CHECK(WorstMargin(mesh) > cap_margin);
}

TEST_CASE("F2 F3 non-flat rings and folded junction cells are left", "[.][NativeLocalCap3D]") {
  {
    const auto owned = BoundMesh(RingPoints({0, 120, 240, 300}), RingCells(4));
    Mesh mesh(owned, false, CapOnly());
    REQUIRE(WorstMargin(mesh) >= CapMargin);
    IdSequence ids(PointBase);
    PassStats stats;
    mesh.CapWork(ids, SIZE_MAX, stats);
    CHECK(stats.caps.caps_in == 0);
    CHECK(stats.caps.splits == 0);
  }
  {
    // A thin ring: each cell's two physical faces are the top and bottom faces, folded with opposite normals.
    const auto owned = BoundMesh(RingPoints({0, 90, 180, 270}, .8, .03), RingCells(4));
    Mesh mesh(owned, false, CapOnly());
    REQUIRE(WorstMargin(mesh) < CapMargin);
    IdSequence ids(PointBase);
    PassStats stats;
    mesh.CapWork(ids, SIZE_MAX, stats);
    CHECK(stats.caps.caps_in == 0);
    CHECK(stats.caps.splits == 0);
    CHECK(stats.caps.junction_low == 4);
  }
}

TEST_CASE("F4 rank-border faces: an open chord ring is left, a border skin face is kept", "[.][NativeLocalCap3D]") {
  const auto points = RingPoints({0, 176, 240, 300});
  {
    // (a) The cell (c, d, e, f) is on another rank: its faces around the chord are border faces.
    auto cells = RingCells(4);
    cells.erase(cells.begin() + 2);
    const std::set<FaceKey> border{Sorted({PointId(0), PointId(1), PointId(3)}),
                                   Sorted({PointId(0), PointId(1), PointId(4)}),
                                   Sorted({PointId(0), PointId(3), PointId(4)}),
                                   Sorted({PointId(1), PointId(3), PointId(4)})};
    const auto owned = BoundMesh(points, cells, border);
    const auto result = Repair(owned, true);
    CHECK(result.stats.caps.splits == 0);
    CHECK(result.stats.caps.caps_out == 1);
    CHECK(result.stats.caps.left[static_cast<size_t>(CapOutcome::Open)] == 1);
  }
  {
    // (b) Only the bottom skin face of the rim cell (c, e, f) is a border face.
    const std::set<FaceKey> border{Sorted({PointId(0), PointId(4), PointId(5)})};
    const auto owned = BoundMesh(points, RingCells(4), border);
    Mesh mesh(owned, true, CapOnly());
    const auto before = Boundary(mesh);
    REQUIRE(std::count_if(before.begin(), before.end(), [](const auto& r) { return std::get<1>(r) == Border; }) == 1);
    IdSequence ids(PointBase);
    PassStats stats;
    mesh.CapWork(ids, SIZE_MAX, stats);
    mesh.Check();
    CHECK(stats.caps.splits == 1);
    CHECK(Boundary(mesh) == before);
  }
}

TEST_CASE("F5 the repair is repeatable", "[.][NativeLocalCap3D]") {
  const auto owned = BoundMesh(RingPoints({0, 176, 240, 300}), RingCells(4));
  const auto first = Repair(owned);
  const auto second = Repair(owned);
  CHECK(first.stats.caps.splits == 1);
  CHECK(first.points == second.points);
  CHECK(first.cells == second.cells);
}

TEST_CASE("F6 two ranks keep their shared border face and values", "[.][NativeLocalCap3DMPI]") {
  World world;
  REQUIRE(world.size == 2);
  // One connected mesh: the flat ring (rank 0) and one outer cell glued below the skin face (c, e, f) (rank 1).
  auto points = RingPoints({0, 176, 240, 300});
  points.push_back({.35, -.6, -.9});
  const FaceKey shared = Sorted({PointId(0), PointId(4), PointId(5)});
  const auto owned = world.rank == 0 ? BoundMesh(points, RingCells(4), {shared})
                                     : BoundMesh(points, {{0, 4, 5, 6}}, {shared});
  const auto repaired = Repair(owned, true, world.rank, world.size);
  const auto repeat = Repair(owned, true, world.rank, world.size);
  CHECK(repaired.points == repeat.points);
  CHECK(repaired.cells == repeat.cells);
  CHECK(repaired.stats.caps.splits == (world.rank == 0 ? 1u : 0u));
  // The shared face: the same three ids on both ranks with opposite orientation, and equal point values.
  Mesh mesh(owned, true, CapOnly());
  IdSequence ids(PointBase, world.rank, world.size);
  PassStats stats;
  mesh.CapWork(ids, SIZE_MAX, stats);
  FaceKey oriented{};
  for (const auto& row : Boundary(mesh))
    if (std::get<1>(row) == Border) oriented = std::get<0>(row);
  CHECK(Sorted(oriented) == shared);
  std::vector<double> values;
  for (auto id : shared)
    for (const auto& p : mesh.Points())
      if (!p.removed && p.node.id == id)
        values.insert(values.end(), {p.node.p.x, p.node.p.y, p.node.p.z, p.tensor.xx, p.tensor.xy, p.tensor.xz,
                                     p.tensor.yy, p.tensor.yz, p.tensor.zz});
  REQUIRE(values.size() == 27);
  std::vector<double> mine(values);
  for (auto id : oriented) mine.push_back(double(id));
  std::vector<double> all(2 * mine.size());
  SU2_MPI::Allgather(mine.data(), int(mine.size()), MPI_DOUBLE, all.data(), int(mine.size()), MPI_DOUBLE,
                     SU2_MPI::GetComm());
  CHECK(std::equal(all.begin(), all.begin() + 27, all.begin() + mine.size()));
  // Opposite orientation: the second rank's cyclic order is the reverse of the first rank's.
  const FaceKey a{Id(all[27]), Id(all[28]), Id(all[29])};
  const FaceKey b{Id(all[mine.size() + 27]), Id(all[mine.size() + 28]), Id(all[mine.size() + 29])};
  const FaceKey reversed{b[0], b[2], b[1]};
  CHECK(a == reversed);
  if (!world.rank) std::cout << "CAP1_FIXTURE F6 ranks=2 splits_rank0=" << repaired.stats.caps.splits << '\n';
}
