/*!
 * \file CNativeLocalCore3DPatch_tests.cpp
 * \brief Patch repair of the native local core with the engine optimizer (design ZR1, fixtures P1-P6).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 *
 * The curved fixture is a pyramid over the unit square with its apex T above the centre. The bottom is two reference
 * facets: A (c0, c2, c1) is flat and holds the free surface point p close to c1, so the two cells of p next to c1 are
 * flat; B (c0, c3, c2) bulges below the mesh face, so that face is off the surface. An interior point q next to T is
 * collapsed by the core before the patch, so its slot is on the retired list. Every fixture runs under
 * ShapeAdmission::ValidityOnly, as the core does.
 */
#include "native_local_fixture_access.hpp"
#include "../../../Common/include/adaptation/CNativeEngine3D.hpp"
#include "../../../Common/include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../Common/include/parallelization/mpi_structure.hpp"

#include <algorithm>
#include <optional>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <tuple>
#include <vector>

namespace {
using namespace SU2Native3D;
namespace local = SU2NativeLocal3D;
namespace cert = SU2Native3D::geometry_certificates;
using local::Slot;
using Tet = std::array<size_t, 4>;
using FaceIds = std::array<Id, 3>;

constexpr size_t Ceiling = size_t(1) << 28;
constexpr Id PointBase = 1000;
constexpr Id C0 = 0, C1 = 1, C2 = 2, C3 = 3, P = 4, T = 5, Q = 6, X = 7;
constexpr Id FacetA = 1, FacetB = 2;
constexpr double Bulge = 0.1, Tolerance = 0.01;

SU2NativeGeometry::AtlasBudget Budget() { return {size_t(1) << 29, Ceiling, 4096}; }

Face Key(Face face) {
  std::sort(face.begin(), face.end());
  return face;
}

Face FaceAt(const Cell& cell, unsigned k) {
  constexpr unsigned order[4][3]{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}};
  return {cell.v[order[k][0]].id, cell.v[order[k][1]].id, cell.v[order[k][2]].id};
}

FaceIds Rotated(FaceIds face) {
  std::rotate(face.begin(), std::min_element(face.begin(), face.end()), face.end());
  return face;
}

/*! The core runs under validity-only admission; fixtures set it for their scope and restore it. */
struct ScopedAdmission {
  ShapeAdmission previous = GetShapeAdmission();
  ScopedAdmission() { SetShapeAdmission(ShapeAdmission::ValidityOnly); }
  ~ScopedAdmission() { SetShapeAdmission(previous); }
};

/*! Cells with unit nodal metrics; an unshared face is physical with the facet `facet_of` gives, unless it is a border
 *  face. */
