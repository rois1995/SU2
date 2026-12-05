/*!
 * \file CNativeLocalCore3DShift_tests.cpp
 * \brief Local tetrahedral core border exchange and two-pass MPI fixtures.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "catch.hpp"
#include "../../../Common/include/adaptation/CNativeEngine3D.hpp"
#include "../../../Common/include/adaptation/CNativeLocalCore3D.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <map>
#include <set>

namespace {
using namespace SU2Native3D;
namespace local = SU2NativeLocal3D;

constexpr int BoxX = 8, BoxYZ = 4;
constexpr Id PointBase = Id(1) << 56, CellBase = Id(1) << 60;
constexpr Id PassOnePoint = PointBase + 1000, InterfacePoint = PointBase + 1001;

Node GridPoint(int x, int y, int z) {
  return {PointBase + Id((z * (BoxYZ + 1) + y) * (BoxX + 1) + x), {double(x), double(y), double(z)}};
}

Tensor BoxSensor(Point p) {
  return {1 + p.x / 1024, p.z / 4096, 0, 1 + p.y / 512, p.x / 4096, 1 + p.z / 512};
}

std::array<Node, 3> FaceNodes(const Cell& cell, unsigned face) {
  constexpr unsigned order[4][3] = {{1, 2, 3}, {0, 3, 2}, {0, 1, 3}, {0, 2, 1}};
  return {cell.v[order[face][0]], cell.v[order[face][1]], cell.v[order[face][2]]};
}

int BoundaryMarker(const std::array<Node, 3>& face) {
  const auto a = face[0].p, b = face[1].p, c = face[2].p;
  if (a.x == b.x && a.x == c.x && (a.x == 0 || a.x == BoxX)) return a.x == 0 ? 0 : 1;
  if (a.y == b.y && a.y == c.y && (a.y == 0 || a.y == BoxYZ)) return a.y == 0 ? 2 : 3;
  if (a.z == b.z && a.z == c.z && (a.z == 0 || a.z == BoxYZ)) return a.z == 0 ? 4 : 5;
  return -1;
}

Owned Box() {
  constexpr std::array<unsigned, 6> ring{1, 2, 3, 7, 4, 5};
  Owned rows;
  for (int z = 0; z < BoxYZ; ++z)
    for (int y = 0; y < BoxYZ; ++y)
      for (int x = 0; x < BoxX; ++x) {
        const std::array<Node, 8> v{GridPoint(x, y, z), GridPoint(x + 1, y, z), GridPoint(x + 1, y + 1, z),
                                    GridPoint(x, y + 1, z), GridPoint(x, y, z + 1), GridPoint(x + 1, y, z + 1),
                                    GridPoint(x + 1, y + 1, z + 1), GridPoint(x, y + 1, z + 1)};
        for (size_t k = 0; k < ring.size(); ++k) {
          const auto id = CellBase + 13 * rows.size();
          OwnedCell row;
          row.cell = {id, {v[0], v[6], v[ring[k]], v[ring[(k + 1) % ring.size()]]}};
          auto& tet = row.cell.v;
          if (Orientation(tet[0].p, tet[1].p, tet[2].p, tet[3].p) < 0) std::swap(tet[0], tet[1]);
          row.version = 1 + rows.size() % 17;
          row.sensor_present = true;
          for (unsigned f = 0; f < 4; ++f) {
            row.physical[f] = {BoundaryMarker(FaceNodes(row.cell, f)) >= 0, 1000 + 4 * rows.size() + f};
            row.sensor[f] = BoxSensor(tet[f].p);
          }
          rows.emplace(id, row);
        }
      }
  return rows;
}

void AddShortStar(Owned& rows, int x, Id point) {
  const auto a = GridPoint(x, 2, 2), b = GridPoint(x, 3, 2);
  const Node split{point, {double(x), 2. + 3. / 16., 2.}};
  auto next = rows.rbegin()->first + 1;
  std::vector<OwnedCell> children;
  for (auto entry = rows.begin(); entry != rows.end();) {
    const auto& row = entry->second;
    const auto& tet = row.cell.v;
    const auto ca = std::find_if(tet.begin(), tet.end(), [&](Node p) { return p.id == a.id; });
    const auto cb = std::find_if(tet.begin(), tet.end(), [&](Node p) { return p.id == b.id; });
    if (ca == tet.end() || cb == tet.end()) {
      ++entry;
      continue;
    }
    REQUIRE(std::none_of(row.physical.begin(), row.physical.end(), [](FacetBinding face) { return face.present; }));
    for (const auto k : {ca - tet.begin(), cb - tet.begin()}) {
      auto child = row;
      child.cell.id = next++;
      child.cell.v[k] = split;
      child.sensor[k] = BoxSensor(split.p);
      children.push_back(child);
    }
    entry = rows.erase(entry);
  }
  REQUIRE_FALSE(children.empty());
  for (const auto& child : children) REQUIRE(rows.emplace(child.cell.id, child).second);
}

Owned Slab(const Owned& rows, World& world, double first_boundary) {
  Owned owned;
  const auto width = double(BoxX) / world.size;
  for (const auto& entry : rows) {
    const auto x = Centroid(entry.second.cell).x;
    int owner = 0;
    while (owner + 1 < world.size && x >= first_boundary + owner * width) ++owner;
    if (owner == world.rank) owned.emplace(entry);
  }
  return owned;
}

template <class... T>
std::vector<char> Bytes(T... values) {
  std::vector<char> bytes;
  RecordStream stream(bytes);
  stream(values...);
  return bytes;
}

struct RankedRow {
  int rank = 0;
  OwnedCell row;
};
using GlobalRows = std::map<Id, RankedRow>;

GlobalRows Gather(const Owned& owned, World& world) {
  std::vector<char> bytes;
  RecordStream write(bytes);
  for (auto entry : owned) {
    int rank = world.rank;
    write(rank, entry.second);
  }
  const auto all = CPassiveComm::Allgatherv(bytes, nullptr, world.comm);
  RecordStream read(all);
  GlobalRows rows;
  while (!read.End()) {
    RankedRow row;
    read(row.rank, row.row);
    const auto id = row.row.cell.id;
    REQUIRE(rows.emplace(id, std::move(row)).second);
  }
  return rows;
}

Face Key(std::array<Node, 3> face) {
  Face key{face[0].id, face[1].id, face[2].id};
  std::sort(key.begin(), key.end());
  return key;
}

struct FaceUse {
  int rank;
  FacetBinding binding;
  bool even;
};

struct NodeUse {
  std::set<int> owners, surface_owners;
  std::vector<char> bytes;
};

struct MeshAudit {
  std::map<Id, NodeUse> nodes;
  std::map<Face, std::pair<Id, bool>> skin;
  std::vector<std::set<Face>> borders;
};

MeshAudit Audit(const GlobalRows& rows, int ranks) {
  MeshAudit audit;
  audit.borders.resize(ranks);
  std::map<Face, std::vector<FaceUse>> faces;
  std::set<std::array<Id, 4>> simplices;
  for (const auto& [id, owned] : rows) {
    const auto& cell = owned.row.cell;
    const auto& v = cell.v;
    REQUIRE(Orientation(v[0].p, v[1].p, v[2].p, v[3].p) > 0);
    REQUIRE(owned.row.sensor_present);
    std::array<Id, 4> key{};
    for (unsigned f = 0; f < 4; ++f) {
      key[f] = v[f].id;
      auto& node = audit.nodes[v[f].id];
      const auto bytes = Bytes(v[f], owned.row.sensor[f]);
      if (node.owners.empty()) node.bytes = bytes;
      REQUIRE(node.bytes == bytes);
      node.owners.insert(owned.rank);
      const auto face = FaceNodes(cell, f);
      const bool even = ((face[0].id > face[1].id) + (face[0].id > face[2].id) + (face[1].id > face[2].id)) % 2 == 0;
      const auto binding = owned.row.physical[f];
      faces[Key(face)].push_back({owned.rank, binding, even});
      if (binding.present)
        for (const auto& p : face) audit.nodes[p.id].surface_owners.insert(owned.rank);
    }
    std::sort(key.begin(), key.end());
    CAPTURE(id, key);
    REQUIRE(simplices.insert(key).second);
  }
  for (const auto& [face, uses] : faces) {
    CAPTURE(face);
    const auto& a = uses.front();
    if (uses.size() == 1) {
      REQUIRE(a.binding.present);
      audit.skin.emplace(face, std::make_pair(a.binding.facet, a.even));
      continue;
    }
    REQUIRE(uses.size() == 2);
    const auto& b = uses.back();
    REQUIRE((a.even != b.even && !a.binding.present && !b.binding.present));
    if (a.rank != b.rank) {
      audit.borders[a.rank].insert(face);
      audit.borders[b.rank].insert(face);
    }
  }
  return audit;
}

void CheckBorderFaces(const local::Mesh& mesh, const MeshAudit& audit, int rank) {
  std::set<Face> observed;
  for (const auto& cell : mesh.Cells()) {
    Cell keyed;
    for (unsigned k = 0; k < 4; ++k) keyed.v[k] = mesh.Points()[cell.vertices[k]].node;
    for (unsigned f = 0; f < 4; ++f)
      if (cell.neighbors[f] == local::Border) CHECK(observed.insert(Key(FaceNodes(keyed, f))).second);
  }
  CHECK(observed == audit.borders[rank]);
}

size_t CheckMeeting(local::Mesh& mesh, const MeshAudit& audit, const local::BorderMeeting& meeting, World& world) {
  std::vector<Id> expected;
  for (const auto& [id, node] : audit.nodes)
    if (node.owners.size() > 1 && id % world.size == unsigned(world.rank)) expected.push_back(id);
  CHECK(meeting.rendezvous == expected);
  mesh.MarkBorderSurface(meeting);
  size_t count = 0, remote_only = 0;
  for (const auto& point : mesh.Points()) {
    const auto id = point.node.id;
    const auto& node = audit.nodes.at(id);
    const auto* record = meeting.Find(id);
    const bool border = node.owners.size() > 1;
    CAPTURE(world.rank, id);
    CHECK(point.border == border);
    CHECK(point.surface == !node.surface_owners.empty());
    CHECK(point.Free() == !(border || !node.surface_owners.empty()));
    CHECK((record != nullptr) == border);
    if (record) {
      ++count;
      CHECK(record->lower == *node.owners.begin());
      CHECK(record->upper == *node.owners.rbegin());
      CHECK(record->surface == !node.surface_owners.empty());
    }
    remote_only += !node.surface_owners.empty() && !node.surface_owners.count(world.rank);
  }
  CHECK(meeting.points.size() == count);
  return remote_only;
}

std::set<Id> FreedByLower(const GlobalRows& rows, const MeshAudit& audit) {
  std::set<Id> freed;
  for (const auto& [id, node] : audit.nodes)
    if (node.owners.size() == 2 && node.surface_owners.empty()) freed.insert(id);
  for (const auto& entry : rows) {
    const auto& v = entry.second.row.cell.v;
    int lower = entry.second.rank;
    for (const auto& p : v) lower = std::min(lower, *audit.nodes.at(p.id).owners.begin());
    for (const auto& p : v)
      if (lower < *audit.nodes.at(p.id).owners.begin()) freed.erase(p.id);
  }
  return freed;
}

size_t BothMeetings(const MeshAudit& first, const MeshAudit& second, World& world) {
  size_t count = 0;
  for (const auto& [id, node] : first.nodes) {
    if (node.owners.size() < 2 || id % world.size != unsigned(world.rank)) continue;
    const auto other = second.nodes.find(id);
    count += other != second.nodes.end() && other->second.owners.size() > 1;
  }
  return count;
}

void CheckShift(const GlobalRows& before, const GlobalRows& after, const MeshAudit& audit, local::Direction direction,
                const local::ShiftStats& stats, World& world) {
  REQUIRE(before.size() == after.size());
  size_t sent = 0, received = 0, cells_before = 0, cells_after = 0;
  for (const auto& [id, prior] : before) {
    CAPTURE(id);
    REQUIRE(after.count(id) == 1);
    const auto& current = after.at(id);
    CHECK(Bytes(prior.row) == Bytes(current.row));
    int destination = prior.rank;
    for (const auto& p : prior.row.cell.v) {
      const auto& owners = audit.nodes.at(p.id).owners;
      destination = direction == local::Direction::Lower ? std::min(destination, *owners.begin())
                                                        : std::max(destination, *owners.rbegin());
    }
    CHECK(current.rank == destination);
    cells_before += prior.rank == world.rank;
    cells_after += current.rank == world.rank;
    sent += prior.rank == world.rank && current.rank != world.rank;
    received += prior.rank != world.rank && current.rank == world.rank;
  }
  CHECK(stats.sent == sent);
  CHECK(stats.received == received);
  CHECK(stats.cells_before == cells_before);
  CHECK(stats.cells_after == cells_after);
}

std::set<Edge> CheckLengths(local::Mesh& mesh, const local::IdSequence& ids, const local::PassStats& stats) {
  std::set<Edge> long_edges;
  mesh.MarkWallNear();
  constexpr uint32_t stamp = UINT32_MAX;
  for (const auto& use : mesh.Edges()) {
    const auto edge = use.edge;
    const auto length = mesh.Length(edge);
    if (length > local::LongEdge) {
      Edge key{mesh.Points()[edge[0]].node.id, mesh.Points()[edge[1]].node.id};
      std::sort(key.begin(), key.end());
      long_edges.insert(key);
      if (mesh.ClosedRing(edge, use.cell)) {
        auto trial = mesh;
        auto point_ids = ids;
        local::PassStats probe;
        const auto reason = trial.Split(edge, use.cell, point_ids, stamp, SIZE_MAX, probe);
        CHECK(((reason == local::Refusal::Validity && (stats.refused_valid || stats.limit)) ||
               (reason == local::Refusal::Size && probe.refused_size == 1) ||
               (reason == local::Refusal::Memory && probe.refused_memory == 1) ||
               (reason == local::Refusal::Blocked && probe.blocked == 1)));
      }
    }
    if (length < local::ShortEdge) {
      local::PassStats probe;
      CHECK((mesh.Collapse(edge, stamp, probe, false) != local::Refusal::None || stats.limit));
    }
  }
  return long_edges;
}

double WorstMargin(const local::Mesh& mesh) {
  double worst = std::numeric_limits<double>::infinity();
  for (const auto& cell : mesh.Cells())
    if (cell.live) worst = std::min(worst, mesh.Margin(cell.vertices));
  return worst;
}

local::PassStats AdaptPass(local::Mesh& mesh, Owned& rows, local::IdSequence& points, local::IdSequence& cells) {
  local::PassStats stats;
  mesh.LengthWork(points, SIZE_MAX, stats);
  const auto allowed_long = CheckLengths(mesh, points, stats);
  const auto margin = WorstMargin(mesh);
  mesh.QualityWork(points, SIZE_MAX, stats);
  CHECK(WorstMargin(mesh) >= margin);
  for (const auto& use : mesh.Edges()) {
    if (mesh.Length(use.edge) <= local::LongEdge) continue;
    Edge key{mesh.Points()[use.edge[0]].node.id, mesh.Points()[use.edge[1]].node.id};
    std::sort(key.begin(), key.end());
    CHECK(allowed_long.count(key) == 1);
  }
  CHECK_NOTHROW(mesh.Check());
  mesh.WriteBack(rows, cells);
  return stats;
}

void CheckFrozen(const MeshAudit& before, const MeshAudit& after) {
  CHECK(after.skin == before.skin);
  for (const auto& [id, node] : before.nodes) {
    if (node.owners.size() == 1 && node.surface_owners.empty()) continue;
    CAPTURE(id);
    const auto found = after.nodes.find(id);
    REQUIRE(found != after.nodes.end());
    CHECK(found->second.bytes == node.bytes);
    CHECK(found->second.owners == node.owners);
  }
}

Owned TwoPasses(const Owned& box, World& world) {
  auto rows = Slab(box, world, double(BoxX) / world.size);
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  local::IdSequence point_ids(InterfacePoint, world.rank, world.size);
  local::IdSequence cell_ids(box.rbegin()->first, world.rank, world.size);

  const auto initial_rows = Gather(rows, world);
  const auto initial = Audit(initial_rows, world.size);
  const auto first = local::MeetBorderPoints(world, rows, memory);
  local::PassStats pass_one;
  {
    local::Mesh mesh(rows, true);
    CheckBorderFaces(mesh, initial, world.rank);
    CheckMeeting(mesh, initial, first, world);
    pass_one = AdaptPass(mesh, rows, point_ids, cell_ids);
  }
  const auto before_lower = Gather(rows, world);
  const auto after_one = Audit(before_lower, world.size);
  CheckFrozen(initial, after_one);
  const auto freed = FreedByLower(before_lower, after_one);
  REQUIRE(freed.count(InterfacePoint) == 1);
  const auto lower = local::ShiftBorders(world, rows, first, local::Direction::Lower, memory);
  const auto after_lower = Gather(rows, world);
  const auto second_mesh = Audit(after_lower, world.size);
  CheckShift(before_lower, after_lower, after_one, local::Direction::Lower, lower, world);

  const auto second = local::MeetBorderPoints(world, rows, memory);
  local::PassStats pass_two;
  {
    local::Mesh mesh(rows, true);
    CheckBorderFaces(mesh, second_mesh, world.rank);
    CheckMeeting(mesh, second_mesh, second, world);
    for (const auto id : freed) {
      CHECK(second_mesh.nodes.at(id).owners == std::set<int>{*after_one.nodes.at(id).owners.begin()});
    }
    for (const auto& point : mesh.Points())
      if (freed.count(point.node.id)) CHECK(point.Free());
    pass_two = AdaptPass(mesh, rows, point_ids, cell_ids);
  }
  const auto before_higher = Gather(rows, world);
  const auto after_two = Audit(before_higher, world.size);
  CheckFrozen(second_mesh, after_two);
  const auto higher = local::ShiftBorders(world, rows, second, local::Direction::Higher, memory, &first);
  const auto final_rows = Gather(rows, world);
  const auto final = Audit(final_rows, world.size);
  CheckShift(before_higher, final_rows, after_two, local::Direction::Higher, higher, world);
  CheckBorderFaces(local::Mesh(rows, true), final, world.rank);
  CHECK(higher.frozen_in_both == BothMeetings(initial, second_mesh, world));
  CHECK(final.nodes.count(PassOnePoint) == 0);
  CHECK(final.nodes.count(InterfacePoint) == 0);
  CHECK(final.skin == initial.skin);

  const auto c1 = world.reduce<uint64_t>(pass_one.collapses, CPassiveComm::Op::SUM);
  const auto c2 = world.reduce<uint64_t>(pass_two.collapses, CPassiveComm::Op::SUM);
  const auto sent_lower = world.reduce<uint64_t>(lower.sent, CPassiveComm::Op::SUM);
  const auto sent_higher = world.reduce<uint64_t>(higher.sent, CPassiveComm::Op::SUM);
  const auto frozen = world.reduce<uint64_t>(higher.frozen_in_both, CPassiveComm::Op::SUM);
  CHECK(c1 > 0);
  CHECK(c2 > 0);
  CHECK(sent_lower > 0);
  CHECK(sent_higher > 0);
  if (!world.rank)
    std::cout << "FP1_FIXTURE shifts ranks=" << world.size << " pass1_collapses=" << c1 << " pass2_collapses=" << c2
              << " lower_sent=" << sent_lower << " higher_sent=" << sent_higher << " freed=" << freed.size()
              << " frozen_in_both=" << frozen << " rows=" << final_rows.size() << '\n';
  return rows;
}

std::vector<Facet> Reference(const Owned& rows) {
  std::vector<Facet> facets;
  for (const auto& entry : rows) {
    const auto& row = entry.second;
    for (unsigned f = 0; f < 4; ++f) {
      if (!row.physical[f].present) continue;
      const auto face = FaceNodes(row.cell, f);
      facets.push_back({row.physical[f].facet, BoundaryMarker(face), face});
    }
  }
  return facets;
}
}  // namespace

TEST_CASE("Local tetrahedral border meetings propagate remote physical surface marks", "[.][NativeLocalCore3DShift]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  const auto rows = Slab(Box(), world, .625);
  const auto audit = Audit(Gather(rows, world), world.size);
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  const auto meeting = local::MeetBorderPoints(world, rows, memory);
  local::Mesh mesh(rows, true);
  CheckBorderFaces(mesh, audit, world.rank);
  const auto remote = world.reduce<uint64_t>(CheckMeeting(mesh, audit, meeting, world), CPassiveComm::Op::SUM);
  CHECK(remote == 9);
  if (!world.rank) std::cout << "FP1_FIXTURE remote_surface ranks=" << world.size << " points=" << remote << '\n';
}

TEST_CASE("Local tetrahedral slab passes and shifts keep exact mesh rows and reach the engine",
          "[.][NativeLocalCore3DShift]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  auto box = Box();
  AddShortStar(box, 3, PassOnePoint);
  AddShortStar(box, 4, InterfacePoint);
  const auto rows = TwoPasses(box, world);
  const auto repeat = TwoPasses(box, world);
  CHECK(rows.size() == repeat.size());
  for (const auto& [id, row] : rows) {
    CAPTURE(id);
    CHECK(repeat.count(id) == 1);
    if (repeat.count(id)) CHECK(Bytes(row) == Bytes(repeat.at(id)));
  }
  const PlanarReference reference(Reference(box));
  std::vector<DonorCell> donors;
  for (const auto& entry : rows) donors.push_back({entry.second.cell, entry.second.sensor});
  const auto result = Refine(world, rows, donors, reference, {}, {});
  INFO(result.reason);
  CHECK_FALSE(world.maximum(!result.valid));
  if (!world.rank)
    std::cout << "FP1_FIXTURE refine ranks=" << world.size << " valid=" << result.valid << " rounds=" << result.stats.rounds
              << " accepted=" << result.stats.accepted << '\n';
}

namespace {
/*! QC1 fixture: the box with one strongly stretched sensor point on the plane x = 4 (a rank border at 2 and 4 ranks),
 *  so the cells around it are bad. The same point carries the same sensor in every cell (Audit checks it). */
