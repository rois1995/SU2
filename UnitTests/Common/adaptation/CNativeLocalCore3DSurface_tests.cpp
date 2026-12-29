/*!
 * \file CNativeLocalCore3DSurface_tests.cpp
 * \brief Local surface ring replacement, placement guards and length/distance sweeps.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "native_local_fixture_access.hpp"
#include "native_local_embedding.hpp"
#include "native_local_surface_probe.hpp"
#include "../../../Common/include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../Common/include/adaptation/CNativeCurvedReference.hpp"
#include "../../../Common/include/adaptation/CNativeRuntimeProfile3D.hpp"

#if defined(HAVE_OCCT) && !defined(_WIN32)
#include "../../../Common/include/adaptation/CNativeCADReference3D.hpp"
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepTools.hxx>
#include <gp_Cylinder.hxx>
#include <gp_Pln.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#endif

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace {
using namespace SU2Native3D;
namespace local = SU2NativeLocal3D;
using Tet = std::array<size_t, 4>;

constexpr Edge BoxDiagonal{0, 2};
constexpr Face AskingFace{0, 1, 2}, LockedFace{0, 2, 3};
constexpr Edge LockedSide{2, 3}, FirstTerminal{3, 6};

bool Holds(const Face& face, Id id) { return std::find(face.begin(), face.end(), id) != face.end(); }

Face Key(Face face) {
  std::sort(face.begin(), face.end());
  return face;
}

Edge EdgeKey(const std::array<Node, 2>& nodes) {
  return {std::min(nodes[0].id, nodes[1].id), std::max(nodes[0].id, nodes[1].id)};
}

Point Midpoint(Point a, Point b) { return {.5 * (a.x + b.x), .5 * (a.y + b.y), .5 * (a.z + b.z)}; }

Face FaceAt(const Cell& cell, unsigned face) {
  constexpr unsigned order[4][3]{{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}};
  return {cell.v[order[face][0]].id, cell.v[order[face][1]].id, cell.v[order[face][2]].id};
}

Owned BoundMesh(const std::vector<Point>& points, const std::vector<Tet>& tets, double metric) {
  Owned owned;
  std::map<Face, std::vector<std::pair<Id, unsigned>>> uses;
  for (const auto& tet : tets) {
    OwnedCell row;
    row.cell.id = owned.size() + 1;
    row.sensor_present = true;
    row.sensor.fill({metric, 0, 0, metric, 0, metric});
    auto& nodes = row.cell.v;
    for (unsigned k = 0; k < 4; ++k) nodes[k] = {tet[k], points.at(tet[k])};
    if (Orientation(nodes[0].p, nodes[1].p, nodes[2].p, nodes[3].p) < 0) std::swap(nodes[0], nodes[1]);
    REQUIRE(Orientation(nodes[0].p, nodes[1].p, nodes[2].p, nodes[3].p) > 0);
    for (unsigned f = 0; f < 4; ++f) uses[Key(FaceAt(row.cell, f))].emplace_back(row.cell.id, f);
    owned.emplace(row.cell.id, row);
  }
  Id facet = 1;
  for (const auto& entry : uses) {
    REQUIRE(entry.second.size() <= 2);
    if (entry.second.size() != 1) continue;
    const auto [id, face] = entry.second.front();
    owned.at(id).physical[face] = {true, facet++};
  }
  return owned;
}

Owned Box(double metric = 1, double corner_x = 0) {
  return BoundMesh({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {corner_x, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}},
                   {{0, 6, 1, 2}, {0, 6, 2, 3}, {0, 6, 3, 7}, {0, 6, 7, 4}, {0, 6, 4, 5}, {0, 6, 5, 1}}, metric);
}

Owned SkewedBox(bool border) {
  auto rows = Box(1, -1);
  if (border) {
    auto& row = rows.at(2);
    for (unsigned f = 0; f < 4; ++f)
      if (Key(FaceAt(row.cell, f)) == Face{2, 3, 6}) row.physical[f] = {};
  }
  return rows;
}

constexpr double CylinderHeight = 1.25;

Owned Cylinder(size_t layers = 1, double layer_height = CylinderHeight) {
  constexpr size_t sides = 8, stride = sides + 1;
  const double angle = 2 * std::acos(-1.) / sides;
  std::vector<Point> points;
  for (size_t layer = 0; layer <= layers; ++layer) {
    const double z = layer_height * layer;
    points.push_back({0, 0, z});
    for (size_t i = 0; i < sides; ++i) points.push_back({std::cos(angle * i), std::sin(angle * i), z});
  }
  std::vector<Tet> tets;
  for (size_t layer = 0; layer < layers; ++layer) {
    const auto bottom = layer * stride, top = bottom + stride;
    for (size_t i = 1; i <= sides; ++i) {
      const auto next = i % sides + 1;
      const auto a = std::min(i, next), b = std::max(i, next);
      tets.push_back({bottom, bottom + a, bottom + b, top + b});
      tets.push_back({bottom, bottom + a, top + a, top + b});
      tets.push_back({bottom, top, top + a, top + b});
    }
  }
  return BoundMesh(points, tets, 2.25);
}

std::vector<SurfaceFace> Surface(const Owned& owned) {
  std::vector<SurfaceFace> result;
  for (const auto& entry : owned) {
    const auto& row = entry.second;
    for (unsigned f = 0; f < 4; ++f)
      if (row.physical[f].present) result.push_back({FaceAt(row.cell, f), row.physical[f].facet});
  }
  return result;
}

std::vector<SurfaceFace> Surface(const local::Mesh& mesh) {
  std::vector<SurfaceFace> result;
  for (local::Slot cell = 0; cell < mesh.Cells().size(); ++cell) {
    const auto& row = mesh.Cells()[cell];
    if (!row.live) continue;
    Cell nodes;
    for (unsigned i = 0; i < 4; ++i) nodes.v[i] = mesh.Points()[row.vertices[i]].node;
    for (unsigned f = 0; f < 4; ++f)
      if (row.neighbors[f] == local::Physical) result.push_back({FaceAt(nodes, f), mesh.Bindings(cell)[f].facet});
  }
  return result;
}

local::Slot SlotOf(const local::Mesh& mesh, Id id) {
  const auto& points = mesh.Points();
  const auto found = std::find_if(points.begin(), points.end(), [&](const auto& p) { return !p.removed && p.node.id == id; });
  REQUIRE(found != points.end());
  return found - points.begin();
}

template <class... T>
std::vector<char> Bytes(T... values) {
  std::vector<char> bytes;
  RecordStream stream(bytes);
  stream(values...);
  return bytes;
}

std::vector<char> Snapshot(const local::Mesh& mesh) {
  std::vector<char> bytes;
  RecordStream stream(bytes);
  auto points = mesh.Points().size(), cells = mesh.Cells().size();
  stream(points, cells);
  for (auto p : mesh.Points())
    stream(p.node, p.tensor, p.incident, p.surface, p.border, p.removed, p.wall_near, p.unresolved, p.changed_at);
  for (local::Slot i = 0; i < cells; ++i) {
    auto row = mesh.Cells()[i];
    auto bindings = mesh.Bindings(i);
    stream(row.vertices, row.neighbors, row.id, row.version, row.binding, row.stamp, row.live, row.changed,
           row.failed_at, bindings);
  }
  return bytes;
}

std::vector<char> OwnedBytes(const Owned& owned) {
  std::vector<char> bytes;
  RecordStream stream(bytes);
  for (auto entry : owned) stream(entry.second);
  return bytes;
}

class FlatGeometry : public local::SurfaceGeometry {
 public:
  FlatGeometry(const Owned& owned, double offset = 0, bool accept_entity = true)
      : offset_(offset), accept_entity_(accept_entity) {
    for (const auto& entry : owned)
      for (auto node : entry.second.cell.v) nodes_.emplace(node.id, node.p);
  }

  double Tolerance() const override { return .02; }
  bool Feature(const Edge&) const override { return false; }
  unsigned Dimension(Id) const override { throw std::logic_error("Unexpected dimension query on flat fixture."); }
  local::SurfaceSamples Samples(const SurfaceFace&) override { return {}; }
  std::optional<double> Chord(const std::array<Node, 2>&) override { return std::nullopt; }
  local::SurfacePlacement Place(const std::array<Node, 2>& nodes, const std::array<SurfaceFace, 2>& parents,
                                Id id) override {
    auto point = Midpoint(nodes[0].p, nodes[1].p);
    if (EdgeKey(nodes) == BoxDiagonal) point.z += offset_;
    return Placement(point, id, parents[0].facet);
  }
  bool OnEntity(const SurfaceFace&, const BoundaryPoint&) override { return accept_entity_; }
  bool OnEntityFace(const SurfaceFace&) const override {
    throw std::logic_error("Unexpected entity query on flat fixture.");
  }
  bool WithinTolerance(const SurfaceFace&) override {
    throw std::logic_error("Unexpected strict bound query on flat fixture.");
  }
  void Accept(local::SurfacePlacement&& placement) override {
    const auto node = placement.point.node;
    REQUIRE(nodes_.emplace(node.id, node.p).second);
    REQUIRE(created.emplace(node.id, node).second);
  }
  void Remove(Id) override { throw std::logic_error("Unexpected removal on flat fixture."); }

  std::map<Id, Node> created;

 protected:
  static local::SurfacePlacement Placement(Point point, Id id, Id facet) {
    local::SurfacePlacement result;
    result.point.node = {id, point};
    result.point.binding.feature = facet;
    result.refusal = local::SurfaceRefusal::None;
    return result;
  }
  Point At(Id id) const { return nodes_.at(id); }

 private:
  double offset_;
  bool accept_entity_;
  std::map<Id, Point> nodes_;
};

class DistanceBoxGeometry : public FlatGeometry {
 public:
  DistanceBoxGeometry(const Owned& owned, double tolerance, bool feature)
      : FlatGeometry(owned), tolerance_(tolerance), feature_(feature) {}

  double Tolerance() const override { return tolerance_; }
  bool Feature(const Edge& edge) const override { return feature_ && edge == BoxDiagonal; }
  local::SurfaceSamples Samples(const SurfaceFace& candidate) override {
    return Key(candidate.v) == Face{0, 1, 2} ? local::SurfaceSamples{{2 * Limit(), 0, 0, 0}, 0}
                                              : local::SurfaceSamples{};
  }
  std::optional<double> Chord(const std::array<Node, 2>& edge) override {
    return Feature(EdgeKey(edge)) ? std::optional<double>{2 * Limit()} : std::nullopt;
  }
  local::SurfacePlacement Place(const std::array<Node, 2>& nodes, const std::array<SurfaceFace, 2>& parents,
                                Id id) override {
    const auto edge = EdgeKey(nodes);
    attempts.push_back(edge);
    if (edge != BoxDiagonal) return FlatGeometry::Place(nodes, parents, id);
    local::SurfacePlacement result;
    result.refusal = local::SurfaceRefusal::Walk;
    return result;
  }

  std::vector<Edge> attempts;

 private:
  double tolerance_;
  bool feature_;
};

class LockedBoxGeometry : public FlatGeometry {
 public:
  LockedBoxGeometry(const Owned& owned, bool feature) : FlatGeometry(owned), feature_(feature) {}

  bool Feature(const Edge& edge) const override { return feature_ && edge == BoxDiagonal; }
  local::SurfaceSamples Samples(const SurfaceFace& candidate) override {
    const auto face = Key(candidate.v);
    return face == AskingFace || (feature_ && face == LockedFace)
               ? local::SurfaceSamples{{2 * Limit(), 0, 0, 0}, 0}
               : local::SurfaceSamples{};
  }
  std::optional<double> Chord(const std::array<Node, 2>& edge) override {
    REQUIRE(Feature(EdgeKey(edge)));
    ++chord_queries;
    return 2 * Limit();
  }
  local::SurfacePlacement Place(const std::array<Node, 2>& nodes, const std::array<SurfaceFace, 2>& parents,
                                Id id) override {
    attempts.push_back(EdgeKey(nodes));
    return FlatGeometry::Place(nodes, parents, id);
  }

  std::vector<Edge> attempts;
  size_t chord_queries = 0;

 private:
  bool feature_;
};

class CylinderGeometry : public FlatGeometry {
 public:
  explicit CylinderGeometry(const Owned& owned, double cap_height = CylinderHeight, bool refuse_rim = true)
      : FlatGeometry(owned), cap_height_(cap_height), refuse_rim_(refuse_rim) {
    for (const auto& face : Surface(owned)) {
      const auto p = At(face.v[0]), q = At(face.v[1]), r = At(face.v[2]);
      const int cap = p.z == q.z && p.z == r.z ? (p.z == 0 ? 0 : 1) : -1;
      caps_.emplace(face.facet, cap);
    }
  }

  double Tolerance() const override { return .1; }
  bool Feature(const Edge& edge) const override {
    const auto a = At(edge[0]), b = At(edge[1]);
    return a.z == b.z && (a.z == 0 || a.z == cap_height_) && OnCylinder(a) && OnCylinder(b);
  }
  local::SurfaceSamples Samples(const SurfaceFace& face) override {
    if (caps_.at(face.facet) >= 0) return {};
    const auto a = At(face.v[0]), b = At(face.v[1]), c = At(face.v[2]);
    const Point center{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, (a.z + b.z + c.z) / 3};
    return {{Error(center), Error(Midpoint(a, b)), Error(Midpoint(b, c)), Error(Midpoint(c, a))}, 0};
  }
  std::optional<double> Chord(const std::array<Node, 2>& edge) override {
    return Error(Midpoint(edge[0].p, edge[1].p));
  }
  local::SurfacePlacement Place(const std::array<Node, 2>& edge, const std::array<SurfaceFace, 2>& parents,
                                Id id) override {
    const auto key = EdgeKey(edge);
    if (refuse_rim_ && key == Edge{1, 2}) {
      // Leave one measurable feature error so the final reason accounting has a nonzero case.
      local::SurfacePlacement result;
      result.refusal = local::SurfaceRefusal::Feature;
      return result;
    }
    auto point = Midpoint(edge[0].p, edge[1].p);
    if (caps_.at(parents[0].facet) < 0 || caps_.at(parents[1].facet) < 0) {
      const auto radius = Radius(point);
      point.x /= radius;
      point.y /= radius;
    }
    auto result = Placement(point, id, parents[0].facet);
    if (Feature(key)) result.parent = key;
    return result;
  }
  bool OnEntity(const SurfaceFace& face, const BoundaryPoint& middle) override {
    const auto cap = caps_.at(face.facet);
    return std::all_of(face.v.begin(), face.v.end(), [&](Id id) {
      const auto p = id == middle.node.id ? middle.node.p : At(id);
      return cap < 0 ? OnCylinder(p) : p.z == (cap == 0 ? 0 : cap_height_);
    });
  }

 private:
  static double Radius(Point point) { return std::hypot(point.x, point.y); }
  static double Error(Point point) { return std::abs(1 - Radius(point)); }
  static bool OnCylinder(Point point) { return Error(point) < 1e-12; }
  double cap_height_;
  bool refuse_rim_;
  std::map<Id, int> caps_;
};

local::Edge BottomEdge(const local::Mesh& mesh) {
  return {SlotOf(mesh, BoxDiagonal[0]), SlotOf(mesh, BoxDiagonal[1])};
}

void CheckChildBindings(const Owned& initial, const local::Mesh& split, Id midpoint) {
  std::map<Face, Id> expected, observed;
  for (const auto& parent : Surface(initial)) {
    if (!Holds(parent.v, BoxDiagonal[0]) || !Holds(parent.v, BoxDiagonal[1])) continue;
    for (const auto end : BoxDiagonal) {
      auto child = parent.v;
      *std::find(child.begin(), child.end(), end) = midpoint;
      expected.emplace(Key(child), parent.facet);
    }
  }
  for (const auto& child : Surface(split))
    if (Holds(child.v, midpoint)) REQUIRE(observed.emplace(Key(child.v), child.facet).second);
  REQUIRE(expected.size() == 4);
  CHECK(observed == expected);
}

struct PassResult {
  std::vector<char> bytes;
  local::PassStats stats;
  std::map<Face, local::SurfaceRemaining> remaining;
};

PassResult Run(Owned owned, FlatGeometry& geometry, bool work_list, bool check_longest = false) {
  local::CoreOptions options;
  options.surface_splits = true;
  options.work_list = work_list;
  local::Mesh mesh(owned, false, options);
  Id last_id = 0;
  for (const auto& point : mesh.Points()) last_id = std::max(last_id, point.node.id);
  local::IdSequence points(last_id), cells(owned.rbegin()->first);
  std::map<Face, local::SurfaceRemaining> remaining;
  local::PassStats report;
  report.surface_remaining_sink = [&](Face face, local::SurfaceRemaining reason) {
    REQUIRE(remaining.emplace(Key(face), reason).second);
  };
  std::optional<local::SurfaceLongestEdgeProbe> probe;
  if (check_longest) probe.emplace(mesh, geometry);
  local::SurfaceGeometry* surface = probe ? &*probe : static_cast<local::SurfaceGeometry*>(&geometry);
  auto stats = mesh.RunPass(points, SIZE_MAX, std::move(report), options, surface);
  if (probe) {
    CHECK(probe->Checked() == stats.surface.splits_distance);
    CHECK(probe->Violations() == 0);
    std::cout << "FP2_B cylinder_invariant checked=" << probe->Checked() << " violations=" << probe->Violations()
              << '\n';
  }
  stats.surface_remaining_sink = {};
  REQUIRE_NOTHROW(mesh.Check());
  for (const auto& [id, node] : geometry.created) {
    const auto& actual = mesh.Points()[SlotOf(mesh, id)];
    CHECK(actual.surface);
    CHECK(Bytes(actual.node) == Bytes(node));
  }
  size_t left = 0;
  for (const auto& face : Surface(mesh)) {
    const auto samples = geometry.Samples(face).distances;
    if (*std::max_element(samples.begin(), samples.end()) <= geometry.Limit()) continue;
    ++left;
    CHECK(remaining.count(Key(face.v)) == 1);
  }
  CHECK(remaining.size() == left);
  mesh.WriteBack(owned, cells);
  return {OwnedBytes(owned), std::move(stats), std::move(remaining)};
}

using SplitAndWaitCounts = std::pair<size_t, size_t>;

struct DistanceRun {
  local::SurfaceCounters counts;
  std::map<Face, local::SurfaceRemaining> remaining;
  std::vector<SplitAndWaitCounts> sweeps;
};

DistanceRun RunDistance(local::Mesh& mesh, LockedBoxGeometry& geometry) {
  local::IdSequence ids(7);
  local::PassStats report;
  DistanceRun result;
  report.surface_remaining_sink = [&](Face face, local::SurfaceRemaining reason) {
    REQUIRE(result.remaining.emplace(Key(face), reason).second);
  };
  report.sink = [&](const local::SweepRow& row) {
    if (row.candidates) result.sweeps.emplace_back(row.counters.splits, report.surface.waits_neighbor);
  };
  local::SurfaceFixtureAccess::DistanceWork(mesh, geometry, ids, report);
  REQUIRE_NOTHROW(mesh.Check());
  result.counts = report.surface;
  return result;
}

double ShortestSpatialEdge(const local::Mesh& mesh) {
  const auto edges = mesh.Edges();
  REQUIRE_FALSE(edges.empty());
  const auto& points = mesh.Points();
  const auto length = [&](local::Edge edge) {
    const auto a = points[edge[0]].node.p, b = points[edge[1]].node.p;
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
  };
  double shortest = length(edges.front().edge);
  for (const auto& use : edges) shortest = std::min(shortest, length(use.edge));
  return shortest;
}

auto Counts(const local::SurfaceCounters& row) {
  return std::tie(row.faces_in, row.faces_out, row.points_in, row.points_out, row.splits_length, row.splits_distance,
                  row.splits_feature, row.sweeps_length, row.sweeps_distance, row.left_long, row.left_border,
                  row.left_distance, row.left_refused, row.left_limit, row.left_short, row.left_neighbor_locked,
                  row.waits_neighbor, row.path_splits, row.path_max,
                  row.refused_walk, row.refused_protected, row.refused_feature, row.refused_trace, row.refused_duplicate,
                  row.refused_outward, row.refused_size, row.refused_valid, row.refused_topology, row.refused_memory,
                  row.refused_entity, row.chord_unknown, row.samples, row.samples_unconverged);
}
}  // namespace

TEST_CASE("Surface Prepare matches the children of both old physical parents", "[.][NativeLocalCoreSurfaceA]") {
  const auto rows = Box();
  const local::Mesh mesh(rows);
  FlatGeometry flat(rows);
  const auto edge = BottomEdge(mesh);
  CHECK(local::SurfaceFixtureAccess::PrepareSplit(mesh, edge, 0, flat, true) == local::Refusal::None);
  CHECK(local::SurfaceFixtureAccess::PrepareSplit(mesh, edge, 0, flat, false) == local::Refusal::Topology);
}

TEST_CASE("Surface splits bind and freeze new points and refuse excess outward motion atomically",
          "[.][NativeLocalCoreSurfaceA]") {
  const auto rows = Box();
  struct PlacementCase {
    double offset;
    bool entity;
    local::SurfaceRefusal refusal;
  };
  using local::SurfaceRefusal;
  for (const PlacementCase trial : {PlacementCase{.03, true, SurfaceRefusal::None},
                                    PlacementCase{-.01, true, SurfaceRefusal::None},
                                    PlacementCase{-.03, true, SurfaceRefusal::Outward},
                                    PlacementCase{.01, false, SurfaceRefusal::Entity}}) {
    CAPTURE(trial.offset, trial.entity);
    local::Mesh mesh(rows);
    FlatGeometry geometry(rows, trial.offset, trial.entity);
    const auto before = Snapshot(mesh);
    local::IdSequence ids(7);
    local::SurfaceCounters stats;
    REQUIRE(mesh.SplitSurface(BottomEdge(mesh), 0, geometry, ids, 1, SIZE_MAX, stats, false) == trial.refusal);
    if (trial.refusal != SurfaceRefusal::None) {
      CHECK(Snapshot(mesh) == before);
      CHECK(geometry.created.empty());
      CHECK(ids.Peek() == 8);
      CHECK(stats.refused_outward == (trial.refusal == SurfaceRefusal::Outward ? 1 : 0));
      CHECK(stats.refused_entity == (trial.refusal == SurfaceRefusal::Entity ? 1 : 0));
    } else {
      REQUIRE(geometry.created.size() == 1);
      const auto& midpoint = mesh.Points()[SlotOf(mesh, 8)];
      CHECK(midpoint.surface);
      CHECK(midpoint.node.p.z == trial.offset);
      CHECK(stats.outward_max == Approx(std::max(0., -trial.offset)));
      CHECK(ids.Peek() == 9);
      CheckChildBindings(rows, mesh, 8);
    }
    CHECK_NOTHROW(mesh.Check());
  }

  const auto larger = Box(2);
  FlatGeometry listed(larger, -.01), scanned(larger, -.01);
  const auto list = Run(larger, listed, true), scan = Run(larger, scanned, false);
  REQUIRE(list.stats.surface.splits_length > 0);
  REQUIRE(listed.created.count(8) == 1);
  CHECK(listed.created.at(8).p.z == -.01);
  CHECK((list.bytes == scan.bytes));
  CHECK(list.stats.surface.splits_length == scan.stats.surface.splits_length);
  CHECK(list.stats.surface.splits_distance == scan.stats.surface.splits_distance);
  std::cout << "FP2A_FIXTURE surface_box splits_length=" << list.stats.surface.splits_length
            << " volume_splits=" << list.stats.splits << " cells=" << list.stats.cells_out << '\n';
}

TEST_CASE("Cylinder surface length and distance steps repeat and account for every residual face",
          "[.][NativeLocalCoreSurfaceA]") {
  const auto rows = Cylinder();
  CylinderGeometry first(rows), second(rows);
  const auto a = Run(rows, first, true, true), b = Run(rows, second, true);
  const auto& stats = a.stats.surface;
  REQUIRE(stats.splits_length > 0);
  REQUIRE(stats.splits_distance > 0);
  CHECK(stats.splits_feature > 0);
  CHECK(stats.sweeps_length <= 50);
  CHECK(stats.sweeps_distance <= 40);
  CHECK((Counts(stats) == Counts(b.stats.surface)));
  CHECK((a.bytes == b.bytes));
  REQUIRE_FALSE(a.remaining.empty());
  CHECK(a.remaining == b.remaining);
  CHECK(a.remaining.size() == stats.left_distance);
  CHECK(stats.left_distance == stats.left_refused + stats.left_limit + stats.left_short + stats.left_neighbor_locked);
  CHECK(stats.left_refused > 0);
  CHECK(stats.left_border == 0);
  std::cout << "FP2A_FIXTURE surface_cylinder splits_length=" << stats.splits_length
            << " splits_distance=" << stats.splits_distance << " left_distance=" << stats.left_distance
            << " left_refused=" << stats.left_refused << " left_short=" << stats.left_short << '\n';
}

TEST_CASE("Distance splits never fall back from the longest edge or cut below the length floor",
          "[.][NativeLocalCoreSurfaceA]") {
  const auto rows = Box();
  using local::SurfaceRemaining;
  const Face target{0, 1, 2};

  DistanceBoxGeometry refused(rows, .02, false);
  const auto attempt = Run(rows, refused, true);
  REQUIRE((refused.attempts == std::vector<Edge>{BoxDiagonal}));
  REQUIRE(attempt.remaining.size() == 1);
  CHECK(attempt.remaining.at(target) == SurfaceRemaining::Refused);
  CHECK(attempt.stats.surface.left_refused == 1);
  CHECK(attempt.stats.surface.splits_distance == 0);

  for (const bool feature : {false, true}) {
    CAPTURE(feature);
    DistanceBoxGeometry short_edge(rows, 1.25, feature);
    const auto skipped = Run(rows, short_edge, true);
    CHECK(short_edge.attempts.empty());
    REQUIRE(skipped.remaining.size() == 1);
    CHECK(skipped.remaining.at(target) == SurfaceRemaining::Short);
    CHECK(skipped.stats.surface.left_short == 1);
    CHECK(skipped.stats.surface.splits_distance == 0);
  }
}

TEST_CASE("Distance splitting bisects each terminal edge before returning to the asking face",
          "[.][NativeLocalCoreSurfaceB]") {
  const auto rows = SkewedBox(false);
  local::Mesh mesh(rows);
  LockedBoxGeometry geometry(rows, false);
  const auto shortest_before = ShortestSpatialEdge(mesh);
  const auto [stats, remaining, sweeps] = RunDistance(mesh, geometry);
  CHECK((geometry.attempts == std::vector<Edge>{FirstTerminal, LockedSide, BoxDiagonal}));
  CHECK((sweeps == std::vector<SplitAndWaitCounts>{{1, 1}, {1, 2}, {1, 2}}));
  CHECK(stats.path_splits == 2);
  CHECK(stats.waits_neighbor == 2);
  CHECK(stats.path_max == 2);
  CHECK(stats.sweeps_distance == 3);
  CHECK(stats.left_neighbor_locked == 0);
  CHECK(remaining.empty());
  CHECK(ShortestSpatialEdge(mesh) >= .5 * shortest_before);
}

TEST_CASE("A border or known refusal locks the longest-edge path",
          "[.][NativeLocalCoreSurfaceB]") {
  using local::SurfaceRemaining;
  const auto bordered = SkewedBox(true);
  local::Mesh partition(bordered, true);
  LockedBoxGeometry locked(bordered, false);
  const auto [stats, remaining, sweeps] = RunDistance(partition, locked);
  CHECK(stats.left_neighbor_locked == 1);
  CHECK(stats.sweeps_distance == 0);
  CHECK(locked.attempts.empty());
  CHECK(sweeps.empty());
  REQUIRE(remaining.size() == 1);
  CHECK(remaining.at(AskingFace) == SurfaceRemaining::NeighborLocked);

  const auto rows = SkewedBox(false);
  const local::Mesh mesh(rows);
  LockedBoxGeometry geometry(rows, false);
  const auto refused = local::SurfaceFixtureAccess::DistanceChoice(mesh, geometry, AskingFace, {LockedSide});
  CHECK_FALSE(refused.first.has_value());
  CHECK(refused.second == SurfaceRemaining::NeighborLocked);
  const auto allowed = local::SurfaceFixtureAccess::DistanceChoice(mesh, geometry, AskingFace, {});
  CHECK(allowed.first == FirstTerminal);
  CHECK_FALSE(allowed.second.has_value());
}

TEST_CASE("Both faces of an above-limit feature chord wait for their terminal splits",
          "[.][NativeLocalCoreSurfaceB]") {
  const auto rows = SkewedBox(false);
  local::Mesh mesh(rows);
  LockedBoxGeometry geometry(rows, true);
  const auto [stats, remaining, sweeps] = RunDistance(mesh, geometry);
  CHECK((geometry.attempts == std::vector<Edge>{FirstTerminal, LockedSide, BoxDiagonal}));
  // Only the two faces at the chord can wait, so two new waits in a sweep cover both faces.
  CHECK((sweeps == std::vector<SplitAndWaitCounts>{{1, 2}, {1, 4}, {1, 4}}));
  CHECK(stats.path_splits == 2);
  CHECK(remaining.empty());
  CHECK(geometry.chord_queries == 1);
}

namespace {
const std::vector<Point> ChainPoints{{0, 0, 0}, {3, 0, 0}, {2, .1, 0}, {1, .9, 0}, {1.5, .3, .8}};
const std::vector<Tet> ChainTets{{0, 1, 2, 4}, {0, 2, 3, 4}};
constexpr Edge ChainLongest{0, 1}, ChainNeighbor{0, 2};

void CheckAltitudeSplit(const Owned& rows, bool distance, bool refuse) {
  local::Mesh mesh(rows);
  LockedBoxGeometry geometry(rows, false);
  const auto before = Snapshot(mesh);
  local::IdSequence ids(4);
  local::PassStats stats;
  size_t sweep_refusals = 0;
  stats.sink = [&](const local::SweepRow& row) {
    REQUIRE(row.surface.has_value());
    sweep_refusals += (*row.surface)[static_cast<size_t>(local::SurfaceRefusal::Near)];
  };
  if (distance)
    local::SurfaceFixtureAccess::DistanceWork(mesh, geometry, ids, stats);
  else
    local::SurfaceFixtureAccess::LengthStep(mesh, geometry, ids, stats);
  REQUIRE((geometry.attempts == std::vector<Edge>{ChainLongest}));
  CHECK(stats.surface.refused_near == (refuse ? 1U : 0U));
  CHECK(sweep_refusals == stats.surface.refused_near);
  CHECK(stats.surface.splits_length + stats.surface.splits_distance == (refuse ? 0U : 1U));
  if (refuse) {
    CHECK(Snapshot(mesh) == before);
    CHECK(ids.Peek() == 5);
    CHECK(geometry.created.empty());
  } else {
    REQUIRE(geometry.created.size() == 1);
    CHECK(ids.Peek() == 6);
  }
  CHECK_NOTHROW(mesh.Check());
}
}  // namespace

TEST_CASE("Length splits leave a shorter edge of a face with a locked longest edge",
          "[.][NativeLocalCoreSurfaceB]") {
  for (const bool border : {false, true}) {
    CAPTURE(border);
    auto rows = BoundMesh(ChainPoints, ChainTets, 1);
    if (border) {
      auto& row = rows.at(1);
      for (unsigned f = 0; f < 4; ++f)
        if (Key(FaceAt(row.cell, f)) == Face{0, 1, 4}) row.physical[f] = {};
    }
    local::Mesh mesh(rows, border);
    LockedBoxGeometry geometry(rows, false);
    local::IdSequence ids(4);
    local::PassStats stats;
    std::vector<local::SweepRow> sweeps;
    stats.sink = [&](const local::SweepRow& row) {
      if (row.candidates) sweeps.push_back(row);
    };
    local::SurfaceFixtureAccess::LengthStep(mesh, geometry, ids, stats);
    CHECK(stats.surface.waits_length == 0);
    CHECK_NOTHROW(mesh.Check());

    if (border) {
      CHECK(stats.surface.splits_length == 0);
      CHECK(stats.surface.sweeps_length == 1);
      CHECK(stats.surface.left_long_neighbor == 1);
      CHECK(stats.surface.left_border == 1);
      CHECK(geometry.attempts.empty());
      CHECK(geometry.created.empty());
      CHECK(ids.Peek() == 5);
      REQUIRE(sweeps.size() == 1);
      CHECK(sweeps.front().counters.blocked == 1);
      CHECK(sweeps.front().counters.evaluated_split == 1);

      std::set<Edge> long_edges;
      for (const auto& face : Surface(mesh)) {
        for (unsigned i = 0; i < 3; ++i) {
          const auto a = face.v[i], b = face.v[(i + 1) % 3];
          if (mesh.Length({SlotOf(mesh, a), SlotOf(mesh, b)}) > local::LongEdge)
            long_edges.insert({std::min(a, b), std::max(a, b)});
        }
      }
      CHECK((long_edges == std::set<Edge>{ChainLongest, ChainNeighbor}));
    } else {
      CHECK(stats.surface.splits_length == 2);
      CHECK(stats.surface.sweeps_length == 2);
      CHECK(stats.surface.left_long_neighbor == 0);
      CHECK((geometry.attempts == std::vector<Edge>{ChainLongest, ChainNeighbor}));
      REQUIRE(sweeps.size() == 2);
      CHECK(sweeps.front().counters.deferred == 1);
      CHECK(sweeps.front().counters.splits == 1);
      CHECK(sweeps.back().counters.splits == 1);
    }
  }
}

TEST_CASE("Length splits wait when the longer neighbor's ring was changed earlier in the sweep",
          "[.][NativeLocalCoreSurfaceB]") {
  auto points = ChainPoints;
  auto tets = ChainTets;
  points.push_back({-1, -.3, 0});
  tets.push_back({0, 1, 5, 4});
  const auto rows = BoundMesh(points, tets, 1);
  local::Mesh mesh(rows);
  LockedBoxGeometry geometry(rows, false);
  local::IdSequence ids(5);
  local::PassStats stats;
  std::vector<size_t> attempts_by_sweep;
  stats.sink = [&](const local::SweepRow& row) {
    if (row.candidates) attempts_by_sweep.push_back(geometry.attempts.size());
  };
  local::SurfaceFixtureAccess::LengthStep(mesh, geometry, ids, stats);
  CHECK(stats.surface.waits_length >= 1);
  CHECK_NOTHROW(mesh.Check());

  constexpr Edge first{1, 5};
  REQUIRE(attempts_by_sweep.size() >= 3);
  REQUIRE(attempts_by_sweep[0] == 1);
  CHECK(geometry.attempts[0] == first);
  REQUIRE(attempts_by_sweep[1] > attempts_by_sweep[0]);
  CHECK(geometry.attempts[attempts_by_sweep[0]] == ChainLongest);
  const auto after_second = geometry.attempts.begin() + attempts_by_sweep[1];
  CHECK(std::find(geometry.attempts.begin(), after_second, ChainNeighbor) == after_second);
  CHECK(std::find(after_second, geometry.attempts.end(), ChainNeighbor) != geometry.attempts.end());
  for (const auto& edge : {first, ChainLongest, ChainNeighbor}) {
    const auto midpoint = Midpoint(points[edge[0]], points[edge[1]]);
    CHECK(std::any_of(geometry.created.begin(), geometry.created.end(), [&](const auto& point) {
      return Bytes(point.second.p) == Bytes(midpoint);
    }));
  }
}

TEST_CASE("Both surface steps refuse children thinner than the geometry limit", "[.][NativeLocalCoreSurfaceB]") {
  for (const double h : {.01, .05}) {
    const auto rows = BoundMesh({{0, 0, 0}, {3, 0, 0}, {1.5, h, 0}, {1.5, -.8, 0}, {1.5, 0, .8}},
                                {{0, 1, 2, 4}, {0, 3, 1, 4}}, 1);
    for (const bool distance : {false, true}) {
      CAPTURE(h, distance);
      CheckAltitudeSplit(rows, distance, h == .01);
    }
  }
}

TEST_CASE("Distance rejects thin children even when all new edges clear the geometry limit",
          "[.][NativeLocalCoreSurfaceB]") {
  constexpr double limit = .014;
  for (const double h : {1.25 * limit, 2 * limit}) {
    CAPTURE(h);
    const auto rows = BoundMesh({{0, 0, 0}, {4, 0, 0}, {1, h, 0}, {2, -.8, 0}, {2, 0, .8}},
                                {{0, 1, 2, 4}, {0, 3, 1, 4}}, 1);
    CheckAltitudeSplit(rows, true, h < 2 * limit);
  }
}

namespace {
constexpr Edge LowerCrease{1, 2}, UpperCrease{7, 8};
constexpr Id LastOriginalPoint = 11;
constexpr size_t ExchangeCeiling = size_t(1) << 28;

Owned TwoCubes() {
  constexpr std::array<size_t, 6> ring{1, 2, 3, 7, 4, 5};
  std::vector<Point> points;
  for (size_t z = 0; z < 2; ++z)
    for (size_t y = 0; y < 2; ++y)
      for (size_t x = 0; x < 3; ++x) points.push_back({double(x), double(y), double(z)});
  std::vector<Tet> tets;
  for (size_t x = 0; x < 2; ++x) {
    const std::array<size_t, 8> v{x, x + 1, x + 4, x + 3, x + 6, x + 7, x + 10, x + 9};
    for (size_t i = 0; i < ring.size(); ++i)
      tets.push_back({v[0], v[6], v[ring[i]], v[ring[(i + 1) % ring.size()]]});
  }
  return BoundMesh(points, tets, 1);
}

SU2NativeGeometry::AtlasBudget AtlasBudget() { return {size_t(1) << 29, ExchangeCeiling, 4096}; }

std::shared_ptr<const PlanarReference> EntityReference(const Owned& rows, bool two_cubes = true) {
  const auto surface = Surface(rows);
  std::map<Id, Node> nodes;
  for (const auto& entry : rows)
    for (const auto& node : entry.second.cell.v) nodes.emplace(node.id, node);
  std::vector<Facet> facets;
  std::map<Id, double> errors;
  for (const auto& face : surface) {
    facets.push_back({face.facet, 0, {nodes.at(face.v[0]), nodes.at(face.v[1]), nodes.at(face.v[2])}});
    errors.emplace(face.facet, 1e-12);
  }
  auto definition = std::make_shared<PlanarReference>(facets);
  auto mapped = std::make_shared<SU2NativeGeometry::MappedFacetReference>(definition, errors, 71, SIZE_MAX, false);
  auto budget = AtlasBudget();
  std::string reason;
  SU2NativeGeometry::MobilityPolicy policy;
  INFO(reason);
  REQUIRE(mapped->BuildMobilityPolicy(45, {{0, 2}}, policy, budget, reason));
  BoundaryPoints points;
  for (const auto& [id, node] : nodes) points.emplace(id, BoundaryPoint{node, mapped->Vertex(id)});
  const BoundaryParameterState initial(mapped, points, surface, 1, ExchangeCeiling, 0, {}, policy, &budget);
  const auto entity = initial.WithEntityGeometry(1e-4, budget, ExchangeCeiling);
  if (two_cubes) {
    REQUIRE(entity->Coverage().traces.count(LowerCrease) == 1);
    REQUIRE(entity->Coverage().traces.count(UpperCrease) == 1);
  }
  return PlanarReference::WithParameters(definition, entity);
}

std::array<SurfaceFace, 2> Parents(const Owned& rows, const Edge& edge) {
  std::vector<SurfaceFace> parents;
  for (const auto& face : Surface(rows))
    if (Holds(face.v, edge[0]) && Holds(face.v, edge[1])) parents.push_back(face);
  REQUIRE(parents.size() == 2);
  return {parents[0], parents[1]};
}

local::SurfacePlacement Propose(local::StateSurfaceGeometry& geometry, const Owned& initial, const Edge& edge, Id id) {
  const auto* a = geometry.Find(edge[0]);
  const auto* b = geometry.Find(edge[1]);
  REQUIRE((a && b));
  auto placement = geometry.Place({a->node, b->node}, Parents(initial, edge), id);
  INFO(placement.reason);
  REQUIRE(placement.Accepted());
  REQUIRE(placement.parent == edge);
  REQUIRE(placement.children.size() == 2);
  return placement;
}

void SplitOnRank(World& world, int owner, Owned& working, const local::BorderMeeting& meeting,
                 local::StateSurfaceGeometry& geometry, const Edge& edge, local::IdSequence& points,
                 local::IdSequence& cells) {
  bool ok = true;
  std::string reason;
  if (world.rank == owner) {
    try {
      local::Mesh mesh(working, true);
      mesh.MarkBorderSurface(meeting);
      const auto point = [&](Id id) {
        const auto& all = mesh.Points();
        const auto found = std::find_if(all.begin(), all.end(), [id](const auto& row) { return row.node.id == id; });
        if (found == all.end()) throw std::invalid_argument("Surface exchange fixture owner lacks a split endpoint.");
        return static_cast<local::Slot>(found - all.begin());
      };
      const local::Edge slots{point(edge[0]), point(edge[1])};
      const auto holds = [&slots](const local::CellRow& row) {
        return std::all_of(slots.begin(), slots.end(), [&](local::Slot slot) {
          return std::find(row.vertices.begin(), row.vertices.end(), slot) != row.vertices.end();
        });
      };
      const auto seed = std::find_if(mesh.Cells().begin(), mesh.Cells().end(), holds);
      if (seed == mesh.Cells().end()) throw std::invalid_argument("Surface exchange fixture owner lacks a child ring.");
      local::SurfaceCounters stats;
      const auto result = mesh.SplitSurface(slots, seed - mesh.Cells().begin(), geometry, points, 1, SIZE_MAX, stats, false);
      ok = result == local::SurfaceRefusal::None && stats.splits_feature == 1;
      if (!ok) {
        reason = std::to_string(static_cast<int>(result)) + " " + stats.first_feature_reason + " " + stats.first_trace_reason;
      } else {
        mesh.Check();
        mesh.WriteBack(working, cells);
      }
    } catch (const std::exception& error) {
      ok = false;
      reason = error.what();
    }
  }
  INFO(reason);
  REQUIRE(world.maximum(!ok) == 0);
}

local::MemoryBudget ExchangeBudget() { return {ExchangeCeiling, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)}; }
}  // namespace

#if defined(HAVE_OCCT) && !defined(_WIN32)
static auto LoadTestFace(const TopoDS_Face& face) {
  char path[] = "/tmp/su2-cad-limit-XXXXXX.brep";
  const int fd = mkstemps(path, 5);
  REQUIRE(fd >= 0);
  struct RemoveFile {
    const char* name;
    ~RemoveFile() { std::remove(name); }
  } cleanup{path};
  REQUIRE(close(fd) == 0);
  REQUIRE(BRepTools::Write(face, path));
  auto model = SU2NativeCAD::CADModel3D::Load(path, "MM");
  REQUIRE(model->NumFaces() == 1);
  return model;
}

#if defined(__SIZEOF_INT128__) && !defined(__FAST_MATH__)
TEST_CASE("Continuous CAD coverage detects a hole between all wall samples", "[CADTrimCoverage]") {
  using P = SU2NativeCAD::Point;
  using Wall = std::vector<std::array<P, 3>>;
  const std::array<P, 4> box{{{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}}};
  const std::array<P, 4> hole{{{.47, 1.73, 0}, {.69, 1.73, 0}, {.69, 1.95, 0}, {.47, 1.95, 0}}};
  const auto point = [](P p) { return gp_Pnt(p.x, p.y, p.z); };
  BRepBuilderAPI_MakePolygon outer(point(box[0]), point(box[1]), point(box[2]), point(box[3]), true);
  BRepBuilderAPI_MakePolygon inner(point(hole[0]), point(hole[3]), point(hole[2]), point(hole[1]), true);
  BRepBuilderAPI_MakeFace face(gp_Pln(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1)), outer.Wire());
  face.Add(inner.Wire());
  const auto cad = LoadTestFace(face.Face());
  Wall ring;
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) % 4;
    ring.push_back({box[i], box[j], hole[j]});
    ring.push_back({box[i], hole[j], hole[i]});
  }
  const auto complete = cad->CertifyHausdorff(ring, {}, .02);
  REQUIRE(complete.within_tolerance);
  CHECK(complete.continuous_tiles > 0);

  const Wall filled{{box[0], box[1], box[2]}, {box[0], box[2], box[3]}};
  const auto bridge = cad->CertifyHausdorff(filled, {}, .02);
  CHECK(bridge.mesh_exceeding_tol == 0);
  CHECK(bridge.cad_exceeding_tol == 0);
  CHECK(bridge.unproven_mesh_triangles > 0);
  CHECK(bridge.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Incomplete);

  ring.erase(ring.begin());
  const auto missing = cad->CertifyHausdorff(ring, {}, .02);
  CHECK(missing.cad_exceeding_tol > 0);
  CHECK(missing.verdict == SU2NativeCAD::CADHausdorffCertificate::Verdict::Violated);
}
#endif

TEST_CASE("CAD split charges the expanded cavity before consuming the midpoint ID", "[CADCellLimit]") {
  // The convex wall is x^2 + z^2 = 1. Its diagonal has a chord midpoint at z=.8 and splits at z=1.
  const gp_Cylinder cylinder(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0, 1, 0), gp_Dir(1, 0, 0)), 1.);
  auto cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
  cad->model = LoadTestFace(BRepBuilderAPI_MakeFace(cylinder, 4., 5.5, -1., 1.).Face());

  auto box = Box();
  std::vector<Point> p(8);
  for (auto& [id, row] : box)
    for (auto& v : row.cell.v) {
      v.p = {1.2 * v.p.x - .6, 1.2 * v.p.y - .6, 1.2 * v.p.z + .8};
      p[v.id] = v.p;
    }
  const auto reference = EntityReference(box, false);
  for (const auto& parent : Parents(box, BoxDiagonal)) cad->facet_to_cad_face[parent.facet] = 0;
  for (Id i = 0; i < 4; ++i) {
    const auto q = cad->model->ProjectOnSpecificFace(p[i], 0, false, false);
    REQUIRE(q.valid);
    REQUIRE(q.in_trim);
    REQUIRE(q.distance < 1e-12);
    cad->vertex_associations[i] = {2, 0, q.u, q.v, q.distance, true};
  }
  cad->ref_vertex_associations = cad->vertex_associations;
  const auto state = reference->Parameters()->WithCADAttachment(cad);
  local::StateSurfaceGeometry geometry(reference->WithParameterState(state), AtlasBudget());

  // Cone the box skin to an offset apex. Subdivide the right tet through its centroid so that
  // crossing (1,2,8) visits an interior neighbour, with the original physical shell unchanged.
  p.push_back({-.3, 0., 1.04});
  p.push_back({.375, .15, 1.16});
  std::vector<Tet> tets;
  for (const auto& f : Surface(box)) {
    if (Key(f.v) == Face{1, 2, 6})
      tets.insert(tets.end(), {{1, 2, 8, 9}, {1, 2, 6, 9}, {1, 6, 8, 9}, {2, 6, 8, 9}});
    else
      tets.push_back({f.v[0], f.v[1], f.v[2], 8});
  }
  const auto rows = BoundMesh(p, tets, 1.);
  REQUIRE(rows.size() == 15);
  local::Mesh mesh(rows);
  const auto edge = BottomEdge(mesh);
  const auto& cells = mesh.Cells();
  const auto seed = std::find_if(cells.begin(), cells.end(), [&](const auto& c) {
    return std::all_of(edge.begin(), edge.end(), [&](auto v) {
      return std::find(c.vertices.begin(), c.vertices.end(), v) != c.vertices.end();
    });
  });
  REQUIRE(seed != cells.end());
  const auto slot = local::Slot(seed - cells.begin());
  const auto before = Snapshot(mesh);
  local::SurfaceCounters stats;
  local::IdSequence ids(9);
  // The original two tets would become four. The visible cavity requires three to become six.
  REQUIRE(mesh.SplitSurface(edge, slot, geometry, ids, 1, rows.size() + 2, stats, false) ==
          local::SurfaceRefusal::Memory);
  CHECK(stats.refused_memory == 1);
  CHECK(Snapshot(mesh) == before);
  CHECK(ids.Peek() == 10);
  CHECK_FALSE(geometry.Find(10));
  REQUIRE(mesh.SplitSurface(edge, slot, geometry, ids, 1, rows.size() + 3, stats, false) ==
          local::SurfaceRefusal::None);
  CHECK(std::count_if(cells.begin(), cells.end(), [](const auto& c) { return c.live; }) == 18);
  REQUIRE(geometry.Find(10));
  CHECK(geometry.Find(10)->node.p.z == Approx(1.));
  CheckChildBindings(rows, mesh, 10);
  mesh.Check();
}
#endif

TEST_CASE("Persistent feature indices are local to their geometry", "[NativeLocalSupport]") {
  using namespace SU2NativeGeometry;
  const auto key = [](SurfaceBinding binding) {
    return BoundaryParameterState::BindingKey({{}, binding});
  };
  for (unsigned dim = 0; dim <= 2; ++dim) {
    const double u = dim ? .25 : 0., v = dim == 2 ? .5 : 0.;
    const auto atlas = key({17, 7, dim, u, v});
    const auto cad = key({17, kCADBindingVersion, dim, u, v});
    CHECK(atlas == key({17, 8, dim, u, v}));
    CHECK(atlas != cad);
    CHECK(cad != key({18, kCADBindingVersion, dim, u, v}));
    if (dim == 2) {
      const auto plane = key({17, kAffinePlaneBindingVersion, dim, u, v});
      CHECK(plane != atlas);
      CHECK(plane != cad);
    }
  }
  CHECK(key({17, kCADBindingVersion, 0, 0., 0.}) == key({17, kCADBindingVersion, 0, .1, .2}));
  CHECK(key({17, kCADBindingVersion, 1, .5, 0.}) != key({17, kCADBindingVersion, 1, .6, 0.}));
}

TEST_CASE("Surface overlays deliver true child traces to the post-shift owner", "[.][NativeLocalCoreSurfaceExchange]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  const auto initial = TwoCubes();
  const auto reference = EntityReference(initial);
  local::StateSurfaceGeometry geometry(reference, AtlasBudget());
  constexpr Id midpoint = LastOriginalPoint + 2;
  const auto expected = Propose(geometry, initial, LowerCrease, midpoint);
  Owned working;
  for (const auto& entry : initial) {
    const int owner = Centroid(entry.second.cell).x < 1 ? 0 : 1;
    if (world.rank == owner) working.emplace(entry);
  }
  const auto input_cells = working.size();
  auto memory = ExchangeBudget();
  local::IdSequence point_ids(LastOriginalPoint, world.rank, world.size);
  local::IdSequence cell_ids(initial.rbegin()->first, world.rank, world.size);
  const auto first = local::MeetBorderPoints(world, working, memory);
  SplitOnRank(world, 1, working, first, geometry, LowerCrease, point_ids, cell_ids);
  CHECK((geometry.Find(midpoint) != nullptr) == (world.rank == 1));
  geometry.Exchange(world, memory, memory.OwnedBytes(working.size()));

  const auto* shared = geometry.Find(midpoint);
  REQUIRE(world.maximum(shared == nullptr) == 0);
  CHECK(Bytes(*shared) == Bytes(expected.point));
  CHECK_FALSE(geometry.Feature(LowerCrease));
  SU2NativeGeometry::BoundaryCoverage actual, oracle;
  for (const auto& [edge, trace] : expected.children) {
    const auto* received = geometry.FindTrace(edge);
    REQUIRE(world.maximum(received == nullptr) == 0);
    actual.traces.emplace(edge, *received);
    oracle.traces.emplace(edge, trace);
  }
  CHECK(EncodeBoundaryAtlas(actual, {}) == EncodeBoundaryAtlas(oracle, {}));

  const auto lower = local::ShiftBorders(world, working, first, local::Direction::Lower, memory);
  CHECK((world.rank == 0 ? lower.received > 0 : true));
  const auto second = local::MeetBorderPoints(world, working, memory);
  const Edge child{LowerCrease[0], midpoint};
  constexpr Id second_midpoint = LastOriginalPoint + 1;
  SplitOnRank(world, 0, working, second, geometry, child, point_ids, cell_ids);
  geometry.Exchange(world, memory, memory.OwnedBytes(working.size()));
  CHECK_FALSE(geometry.Feature(child));
  CHECK(geometry.Find(second_midpoint) != nullptr);
  CHECK(geometry.Feature({child[0], second_midpoint}));
  CHECK(geometry.Feature({second_midpoint, child[1]}));
  local::ShiftBorders(world, working, second, local::Direction::Higher, memory, &first);
  const auto caller = transfer_memory::Add(reference->ResidentBytes(), memory.OwnedBytes(working.size()));
  const auto rebuilt = local::BuildSurfaceState(world, working, geometry, memory, caller);
  REQUIRE(rebuilt.state);
  const auto& state = *rebuilt.state;
  const auto& before = *reference->Parameters();
  CHECK(rebuilt.splits == 2);
  CHECK(state.Revision() == before.Revision() + 1);
  CHECK(state.Surface().size() == 24);
  CHECK(state.Records().size() == 14);
  CHECK(state.Coverage().traces.size() == before.Coverage().traces.size() + 2);
  const auto owned_faces = Surface(working).size();
  const auto summed_faces = world.reduce<uint64_t>(owned_faces, CPassiveComm::Op::SUM);
  CHECK(summed_faces == state.Surface().size());
  const auto snapshot = state.Snapshot();
  auto reference_bytes = world.rank == 0 ? snapshot : std::vector<char>{};
  CPassiveComm::BcastRounds(reference_bytes, 0, world.comm);
  REQUIRE_FALSE(world.maximum(snapshot != reference_bytes));
  std::cout << "FP2_A MPI_BUILD rank=" << world.rank << " ranks=" << world.size << " splits=" << rebuilt.splits
            << " input_cells=" << input_cells << " output_cells=" << working.size() << " owned_faces=" << owned_faces
            << " total_owned_faces=" << summed_faces << " faces=" << state.Surface().size()
            << " points=" << state.Records().size() << " traces=" << state.Coverage().traces.size()
            << " revision=" << state.Revision() << " snapshot_bytes=" << snapshot.size()
            << " snapshot_equal=1 peak_rss=" << ProcessPeakRSS3D() << '\n';
  if (world.rank == 0)
    std::cout << "FP2A_FIXTURE surface_exchange ranks=" << world.size << " owner_before=1 owner_after=0 received="
              << lower.received << " point=" << midpoint << " child_point=" << second_midpoint
              << " traces=" << expected.children.size() << '\n';
}

TEST_CASE("Surface exchanges elect duplicate ids and child-trace keys", "[.][NativeLocalCoreSurfaceExchange]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  const auto initial = TwoCubes();
  const auto reference = EntityReference(initial);
  for (const bool duplicate_id : {true, false}) {
    CAPTURE(duplicate_id);
    local::StateSurfaceGeometry geometry(reference, AtlasBudget());
    auto lower = Propose(geometry, initial, LowerCrease, LastOriginalPoint + 1);
    auto upper = Propose(geometry, initial, UpperCrease, LastOriginalPoint + (duplicate_id ? 1 : 2));
    if (!duplicate_id) {
      auto shared = upper.children.extract(upper.children.begin());
      shared.key() = {LowerCrease[0], LastOriginalPoint + 1};
      REQUIRE(upper.children.insert(std::move(shared)).inserted);
    }
    if (world.rank == 0) geometry.Accept(std::move(lower));
    if (world.rank == 1) geometry.Accept(std::move(upper));
    auto memory = ExchangeBudget();
    std::string message;
    try {
      geometry.Exchange(world, memory, 0);
    } catch (const CElectedFailure& failure) {
      message = failure.message;
    }
    INFO(message);
    CHECK(message == (duplicate_id ? "Duplicate native local surface point id from workers."
                                   : "Duplicate native local surface child edge from workers."));
    if (world.rank == 0)
      std::cout << "FP2A_FIXTURE surface_exchange_duplicate ranks=" << world.size
                << " kind=" << (duplicate_id ? "point" : "trace") << '\n';
  }
}

TEST_CASE("Native local V-split preserves the physical boundary and rolls back a non-improving trial",
          "[.][NativeLocalCoreVolumeB]") {
  bool improve = true;
  SECTION("stretched internal edge") { improve = true; }
  SECTION("short internal edge") { improve = false; }
  const double height = improve ? 1.25 : .375;
  const std::vector<Point> points{{0, 0, -height}, {0, 0, height}, {.5, 0, 0}, {-.25, .5, 0}, {-.25, -.5, 0}};
  const std::vector<Tet> ring{{0, 1, 2, 3}, {0, 1, 3, 4}, {0, 1, 4, 2}};
  local::Mesh mesh(BoundMesh(points, ring, .25));
  const auto boundary = [&] {
    std::map<Face, Id> faces;
    for (const auto& face : Surface(mesh)) REQUIRE(faces.emplace(Key(face.v), face.facet).second);
    return faces;
  };
  const auto before = boundary();
  const auto rows_before = Snapshot(mesh);
  const auto edge = local::Edge{SlotOf(mesh, 0), SlotOf(mesh, 1)};
  REQUIRE(mesh.ClosedRing(edge, 0));
  local::IdSequence ids(4);
  REQUIRE(local::SurfaceFixtureAccess::SplitInside(mesh, 0, ids) == improve);
  CHECK(ids.Peek() == (improve ? 6 : 5));
  REQUIRE_NOTHROW(mesh.Check());
  CHECK(boundary() == before);
  if (improve) {
    CHECK(mesh.Points().size() == points.size() + 1);
    CHECK(Bytes(mesh.Points().back().node) == Bytes(Node{5, {0, 0, 0}}));
  } else {
    CHECK(Snapshot(mesh) == rows_before);
  }
}

TEST_CASE("Native local V-collapse keeps fixed surface nodal values bit-equal", "[.][NativeLocalCoreVolumeB]") {
  const auto owned = BoundMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {.02, .03, .04}},
                               {{4, 1, 2, 3}, {0, 4, 2, 3}, {0, 1, 4, 3}, {0, 1, 2, 4}}, 1);
  local::Mesh mesh(owned);
  const auto free = SlotOf(mesh, 4);
  REQUIRE(mesh.Points()[free].Free());
  std::map<Id, std::vector<char>> fixed;
  for (const auto& p : mesh.Points())
    if (p.surface) fixed.emplace(p.node.id, Bytes(p.node, p.tensor));
  REQUIRE(fixed.size() == 4);
  REQUIRE(local::SurfaceFixtureAccess::CollapseNear(mesh, 0));
  CHECK(mesh.Points()[free].removed);
  REQUIRE_NOTHROW(mesh.Check());
  CHECK(std::count_if(mesh.Cells().begin(), mesh.Cells().end(), [](const auto& row) { return row.live; }) == 1);
  for (const auto& [id, bytes] : fixed) {
    const auto& p = mesh.Points()[SlotOf(mesh, id)];
    CHECK(Bytes(p.node, p.tensor) == bytes);
  }
}

TEST_CASE("Native local V rounds run quality once when empty and respect the surface option",
          "[.][NativeLocalCoreVolumeB]") {
  const auto owned = BoundMesh({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 1, 2, 3}}, 1);
  FlatGeometry geometry(owned);
  for (const bool enabled : {false, true}) {
    CAPTURE(enabled);
    local::CoreOptions options;
    options.surface_splits = enabled;
    local::Mesh mesh(owned, false, options);
    local::IdSequence ids(3);
    const auto stats = mesh.RunPass(ids, SIZE_MAX, true, options, &geometry);
    CHECK(stats.surface.v_rounds == (enabled ? 1 : 0));
    CHECK(stats.surface.v_changes == (enabled ? "c0s0q1" : ""));
    CHECK(stats.sweeps_quality == (enabled ? 2 : 1));
  }
}

#include "native_local_surface_collapse_fixtures.inc"
#include "native_local_distance_fixtures.inc"
#include "native_local_contact_fixtures.inc"
#include "native_local_contact_mpi_fixtures.inc"

#include "../../../Common/include/adaptation/CNativeGeometryBackend3D.hpp"
#include "../../../Common/include/adaptation/CNativeReferenceIO3D.hpp"

TEST_CASE("A subdivided curved marker seam survives private and shared native edits", "[.][TOL1][TOL1Seam]") {
  using SU2NativeGeometry::FrozenSeamChanged;
  using SU2NativeGeometry::MappedFacetReference;
  using SU2NativeGeometry::MobilityPolicy;
  using SU2NativeGeometry::NativeMappedGeometryBackend3D;
  using SU2NativeGeometry::RoleClass;
  using SU2NativeGeometry::RoleKind;
  const std::vector<Point> corners{{0,0,0}, {1,0,0}, {0,1,0}, {0,0,1}};
  const auto original = BoundMesh(corners, {{0,1,2,3}}, 1);
  std::vector<Facet> facets;
  std::map<Face, Id> original_faces;
  std::map<Id, double> errors;
  MappedFacetReference::CurvedNets curves;
  const unsigned powers[10][3]{{3,0,0}, {0,3,0}, {0,0,3}, {2,1,0}, {1,2,0},
                               {0,2,1}, {0,1,2}, {1,0,2}, {2,0,1}, {1,1,1}};
  for (const auto& face : Surface(original)) {
    const int marker = Key(face.v) == Face{0,1,2} ? 1 : 0;
    facets.push_back({face.facet, marker, {{{face.v[0], corners[face.v[0]]},
        {face.v[1], corners[face.v[1]]}, {face.v[2], corners[face.v[2]]}}}});
    original_faces.emplace(Key(face.v), face.facet);
    errors.emplace(face.facet, 1e-12);
    auto& net = curves[face.facet];
    for (unsigned k = 0; k < 10; ++k) {
      std::array<unsigned,4> weights{};
      for (unsigned j = 0; j < 3; ++j) weights[face.v[j]] = powers[k][j];
      net[k] = {weights[1] / 3., weights[2] / 3., weights[3] / 3.};
      if (weights[0] * weights[1] && weights[0] + weights[1] == 3) {
        net[k].y -= .03125;
        net[k].z -= .03125;
      }
    }
    if (marker == 1) net[9].z -= .03125;
  }
  auto definition = std::make_shared<PlanarReference>(facets);
  auto mapped = std::make_shared<MappedFacetReference>(definition, errors, 73, ExchangeCeiling, false, curves);
  auto budget = AtlasBudget();
  std::string reason;
  MobilityPolicy scalar, equal, mixed;
  REQUIRE(mapped->BuildMobilityPolicy(45, {{0,0}, {1,2}}, scalar, budget, reason));
  REQUIRE(mapped->BuildMobilityPolicy(45, {{0,0 + 4*0}, {1,2 + 4*0}}, equal, budget, reason));
  REQUIRE(mapped->BuildMobilityPolicy(45, {{0,0}, {1,2 + 4}}, mixed, budget, reason));
  CHECK(EncodeBoundaryAtlas({}, scalar) == EncodeBoundaryAtlas({}, equal));
  CHECK(scalar.identity == equal.identity);
  CHECK(mixed.identity != scalar.identity);
  CHECK(RoleKind(mixed.roles.at(0)) == 0);
  CHECK(RoleKind(mixed.roles.at(1)) == 2);
  CHECK(RoleClass(mixed.roles.at(0)) == 0);
  CHECK(RoleClass(mixed.roles.at(1)) == 1);

  constexpr Edge reference_edge{0,1}, seam_child{0,4};
  const auto middle = mapped->EdgePoint(reference_edge, .5);
  REQUIRE(middle.feature == 0);  // The old corner lookup would mistakenly use original vertex 0.
  const auto midpoint = mapped->Realize(middle);
  REQUIRE(midpoint.z != 0);
  auto points = corners;
  points.push_back(midpoint);
  auto owned = BoundMesh(points, {{0,4,2,3}, {4,1,2,3}}, 1);
  for (auto& row : owned) for (unsigned k = 0; k < 4; ++k) if (row.second.physical[k].present) {
    auto face = FaceAt(row.second.cell, k);
    if (Holds(face, 4)) *std::find(face.begin(), face.end(), 4) = Holds(face, 0) ? 1 : 0;
    row.second.physical[k].facet = original_faces.at(Key(face));
  }
  const auto faces = Surface(owned);
  BoundaryPoints associations;
  for (Id id = 0; id < corners.size(); ++id) associations.emplace(id, BoundaryPoint{{id, corners[id]}, mapped->Vertex(id)});
  associations.emplace(4, BoundaryPoint{{4, midpoint}, middle});
  const BoundaryParameterState initial(mapped, associations, faces, 1, ExchangeCeiling, 0, {}, mixed, &budget);
  auto state = initial.WithEntityGeometry(1e-4, budget, ExchangeCeiling);
  const auto reference = PlanarReference::WithParameters(definition, state);
  CHECK(state->FrozenSeamCounts() == std::make_pair(size_t(4), size_t(4)));
  for (Id id : {0,1,2,4}) CHECK(mapped->MobilityDimension(associations.at(id).binding, mixed) == 0);
  CHECK(mapped->MobilityDimension(middle, equal) == 1);
  CHECK_FALSE(state->FrozenSeamPoint(3));

  NativeMappedGeometryBackend3D backend(mapped, mixed);
  bool allowed = true;
  REQUIRE(backend.ContractionAllowed(mapped->Vertex(0), mapped->Vertex(3), allowed, budget, reason));
  CHECK_FALSE(allowed);
  REQUIRE(backend.ContractionAllowed(mapped->EdgePoint({0,3}, .5), middle, allowed, budget, reason));
  CHECK_FALSE(allowed);

  const auto private_reference = reference->PrivateParameters({}, &budget);
  const auto parents = Parents(owned, seam_child);
  CHECK_THROWS_WITH(private_reference->BindMovedPoint(4, {5, midpoint}, {parents[0].facet, parents[1].facet}),
                    FrozenSeamChanged);
  local::StateSurfaceGeometry local_geometry(reference, AtlasBudget());

  auto changed = associations.at(4);
  changed.node.p.y += .001;
  const auto remove = state->Prepare({{associations.at(4), state->Revision(), false}}, {}, reason);
  CHECK_FALSE(remove.valid);
  CHECK(reason == FrozenSeamChanged);
  local::SurfaceEdits edits{associations, faces, state->Coverage()};
  edits.points.at(4) = changed;
  CHECK_THROWS_WITH(local::BuildSurfaceState(local_geometry, edits, ExchangeCeiling, 0, false), FrozenSeamChanged);
  edits.points.at(4) = associations.at(4);

  const auto* old_face = state->IncidentFace(seam_child);
  REQUIRE(old_face != nullptr);
  Point chart[3];
  for (unsigned k = 0; k < 3; ++k)
    chart[k] = mapped->SurfaceCoordinates(old_face->facet, associations.at(old_face->v[k]).binding);
  const auto new_binding = mapped->FacetPoint(old_face->facet,
      (chart[0].y + chart[1].y + 2*chart[2].y) / 4, (chart[0].z + chart[1].z + 2*chart[2].z) / 4);
  const BoundaryPoint inserted{{5, mapped->Realize(new_binding)}, new_binding};
  std::vector<BoundaryFaceChange> fan{{old_face->v, old_face->facet, false}};
  for (unsigned k = 0; k < 3; ++k) fan.push_back({{old_face->v[k], old_face->v[(k+1)%3], 5}, old_face->facet, true});
  const auto retained = state->Prepare({{inserted, state->Revision(), true}}, fan, reason, ExchangeCeiling, 0, {}, &budget);
  INFO(reason);
  REQUIRE(retained.valid);

  const auto installation = local::BuildSurfaceState(local_geometry, edits, ExchangeCeiling, 0, false);
  const auto encoded_policy = EncodeBoundaryAtlas({}, mixed);
  CHECK(EncodeBoundaryAtlas({}, installation.state->Mobility()) == encoded_policy);
  const auto payload = state->Payload();
  const auto worker = BoundaryParameterState::FromPayload(mapped, payload, ExchangeCeiling);
  CHECK(worker->Payload() == payload);
  const auto sidecar = EncodeReference({reference, facets, {"symmetry", "curved"}}, ExchangeCeiling);
  const auto decoded = DecodeReference(sidecar, ExchangeCeiling);
  CHECK(EncodeBoundaryAtlas({}, decoded.original->Parameters()->Mobility()) == encoded_policy);
  CHECK(EncodeReference(decoded, ExchangeCeiling) == sidecar);
  CHECK_THROWS_WITH(state->WithMobilityPolicy(45, equal.roles, budget, ExchangeCeiling),
                    "Accepted boundary mobility policy differs from requested configuration.");

  World world;
  std::vector<Dependency> removals;
  std::vector<OwnedCell> replacements;
  if (world.rank == 0) for (const auto& row : owned) {
    removals.push_back({row.first, row.second.version, 0});
    auto& copy = replacements.emplace_back(row.second);
    ++copy.version;
    for (auto& node : copy.cell.v) if (node.id == 4) node = changed.node;
  }
  if (world.rank != 0) owned.clear();
  Directory directory(world, false, state.get());
  REQUIRE(directory.Build(owned, reason, ExchangeCeiling));
  const auto before = OwnedBytes(owned);
  CHECK_FALSE(directory.Publish(owned, removals, replacements, true, reason, ExchangeCeiling));
  CHECK(reason.find(FrozenSeamChanged) != std::string::npos);
  CHECK(OwnedBytes(owned) == before);
  CHECK(state->Payload() == payload);
}

namespace {
class MarkerDistanceFixture final : public FlatGeometry {
 public:
  using FlatGeometry::Tolerance;
  MarkerDistanceFixture(const Owned& owned, Id facet, double value, bool centroid)
      : FlatGeometry(owned), facet_(facet), value_(value), centroid_(centroid) {}

  double Tolerance() const override { return 1e-4; }
  double Tolerance(Id facet) const override { return facet == facet_ ? value_ : Tolerance(); }
  local::SurfaceSamples Samples(const SurfaceFace& face) override {
    local::SurfaceSamples samples{};
    if (Key(face.v) == AskingFace) samples.distances[centroid_ ? 0 : 1] = .005;
    return samples;
  }

 private:
  Id facet_;
  double value_;
  bool centroid_;
};
}  // namespace

TEST_CASE("TOL1 step D honors the marker limit for midpoint and centroid triggers", "[.][TOL1]") {
  const bool centroid = GENERATE(false, true);
  const auto rows = SkewedBox(false);
  const auto surface = Surface(rows);
  const auto asking = std::find_if(surface.begin(), surface.end(), [](const auto& face) {
    return Key(face.v) == AskingFace;
  });
  REQUIRE(asking != surface.end());
  local::CoreOptions options;
  options.distance_error_cut = true;
  for (const double value : {1e-4, .02}) {
    CAPTURE(value, centroid);
    MarkerDistanceFixture geometry(rows, asking->facet, value, centroid);
    local::Mesh mesh(rows, false, options);
    local::IdSequence ids(7);
    local::PassStats report;
    const auto before = Snapshot(mesh);
    local::SurfaceFixtureAccess::DistanceWork(mesh, geometry, ids, report);
    REQUIRE_NOTHROW(mesh.Check());
    if (value == geometry.Tolerance()) {
      CHECK((report.surface.d_error_edges > 0) == !centroid);
      CHECK((report.surface.d_centroid_only > 0) == centroid);
      CHECK(report.surface.sweeps_distance > 0);
    } else {
      CHECK(report.surface.d_error_edges == 0);
      CHECK(report.surface.d_centroid_only == 0);
      CHECK(report.surface.sweeps_distance == 0);
      CHECK(report.surface.splits_distance == 0);
      CHECK(Snapshot(mesh) == before);
    }
  }
}
#include "../../../Common/include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../Common/include/adaptation/CNativeMarkerTolerance3D.hpp"

namespace {
constexpr Edge Tol2Reference{0, 2}, Tol2Parent{0, 8}, Tol2Child{0, 9};
constexpr Id Tol2First = 9, Tol2Second = 10;
constexpr double Tol2Strict = .02, Tol2Loose = .04;

struct Tol2SeamFixture {
  Owned owned;
  std::shared_ptr<const PlanarReference> reference;
  std::shared_ptr<BoundaryParameterState> state;
  std::shared_ptr<SU2NativeGeometry::MappedFacetReference> mapped;
  Id loose_facet = 0, strict_facet = 0;

  explicit Tol2SeamFixture(SU2NativeGeometry::AtlasBudget& budget) {
    auto points = std::vector<Point>{{0,0,0}, {1,0,0}, {1,1,0}, {0,1,0},
                                     {0,0,1}, {1,0,1}, {1,1,1}, {0,1,1}};
    const auto original = Box();
    std::vector<Facet> facets;
    std::map<Face, Id> original_faces;
    std::map<Id, double> errors;
    SU2NativeGeometry::MappedFacetReference::CurvedNets curves;
    constexpr unsigned powers[10][3]{{3,0,0}, {0,3,0}, {0,0,3}, {2,1,0}, {1,2,0},
                                      {0,2,1}, {0,1,2}, {1,0,2}, {2,0,1}, {1,1,1}};
    for (const auto& face : Surface(original)) {
      const auto key = Key(face.v);
      if (key == Face{0,1,2}) loose_facet = face.facet;
      if (key == Face{0,2,3}) strict_facet = face.facet;
      Facet facet{face.facet, key == Face{0,1,2} ? 1 : 0, {}};
      for (unsigned j = 0; j < 3; ++j) facet.v[j] = {face.v[j], points[face.v[j]]};
      facets.push_back(facet);
      original_faces.emplace(key, face.facet);
      errors.emplace(face.facet, 1e-12);
      auto& net = curves[face.facet];
      for (unsigned k = 0; k < 10; ++k) {
        std::array<unsigned,8> weights{};
        for (unsigned j = 0; j < 3; ++j) weights[face.v[j]] = powers[k][j];
        auto& point = net[k];
        point = {(weights[1] + weights[2] + weights[5] + weights[6]) / 3.,
                 (weights[2] + weights[3] + weights[6] + weights[7]) / 3.,
                 (weights[4] + weights[5] + weights[6] + weights[7]) / 3.};
        if (weights[0] * weights[2] && weights[0] + weights[2] == 3) {
          point.x += 1. / 128.;
          point.y -= 1. / 128.;
        }
      }
    }
    REQUIRE(loose_facet != 0);
    REQUIRE(strict_facet != 0);
    const auto definition = std::make_shared<PlanarReference>(facets);
    mapped = std::make_shared<SU2NativeGeometry::MappedFacetReference>(
        definition, errors, 74, ExchangeCeiling, false, curves);
    SU2NativeGeometry::MobilityPolicy policy;
    std::string reason;
    REQUIRE(mapped->BuildMobilityPolicy(45, {{0,2}, {1,6}}, policy, budget, reason));

    const auto middle = mapped->EdgePoint(Tol2Reference, .5);
    points.push_back(mapped->Realize(middle));
    REQUIRE(points[8].x > points[8].y);
    REQUIRE(std::abs(points[8].z) < 1e-12);
    std::vector<Tet> cells;
    for (const auto& row : original) {
      Tet cell{};
      for (unsigned k = 0; k < 4; ++k) cell[k] = row.second.cell.v[k].id;
      const auto a = std::find(cell.begin(), cell.end(), Tol2Reference[0]);
      const auto b = std::find(cell.begin(), cell.end(), Tol2Reference[1]);
      if (a != cell.end() && b != cell.end()) {
        auto other = cell;
        other[a - cell.begin()] = 8;
        cells.push_back(other);
        *b = 8;
      }
      cells.push_back(cell);
    }
    owned = BoundMesh(points, cells, 1.);
    for (auto& row : owned) for (unsigned k = 0; k < 4; ++k) if (row.second.physical[k].present) {
      auto face = FaceAt(row.second.cell, k);
      if (auto middle_id = std::find(face.begin(), face.end(), 8); middle_id != face.end())
        *middle_id = Holds(face, Tol2Reference[0]) ? Tol2Reference[1] : Tol2Reference[0];
      row.second.physical[k].facet = original_faces.at(Key(face));
    }
    const auto faces = Surface(owned);
    BoundaryPoints associations;
    for (Id id = 0; id < 8; ++id) associations.emplace(id, BoundaryPoint{{id, points[id]}, mapped->Vertex(id)});
    associations.emplace(8, BoundaryPoint{{8, points[8]}, middle});
    const BoundaryParameterState initial(mapped, associations, faces, 1, ExchangeCeiling, 0, {}, policy, &budget);
    state = initial.WithEntityGeometry(Tol2Strict, budget, ExchangeCeiling);
    reference = PlanarReference::WithParameters(definition, state);
    REQUIRE(state->FrozenSeamEdge(Tol2Parent));
    REQUIRE(state->FrozenSeamPoint(8));
  }

  BoundaryPoint OnEdge(Id id, Edge support, double parameter) const {
    const auto binding = mapped->EdgePoint(support, parameter);
    return {{id, mapped->Realize(binding)}, binding};
  }
};

Patch Tol2Star(const Owned& owned, Edge edge, const PlanarReference& reference,
               SU2NativeGeometry::AtlasBudget& budget) {
  Patch patch;
  for (const auto& row : owned) {
    const auto& cell = row.second.cell;
    const auto ends = std::count_if(cell.v.begin(), cell.v.end(), [&](const Node& node) {
      return node.id == edge[0] || node.id == edge[1];
    });
    if (ends != 2) continue;
    patch.cells.push_back(cell);
    for (unsigned k = 0; k < 4; ++k)
      if (row.second.physical[k].present) patch.surface.push_back({FaceAt(cell, k), row.second.physical[k].facet});
  }
  REQUIRE_FALSE(patch.cells.empty());
  reference.ExportParameters(patch, &budget);
  return patch;
}

std::vector<OwnedCell> Tol2OwnedChildren(const Patch& fresh) {
  std::map<Face, Id> facets;
  for (const auto& face : fresh.surface) facets.emplace(Key(face.v), face.facet);
  std::vector<OwnedCell> rows;
  for (const auto& cell : fresh.cells) {
    auto& row = rows.emplace_back();
    row.cell = cell;
    row.sensor_present = true;
    row.sensor.fill({1., 0., 0., 1., 0., 1.});
    for (unsigned k = 0; k < 4; ++k) {
      const auto found = facets.find(Key(FaceAt(cell, k)));
      if (found != facets.end()) row.physical[k] = {true, found->second};
    }
  }
  return rows;
}

void Tol2VerifyPoint(const Tol2SeamFixture& fixture, const BoundaryPoint& point, double lower, double upper) {
  CHECK(point.binding.dimension == 1);
  CHECK(point.binding.feature == fixture.mapped->EdgePoint(Tol2Reference, .5).feature);
  CHECK(point.binding.u > lower);
  CHECK(point.binding.u < upper);
  CHECK(Bytes(point.node.p) == Bytes(fixture.mapped->Realize(point.binding)));
  CHECK(fixture.mapped->MobilityDimension(point.binding, fixture.state->Mobility()) == 0);
}

void Tol2EngineSplit(World& world, Tol2SeamFixture& fixture, Directory& directory, Edge edge, Id point,
                     Id first_cell, bool inject, SU2NativeGeometry::AtlasBudget& budget) {
  auto scoped = fixture.reference->WithAtlasReservation(budget);
  const auto old = Tol2Star(fixture.owned, edge, *scoped, budget);
  const auto a = old.parameters.at(edge[0]).node.p, b = old.parameters.at(edge[1]).node.p;
  Patch fresh;
  std::string reason;
  const bool split = SplitEdge(old, edge, {point, Midpoint(a,b)}, first_cell, *scoped, fresh, reason);
  INFO(reason);
  REQUIRE(split);
  const auto accepted = fresh.parameters.at(point);
  Tol2VerifyPoint(fixture, accepted, 0., old.parameters.at(edge[1]).binding.u);
  REQUIRE(fixture.state->CheckReplacement(old, fresh, reason, ExchangeCeiling, 0, &budget));
  auto children = Tol2OwnedChildren(fresh);
  std::vector<Dependency> remove;
  for (const auto& cell : old.cells) remove.push_back({cell.id, fixture.owned.at(cell.id).version, world.rank});
  const auto edits = BoundaryParameterState::Changes(old, fresh, fixture.state->Revision());
  if (inject) {
    const auto before = OwnedBytes(fixture.owned);
    const auto geometry_before = fixture.state->Snapshot();
    auto broken = children;
    for (auto& row : broken) for (auto& node : row.cell.v) if (node.id == point) node.p.z += 1. / 65536.;
    REQUIRE_FALSE(directory.Publish(fixture.owned, remove, broken, true, reason, ExchangeCeiling, 0,
                                    edits, fresh.coverage, &budget));
    CHECK(reason.find(SU2NativeGeometry::FrozenSeamChanged) != std::string::npos);
    CHECK(OwnedBytes(fixture.owned) == before);
    CHECK(fixture.state->Snapshot() == geometry_before);
  }
  const bool published = directory.Publish(fixture.owned, remove, children, true, reason, ExchangeCeiling, 0,
                                           edits, fresh.coverage, &budget);
  INFO(reason);
  REQUIRE(published);
  REQUIRE(fixture.state->Find(point));
  CHECK(Bytes(*fixture.state->Find(point)) == Bytes(accepted));
}

void Tol2LocalSplit(local::Mesh& mesh, local::StateSurfaceGeometry& geometry, Edge edge, local::IdSequence& points,
                    unsigned stamp) {
  const local::Edge slots{SlotOf(mesh, edge[0]), SlotOf(mesh, edge[1])};
  const auto seed = std::find_if(mesh.Cells().begin(), mesh.Cells().end(), [&](const auto& row) {
    return row.live && std::all_of(slots.begin(), slots.end(), [&](auto slot) {
      return std::find(row.vertices.begin(), row.vertices.end(), slot) != row.vertices.end();
    });
  });
  REQUIRE(seed != mesh.Cells().end());
  local::SurfaceCounters stats;
  const auto result = mesh.SplitSurface(slots, seed - mesh.Cells().begin(), geometry, points, stamp, SIZE_MAX,
                                       stats, false, true);
  INFO(stats.first_feature_reason);
  INFO(stats.first_trace_reason);
  REQUIRE(result == local::SurfaceRefusal::None);
  CHECK(stats.splits_feature == 1);
  CHECK(stats.outward_max < 1e-12);
  std::cout << "TOL2_FIXTURE local_split=" << stamp << " outward_height=" << stats.outward_max
            << " strict_limit=" << geometry.Tolerance() << '\n';
}
}  // namespace

TEST_CASE("A curved marker seam can only be subdivided on its reference edge", "[.][TOL2]") {
  const MarkerTolerance3D table({{"strict", Tol2Strict}, {"loose", Tol2Loose}}, {"strict", "loose"}, 1.);
  const geometry_certificates::ScopedValue<const MarkerTolerance3D*> tolerance(active_marker_tolerance, &table);
  World world;
  REQUIRE(world.size == 1);
  auto budget = AtlasBudget();
  Tol2SeamFixture local_fixture(budget);
  auto engine = local_fixture;
  engine.state = std::make_shared<BoundaryParameterState>(*local_fixture.state);
  engine.reference = engine.reference->WithParameterState(engine.state);
  std::string reason;
  Directory directory(world, false, engine.state.get());
  REQUIRE(directory.Build(engine.owned, reason, ExchangeCeiling));
  Tol2EngineSplit(world, engine, directory, Tol2Parent, Tol2First, 100, true, budget);

  const auto private_reference = engine.reference->PrivateParameters({}, &budget);
  const auto child_parents = Parents(engine.owned, Tol2Child);
  const auto replacement = engine.OnEdge(Tol2First, Tol2Reference, .2);
  CHECK_THROWS_WITH(private_reference->BindMovedPoint(Tol2First, replacement.node,
                                                     {child_parents[0].facet, child_parents[1].facet}),
                    SU2NativeGeometry::FrozenSeamChanged);
  const SU2NativeGeometry::NativeMappedGeometryBackend3D backend(engine.mapped, engine.state->Mobility());
  bool allowed = true;
  REQUIRE(backend.ContractionAllowed(engine.state->Find(Tol2First)->binding,
                                     engine.state->Find(0)->binding, allowed, budget, reason));
  CHECK_FALSE(allowed);
  CHECK_FALSE(engine.state->Prepare({{*engine.state->Find(Tol2First), engine.state->Revision(), false}},
                                    {}, reason).valid);
  CHECK(reason == SU2NativeGeometry::FrozenSeamChanged);

  auto moved = engine.owned;
  std::vector<Dependency> removed;
  std::vector<OwnedCell> added;
  for (auto& row : moved) {
    bool changed = false;
    for (auto& node : row.second.cell.v) if (node.id == Tol2First) {
      node.p = replacement.node.p;
      changed = true;
    }
    if (changed) {
      removed.push_back({row.first, row.second.version, world.rank});
      ++row.second.version;
      added.push_back(row.second);
    }
  }
  CHECK_FALSE(directory.Publish(engine.owned, removed, added, true, reason, ExchangeCeiling));
  CHECK(reason.find(SU2NativeGeometry::FrozenSeamChanged) != std::string::npos);
  Tol2EngineSplit(world, engine, directory, Tol2Child, Tol2Second, 200, false, budget);

  local::StateSurfaceGeometry local_geometry(local_fixture.reference, AtlasBudget());
  local::Mesh mesh(local_fixture.owned, false);
  local::IdSequence points(8), cells(local_fixture.owned.rbegin()->first);
  Tol2LocalSplit(mesh, local_geometry, Tol2Parent, points, 1);
  REQUIRE(local_geometry.Find(Tol2First));
  Tol2VerifyPoint(local_fixture, *local_geometry.Find(Tol2First), 0., .5);
  CHECK_THROWS_WITH(local_geometry.Remove(Tol2First), SU2NativeGeometry::FrozenSeamChanged);
  Tol2LocalSplit(mesh, local_geometry, Tol2Child, points, 2);
  REQUIRE(local_geometry.Find(Tol2Second));
  Tol2VerifyPoint(local_fixture, *local_geometry.Find(Tol2Second), 0., local_geometry.Find(Tol2First)->binding.u);
  mesh.Check();
  mesh.WriteBack(local_fixture.owned, cells);
  const auto surface = Surface(local_fixture.owned);
  const auto edits = local_geometry.GatherEdits(surface);
  const auto rebuilt = local::BuildSurfaceState(local_geometry, edits, ExchangeCeiling, 0, false);
  REQUIRE(rebuilt.state);
  CHECK(rebuilt.splits == 2);
  for (Id id : {Tol2First, Tol2Second}) {
    REQUIRE(engine.state->Find(id));
    REQUIRE(rebuilt.state->Find(id));
    CHECK(Bytes(*engine.state->Find(id)) == Bytes(*rebuilt.state->Find(id)));
    CHECK(rebuilt.state->FrozenSeamPoint(id));
  }

  auto modified = edits;
  modified.points.at(Tol2First) = replacement;
  REQUIRE_NOTHROW(local_fixture.state->CheckFrozenSeam(modified.points, modified.faces));
  CHECK_THROWS_WITH(local::BuildSurfaceState(local_geometry, modified, ExchangeCeiling, 0, false),
                    SU2NativeGeometry::FrozenSeamChanged);
  CHECK_THROWS_WITH(rebuilt.state->CheckFrozenSeam(modified.points, modified.faces),
                    SU2NativeGeometry::FrozenSeamChanged);

  const auto reject = [&](const auto& points, const auto& faces) {
    CHECK_THROWS_WITH(local_fixture.state->CheckFrozenSeam(points, faces), SU2NativeGeometry::FrozenSeamChanged);
  };
  modified = edits;
  const auto off_edge = local_fixture.mapped->FacetPoint(local_fixture.loose_facet, .2, .2);
  modified.points.at(Tol2First) = {{Tol2First, local_fixture.mapped->Realize(off_edge)}, off_edge};
  reject(modified.points, modified.faces);
  modified.points.at(Tol2First) = local_fixture.OnEdge(Tol2First, {0,1}, .2);
  reject(modified.points, modified.faces);
  modified = edits;
  std::swap(modified.points.at(Tol2First), modified.points.at(Tol2Second));
  modified.points.at(Tol2First).node.id = Tol2First;
  modified.points.at(Tol2Second).node.id = Tol2Second;
  reject(modified.points, modified.faces);
  modified = edits;
  modified.points.emplace(11, local_fixture.OnEdge(11, Tol2Reference, .4));
  reject(modified.points, modified.faces);
  modified = edits;
  modified.points.erase(8);
  reject(modified.points, modified.faces);
  modified = edits;
  modified.points.at(8) = local_fixture.OnEdge(8, Tol2Reference, .49);
  reject(modified.points, modified.faces);

  // Labels on either side must survive even when the endpoints and class are unchanged.
  Id other_sheet = 0;
  for (const auto& face : edits.faces)
    if (std::get<2>(rebuilt.state->Entity(face.facet)) == 0 &&
        rebuilt.state->Entity(face.facet) != rebuilt.state->Entity(local_fixture.strict_facet))
      other_sheet = face.facet;
  REQUIRE(other_sheet);
  for (const auto edge : {Edge{0,Tol2Second}, Edge{2,8}}) {
    for (const Id new_facet : {other_sheet, local_fixture.loose_facet}) {
      modified = edits;
      auto face = std::find_if(modified.faces.begin(), modified.faces.end(), [&](const SurfaceFace& row) {
        return row.facet == local_fixture.strict_facet && Holds(row.v, edge[0]) && Holds(row.v, edge[1]);
      });
      REQUIRE(face != modified.faces.end());
      face->facet = new_facet;
      reject(modified.points, modified.faces);
    }
  }

  // Flip the first child of the curved diagonal across its two coplanar parents.
  modified = edits;
  const Id side = Tol2Second;
  auto a = std::find_if(modified.faces.begin(), modified.faces.end(), [&](const SurfaceFace& row) {
    return row.facet == local_fixture.loose_facet && Holds(row.v, 0) && Holds(row.v, side);
  });
  auto b = std::find_if(modified.faces.begin(), modified.faces.end(), [&](const SurfaceFace& row) {
    return row.facet == local_fixture.strict_facet && Holds(row.v, 0) && Holds(row.v, side);
  });
  REQUIRE(a != modified.faces.end());
  REQUIRE(b != modified.faces.end());
  auto rotate = [side](Face face) {
    for (unsigned k = 0; k < 3; ++k) {
      const Id a = face[k], b = face[(k+1)%3];
      if ((a == 0 && b == side) || (a == side && b == 0)) return Face{a, b, face[(k+2)%3]};
    }
    throw std::logic_error("Missing oriented seam parent.");
  };
  const auto left = rotate(a->v), right = rotate(b->v);
  REQUIRE(left[0] == right[1]);
  REQUIRE(left[1] == right[0]);
  a->v = {left[2], left[0], right[2]};
  b->v = {left[2], right[2], left[1]};
  reject(modified.points, modified.faces);

  modified = edits;
  const auto top = std::find_if(modified.faces.begin(), modified.faces.end(), [](const SurfaceFace& row) {
    return Key(row.v) == Face{4,5,6};
  });
  REQUIRE(top != modified.faces.end());
  top->facet = local_fixture.loose_facet;
  reject(modified.points, modified.faces);

  // An interior face relabel creates extra mixed chords and leaves every original seam interval intact.
  modified = edits;
  const auto fan = std::find_if(modified.faces.begin(), modified.faces.end(), [&](const SurfaceFace& row) {
    return row.facet == local_fixture.strict_facet && Holds(row.v, 2) && Holds(row.v, 3);
  });
  REQUIRE(fan != modified.faces.end());
  const auto parent = *fan;
  Point center{};
  for (Id id : parent.v) {
    const auto chart = local_fixture.mapped->SurfaceCoordinates(parent.facet, modified.points.at(id).binding);
    center.y += chart.y / 3;
    center.z += chart.z / 3;
  }
  const auto fan_binding = local_fixture.mapped->FacetPoint(parent.facet, center.y, center.z);
  modified.points.emplace(11, BoundaryPoint{{11, local_fixture.mapped->Realize(fan_binding)}, fan_binding});
  modified.faces.erase(fan);
  for (unsigned k = 0; k < 3; ++k)
    modified.faces.push_back({{parent.v[k], parent.v[(k+1)%3], 11}, parent.facet});
  REQUIRE_NOTHROW(local_fixture.state->CheckFrozenSeam(modified.points, modified.faces));
  auto relabel = std::find_if(modified.faces.end()-3, modified.faces.end(), [](const SurfaceFace& row) {
    return Holds(row.v, 2) && Holds(row.v, 3);
  });
  REQUIRE(relabel != modified.faces.end());
  relabel->facet = local_fixture.loose_facet;
  reject(modified.points, modified.faces);

  const auto reverse = rebuilt.state->OwnedFaceReverseBounds(surface, budget);
  REQUIRE(rebuilt.state->ReverseProofComplete(reverse));
  BoundaryParameterState::Certificates proof;
  rebuilt.state->GeometryCertificates(budget, true, &reverse, &proof);
  size_t checked = 0;
  std::set<int> markers;
  for (const auto& row : proof) {
    const auto marker = std::get<2>(row.first);
    const auto limit = table.Marker(marker);
    markers.insert(marker);
    CHECK(row.second.within_tolerance);
    CHECK(row.second.mesh_to_model <= limit);
    CHECK(row.second.model_to_mesh <= limit);
    checked += row.second.physical_pieces;
    std::ostringstream line;
    line.precision(17);
    line << "TOL2_FIXTURE marker=" << marker << " mesh_to_model=" << row.second.mesh_to_model
         << " model_to_mesh=" << row.second.model_to_mesh << " tolerance=" << limit << '\n';
    std::cout << line.str();
  }
  CHECK((markers == std::set<int>{0,1}));
  CHECK(checked == surface.size());
}

// ---- SURF1A: the surface flip sweep of the closure pass ([NativeLocalSurf1]) ---------------------------------------

namespace {
// The kites below have two cells around the surface edge a-b (ids 0, 1), the only long edge: with the metric 0.25 its
// length is 2 > 1.8 and every other edge is shorter than 1.7. Its open ring is c - e - d (ids 2, 4, 3). The 2-2 flip
// replaces the cells (a, b, c, e) and (a, b, e, d) by (a, c, e, d) and (b, c, e, d): the new surface edge c-d and the
// new surface faces a-c-d and b-c-d.
constexpr Id KiteA = 0, KiteB = 1, KiteC = 2, KiteD = 3;
constexpr double KiteMetric = .25;
const std::vector<Tet> KiteCells{{0, 1, 2, 4}, {0, 1, 4, 3}};
const std::vector<Tet> FlippedKiteCells{{0, 2, 4, 3}, {1, 2, 4, 3}};

/*! A flat kite a-c-b-d (z = 0) under the apex e. With the half width 1 every flip test passes (cell margins: old 2.5,
 *  new 4.1); with the half width 2.5 the new edge c-d (length 2.5) is longer than a-b. */