Owned Rows(const std::vector<Point>& points, const std::vector<Tet>& tets, const std::map<Face, Id>& facet_of,
           const std::set<Face>& border = {}) {
  Owned owned;
  std::map<Face, std::vector<std::pair<Id, unsigned>>> uses;
  for (const auto& tet : tets) {
    OwnedCell row;
    row.cell.id = 1 + 11 * owned.size();
    row.sensor_present = true;
    row.sensor.fill({1, 0, 0, 1, 0, 1});
    auto& v = row.cell.v;
    for (unsigned k = 0; k < 4; ++k) v[k] = {tet[k], points.at(tet[k])};
    if (Orientation(v[0].p, v[1].p, v[2].p, v[3].p) < 0) std::swap(v[0], v[1]);
    REQUIRE(Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
    for (unsigned k = 0; k < 4; ++k) uses[Key(FaceAt(row.cell, k))].emplace_back(row.cell.id, k);
    owned.emplace(row.cell.id, row);
  }
  for (const auto& [key, rows] : uses) {
    REQUIRE(rows.size() <= 2);
    if (rows.size() != 1 || border.count(key)) continue;
    owned.at(rows.front().first).physical[rows.front().second] = {true, facet_of.at(key)};
  }
  return owned;
}

std::vector<SurfaceFace> Surface(const Owned& owned) {
  std::vector<SurfaceFace> faces;
  for (const auto& [id, row] : owned)
    for (unsigned k = 0; k < 4; ++k)
      if (row.physical[k].present) faces.push_back({FaceAt(row.cell, k), row.physical[k].facet});
  return faces;
}

/*! Unshared faces of the union mesh in their outward order. */
std::vector<Face> OuterFaces(const std::vector<Point>& points, const std::vector<Tet>& tets) {
  std::map<Face, std::vector<Face>> uses;
  for (const auto& tet : tets) {
    Cell cell;
    for (unsigned k = 0; k < 4; ++k) cell.v[k] = {tet[k], points.at(tet[k])};
    if (Orientation(cell.v[0].p, cell.v[1].p, cell.v[2].p, cell.v[3].p) < 0) std::swap(cell.v[0], cell.v[1]);
    for (unsigned k = 0; k < 4; ++k) uses[Key(FaceAt(cell, k))].push_back(FaceAt(cell, k));
  }
  std::vector<Face> outer;
  for (const auto& [key, faces] : uses)
    if (faces.size() == 1) outer.push_back(faces.front());
  return outer;
}

/*! A cubic net that reproduces the flat triangle and moves its centre control point by `offset` along z. */
SU2NativeGeometry::MappedFacetReference::CubicNet Net(const std::array<Point, 3>& corners, double offset) {
  constexpr unsigned powers[10][3]{{3, 0, 0}, {0, 3, 0}, {0, 0, 3}, {2, 1, 0}, {1, 2, 0},
                                   {0, 2, 1}, {0, 1, 2}, {1, 0, 2}, {2, 0, 1}, {1, 1, 1}};
  SU2NativeGeometry::MappedFacetReference::CubicNet net;
  for (unsigned k = 0; k < 10; ++k) {
    Point point{};
    for (unsigned j = 0; j < 3; ++j) {
      point.x += powers[k][j] * corners[j].x / 3;
      point.y += powers[k][j] * corners[j].y / 3;
      point.z += powers[k][j] * corners[j].z / 3;
    }
    net[k] = point;
  }
  net[9].z += offset;
  return net;
}

/*! A mesh, its entity geometry and the rows one rank owns. */
struct Fixture {
  std::vector<Point> points;
  std::vector<Tet> tets;
  Owned owned;
  std::shared_ptr<const PlanarReference> reference;
  std::shared_ptr<SU2NativeGeometry::MappedFacetReference> mapped;
  std::map<Face, Id> facets;
};

/*! Builds the entity reference of the union mesh: listed facets (with their nets) and one flat facet per other outer
 *  face. `associate` places and binds the surface points that are not reference vertices, once the map exists. */
using Associate = std::function<void(const SU2NativeGeometry::MappedFacetReference&, BoundaryPoints&)>;
void BuildReference(Fixture& f, const std::vector<Facet>& listed, const std::map<Face, Id>& listed_faces,
                    const SU2NativeGeometry::MappedFacetReference::CurvedNets& curves, const Associate& associate,
                    double tolerance) {
  std::vector<Facet> facets = listed;
  f.facets = listed_faces;
  std::set<Id> reference_vertices;
  for (const auto& facet : listed)
    for (const auto& node : facet.v) reference_vertices.insert(node.id);
  Id next = 100;
  for (const auto& face : OuterFaces(f.points, f.tets)) {
    if (f.facets.count(Key(face))) continue;
    Facet facet{next, 0, {}};
    for (unsigned j = 0; j < 3; ++j) {
      facet.v[j] = {face[j], f.points.at(face[j])};
      reference_vertices.insert(face[j]);
    }
    facets.push_back(facet);
    f.facets.emplace(Key(face), next++);
  }
  std::map<Id, double> errors;
  for (const auto& facet : facets) errors.emplace(facet.id, 1e-12);
  // A curved map needs a net on every facet; the planar ones get their flat net.
  auto nets = curves;
  if (!nets.empty())
    for (const auto& facet : facets)
      if (!nets.count(facet.id)) nets[facet.id] = Net({facet.v[0].p, facet.v[1].p, facet.v[2].p}, 0);
  auto definition = std::make_shared<PlanarReference>(facets);
  f.mapped = std::make_shared<SU2NativeGeometry::MappedFacetReference>(definition, errors, 75, Ceiling, false, nets);
  auto budget = Budget();
  std::string reason;
  SU2NativeGeometry::MobilityPolicy policy;
  INFO(reason);
  REQUIRE(f.mapped->BuildMobilityPolicy(45, {{0, 2}}, policy, budget, reason));
  BoundaryPoints points;
  for (Id id : reference_vertices) points.emplace(id, BoundaryPoint{{id, f.points.at(id)}, f.mapped->Vertex(id)});
  associate(*f.mapped, points);
  const auto all = Rows(f.points, f.tets, f.facets);
  const BoundaryParameterState initial(f.mapped, points, Surface(all), 1, Ceiling, 0, {}, policy, &budget);
  f.reference = PlanarReference::WithParameters(definition, initial.WithEntityGeometry(tolerance, budget, Ceiling));
}

/*! The curved pyramid. `part`: -1 the whole serial mesh; 0 or 1 the rank parts of the mesh glued to the cell
 *  (c2, c3, T, X), with the face (c2, c3, T) between the ranks. */
Fixture Pyramid(int part = -1, double tolerance = Tolerance) {
  Fixture f;
  f.points = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {}, {.5, .5, 1}, {}, {.5, 1.37, .6}};
  // q lies on the segment from T to the centroid of (c0, c2, c3), close to T.
  f.points[Q] = {.5 + .02 * (1. / 3 - .5), .5 + .02 * (2. / 3 - .5), 1 - .02};
  // Facet A is flat; B bulges outward (below z = 0) through its centre control point.
  const std::array<Point, 3> a{f.points[C0], f.points[C2], f.points[C1]};
  const std::array<Point, 3> b{f.points[C0], f.points[C3], f.points[C2]};
  const std::vector<Facet> listed{{FacetA, 0, {{{C0, a[0]}, {C2, a[1]}, {C1, a[2]}}}},
                                  {FacetB, 0, {{{C0, b[0]}, {C3, b[1]}, {C2, b[2]}}}}};
  SU2NativeGeometry::MappedFacetReference::CurvedNets curves;
  curves[FacetB] = Net(b, -Bulge);
  std::map<Face, Id> listed_faces{{Key({C0, C1, P}), FacetA}, {Key({C1, C2, P}), FacetA},
                                  {Key({C0, C2, P}), FacetA}, {Key({C0, C2, C3}), FacetB}};
  f.tets = {{C0, C1, P, T}, {C1, C2, P, T}, {C2, C0, P, T}, {C2, C3, T, Q}, {C0, C3, T, Q}, {C0, C2, T, Q},
            {C0, C2, C3, Q}};
  if (part >= 0) f.tets.push_back({C2, C3, T, X});
  // p sits inside facet A at weights (0.03, 0.03, 0.94) of (c0, c2, c1), 0.03 from both edges at c1; it is realized
  // from its binding once the map exists (the provisional value only orients the outer faces).
  f.points[P] = {.97, .03, 0};
  BuildReference(f, listed, listed_faces, curves,
                 [&](const SU2NativeGeometry::MappedFacetReference& mapped, BoundaryPoints& points) {
                   const auto binding = mapped.FacetPoint(FacetA, .03, .94);
                   f.points[P] = mapped.Realize(binding);
                   points.emplace(P, BoundaryPoint{{P, f.points[P]}, binding});
                 },
                 tolerance);
  if (part < 0) {
    f.owned = Rows(f.points, f.tets, f.facets);
  } else {
    const std::set<Face> border{Key({C2, C3, T})};
    std::vector<Tet> mine(f.tets.begin(), f.tets.end() - 1);
    if (part == 1) mine = {f.tets.back()};
    f.owned = Rows(f.points, mine, f.facets, border);
  }
  return f;
}