Owned FocusBox() {
  auto rows = Box();
  const auto stretched = GridPoint(4, 2, 2).id;
  for (auto& entry : rows)
    for (unsigned k = 0; k < 4; ++k)
      if (entry.second.cell.v[k].id == stretched) entry.second.sensor[k] = {400, 0, 0, 1, 0, 1};
  return rows;
}

/*! Expected owner of every cell after one focus shift, computed from the gathered rows (QC1 2.2). With pull_long
 *  (PORT1A) each rank also pulls the border points that end a long edge of one of its cells. */
std::map<Id, int> FocusOwners(const GlobalRows& rows, const MeshAudit& audit, bool pull_long = false) {
  const auto lower = [&](Id id) { return *audit.nodes.at(id).owners.begin(); };
  const auto upper = [&](Id id) { return *audit.nodes.at(id).owners.rbegin(); };
  const auto border = [&](Id id) { return audit.nodes.at(id).owners.size() > 1; };
  // Points that some rank pulls (border points of its bad cells), and the ranks that pull each point.
  std::map<Id, std::set<int>> pulled;
  for (const auto& [id, owned] : rows) {
    if (local::NodalMargin(owned.row) < local::BadMargin)
      for (const auto& node : owned.row.cell.v)
        if (border(node.id)) pulled[node.id].insert(owned.rank);
    if (!pull_long) continue;
    for (unsigned a = 0; a < 4; ++a)
      for (unsigned b = a + 1; b < 4; ++b) {
        if (!(local::NodalEdgeLength(owned.row, a, b) > local::LongEdge)) continue;
        for (const unsigned end : {a, b})
          if (border(owned.row.cell.v[end].id)) pulled[owned.row.cell.v[end].id].insert(owned.rank);
      }
  }
  std::map<Id, int> owners;
  for (const auto& [id, owned] : rows) {
    int destination = owned.rank;
    for (const auto& node : owned.row.cell.v) {
      const auto found = pulled.find(node.id);
      if (found == pulled.end() || !audit.nodes.at(node.id).owners.count(owned.rank)) continue;
      const bool known = found->second.count(owned.rank) || owned.rank == lower(node.id) || owned.rank == upper(node.id);
      if (known) destination = std::min(destination, lower(node.id));
    }
    owners[id] = destination;
  }
  return owners;
}
}  // namespace