std::vector<Point> FlatKitePoints(double half_width = 1) {
  return {{-2, 0, 0}, {2, 0, 0}, {0, -half_width, 0}, {0, half_width, 0}, {0, 0, 1}};
}

/*! A folded kite: c and d are raised near b, so the new cell (b, c, e, d) is a sliver (margin 0.26, positive) while
 *  both old cells are good (margin 2.56). The flip passes every test but the no-new-bad-cell rule. */
std::vector<Point> FoldedKitePoints() { return {{-2, 0, 0}, {2, 0, 0}, {1.2, -.8, .6}, {1.2, .8, .6}, {-.5, 0, 2}}; }

/*! A lowered kite: c and d lie 0.2 below a-b, so the fan also fills the wedge (a, b, c, d) under the old skin (cell
 *  margins: old 2.47, new 4.49). With `blocker` a separate small cell (ids 5 to 8) lies inside that wedge, 0.08 below
 *  the old skin and 0.08 above the new one: outside every old cell, inside the fan. */
std::vector<Point> LoweredKitePoints(bool blocker, double depth = .2) {
  std::vector<Point> points{{-2, 0, 0}, {2, 0, 0}, {0, -1, -depth}, {0, 1, -depth}, {0, 0, 1}};
  if (blocker) points.insert(points.end(), {{-.02, 0, -.08}, {.02, 0, -.08}, {0, -.02, -.12}, {0, .02, -.12}});
  return points;
}
const Tet BlockerCell{5, 6, 7, 8};