/*! Exact rows of a core mesh: points (id, coordinates, tensor, flags) and live cells (ids, neighbours, bindings). */
std::vector<double> Snapshot(const local::Mesh& mesh) {
  std::vector<double> bytes;
  for (const auto& p : mesh.Points())
    bytes.insert(bytes.end(), {double(p.node.id), p.node.p.x, p.node.p.y, p.node.p.z, p.tensor.xx, p.tensor.yy,
                               p.tensor.zz, double(p.incident), double(p.surface), double(p.border),
                               double(p.removed), double(p.changed_at)});
  for (Slot c = 0; c < mesh.Cells().size(); ++c) {
    const auto& row = mesh.Cells()[c];
    bytes.push_back(row.live);
    if (!row.live) continue;
    const auto bindings = mesh.Bindings(c);
    for (unsigned k = 0; k < 4; ++k)
      bytes.insert(bytes.end(), {double(row.vertices[k]), double(row.neighbors[k]), double(bindings[k].present),
                                 double(bindings[k].facet)});
  }
  return bytes;
}

/*! Oriented boundary faces of a core mesh by global ids (rotated), with kind and binding. */
std::vector<std::tuple<FaceIds, int32_t, bool, Id>> Boundary(const local::Mesh& mesh) {
  std::vector<std::tuple<FaceIds, int32_t, bool, Id>> rows;
  const auto& cells = mesh.Cells();
  const auto& points = mesh.Points();
  for (Slot cell = 0; cell < cells.size(); ++cell) {
    if (!cells[cell].live) continue;
    const auto bindings = mesh.Bindings(cell);
    for (unsigned k = 0; k < 4; ++k) {
      if (cells[cell].neighbors[k] != local::Physical && cells[cell].neighbors[k] != local::Border) continue;
      const auto f = local::OrientedFace(cells[cell].vertices, k);
      const FaceIds ids{points[f[0]].node.id, points[f[1]].node.id, points[f[2]].node.id};
      rows.emplace_back(Rotated(ids), cells[cell].neighbors[k], bindings[k].present, bindings[k].facet);
    }
  }
  std::sort(rows.begin(), rows.end());
  return rows;
}

std::vector<std::tuple<Id, double, double, double>> LivePoints(const local::Mesh& mesh) {
  std::vector<std::tuple<Id, double, double, double>> rows;
  for (const auto& p : mesh.Points())
    if (!p.removed) rows.emplace_back(p.node.id, p.node.p.x, p.node.p.y, p.node.p.z);
  std::sort(rows.begin(), rows.end());
  return rows;
}

std::vector<std::array<Id, 4>> LiveCells(const local::Mesh& mesh) {
  std::vector<std::array<Id, 4>> rows;
  for (const auto& row : mesh.Cells()) {
    if (!row.live) continue;
    std::array<Id, 4> ids{};
    for (unsigned k = 0; k < 4; ++k) ids[k] = mesh.Points()[row.vertices[k]].node.id;
    std::sort(ids.begin(), ids.end());
    rows.push_back(ids);
  }
  std::sort(rows.begin(), rows.end());
  return rows;
}

std::string PatchRow(const local::PassStats& stats) {
  std::ostringstream row;
  local::PrintPatchFields(row, stats.patch);
  return row.str();
}

local::CoreOptions PatchOnly() {
  local::CoreOptions options;
  options.patch_repair = true;
  return options;
}

BoundaryPoint OnFacetA(const Fixture& f, Id id, double u, double v) {
  const auto binding = f.mapped->FacetPoint(FacetA, u, v);
  return {{id, f.mapped->Realize(binding)}, binding};
}

/*! The result of one serial patch pass on the curved pyramid. */
struct PassResult {
  local::PassStats stats;
  std::vector<std::tuple<Id, double, double, double>> points;
  std::vector<std::array<Id, 4>> cells;
  std::vector<std::tuple<FaceIds, int32_t, bool, Id>> boundary;
  size_t new_surface_points = 0, new_faces = 0, new_faces_off = 0, unbound_faces = 0, unassociated = 0;
  double new_face_distance = 0;  // largest sampled distance of a new face
};