TEST_CASE("QC1 focus shifts move the cells around the border points of bad cells to the lower rank",
          "[.][NativeLocalFocusShift]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  auto rows = Slab(FocusBox(), world, double(BoxX) / world.size);
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  uint64_t moved_total = 0;
  for (unsigned round = 0; round < local::FocusShiftRounds; ++round) {
    const auto before = Gather(rows, world);
    const auto audit = Audit(before, world.size);
    const auto expected = FocusOwners(before, audit);
    const auto focus = local::FocusBorders(world, rows, memory);
    const auto after = Gather(rows, world);
    // No cell is lost or duplicated (Gather requires unique ids), each row is unchanged, each owner as expected.
    REQUIRE(after.size() == before.size());
    size_t moved = 0;
    for (const auto& [id, owned] : before) {
      CAPTURE(round, id);
      REQUIRE(after.count(id) == 1);
      CHECK(Bytes(after.at(id).row) == Bytes(owned.row));
      CHECK(after.at(id).rank == expected.at(id));
      moved += after.at(id).rank != owned.rank;
    }
    CHECK(Audit(after, world.size).skin == audit.skin);
    CHECK(world.reduce<uint64_t>(focus.shift.sent, CPassiveComm::Op::SUM) == moved);
    if (round == 0) CHECK(world.reduce<uint64_t>(focus.bad, CPassiveComm::Op::SUM) > 0);
    moved_total += moved;
  }
  CHECK(moved_total > 0);
  if (!world.rank) std::cout << "QC1_FIXTURE focus ranks=" << world.size << " moved=" << moved_total << '\n';
}