/*! The facing kite of the other rank (Codex SURF1A pass 2): its long diagonal a'-b' runs along y at the height -gap,
 *  under the local kite, with c', d' 0.01 above it (its own flip would fill the gap upwards) and its apex below. The
 *  remote set holds its physical faces with the production margin. */
local::RemoteSurface FacingRemoteSet(double gap, double tolerance) {
  const std::vector<Point> points{{0, -2, -gap}, {0, 2, -gap}, {-1, 0, .01 - gap}, {1, 0, .01 - gap}, {0, 0, -1 - gap}};
  std::vector<std::pair<Cell, unsigned>> faces;
  for (const auto& entry : BoundMesh(points, KiteCells, KiteMetric)) {
    auto cell = entry.second.cell;
    for (auto& node : cell.v) node.id += 10;  // ids of the other rank
    for (unsigned k = 0; k < 4; ++k)
      if (entry.second.physical[k].present) faces.emplace_back(cell, k);
  }
  return local::RemoteSurface::FromFaces(faces, local::SurfaceContactMargin(tolerance));
}

/*! The flat fixture geometry with switchable refusals of the flip tests. `offset` is added to the kite ids (the
 *  kite of another rank in the two-rank test has its ids shifted). */
class FlipGeometry : public FlatGeometry {
 public:
  enum class Mode { Accept, Feature, Far, Entity };
  explicit FlipGeometry(const Owned& owned, Mode mode = Mode::Accept, Id offset = 0)
      : FlatGeometry(owned), mode_(mode), offset_(offset) {}