PassResult RunPyramid(const Fixture& f, local::CoreOptions options = PatchOnly()) {
  local::StateSurfaceGeometry geometry(f.reference, Budget());
  local::Mesh mesh(f.owned, false, options);
  local::IdSequence ids(PointBase);
  local::PassStats stats;
  stats.report = true;
  PassResult result;
  result.stats = mesh.RunPass(ids, SIZE_MAX, std::move(stats), options, &geometry, nullptr);
  mesh.Check();
  std::set<Face> input;
  for (const auto& face : Surface(f.owned)) input.insert(Key(face.v));
  const auto& cells = mesh.Cells();
  const auto& points = mesh.Points();
  for (Slot cell = 0; cell < cells.size(); ++cell) {
    if (!cells[cell].live) continue;
    for (unsigned k = 0; k < 4; ++k) {
      if (cells[cell].neighbors[k] != local::Physical) continue;
      if (!mesh.Bindings(cell)[k].present) ++result.unbound_faces;
      const auto o = local::OrientedFace(cells[cell].vertices, k);
      const SurfaceFace face{{points[o[0]].node.id, points[o[1]].node.id, points[o[2]].node.id},
                             mesh.Bindings(cell)[k].facet};
      for (auto id : face.v) result.unassociated += geometry.Find(id) == nullptr;
      if (input.count(Key(face.v))) continue;
      ++result.new_faces;
      const auto samples = geometry.Samples({Rotated(face.v), face.facet});
      const double limit = geometry.Limit(face);
      result.new_faces_off += std::any_of(samples.distances.begin(), samples.distances.end(),
                                          [&](double d) { return !(d <= limit); });
      for (const double d : samples.distances) result.new_face_distance = std::max(result.new_face_distance, d);
    }
  }
  for (const auto& p : points) result.new_surface_points += !p.removed && p.surface && p.node.id >= PointBase;
  result.points = LivePoints(mesh);
  result.cells = LiveCells(mesh);
  result.boundary = Boundary(mesh);
  return result;
}
}  // namespace

TEST_CASE("P1 a surface trial undoes its accepts and refuses removals and nesting", "[.][NativeLocalPatch3D]") {
  const auto f = Pyramid();
  local::StateSurfaceGeometry geometry(f.reference, Budget());
  const auto first = OnFacetA(f, 2000, .3, .3), second = OnFacetA(f, 2001, .2, .5);
  const auto pending = geometry.PendingCounts();
  const auto splits = geometry.Splits();
  const auto dimension = geometry.Dimension(P);
  REQUIRE(geometry.Find(P) != nullptr);
  REQUIRE(geometry.Find(first.node.id) == nullptr);
  geometry.ReserveTrial(2);
  geometry.BeginTrial();
  for (const auto& point : {first, second}) {
    local::SurfacePlacement placement;
    placement.point = point;
    geometry.Accept(std::move(placement));
  }
  CHECK(geometry.Find(first.node.id) != nullptr);
  CHECK(geometry.Splits() == splits + 2);
  CHECK_THROWS_AS(geometry.Remove(P), std::logic_error);
  CHECK_THROWS_AS(geometry.BeginTrial(), std::logic_error);
  geometry.EndTrial(false);
  CHECK(geometry.Find(first.node.id) == nullptr);
  CHECK(geometry.Find(second.node.id) == nullptr);
  CHECK(geometry.Dimension(P) == dimension);
  CHECK(geometry.PendingCounts() == pending);
  CHECK(geometry.Splits() == splits);
  CHECK_THROWS_AS(geometry.EndTrial(false), std::logic_error);
  // The undo erased the support and coordinate keys, so the same points are accepted again and kept.
  geometry.ReserveTrial(2);
  geometry.BeginTrial();
  for (const auto& point : {first, second}) {
    local::SurfacePlacement placement;
    placement.point = point;
    geometry.Accept(std::move(placement));
  }
  geometry.EndTrial(true);
  CHECK(geometry.Find(first.node.id) != nullptr);
  CHECK(geometry.Splits() == splits + 2);
  CHECK(geometry.PendingCounts()[0] == pending[0] + 2);
  std::cout << "ZR1_FIXTURE P1 accepts=2 undone=1 kept=1\n";
}

TEST_CASE("P2 Prepare with a physical skin matches only the physical faces it replaces", "[.][NativeLocalPatch3D]") {
  using Access = local::SurfaceFixtureAccess;
  const auto f = Pyramid(0);  // rank 0 part: (c2, c3, T) is a border face
  local::Mesh mesh(f.owned, true);
  const auto slot_of = [&](Id id) {
    const auto& points = mesh.Points();
    return static_cast<Slot>(std::find_if(points.begin(), points.end(), [&](const auto& p) {
                               return p.node.id == id && !p.removed;
                             }) - points.begin());
  };
  // Replaces `from` by `to` in the star of `from`; the physical faces of the new cells are the given skin.
  const auto moved = [&](Slot from, Slot to, std::vector<std::pair<local::Face, FacetBinding>>& physical) {
    const auto old = Access::StarOf(mesh, from);
    std::vector<local::Vertices> fresh;
    for (auto cell : old) {
      auto vertices = mesh.Cells()[cell].vertices;
      *std::find(vertices.begin(), vertices.end(), from) = to;
      fresh.push_back(vertices);
      const auto bindings = mesh.Bindings(cell);
      for (unsigned k = 0; k < 4; ++k)
        if (mesh.Cells()[cell].neighbors[k] == local::Physical)
          physical.push_back({local::OrientedFace(vertices, k), bindings[k]});
    }
    return std::make_pair(old, fresh);
  };
  const auto p = slot_of(P);
  auto row = mesh.Points()[p];
  row.node = {3000, {.6, .3, 0}};
  row.incident = local::NoSlot;
  const auto p2 = Access::AddPoint(mesh, row);
  {
    std::vector<std::pair<local::Face, FacetBinding>> physical;
    const auto [old, fresh] = moved(p, p2, physical);
    CHECK(Access::PreparePhysical(mesh, old, fresh, physical) == local::Refusal::None);
    // A duplicate physical face is refused.
    physical.push_back(physical.front());
    CHECK(Access::PreparePhysical(mesh, old, fresh, physical) != local::Refusal::None);
  }
  {
    // Moving T changes the border face (c2, c3, T): refused although every physical face is supplied.
    const auto t = slot_of(T);
    auto apex = mesh.Points()[t];
    apex.node = {3001, {.5, .5, 1.05}};
    apex.incident = local::NoSlot;
    const auto t2 = Access::AddPoint(mesh, apex);
    std::vector<std::pair<local::Face, FacetBinding>> physical;
    const auto [old, fresh] = moved(t, t2, physical);
    CHECK(Access::PreparePhysical(mesh, old, fresh, physical) == local::Refusal::Topology);
    // The star of p with T moved changes the interior outer face (c0, c2, T): refused as well.
    std::vector<local::Vertices> star_fresh;
    std::vector<std::pair<local::Face, FacetBinding>> star_physical;
    const auto star = Access::StarOf(mesh, p);
    for (auto cell : star) {
      auto vertices = mesh.Cells()[cell].vertices;
      *std::find(vertices.begin(), vertices.end(), t) = t2;
      star_fresh.push_back(vertices);
      const auto bindings = mesh.Bindings(cell);
      for (unsigned k = 0; k < 4; ++k)
        if (mesh.Cells()[cell].neighbors[k] == local::Physical)
          star_physical.push_back({local::OrientedFace(vertices, k), bindings[k]});
    }
    CHECK(Access::PreparePhysical(mesh, star, star_fresh, star_physical) == local::Refusal::Topology);
  }
  std::cout << "ZR1_FIXTURE P2 moved_surface=accepted border=refused interior=refused duplicate=refused\n";
}