TEST_CASE("QC1 a focus exchange refused on one rank fails on every rank and moves no cell",
          "[.][NativeLocalFocusShift]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  auto rows = Slab(FocusBox(), world, double(BoxX) / world.size);
  const auto before = Gather(rows, world);
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  // Only rank 1 refuses, at the focus exchange (after the meeting and the pull marks): the exchange admission is
  // collective, so every rank leaves the same call with an error and no rank reaches the migration.
  const size_t ceiling = world.rank == 1 ? size_t(1) : SIZE_MAX;
  std::string message;
  try {
    local::FocusBorders(world, rows, memory, true, ceiling);
  } catch (const CElectedFailure& failure) {
    message = failure.message;
  }
  CHECK(message.find("focus pull exchange exceeds storage admission") != std::string::npos);
  const auto after = Gather(rows, world);  // the ranks are still in step
  REQUIRE(after.size() == before.size());
  for (const auto& [id, owned] : before) CHECK(after.at(id).rank == owned.rank);
}

namespace {
/*! PORT1A fixture: the box with every sensor scaled by 1.3, so that the body diagonal of each unit cube (metric length
 *  about 1.98) is the only edge above LongEdge (face diagonals about 1.62). Each diagonal has the six cells of its cube
 *  as its ring, so the ring is closed exactly when the whole cube is on one rank. */
Owned LongDiagonalBox() {
  auto rows = Box();
  for (auto& entry : rows)
    for (auto& m : entry.second.sensor) {
      m.xx *= 1.3, m.xy *= 1.3, m.xz *= 1.3;
      m.yy *= 1.3, m.yz *= 1.3, m.zz *= 1.3;
    }
  return rows;
}

using IdEdge = std::array<Id, 2>;

IdEdge Diagonal(int x, int y, int z) { return {GridPoint(x, y, z).id, GridPoint(x + 1, y + 1, z + 1).id}; }

/*! The competing cell: the cube [5,6]x[2,3]x[1,2] cell {(5,2,1), (6,3,2), (6,2,1), (6,3,1)}. Given to rank 0, it
 *  makes the point (5,2,1) a rank-0 border point (lower rank 0) that two ring cells of the cube [4,5]x[1,2]x[1,2] share,
 *  while the other four ring cells meet rank 1 only at the plane x = 4 (lower rank 1 at four ranks). */
Id CompetingCell(const Owned& rows) {
  std::set<Id> wanted{GridPoint(5, 2, 1).id, GridPoint(6, 3, 2).id, GridPoint(6, 2, 1).id, GridPoint(6, 3, 1).id};
  for (const auto& [id, row] : rows) {
    std::set<Id> vertices;
    for (const auto& node : row.cell.v) vertices.insert(node.id);
    if (vertices == wanted) return id;
  }
  FAIL("the competing cell is missing");
  return 0;
}

/*! The slab partition of LongDiagonalBox, with the competing cell on rank 0 when `competing` is set. */
Owned Port1Partition(World& world, bool competing) {
  const auto box = LongDiagonalBox();
  auto rows = Slab(box, world, double(BoxX) / world.size);
  if (!competing) return rows;
  const auto cell = CompetingCell(box);
  rows.erase(cell);
  if (world.rank == 0) rows.emplace(cell, box.at(cell));
  return rows;
}

bool HasEdge(const GlobalRows& rows, IdEdge edge) {
  return std::any_of(rows.begin(), rows.end(), [&](const auto& entry) {
    const auto& v = entry.second.row.cell.v;
    const auto has = [&](Id id) { return std::any_of(v.begin(), v.end(), [id](const Node& p) { return p.id == id; }); };
    return has(edge[0]) && has(edge[1]);
  });
}

/*! The ranks that own the cells holding both ends of `edge` (the ring of the edge). */
std::set<int> RingRanks(const GlobalRows& rows, IdEdge edge) {
  std::set<int> ranks;
  for (const auto& [id, owned] : rows) {
    const auto& v = owned.row.cell.v;
    const auto has = [&](Id point) { return std::any_of(v.begin(), v.end(), [point](const Node& p) { return p.id == point; }); };
    if (has(edge[0]) && has(edge[1])) ranks.insert(owned.rank);
  }
  return ranks;
}

/*! The long body diagonals of the gathered rows (both ends sorted), each with the ranks of its ring. */
std::map<IdEdge, std::set<int>> LongDiagonals(const GlobalRows& rows) {
  std::map<IdEdge, std::set<int>> diagonals;
  for (const auto& [id, owned] : rows)
    for (unsigned a = 0; a < 4; ++a)
      for (unsigned b = a + 1; b < 4; ++b) {
        if (!(local::NodalEdgeLength(owned.row, a, b) > local::LongEdge)) continue;
        IdEdge key{owned.row.cell.v[a].id, owned.row.cell.v[b].id};
        std::sort(key.begin(), key.end());
        diagonals[key].insert(owned.rank);
      }
  return diagonals;
}

/*! One closure-pass split step on each rank: RunPass with patch_only and port1_split only (no quality sweep, no
 *  patch), so the result shows Port1Splits alone. Writes the pass back to the rows. */
local::Port1SplitCounters Port1Pass(Owned& rows, World& world) {
  local::IdSequence point_ids(PointBase + 4096, world.rank, world.size);
  local::IdSequence cell_ids(CellBase + (Id(1) << 40), world.rank, world.size);
  local::Mesh mesh(rows, true);
  local::CoreOptions options;
  options.patch_only = true;
  options.port1_split = true;
  const auto stats = mesh.RunPass(point_ids, SIZE_MAX, true, options);
  mesh.WriteBack(rows, cell_ids);
  return stats.port1;
}

uint64_t Sum(World& world, size_t value) { return world.reduce<uint64_t>(value, CPassiveComm::Op::SUM); }

/*! Checks one Port1Pass: every long diagonal whose ring was on one rank is split, every other stays, the counters
 *  agree, and the result is a conforming mesh with the same skin. Returns the number of diagonals that stayed. */
size_t CheckPort1Pass(const GlobalRows& before, Owned& rows, World& world) {
  const auto audit = Audit(before, world.size);
  const auto diagonals = LongDiagonals(before);
  const auto counters = Port1Pass(rows, world);
  const auto after = Gather(rows, world);
  CHECK(Audit(after, world.size).skin == audit.skin);
  size_t closed = 0, open = 0, holders = 0;
  for (const auto& [edge, ranks] : diagonals) {
    CAPTURE(edge, ranks.size());
    if (ranks.size() == 1) {
      ++closed;
      CHECK_FALSE(HasEdge(after, edge));  // a closed interior ring is split
    } else {
      ++open;
      holders += ranks.size();
      CHECK(HasEdge(after, edge));  // an incomplete ring is never split
    }
  }
  CHECK(Sum(world, counters.split_done) == closed);
  CHECK(Sum(world, counters.split_tried) == closed);
  CHECK(Sum(world, counters.left_border) == holders);  // each rank that holds part of an open ring counts it
  CHECK(Sum(world, counters.left_physical + counters.left_blocked + counters.left_refused) == 0);
  CHECK(Sum(world, counters.spoke + counters.positivity + counters.split_other) == 0);
  CHECK(LongDiagonals(after).size() == open);
  return open;
}
}  // namespace