  bool Feature(const Edge& edge) const override {
    return mode_ == Mode::Feature && edge == Edge{KiteA + offset_, KiteB + offset_};
  }
  local::SurfaceSamples Samples(const SurfaceFace& face) override {
    // Far: a new face (with c and d) leaves the surface by twice its face limit; every old face lies on it.
    if (mode_ == Mode::Far && NewFace(face)) return {{2 * Limit(face), 0, 0, 0}, 0};
    return {};
  }
  bool OnEntityFace(const SurfaceFace& face) const override { return !(mode_ == Mode::Entity && NewFace(face)); }
  void MarkSkinChanged() override { ++skin_changes; }

  size_t skin_changes = 0;

 private:
  bool NewFace(const SurfaceFace& face) const {
    return Holds(face.v, KiteC + offset_) && Holds(face.v, KiteD + offset_);
  }
  Mode mode_;
  Id offset_;
};

/*! One patch-only pass with the surface flips (the closure-pass step alone) and its result. */
struct FlipRun {
  local::PassStats stats;
  std::vector<char> snapshot;
  std::set<std::array<Id, 4>> cells;      // live cells by sorted ids
  std::set<std::pair<Face, Id>> surface;  // physical faces by sorted ids, with their facets
};

FlipRun RunFlips(const Owned& owned, FlipGeometry& geometry, bool flips = true, bool report = true,
                 bool contact = false, local::RemoteSurface* remote = nullptr,
                 const local::FlipExchange* exchange = nullptr) {
  local::CoreOptions options;
  options.patch_only = true;
  options.surface_flips = flips;
  options.outward_collapses = contact;  // the local contact index of the closure pass (as the worker sets it)
  local::Mesh mesh(owned, false, options);
  local::IdSequence ids(100);
  local::PassStats stats;
  stats.report = report;
  FlipRun run;
  run.stats = mesh.RunPass(ids, SIZE_MAX, std::move(stats), options, &geometry, remote, exchange);
  run.snapshot = Snapshot(mesh);
  for (const auto& row : mesh.Cells()) {
    if (!row.live) continue;
    std::array<Id, 4> key{};
    for (unsigned k = 0; k < 4; ++k) key[k] = mesh.Points()[row.vertices[k]].node.id;
    std::sort(key.begin(), key.end());
    run.cells.insert(key);
  }
  for (const auto& face : Surface(mesh)) run.surface.emplace(Key(face.v), face.facet);
  return run;
}