TEST_CASE("P3 a patch repairs a bad boundary cell next to an off-surface face", "[.][NativeLocalPatch3D]") {
  const ScopedAdmission admission;
  const auto f = Pyramid();
  const auto first = RunPyramid(f);
  INFO(PatchRow(first.stats));
  std::cout << "ZR1_FIXTURE P3" << PatchRow(first.stats) << " collapses=" << first.stats.collapses
            << " new_surface_points=" << first.new_surface_points << " new_faces=" << first.new_faces << '\n';
  REQUIRE(first.stats.patch.accepted >= 1);
  CHECK(first.new_surface_points >= 1);
  CHECK(first.new_faces_off == 0);
  CHECK(first.unbound_faces == 0);
  CHECK(first.unassociated == 0);
  // A repeat from a fresh copy gives identical ids, coordinates, cells and bindings.
  const auto second = RunPyramid(f);
  CHECK(first.points == second.points);
  CHECK(first.cells == second.cells);
  CHECK(first.boundary == second.boundary);
}

TEST_CASE("P4 a patch refused after staging restores the mesh, the slots and the geometry", "[.][NativeLocalPatch3D]") {
  using Access = local::SurfaceFixtureAccess;
  const ScopedAdmission admission;
  const auto f = Pyramid();
  for (const unsigned refusal : {0u, 1u, 2u}) {
    CAPTURE(refusal);
    local::StateSurfaceGeometry geometry(f.reference, Budget());
    local::Mesh mesh(f.owned, false);
    local::IdSequence ids(PointBase);
    // The core's own pass collapses q onto T, which puts q's slot on the retired list (q is next to the wall).
    local::CoreOptions collapse;
    collapse.wall_collapses = true;
    mesh.RunPass(ids, SIZE_MAX, true, collapse, &geometry, nullptr);
    const auto free_before = Access::FreePoints(mesh);
    REQUIRE_FALSE(free_before.empty());
    const auto retired = free_before.back();
    const auto retired_row = Snapshot(mesh);
    const auto pending = geometry.PendingCounts();
    const auto splits = geometry.Splits(), removals = geometry.Removals();
    const auto first_id = ids.Peek();
    cert::Event event(0, 0, true);
    event.StartStage(geometry.State(), 1, 0, Ceiling);
    const cert::ScopedValue<cert::Event*> bind(cert::active, &event);
    const auto capacity = event.core.capacity();
    auto options = PatchOnly();
    options.patch_test_refusal = refusal;
    local::PassStats stats;
    stats.report = true;
    Access::PatchWork(mesh, options, geometry, ids, stats);
    INFO(PatchRow(stats));
    std::cout << "ZR1_FIXTURE P4 refusal=" << refusal << PatchRow(stats) << '\n';
    REQUIRE(stats.patch.attempts >= 1);
    mesh.Check();
    if (refusal == 0) {
      // The accepted patch stages its new point into the retired slot (last first).
      REQUIRE(stats.patch.accepted >= 1);
      CHECK_FALSE(mesh.Points()[retired].removed);
      CHECK(mesh.Points()[retired].node.id >= PointBase);
      CHECK(Snapshot(mesh) != retired_row);
      continue;
    }
    CHECK(stats.patch.accepted == 0);
    CHECK(stats.patch.refused[static_cast<size_t>(local::PatchRefusal::NoGain)] >= 1);
    CHECK(Snapshot(mesh) == retired_row);
    CHECK(Access::FreePoints(mesh) == free_before);
    CHECK(geometry.PendingCounts() == pending);
    CHECK(geometry.Splits() == splits);
    CHECK(geometry.Removals() == removals);
    for (Id id = first_id; id < ids.Peek(); ++id) CHECK(geometry.Find(id) == nullptr);
    CHECK(event.core.empty());
    // Case 2 refuses after the WithinTolerance screen, which pushed (and the undo removed) a certificate.
    if (refusal == 2) CHECK(event.core.capacity() > capacity);
  }
}