TEST_CASE("PORT1A focus with pull_long also pulls the ends of long border edges; without it the round is QC1's",
          "[.][NativeLocalPort1Split]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  uint64_t moved_long = 0, marked_long = 0;
  for (const bool pull_long : {false, true}) {
    auto rows = Port1Partition(world, false);
    for (unsigned round = 0; round < local::FocusShiftRounds; ++round) {
      const auto before = Gather(rows, world);
      const auto audit = Audit(before, world.size);
      const auto expected = FocusOwners(before, audit, pull_long);
      // This rank's border points that only its long edges mark (not a border point of one of its bad cells).
      std::set<Id> by_bad, by_long;
      for (const auto& [id, owned] : before) {
        if (owned.rank != world.rank) continue;
        const auto border = [&](Id point) { return audit.nodes.at(point).owners.size() > 1; };
        if (local::NodalMargin(owned.row) < local::BadMargin)
          for (const auto& node : owned.row.cell.v)
            if (border(node.id)) by_bad.insert(node.id);
        for (unsigned a = 0; a < 4; ++a)
          for (unsigned b = a + 1; b < 4; ++b)
            if (local::NodalEdgeLength(owned.row, a, b) > local::LongEdge)
              for (const unsigned end : {a, b})
                if (border(owned.row.cell.v[end].id)) by_long.insert(owned.row.cell.v[end].id);
      }
      size_t only_long = 0;
      for (const auto point : by_long) only_long += !by_bad.count(point);
      const auto focus = local::FocusBorders(world, rows, memory, true, SIZE_MAX, pull_long);
      const auto after = Gather(rows, world);
      // Conservation: no cell is lost or duplicated (Gather requires unique ids), each row is unchanged, and each cell
      // has exactly the one destination of the rule.
      REQUIRE(after.size() == before.size());
      size_t moved = 0;
      for (const auto& [id, owned] : before) {
        CAPTURE(pull_long, round, id);
        REQUIRE(after.count(id) == 1);
        CHECK(Bytes(after.at(id).row) == Bytes(owned.row));
        CHECK(after.at(id).rank == expected.at(id));
        moved += after.at(id).rank != owned.rank;
      }
      CHECK(Audit(after, world.size).skin == audit.skin);
      CHECK(Sum(world, focus.shift.sent) == moved);
      CHECK(focus.long_marked == (pull_long ? only_long : 0));
      if (pull_long) {
        moved_long += moved;
        marked_long += Sum(world, focus.long_marked);
      } else {
        CHECK(moved == 0);  // the scaled box has no bad cell: QC1's round moves nothing
      }
    }
  }
  CHECK(moved_long > 0);
  CHECK(marked_long > 0);
  if (!world.rank)
    std::cout << "PORT1A_FIXTURE focus ranks=" << world.size << " moved=" << moved_long << " long_marked=" << marked_long
              << '\n';
}