/*! The cell margins of a fixture (all cells of BoundMesh with the kite metric). */
std::vector<double> Margins(const std::vector<Point>& points, const std::vector<Tet>& tets) {
  std::vector<double> margins;
  for (const auto& entry : BoundMesh(points, tets, KiteMetric)) margins.push_back(local::NodalMargin(entry.second));
  return margins;
}

size_t RefusalCount(const local::PassStats& stats, local::SurfaceFlipRefusal refusal) {
  return stats.surface_flips.refusals[static_cast<size_t>(refusal)];
}

std::string FlipRow(const local::SurfaceFlipCounters& row) {
  std::ostringstream out;
  local::PrintSurfaceFlipFields(out, row);
  return out.str();
}
}  // namespace

TEST_CASE("A local 3D quality swap next to a rank cut preserves its exact footprint", "[.][NativeLocalQualityBorder]") {
  enum class Case { Plane, Fold, BothEnds, NewEdgeShared, Feature, Length };
  for (auto test : {Case::Plane, Case::Fold, Case::BothEnds, Case::NewEdgeShared, Case::Feature, Case::Length}) {
    CAPTURE(static_cast<int>(test));
    auto points = FlatKitePoints();
    for (auto& p : points) p.z += 1;
    if (test == Case::Fold) points[KiteD].z = std::nextafter(1., 2.);
    auto owned = BoundMesh(points, KiteCells, KiteMetric);
    std::set<Face> cut{{KiteA, KiteC, 4}};
    if (test == Case::BothEnds) cut.insert({KiteB, KiteC, 4});
    if (test == Case::NewEdgeShared) cut.insert({KiteA, KiteD, 4});
    for (auto& [id, row] : owned)
      for (unsigned k = 0; k < 4; ++k)
        if (cut.count(Key(FaceAt(row.cell, k)))) row.physical[k] = {};

    FlipGeometry geometry(owned, test == Case::Feature ? FlipGeometry::Mode::Feature : FlipGeometry::Mode::Accept);
    local::CoreOptions options;
    options.patch_only = true;
    options.surface_flips = test == Case::Length;
    options.closure = options.enable_surface_swap = !options.surface_flips;
    local::Mesh mesh(owned, true, options);
    local::IdSequence pids(100), cids(200);
    mesh.RunPass(pids, 100, false, options, &geometry);
    mesh.Check();
    mesh.WriteBack(owned, cids);

    CHECK(geometry.skin_changes == (test == Case::Plane ? 1 : 0));
    REQUIRE(owned.size() == 2);
    std::map<Face, unsigned> unbound;
    for (const auto& [id, row] : owned) {
      const auto& v = row.cell.v;
      CHECK(Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
      for (unsigned k = 0; k < 4; ++k) {
        const auto& p = points.at(v[k].id);
        CHECK((p.x == v[k].p.x && p.y == v[k].p.y && p.z == v[k].p.z));
        if (!row.physical[k].present) ++unbound[Key(FaceAt(row.cell, k))];
      }
    }
    const Face interior = test == Case::Plane ? Face{KiteC, KiteD, 4} : Face{KiteA, KiteB, 4};
    CHECK(unbound.size() == cut.size() + 1);
    CHECK(unbound.at(interior) == 2);
    for (const auto& f : cut) CHECK(unbound.at(f) == 1);
  }
}

TEST_CASE("SURF1A a long surface edge is flipped when every test passes; the counters are print-only",
          "[.][NativeLocalSurf1]") {
  const auto points = FlatKitePoints();
  for (const double margin : Margins(points, KiteCells)) CHECK(margin >= local::BadMargin);
  for (const double margin : Margins(points, FlippedKiteCells)) CHECK(margin >= local::BadMargin);
  const auto owned = BoundMesh(points, KiteCells, KiteMetric);
  std::map<Face, Id> facet;
  for (const auto& face : Surface(owned)) facet.emplace(Key(face.v), face.facet);

  FlipGeometry geometry(owned);
  const auto run = RunFlips(owned, geometry);
  const auto& row = run.stats.surface_flips;
  CHECK(row.sweeps == 1);
  CHECK(row.tried == 1);
  CHECK(row.flipped == 1);
  CHECK(row.refused == 0);
  CHECK(row.long_before == 1);
  CHECK(row.long_after == 0);
  CHECK(row.unresolved_after == 0);
  CHECK(row.cells_before == 2);
  CHECK(row.cells_after == 2);
  CHECK(geometry.skin_changes == 1);
  // The cells of the flip; a-c-d takes the facet of a-b-c, b-c-d that of a-b-d, the four side faces keep theirs.
  CHECK(run.cells == std::set<std::array<Id, 4>>{{0, 2, 3, 4}, {1, 2, 3, 4}});
  std::set<std::pair<Face, Id>> expected;
  for (const auto& [key, id] : facet)
    if (!(Holds(key, KiteA) && Holds(key, KiteB))) expected.emplace(key, id);
  expected.emplace(Face{KiteA, KiteC, KiteD}, facet.at(Face{KiteA, KiteB, KiteC}));
  expected.emplace(Face{KiteB, KiteC, KiteD}, facet.at(Face{KiteA, KiteB, KiteD}));
  CHECK(run.surface == expected);
  const auto text = FlipRow(row);
  CHECK(text.find(" flipped=1 ") != std::string::npos);
  CHECK(text.find(" refusals=-") != std::string::npos);
  std::cout << "SURF1A_FIXTURE accept" << text << '\n';

  // R11: with report off the same flip is made and no counter is written.
  FlipGeometry quiet(owned);
  const auto silent = RunFlips(owned, quiet, true, false);
  CHECK(silent.cells == run.cells);
  CHECK(silent.surface == run.surface);
  CHECK(quiet.skin_changes == 1);
  const auto& none = silent.stats.surface_flips;
  CHECK(none.sweeps + none.tried + none.flipped + none.refused + none.long_before + none.cells_before == 0);
}

TEST_CASE("SURF1A a flip that fails one test is refused and leaves the mesh as it was", "[.][NativeLocalSurf1]") {
  using Mode = FlipGeometry::Mode;
  using Reason = local::SurfaceFlipRefusal;
  struct Case {
    const char* name;
    std::vector<Point> points;
    Mode mode;
    Reason reason;
  };
  const std::vector<Case> cases{{"feature", FlatKitePoints(), Mode::Feature, Reason::Feature},
                                {"progress", FlatKitePoints(2.5), Mode::Accept, Reason::Progress},
                                {"far", FlatKitePoints(), Mode::Far, Reason::Far},
                                {"entity", FlatKitePoints(), Mode::Entity, Reason::Entity}};
  for (const auto& test : cases) {
    INFO(test.name);
    const auto owned = BoundMesh(test.points, KiteCells, KiteMetric);
    FlipGeometry geometry(owned, test.mode), unused(owned, test.mode);
    const auto run = RunFlips(owned, geometry);
    const auto base = RunFlips(owned, unused, false);
    const auto& row = run.stats.surface_flips;
    CHECK(row.tried == 1);
    CHECK(row.flipped == 0);
    CHECK(row.refused == 1);
    CHECK(RefusalCount(run.stats, test.reason) == 1);
    CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
    CHECK(row.long_after == 1);
    CHECK(geometry.skin_changes == 0);
    CHECK(run.snapshot == base.snapshot);
    std::cout << "SURF1A_FIXTURE " << test.name << FlipRow(row) << '\n';
  }
}

TEST_CASE("SURF1A the no-new-bad-cell rule refuses a flip that makes a sliver from good cells",
          "[.][NativeLocalSurf1]") {
  // The fixture: both old cells are good, the new cell (b, c, e, d) is positive but bad.
  const auto points = FoldedKitePoints();
  for (const double margin : Margins(points, KiteCells)) CHECK(margin >= local::BadMargin);
  const auto flipped = Margins(points, FlippedKiteCells);
  CHECK(std::count_if(flipped.begin(), flipped.end(), [](double margin) { return margin < local::BadMargin; }) == 1);

  const auto owned = BoundMesh(points, KiteCells, KiteMetric);
  FlipGeometry geometry(owned), unused(owned);
  const auto run = RunFlips(owned, geometry);
  const auto base = RunFlips(owned, unused, false);
  const auto& row = run.stats.surface_flips;
  CHECK(row.tried == 1);
  CHECK(row.flipped == 0);
  CHECK(RefusalCount(run.stats, local::SurfaceFlipRefusal::Bad) == 1);
  CHECK(geometry.skin_changes == 0);
  CHECK(run.snapshot == base.snapshot);
  std::cout << "SURF1A_FIXTURE bad" << FlipRow(row) << '\n';
}

TEST_CASE("SURF1A the contact screen of the patch rung refuses a flip whose fan meets a kept cell",
          "[.][NativeLocalSurf1]") {
  // Control: the lowered kite alone flips with the contact screen on.
  for (const double margin : Margins(LoweredKitePoints(false), KiteCells)) CHECK(margin >= local::BadMargin);
  for (const double margin : Margins(LoweredKitePoints(false), FlippedKiteCells)) CHECK(margin >= local::BadMargin);
  const auto alone = BoundMesh(LoweredKitePoints(false), KiteCells, KiteMetric);
  FlipGeometry free_geometry(alone);
  const auto control = RunFlips(alone, free_geometry, true, true, true);
  CHECK(control.stats.surface_flips.flipped == 1);
  CHECK(control.cells == std::set<std::array<Id, 4>>{{0, 2, 3, 4}, {1, 2, 3, 4}});

  // With the small cell inside the wedge, every other test passes and the screen refuses; the mesh stays as it was.
  auto cells = KiteCells;
  cells.push_back(BlockerCell);
  const auto owned = BoundMesh(LoweredKitePoints(true), cells, KiteMetric);
  FlipGeometry geometry(owned), unused(owned);
  const auto run = RunFlips(owned, geometry, true, true, true);
  const auto base = RunFlips(owned, unused, false, true, true);
  const auto& row = run.stats.surface_flips;
  CHECK(row.tried == 1);
  CHECK(row.flipped == 0);
  CHECK(RefusalCount(run.stats, local::SurfaceFlipRefusal::Contact) == 1);
  CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
  CHECK(geometry.skin_changes == 0);
  CHECK(run.snapshot == base.snapshot);
  std::cout << "SURF1A_FIXTURE contact" << FlipRow(row) << '\n';
}

TEST_CASE("SURF1A with a remote set, a flip whose wedge box grown by D meets a remote face or whose drift passes D is "
          "refused", "[.][NativeLocalSurf1]") {
  using Reason = local::SurfaceFlipRefusal;
  // Rev 8 (plan 2.2a): D = max(G, the agreed largest wedge of the pass start). G is the tolerance of the fixture
  // geometry (no marker list): 0.02. Without an exchange (one rank) the agreed wedge is the rank's own: the kite's only
  // long edge a-b, whose wedge height is the depth of c, d below it. The shallow kite (0.01) keeps D = G; the deep kite
  // (0.2) gives D = 0.2, so its first flip passes `height` and its box is grown by 0.2.
  const auto shallow = BoundMesh(LoweredKitePoints(false, .01), KiteCells, KiteMetric);
  FlipGeometry probe(shallow);
  const double tolerance = probe.Tolerance();
  struct Case {
    const char* name;
    double depth, gap;
    Reason reason;  // None: flipped
  };
  // The facing kite `gap` below; its faces grown by the margin 0.06 reach z = 0.07 - gap.
  // near: box down to -0.03 meets it at gap 0.05; far: nothing within reach; deep: D = 0.2, box down to -0.4, the kite
  // at gap 1 is out of reach; deep near: the same box meets the kite at gap 0.3 (top -0.23), which a box grown by G
  // only (down to -0.22) would miss.
  const std::vector<Case> cases{{"near", .01, .05, Reason::RemoteGap},
                                {"far", .01, 1, Reason::None},
                                {"deep", .2, 1, Reason::None},
                                {"deep near", .2, .3, Reason::RemoteGap}};
  for (const auto& test : cases) {
    INFO(test.name);
    auto remote = FacingRemoteSet(test.gap, tolerance);
    const auto owned = BoundMesh(LoweredKitePoints(false, test.depth), KiteCells, KiteMetric);
    FlipGeometry geometry(owned), unused(owned);
    const auto run = RunFlips(owned, geometry, true, true, true, &remote);
    const auto& row = run.stats.surface_flips;
    CHECK(row.tried == 1);
    CHECK(row.wedge > 0);
    CHECK(row.bound == std::max(tolerance, row.wedge));
    if (test.reason == Reason::None) {
      CHECK(row.flipped == 1);
      CHECK(row.drift_max == row.wedge);  // a first flip: its drift is its wedge
      CHECK(run.cells == std::set<std::array<Id, 4>>{{0, 2, 3, 4}, {1, 2, 3, 4}});
    } else {
      const auto base = RunFlips(owned, unused, false, true, true, &remote);
      CHECK(row.flipped == 0);
      CHECK(RefusalCount(run.stats, test.reason) == 1);
      CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
      CHECK(geometry.skin_changes == 0);
      CHECK(run.snapshot == base.snapshot);
    }
    std::cout << "SURF1A_FIXTURE remote_" << test.name << FlipRow(row) << '\n';
  }
  // `height`: a drift above the agreed D. In a run that is a chained flip (a parent face made by an earlier flip); here
  // the stage's bound collective is a stub that agrees on 0, so D = G = 0.02 is below the deep kite's wedge 0.2.
  {
    auto remote = FacingRemoteSet(1, tolerance);
    const auto owned = BoundMesh(LoweredKitePoints(false, .2), KiteCells, KiteMetric);
    FlipGeometry geometry(owned), unused(owned);
    local::FlipExchange stub;
    stub.bound = [](bool, double) { return 0.0; };
    stub.exchange = [](std::vector<Cell>, bool, size_t) { return local::FlipExchangeResult{}; };
    const auto run = RunFlips(owned, geometry, true, true, true, &remote, &stub);
    const auto base = RunFlips(owned, unused, false, true, true, &remote);
    const auto& row = run.stats.surface_flips;
    CHECK(row.bound == tolerance);
    CHECK(row.flipped == 0);
    CHECK(RefusalCount(run.stats, Reason::Height) == 1);
    CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
    CHECK(run.snapshot == base.snapshot);
    std::cout << "SURF1A_FIXTURE remote_high" << FlipRow(row) << '\n';
  }
  // Without a remote set (one rank) the near case flips: the rule applies only between ranks.
  FlipGeometry alone(shallow);
  CHECK(RunFlips(shallow, alone, true, true, true).stats.surface_flips.flipped == 1);
}

TEST_CASE("SURF1A a flip that would turn a kept physical face around is refused", "[.][NativeLocalSurf1]") {
  // Codex SURF1A pass 3: the rim apex e lies inside tet(a, b, c, d) (barycentric coordinates 1/4 each). Both fans of
  // the open ring c - e - d are positive and disjoint, but they fill the other half of tet(a, b, c, d), so each of
  // the four kept side faces (a, c, e), (b, c, e), (a, e, d), (b, e, d) would face the other way.
  const std::vector<Point> points{{-2, 0, 0}, {2, 0, 0}, {0, -1, -1}, {0, 1, -1}, {0, 0, -.5}};
  const auto owned = BoundMesh(points, KiteCells, KiteMetric);
  FlipGeometry geometry(owned), unused(owned);
  const auto run = RunFlips(owned, geometry);
  const auto base = RunFlips(owned, unused, false);
  const auto& row = run.stats.surface_flips;
  CHECK(row.tried == 1);
  CHECK(row.flipped == 0);
  CHECK(RefusalCount(run.stats, local::SurfaceFlipRefusal::Orientation) == 1);
  CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
  CHECK(FlipRow(row).find("orientation:1") != std::string::npos);
  CHECK(geometry.skin_changes == 0);
  CHECK(run.snapshot == base.snapshot);
  std::cout << "SURF1A_FIXTURE orientation" << FlipRow(row) << '\n';
  // Control: the flat kite (apex above the skin) keeps every side face's orientation and flips.
  const auto flat = BoundMesh(FlatKitePoints(), KiteCells, KiteMetric);
  FlipGeometry control(flat);
  CHECK(RunFlips(flat, control).stats.surface_flips.flipped == 1);
}

namespace {
constexpr Id RankKiteOffset = 10;  // the ids of rank 1's kite

/*! One rank's part of the two-rank SURF1A fixture: its owned cells and the geometry mode of its flip. */
struct RankKite {
  Owned owned;
  FlipGeometry::Mode mode;
  Id offset;
};

/*! Rank 0: the shallow lowered kite (its flip fills a wedge of height 0.01 under the old skin); rank 1: the same kite
 *  5 below (far beyond every grown box), ids shifted by RankKiteOffset. `flip0` = false makes rank 0's long edge a
 *  feature edge; rank 1's long edge (its own ids) is always a feature edge, so rank 1 never flips. */
RankKite TwoRankKite(int rank, bool flip0) {
  auto points = LoweredKitePoints(false, .01);
  const Id offset = rank == 1 ? RankKiteOffset : 0;
  if (rank == 1)
    for (auto& point : points) point.z -= 5;
  Owned owned;
  for (auto entry : BoundMesh(points, KiteCells, KiteMetric)) {
    for (auto& node : entry.second.cell.v) node.id += offset;
    entry.second.cell.id += offset;
    owned.emplace(entry.second.cell.id, entry.second);
  }
  const bool flips = rank == 0 && flip0;
  return {std::move(owned), flips ? FlipGeometry::Mode::Accept : FlipGeometry::Mode::Feature, offset};
}

/*! A small cell of a third id range inside rank 0's flip wedge: under the old skin (outside both old cells) and over
 *  the new skin c-d (inside the fan), as a QC1 patch cell of rank 1 could reach after rank 0's flip. */
Cell WedgeProbeCell() {
  Cell cell;
  const std::array<Point, 4> points{{{-.002, 0, -.004}, {.002, 0, -.004}, {0, -.002, -.006}, {0, .002, -.006}}};
  for (unsigned k = 0; k < 4; ++k) {
    cell.v[k].id = 50 + k;
    cell.v[k].p = points[k];
  }
  return cell;
}

/*! Rank 1's screen fixture: two small cells of their own ids (60 to 67), meshed alone so that the patch step's shared
 *  screen can test them as fresh cells. Slot 0 of the cells: the probe of WedgeProbeCell (only in rank 0's wedge, so
 *  only an exchanged row meets it); slot 1: a cell inside rank 0's old cells near the apex (a pass-start row meets it,
 *  and after a flip also an exchanged row). */
struct ScreenFixture {
  Owned owned;
};

ScreenFixture RankOneScreen() {
  std::vector<Point> points;
  for (const auto& node : WedgeProbeCell().v) points.push_back(node.p);
  points.insert(points.end(), {{-.01, 0, .29}, {.01, 0, .29}, {0, -.01, .31}, {0, .01, .31}});
  ScreenFixture fixture;
  for (auto entry : BoundMesh(points, {{0, 1, 2, 3}, {4, 5, 6, 7}}, KiteMetric)) {
    for (auto& node : entry.second.cell.v) node.id += 60;
    fixture.owned.emplace(entry.second.cell.id, entry.second);
  }
  return fixture;
}

enum class TwoRankCase { RankZeroFlips, NoFlip, RankOneFailsFirst, RankOneFailsAfterDecide };
}  // namespace

TEST_CASE("SURF1A two ranks: after a flip the other rank's remote set holds the flip cells, without one it is kept",
          "[.][NativeLocalSurf1MPI]") {
  // Plan 2.2b. Each rank runs the closure-pass flips through RunPass with the exchange that the worker installs (the
  // FlipDecision collective, then ExtendRemoteSurface only after a flip) and settles the decision after the pass, as
  // the worker does. The patch screen (Mesh::FreshCellsTouch) asks RemoteSurface::Disjoint for every fresh cell; the
  // probe cell shows what that screen reads on rank 1 (rank 0 in the failure case).
  World world;
  REQUIRE(world.size == 2);
  using Case = TwoRankCase;
  using Reason = local::SurfaceFlipRefusal;
  for (const auto test : {Case::RankZeroFlips, Case::NoFlip, Case::RankOneFailsFirst, Case::RankOneFailsAfterDecide}) {
    INFO("case " << static_cast<int>(test));
    const bool flip0 = test != Case::NoFlip;
    auto part = TwoRankKite(world.rank, flip0);
    FlipGeometry geometry(part.owned, part.mode, part.offset);
    const double margin = local::SurfaceContactMargin(geometry.Tolerance());
    auto memory = ExchangeBudget();
    const auto caller = memory.OwnedBytes(part.owned.size());
    auto remote = local::GatherRemoteSurface(world, part.owned, margin, memory, caller, false, true);
    const auto probe = WedgeProbeCell();
    const bool before = remote.Disjoint(probe);
    const auto bytes_before = remote.Bytes();
    local::FlipDecision decision(world, true);
    // RankOneFailsAfterDecide: rank 1's exchange admission is denied (its caller bytes pass the ceiling), a failure of
    // one rank after the decision; the elected admission fails both ranks together.
    const bool deny = test == Case::RankOneFailsAfterDecide && world.rank == 1;
    const auto exchange_caller = deny ? memory.ceiling + 1 : caller;
    local::FlipExchange exchange;
    // The agreed value as the bound collective returned it on this rank (-1: the rank never reached its stage). The
    // print-only row is filled only when RunPass returns, so the agreement is checked on this value in every case.
    double agreed = -1;
    exchange.bound = [&](bool failed, double wedge) { return agreed = decision.Bound(failed, wedge); };
    exchange.exchange = [&](std::vector<Cell> made, bool failed, size_t) {
      local::FlipExchangeResult result;
      result.decision = decision.Decide(failed, !made.empty());
      if (result.decision == local::FlipDecision::Flipped)
        result.received =
            local::ExtendRemoteSurface(world, remote, std::move(made), margin, memory, exchange_caller, false);
      return result;
    };
    local::CoreOptions options;
    options.patch_only = true;
    options.surface_flips = true;
    options.outward_collapses = true;
    local::IdSequence ids(100, world.rank, world.size);
    local::PassStats stats;
    stats.report = true;
    std::string error;
    try {
      // RankOneFailsFirst: rank 1 fails before its flip stage (as a failed mesh build or geometry admission would).
      if (test == Case::RankOneFailsFirst && world.rank == 1) throw std::runtime_error("setup failure on rank 1");
      local::Mesh mesh(part.owned, false, options);
      stats = mesh.RunPass(ids, SIZE_MAX, std::move(stats), options, &geometry, &remote, &exchange);
    } catch (const std::exception& e) {
      error = e.what();
    } catch (const CElectedFailure& e) {
      error = "elected: " + e.message;
    }
    decision.Settle();
    const auto failures = world.reduce<int>(error.empty() ? 0 : 1, CPassiveComm::Op::SUM);
    const auto& row = stats.surface_flips;
    // Rev 8 (plan 2.2a): every rank that reached its flip stage got the same agreed wedge from the bound collective
    // (both ranks reach it in every case but RankOneFailsFirst, where rank 1 joins it from Settle). Where RunPass
    // returned (no failure on either rank) the row holds the sweep's bound D = max(G, agreed), at least its own wedge.
    const auto agreed_max = world.reduce<double>(agreed, CPassiveComm::Op::MAX);
    const auto agreed_min = world.reduce<double>(agreed, CPassiveComm::Op::MIN);
    if (test != Case::RankOneFailsFirst) {
      CHECK(agreed_min >= 0);
      CHECK(agreed_max == agreed_min);
    } else if (world.rank == 0) {
      CHECK(agreed >= 0);  // rank 1's Settle joined the bound with 0: the MAX is rank 0's own wedge
    }
    if (failures == 0) {
      CHECK(row.bound == std::max(geometry.Tolerance(), agreed));
      CHECK(row.bound >= row.wedge);
      CHECK(row.wedge > 0);
    }
    if (test == Case::RankOneFailsAfterDecide) {
      // Both ranks leave the exchange through the same elected admission failure; no collective is left open.
      CHECK(failures == 2);
      CHECK(error.find("elected: ") == 0);
      CHECK(error.find("admission") != std::string::npos);
    } else if (test == Case::RankOneFailsFirst) {
      CHECK(failures == 1);
      CHECK(error.empty() == (world.rank == 0));
      if (world.rank == 0) {
        // Rank 0 flipped, met rank 1's failure in the decision and made no exchange.
        CHECK(row.flipped == 1);
        CHECK(row.exchange == 2);
        CHECK(row.exchange_sent == 0);
        CHECK(row.exchange_rows == 0);
        CHECK(remote.Bytes() == bytes_before);
      }
    } else {
      INFO(error);
      REQUIRE(failures == 0);
      const bool flips_here = world.rank == 0 && flip0;
      CHECK(row.tried == 1);
      CHECK(row.flipped == (flips_here ? 1u : 0u));
      // Each rank that does not flip is refused by its own feature edge, and only by it.
      if (!flips_here) {
        CHECK(RefusalCount(stats, Reason::Feature) == 1);
        CHECK(std::accumulate(row.refusals.begin(), row.refusals.end(), size_t(0)) == 1);
      }
      CHECK(row.exchange == (flip0 ? 1u : 0u));
      CHECK(row.exchange_sent == (flips_here ? 2u : 0u));
      CHECK(row.exchange_rows == (flip0 && world.rank == 1 ? 2u : 0u));
      if (world.rank == 1) {
        // Rank 0's old cells lie over the old skin: the probe passes the screen before the exchange.
        CHECK(before);
        CHECK(remote.Disjoint(probe) == !flip0);
        bool exchange_only = false;
        CHECK(remote.Disjoint(probe, &exchange_only) == !flip0);
        CHECK(exchange_only == flip0);
        CHECK((remote.Bytes() == bytes_before) == !flip0);
        // The shared patch screen (Mesh::FreshCellsTouch, as PatchRepair::Screen calls it for the optimizer path and
        // the QC1 rungs) counts a touch only when exchanged rows alone cause it.
        auto screen = RankOneScreen();
        local::Mesh fresh_mesh(screen.owned, false);
        std::vector<local::Vertices> cells;
        for (const auto& cell : fresh_mesh.Cells())
          if (cell.live) cells.push_back(cell.vertices);
        REQUIRE(cells.size() == 2);
        const auto first_id = [&](const local::Vertices& v) { return fresh_mesh.Points()[v[0]].node.id; };
        if (first_id(cells[0]) > first_id(cells[1])) std::swap(cells[0], cells[1]);  // the probe has ids 60 to 63
        local::SurfaceCounters counters;
        size_t exchange_contacts = 0;
        using Access = local::SurfaceFixtureAccess;
        // The probe alone: refused only after the flip, and then by an exchanged row only (count 1).
        CHECK(Access::FreshCellsTouch(fresh_mesh, {cells[0]}, remote, counters, exchange_contacts) == flip0);
        CHECK(exchange_contacts == (flip0 ? 1u : 0u));
        // The inside cell: a pass-start row refuses it in both cases (count unchanged).
        CHECK(Access::FreshCellsTouch(fresh_mesh, {cells[1]}, remote, counters, exchange_contacts));
        CHECK(exchange_contacts == (flip0 ? 1u : 0u));
        // Both as one patch: the pass-start row of the second cell also refuses it, so the count stays.
        CHECK(Access::FreshCellsTouch(fresh_mesh, {cells[0], cells[1]}, remote, counters, exchange_contacts));
        CHECK(exchange_contacts == (flip0 ? 1u : 0u));
      }
    }
    std::cout << "SURF1A_FIXTURE mpi case=" << static_cast<int>(test) << " rank=" << world.rank
              << " probe_before=" << before << " probe_after=" << remote.Disjoint(probe) << FlipRow(row) << '\n';
  }
}