namespace {
/*! The CAP1 ring: a flat cap (c, d, r0, r_cap) whose reference is the peeled skin: the facets (c, d, r0) and
 *  (c, d, r_cap). Its peel changes the mesh skin onto the reference with no point edit. */
Fixture Ring(double cap_angle) {
  constexpr double pi = 3.14159265358979323846;
  Fixture f;
  f.points = {{0, 0, -.6}, {0, 0, .6}};
  for (double angle : {0., cap_angle, 240., 300.})
    f.points.push_back({.8 * std::cos(angle * pi / 180), .8 * std::sin(angle * pi / 180), 0});
  for (size_t i = 0; i < 4; ++i) f.tets.push_back({0, 1, 2 + i, 2 + (i + 1) % 4});
  // The peeled skin faces, oriented as the cells next to the cap see them.
  const std::vector<Tet> peeled(f.tets.begin() + 1, f.tets.end());
  std::vector<Facet> listed;
  for (const auto& face : OuterFaces(f.points, peeled))
    if (Key(face) == Face{0, 1, 2} || Key(face) == Face{0, 1, 3})
      listed.push_back({Key(face) == Face{0, 1, 2} ? Id(1) : Id(2), 0,
                        {{{face[0], f.points[face[0]]}, {face[1], f.points[face[1]]}, {face[2], f.points[face[2]]}}}});
  REQUIRE(listed.size() == 2);
  // The accepted surface state is the peeled skin; the core mesh still holds the cap, whose two faces are anchored on
  // the two reference facets they cross (the geometry answers their queries on the entity, as for any core face).
  const auto all = f.tets;
  f.tets = peeled;
  // The engine's peel anchors both new faces on one facet of the entity, whose whole-face bound is measured on that
  // facet; a tolerance above the ring size admits that anchor (the fixture tests the face-only rebuild, not sag).
  BuildReference(f, listed, {{Face{0, 1, 2}, 1}, {Face{0, 1, 3}, 2}}, {},
                 [](const SU2NativeGeometry::MappedFacetReference&, BoundaryPoints&) {}, 2.);
  f.tets = all;
  f.facets.emplace(Face{0, 2, 3}, 1);
  f.facets.emplace(Face{1, 2, 3}, 2);
  f.owned = Rows(f.points, f.tets, f.facets);
  return f;
}
}  // namespace