TEST_CASE("PORT1A pass-6 splits split closed interior rings and never a ring that stays split over ranks",
          "[.][NativeLocalPort1Split]") {
  World world;
  REQUIRE((world.size == 2 || world.size == 4));
  local::MemoryBudget memory{SIZE_MAX, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
  const auto competing = Diagonal(4, 1, 1);  // the cube [4,5]x[1,2]x[1,2]
  uint64_t splits = 0;
  {
    // 1. Without focus: the competing cell leaves the ring of its own cube split between rank 0 and its slab rank.
    auto rows = Port1Partition(world, true);
    const auto before = Gather(rows, world);
    REQUIRE(RingRanks(before, Diagonal(5, 2, 1)).size() == 2);
    CHECK(CheckPort1Pass(before, rows, world) == 1);
    splits += LongDiagonals(before).size() - 1;
  }
  {
    // 2. One focus round with pull_long, then the splits. At four ranks the marks compete: the two ring cells of the
    //    cube [4,5]x[1,2]x[1,2] that hold (5,2,1) go to rank 0, the four others to rank 1, so the ring stays split
    //    and must not be split. At two ranks every mark has lower rank 0: the ring is gathered and split.
    auto rows = Port1Partition(world, true);
    const auto before = Gather(rows, world);
    const auto expected = FocusOwners(before, Audit(before, world.size), true);
    local::FocusBorders(world, rows, memory, true, SIZE_MAX, true);
    const auto shifted = Gather(rows, world);
    REQUIRE(shifted.size() == before.size());
    for (const auto& [id, owned] : shifted) CHECK(owned.rank == expected.at(id));
    const auto ranks = RingRanks(shifted, competing);
    CAPTURE(ranks.size());
    if (world.size == 4)
      REQUIRE(ranks == std::set<int>{0, 1});
    else
      REQUIRE(ranks == std::set<int>{0});
    CheckPort1Pass(shifted, rows, world);
    const auto after = Gather(rows, world);
    CHECK(HasEdge(after, competing) == (world.size == 4));
  }
  if (!world.rank) std::cout << "PORT1A_FIXTURE splits ranks=" << world.size << " closed_rings=" << splits << '\n';
}