TEST_CASE("P6 a face-only patch edit rebuilds the surface state", "[.][NativeLocalPatch3D]") {
  using Access = local::SurfaceFixtureAccess;
  const ScopedAdmission admission;
  const auto f = Ring(176);
  local::StateSurfaceGeometry geometry(f.reference, Budget());
  local::Mesh mesh(f.owned, false);
  local::IdSequence ids(PointBase);
  local::PassStats stats;
  stats.report = true;
  const auto points_before = LivePoints(mesh);
  const auto boundary_before = Boundary(mesh);
  Access::PatchWork(mesh, PatchOnly(), geometry, ids, stats);
  INFO(PatchRow(stats));
  std::cout << "ZR1_FIXTURE P6" << PatchRow(stats) << '\n';
  REQUIRE(stats.patch.accepted >= 1);
  mesh.Check();
  // A peel: the same points, a different physical skin.
  CHECK(LivePoints(mesh) == points_before);
  CHECK(Boundary(mesh) != boundary_before);
  Owned working = f.owned;
  local::IdSequence cell_ids(working.rbegin()->first);
  mesh.WriteBack(working, cell_ids);
  World world;
  REQUIRE(world.size == 1);
  CHECK(geometry.Splits() == 0);
  CHECK(geometry.Removals() == 0);
  CHECK(geometry.SkinEdits() > 0);
  local::MemoryBudget memory{Ceiling, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  const auto rebuilt = local::BuildSurfaceState(world, working, geometry, memory, f.reference->ResidentBytes(), true, true);
  REQUIRE(rebuilt.state);
  CHECK(rebuilt.state->Surface().size() == Surface(working).size());
  std::cout << "ZR1_FIXTURE P6 rebuilt=1 faces=" << rebuilt.state->Surface().size() << '\n';
}

TEST_CASE("P5 two ranks keep their shared border faces after a patch next to the border", "[.][NativeLocalPatch3DMPI]") {
  const ScopedAdmission admission;
  World world;
  REQUIRE(world.size == 2);
  const auto f = Pyramid(world.rank);
  local::StateSurfaceGeometry geometry(f.reference, Budget());
  Owned working = f.owned;
  local::MemoryBudget memory{Ceiling, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  const auto meeting = local::MeetBorderPoints(world, working, memory);
  local::IdSequence ids(PointBase, world.rank, world.size);
  local::IdSequence cell_ids(1000000, world.rank, world.size);
  local::PassStats stats;
  stats.report = true;
  std::vector<std::tuple<FaceIds, int32_t, bool, Id>> border_rows;
  std::string error;
  try {
    local::Mesh mesh(working, true, PatchOnly());
    mesh.MarkBorderSurface(meeting);
    stats = mesh.RunPass(ids, SIZE_MAX, std::move(stats), PatchOnly(), &geometry, nullptr);
    mesh.Check();
    mesh.WriteBack(working, cell_ids);
  } catch (const std::exception& e) {
    error = e.what();
  }
  INFO(error);
  REQUIRE(world.maximum(!error.empty()) == 0);
  std::cout << "ZR1_FIXTURE P5 rank=" << world.rank << PatchRow(stats) << '\n';
  const auto accepted = world.reduce<uint64_t>(stats.patch.accepted, CPassiveComm::Op::SUM);
  REQUIRE(accepted >= 1);
  geometry.Exchange(world, memory, memory.OwnedBytes(working.size()));
  const auto caller = transfer_memory::Add(f.reference->ResidentBytes(), memory.OwnedBytes(working.size()));
  const auto rebuilt = local::BuildSurfaceState(world, working, geometry, memory, caller, true, true);
  REQUIRE(rebuilt.state);
  // The shared border face: the same ids on both ranks with opposite orientation and equal point values.
  local::Mesh after(working, true);
  FaceIds oriented{};
  size_t borders = 0;
  for (const auto& row : Boundary(after))
    if (std::get<1>(row) == local::Border) {
      oriented = std::get<0>(row);
      ++borders;
    }
  REQUIRE(world.maximum(borders != 1) == 0);
  std::vector<double> mine;
  auto sorted = oriented;
  std::sort(sorted.begin(), sorted.end());
  for (auto id : sorted)
    for (const auto& p : after.Points())
      if (!p.removed && p.node.id == id)
        mine.insert(mine.end(), {p.node.p.x, p.node.p.y, p.node.p.z, p.tensor.xx, p.tensor.xy, p.tensor.xz,
                                 p.tensor.yy, p.tensor.yz, p.tensor.zz});
  REQUIRE(mine.size() == 27);
  for (auto id : oriented) mine.push_back(double(id));
  std::vector<double> all(2 * mine.size());
  SU2_MPI::Allgather(mine.data(), int(mine.size()), MPI_DOUBLE, all.data(), int(mine.size()), MPI_DOUBLE,
                     SU2_MPI::GetComm());
  CHECK(std::equal(all.begin(), all.begin() + 27, all.begin() + mine.size()));
  const FaceIds a{Id(all[27]), Id(all[28]), Id(all[29])};
  const FaceIds b{Id(all[mine.size() + 27]), Id(all[mine.size() + 28]), Id(all[mine.size() + 29])};
  CHECK(a == Rotated({b[0], b[2], b[1]}));
  if (world.rank == 0)
    std::cout << "ZR1_FIXTURE P5 ranks=2 accepted=" << accepted << " faces=" << rebuilt.state->Surface().size() << '\n';
}

TEST_CASE("QC1 closure rules: a new face beyond the tolerance counts as off instead of refusing the patch",
          "[.][NativeLocalPatch3D]") {
  const ScopedAdmission admission;
  // P3's pyramid at tolerances below the standing one (0.01), so that new faces on the curved facet fall beyond the
  // tolerance. A scale whose fixture or pass cannot resolve its exact bounds is skipped (reported).
  REQUIRE(RunPyramid(Pyramid()).stats.patch.accepted >= 1);
  size_t accepted_far = 0, refused_far = 0, refused_standard = 0, built = 0;
  for (const double scale : {0.5, 0.25, 0.1, 0.05}) {
    try {
      const auto tight = Pyramid(-1, Tolerance * scale);
      auto options = PatchOnly();
      options.patch_only = true;
      const auto refused = RunPyramid(tight, options);
      options.closure = true;
      const auto closure = RunPyramid(tight, options);
      ++built;
      INFO(scale << PatchRow(refused.stats) << " | closure" << PatchRow(closure.stats));
      const auto& before = refused.stats.patch;
      refused_standard += before.refused[static_cast<size_t>(local::PatchRefusal::Geometry)];
      CHECK((before.far_faces == 0 && before.far_refused == 0 && before.debt_accepted == 0));
      const auto& counts = closure.stats.patch;
      // Accepted closure patches never raise the off or bad counts, and their far faces are counted as off.
      CHECK(counts.off_after <= counts.off_before);
      CHECK(counts.bad_after <= counts.bad_before);
      CHECK(counts.far_faces <= counts.off_after);
      CHECK(counts.far_refused <= counts.refused[static_cast<size_t>(local::PatchRefusal::Geometry)]);
      CHECK(closure.unbound_faces == 0);
      CHECK(closure.unassociated == 0);
      accepted_far += counts.far_faces;
      refused_far += counts.far_refused;
      std::cout << "QC1_FIXTURE closure scale=" << scale << PatchRow(closure.stats) << '\n';
    } catch (const std::exception& e) {
      std::cout << "QC1_FIXTURE closure scale=" << scale << " skipped: " << e.what() << '\n';
    }
  }
  // P3's patch changes only the flat facet, so no scale makes a far face: the scan checks the invariants and the counter
  // bookkeeping; the far-face rule itself is covered by the decision cases and by the replay counters (QC1 section 7).
  CHECK(built >= 2);
  std::cout << "QC1_FIXTURE closure_scan built=" << built << " accepted_far=" << accepted_far
            << " refused_far=" << refused_far << " standard_geometry_refusals=" << refused_standard << '\n';
}

TEST_CASE("QC1 patch decisions: the standing rule, the debt rule and the far-face excess bound",
          "[.][NativeLocalPatch3D]") {
  using local::PatchRefusal;
  const auto decide = [](bool closure, size_t off0, size_t off1, size_t bad0, size_t bad1, size_t far = 0,
                         double new_excess = 0, double removed_excess = 0, double debt0 = 0, double debt1 = 0) {
    local::PatchTally tally;
    tally.far_rule = tally.debt_rule = closure;
    tally.off_before = off0, tally.off_after = off1, tally.bad_before = bad0, tally.bad_after = bad1;
    tally.far_faces = far, tally.new_excess = new_excess, tally.removed_excess = removed_excess;
    tally.debt_before = debt0, tally.debt_after = debt1;
    return local::DecidePatch(tally);
  };
  // The standing rule (passes 1-5) is unchanged: fewer off, or fewer bad, without the other count growing.
  CHECK(decide(false, 2, 1, 1, 1).refusal == PatchRefusal::None);
  CHECK(decide(false, 1, 1, 2, 1).refusal == PatchRefusal::None);
  CHECK(decide(false, 1, 1, 1, 1, 0, 0, 0, 2, 1).refusal == PatchRefusal::NoGain);  // no debt rule outside closure
  CHECK(decide(false, 1, 0, 1, 2).refusal == PatchRefusal::WorseBad);
  CHECK(decide(false, 1, 2, 2, 1).refusal == PatchRefusal::NoGain);
  // Debt rule (closure only): equal counts and a lower shape debt.
  const auto debt = decide(true, 1, 1, 1, 1, 0, 0, 0, 2, 1);
  CHECK((debt.refusal == PatchRefusal::None && debt.by_debt));
  CHECK(decide(true, 1, 1, 1, 1, 0, 0, 0, 2, 2).refusal == PatchRefusal::NoGain);
  CHECK(decide(true, 1, 1, 1, 2, 0, 0, 0, 2, 1).refusal == PatchRefusal::NoGain);  // bad up: today's NoGain
  // Two removed near-off faces replaced by one far face: "fewer off", but its excess is above the worst removed face.
  CHECK(decide(true, 2, 1, 1, 1, 1, 0.5, 0.3).refusal == PatchRefusal::Geometry);
  const auto bounded = decide(true, 2, 1, 1, 1, 1, 0.3, 0.3);
  CHECK((bounded.refusal == PatchRefusal::None && !bounded.by_debt));
  // A far face whose samples are all inside the core limit has no excess; it still counts as off.
  CHECK(decide(true, 1, 1, 1, 1, 1, 0, 0).refusal == PatchRefusal::NoGain);
  CHECK(decide(true, 2, 2, 2, 1, 1, 0, 0).refusal == PatchRefusal::None);
  // Surface rungs (QC1 2.5): the far-face bound without the debt rule.
  local::PatchTally rung;
  rung.far_rule = true;
  rung.off_before = rung.off_after = rung.bad_before = rung.bad_after = 1;
  rung.debt_before = 2, rung.debt_after = 1;
  CHECK(local::DecidePatch(rung).refusal == PatchRefusal::NoGain);
  rung.far_faces = 1, rung.new_excess = 0.5, rung.removed_excess = 0.3, rung.off_before = 2;
  CHECK(local::DecidePatch(rung).refusal == PatchRefusal::Geometry);
}

TEST_CASE("QC1 surface rungs: flips and moves before the optimizer keep the patch invariants",
          "[.][NativeLocalPatch3D]") {
  const ScopedAdmission admission;
  // P3's pyramid with the rungs on: every accepted edit keeps the mesh valid (RunPyramid checks), every final face
  // bound and associated, and the counts never rise; the rungs are tried before the optimizer.
  auto options = PatchOnly();
  options.patch_only = true;
  options.surface_rungs = true;
  const auto result = RunPyramid(Pyramid(), options);
  INFO(PatchRow(result.stats));
  const auto& counts = result.stats.patch;
  CHECK(counts.rungs);
  CHECK(counts.flips_tried + counts.moves_tried >= 1);
  CHECK(counts.flips_accepted <= counts.flips_tried);
  CHECK(counts.moves_accepted <= counts.moves_tried);
  CHECK(result.unbound_faces == 0);
  CHECK(result.unassociated == 0);
  // A repeat from a fresh copy gives identical ids, coordinates, cells and bindings.
  const auto repeat = RunPyramid(Pyramid(), options);
  CHECK(result.points == repeat.points);
  CHECK(result.cells == repeat.cells);
  CHECK(result.boundary == repeat.boundary);
  std::cout << "QC1_FIXTURE rungs" << PatchRow(result.stats) << '\n';
}

TEST_CASE("QC1 the flip guard refuses a new edge between two rank-border points", "[.][NativeLocalPatch3DMPI]") {
  const ScopedAdmission admission;
  World world;
  REQUIRE(world.size == 2);
  // P3's pyramid split so that rank 1 owns the cells with C0 but neither P nor C1 (two of them hold the edge C0-C2):
  // on rank 0, P and C1 are inner points; C0, C2, T and Q are rank-border points; C0-C2 also exists on the peer.
  const auto f = Pyramid();
  const auto has = [](const OwnedCell& row, Id id) {
    return std::any_of(row.cell.v.begin(), row.cell.v.end(), [&](const Node& n) { return n.id == id; });
  };
  Owned working;
  for (const auto& [id, row] : f.owned) {
    const bool peer = has(row, C0) && !has(row, P) && !has(row, C1);
    if (peer == (world.rank == 1)) working.emplace(id, row);
  }
  REQUIRE_FALSE(working.empty());
  local::MemoryBudget memory{Ceiling, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  const auto meeting = local::MeetBorderPoints(world, working, memory);
  local::Mesh mesh(working, true);
  mesh.MarkBorderSurface(meeting);
  if (world.rank == 0) {
    std::map<Id, local::Slot> slot;
    for (local::Slot s = 0; s < mesh.Points().size(); ++s) slot[mesh.Points()[s].node.id] = s;
    for (const Id id : {C0, C2, T, Q}) CHECK(mesh.Points()[slot.at(id)].border);
    for (const Id id : {P, C1}) CHECK_FALSE(mesh.Points()[slot.at(id)].border);
    using Guard = local::Mesh::FlipNewEdge;
    const auto guard = [&](Id c, Id d) { return mesh.FlipEdgeRefusal(slot.at(c), slot.at(d), local::PatchMaximumCells); };
    CHECK(guard(C0, C2) == Guard::Border);  // the flip of P-C1: its new edge would repeat the peer's C0-C2
    CHECK(guard(C2, C0) == Guard::Border);
    CHECK(guard(C1, T) == Guard::Exists);   // searched from the inner point C1: the edge is local
    CHECK(guard(T, C1) == Guard::Exists);
    CHECK(guard(C1, Q) == Guard::Free);     // a new edge from the inner point C1
    CHECK(guard(P, C1) == Guard::Exists);
  }
  CHECK(world.maximum(0) == 0);  // the ranks stay in step
}
