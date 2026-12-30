/*!
 * \file CNativeLocalCore3DShift.cpp
 * \brief Worker-only rendezvous and deterministic migration of intact tetrahedron rows.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include <cmath>
#include <algorithm>
#include <unistd.h>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include <tuple>

namespace SU2NativeLocal3D {
namespace {
void Elect(const World& world, const CLocalFailure& local) {
  const auto elected = world.elect(local);
  if (elected.any) throw elected;
}

template <class Action>
void LocalStep(const World& world, Action action) {
  CLocalFailure failure;
  try {
    action();
  } catch (const std::exception& e) {
    failure.Set(2, 0, e.what());
  }
  Elect(world, failure);
}

template <class Row>
std::vector<Row> Exchange(World& world, const std::vector<std::vector<Row>>& outgoing, MemoryBudget& budget,
                          size_t baseline, const char* reason) {
  std::vector<Row> result;
  LocalStep(world, [&] {
    bool admitted = false;
    result = world.exchange(outgoing, &admitted, budget.ceiling, baseline);
    budget.maximum_bytes = std::max(budget.maximum_bytes, world.max_exchange_work_bytes);
    if (!admitted) throw std::length_error(reason);
  });
  return result;
}

struct FaceMark {
  std::array<Id, 3> key;
  bool physical;
};

struct Announcement {
  Id id = 0;
  int rank = 0;
  bool surface = false, unresolved = false;

  template <class Stream>
  void Fields(Stream& stream) {
    stream(id, rank, surface, unresolved);
  }
};

using BlockedFaces = std::set<std::array<Id, 3>>;

std::vector<Announcement> LocalBorder(const Owned& owned, int rank, const BlockedFaces* skin) {
  std::vector<FaceMark> faces;
  faces.reserve(4 * owned.size());
  for (const auto& entry : owned) {
    const auto& row = entry.second;
    for (unsigned k = 0; k < 4; ++k) {
      std::array<Id, 3> key{};
      for (unsigned i = 0, j = 0; i < 4; ++i)
        if (i != k) key[j++] = row.cell.v[i].id;
      std::sort(key.begin(), key.end());
      faces.push_back({key, row.physical[k].present});
    }
  }
  std::sort(faces.begin(), faces.end(), [](const auto& a, const auto& b) { return a.key < b.key; });
  std::vector<Id> physical, border;
  for (size_t i = 0; i < faces.size();) {
    size_t last = i + 1;
    while (last < faces.size() && faces[last].key == faces[i].key) ++last;
    const auto& face = faces[i];
    if (last == i + 1) {
      // An exposed face on the protected layer has no exterior MPI neighbour.
      auto& ids = face.physical || (skin && skin->count(face.key)) ? physical : border;
      ids.insert(ids.end(), face.key.begin(), face.key.end());
    } else if (last != i + 2 || face.physical || faces[i + 1].physical) {
      throw std::invalid_argument("Native local border meeting found invalid face incidence.");
    }
    i = last;
  }
  std::sort(physical.begin(), physical.end());
  std::sort(border.begin(), border.end());
  border.erase(std::unique(border.begin(), border.end()), border.end());
  const auto unresolved = UnresolvedSurfacePoints(owned);
  std::vector<Announcement> result;
  result.reserve(border.size());
  for (auto id : border)
    result.push_back({id, rank, std::binary_search(physical.begin(), physical.end(), id),
                      std::binary_search(unresolved.begin(), unresolved.end(), id)});
  return result;
}

void BorderReplies(const std::vector<Announcement>& received, std::vector<std::vector<BorderPoint>>& replies,
                   std::vector<Id>& rendezvous, bool /*report*/) {
  for (size_t i = 0; i < received.size();) {
    const auto id = received[i].id;
    bool surface = received[i].surface;
    bool unresolved = received[i].unresolved;
    size_t last = i + 1;
    while (last < received.size() && received[last].id == id) {
      if (received[last].rank == received[last - 1].rank)
        throw std::invalid_argument("Native local border meeting received a duplicate rank.");
      surface |= received[last].surface;
      unresolved |= received[last++].unresolved;
    }
    if (last == i + 1) throw std::invalid_argument("Native local border point has no partner rank.");
    const BorderPoint value{id, received[i].rank, received[last - 1].rank, surface, unresolved};
    for (size_t j = i; j < last; ++j) replies.at(received[j].rank).push_back(value);
    // Keep the list in both modes because it is part of the admission accounting.
    rendezvous.push_back(id);
    i = last;
  }
}

int Destination(const SU2Native3D::OwnedCell& cell, const BorderMeeting& meeting, Direction direction, int rank) {
  int destination = rank;
  for (const auto& node : cell.cell.v) {
    const auto* border = meeting.Find(node.id);
    if (!border) continue;
    if (direction == Direction::Lower)
      destination = std::min(destination, border->lower);
    else
      destination = std::max(destination, border->upper);
  }
  return destination;
}

size_t CommonPoints(const std::vector<Id>& first, const std::vector<Id>& second) {
  size_t count = 0;
  auto a = first.begin(), b = second.begin();
  while (a != first.end() && b != second.end()) {
    if (*a < *b)
      ++a;
    else if (*b < *a)
      ++b;
    else {
      ++a;
      ++b;
      ++count;
    }
  }
  return count;
}
}  // namespace

size_t MemoryBudget::OwnedBytes(size_t cells) const { return transfer_memory::Mul(cells, owned_row_bytes); }

void MemoryBudget::Require(const World& world, size_t bytes, const char* reason) {
  CLocalFailure failure;
  if (bytes == SIZE_MAX || bytes > ceiling) failure.Set(3, 0, reason);
  Elect(world, failure);
  maximum_bytes = std::max(maximum_bytes, bytes);
}

const BorderPoint* BorderMeeting::Find(Id id) const {
  const auto found =
      std::lower_bound(points.begin(), points.end(), id, [](const auto& point, Id key) { return point.id < key; });
  return found != points.end() && found->id == id ? &*found : nullptr;
}

size_t BorderMeeting::Bytes() const {
  return transfer_memory::Add(transfer_memory::Bytes(points), transfer_memory::Bytes(rendezvous));
}

static BorderMeeting Meet(World& world, const Owned& owned, MemoryBudget& budget, size_t retained, bool report,
                          const BlockedFaces* skin) {
  if (world.size == 1) return {};
  using transfer_memory::Add;
  using transfer_memory::Bytes;
  using transfer_memory::GrowthBound;
  using transfer_memory::Mul;
  const auto baseline = Add(budget.caller_bytes, budget.OwnedBytes(owned.size()), retained);
  const auto local_scratch =
      Mul(owned.size(), 4 * sizeof(FaceMark) + 12 * (7 * sizeof(Id) + sizeof(Announcement)));
  budget.Require(world, Add(baseline, local_scratch), "Native local border incidence exceeds storage admission.");
  std::vector<Announcement> local;
  LocalStep(world, [&] { local = LocalBorder(owned, world.rank, skin); });

  std::vector<Announcement> received;
  {
    budget.Require(world,
                   Add(baseline, Bytes(local), GrowthBound(local.size(), sizeof(Announcement)),
                       Mul(world.size, sizeof(std::vector<Announcement>))),
                   "Native local border requests exceed storage admission.");
    std::vector<std::vector<Announcement>> outgoing;
    LocalStep(world, [&] {
      outgoing.resize(world.size);
      for (const auto& point : local) outgoing[point.id % world.size].push_back(point);
    });
    received = Exchange(world, outgoing, budget, Add(baseline, Bytes(local)),
                        "Native local border request exchange exceeds storage admission.");
  }
  std::sort(received.begin(), received.end(),
            [](const auto& a, const auto& b) { return std::tie(a.id, a.rank) < std::tie(b.id, b.rank); });
  BorderMeeting meeting;
  const auto response_baseline = Add(baseline, Bytes(local), Bytes(received));
  budget.Require(world,
                 Add(response_baseline, GrowthBound(received.size(), sizeof(BorderPoint)),
                     Mul(world.size, sizeof(std::vector<BorderPoint>)), GrowthBound(received.size(), sizeof(Id))),
                 "Native local border replies exceed storage admission.");
  std::vector<std::vector<BorderPoint>> replies;
  LocalStep(world, [&] {
    replies.resize(world.size);
    BorderReplies(received, replies, meeting.rendezvous, report);
  });
  meeting.points = Exchange(world, replies, budget, Add(response_baseline, Bytes(meeting.rendezvous)),
                            "Native local border reply exchange exceeds storage admission.");
  std::sort(meeting.points.begin(), meeting.points.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
  LocalStep(world, [&] {
    if (meeting.points.size() != local.size() || !std::equal(local.begin(), local.end(), meeting.points.begin(),
                                                             [](const auto& a, const auto& b) { return a.id == b.id; }))
      throw std::runtime_error("Native local border meeting lost an announced point.");
  });
  return meeting;
}

void Mesh::MarkBorderSurface(const BorderMeeting& meeting) {
  for (auto& point : points_) {
    if (!point.border) continue;
    const auto* mark = meeting.Find(point.node.id);
    if (!mark) throw std::runtime_error("Native local pass has a border point missing from the meeting.");
    point.surface |= mark->surface;
    point.unresolved |= mark->unresolved;
  }
}

BorderMeeting MeetBorderPoints(World& world, const Owned& owned, MemoryBudget& budget, size_t retained, bool report) {
  return Meet(world, owned, budget, retained, report, nullptr);
}

ShiftStats ShiftBorders(World& world, Owned& owned, const BorderMeeting& meeting, Direction direction,
                        MemoryBudget& budget, const BorderMeeting* previous, bool report) {
  if (world.size == 1) return {};
  using transfer_memory::Add;
  using transfer_memory::Bytes;
  using transfer_memory::GrowthBound;
  using transfer_memory::Mul;
  using Row = SU2Native3D::OwnedCell;
  const auto baseline =
      Add(budget.caller_bytes, budget.OwnedBytes(owned.size()), meeting.Bytes(), previous ? previous->Bytes() : 0);
  budget.Require(world,
                 Add(baseline, GrowthBound(owned.size(), sizeof(Row)), Mul(world.size, sizeof(std::vector<Row>))),
                 "Native local border migration send storage exceeds admission.");
  ShiftStats stats;
  if (report) {
    stats.cells_before = owned.size();
    stats.border_points = meeting.points.size();
    if (previous) stats.frozen_in_both = CommonPoints(previous->rendezvous, meeting.rendezvous);
  }
  std::vector<Row> received;
  {
    std::vector<std::vector<Row>> outgoing;
    LocalStep(world, [&] {
      outgoing.resize(world.size);
      for (const auto& entry : owned) {
        const auto destination = Destination(entry.second, meeting, direction, world.rank);
        outgoing.at(destination).push_back(entry.second);
        if (report && destination != world.rank) ++stats.sent;
      }
    });
    received = Exchange(world, outgoing, budget, baseline, "Native local border migration exceeds storage admission.");
  }
  budget.Require(world, Add(baseline, Bytes(received), budget.OwnedBytes(received.size())),
                 "Native local border migration replacement map exceeds admission.");
  Owned next;
  LocalStep(world, [&] {
    for (auto& row : received) {
      if (report && !owned.count(row.cell.id)) ++stats.received;
      if (!next.emplace(row.cell.id, std::move(row)).second)
        throw std::invalid_argument("Native local border shift received a duplicate cell id.");
    }
  });
  owned.swap(next);
  if (report) stats.cells_after = owned.size();
  return stats;
}

namespace {
[[noreturn]] void FocusAllocationFailure() {
  static const char line[] = "NATIVE3D_LOCAL_FOCUS_ABORT reason=allocation_failure\n";
  const auto written = ::write(2, line, sizeof(line) - 1);
  (void)written;
#ifdef HAVE_MPI
  int initialized = 0;
  MPI_Initialized(&initialized);
  if (initialized) MPI_Abort(MPI_COMM_WORLD, 3);
#endif
  std::abort();
}

void FocusAllocationHandler() { FocusAllocationFailure(); }

/*! A focus round has collectives between its allocations, so a rank-local allocation failure cannot be elected safely:
 *  for the whole round operator new aborts every rank instead (as the patch step does). Ranks are single-threaded. */
class FocusAllocationGuard {
 public:
  FocusAllocationGuard() : previous_(std::set_new_handler(&FocusAllocationHandler)) {}
  ~FocusAllocationGuard() { std::set_new_handler(previous_); }
  FocusAllocationGuard(const FocusAllocationGuard&) = delete;
  FocusAllocationGuard& operator=(const FocusAllocationGuard&) = delete;

 private:
  std::new_handler previous_;
};

/*! PORT1A (PORT1 plan 2.1 step 1): marks each meeting point that ends an edge of this owned row longer than LongEdge
 *  (the core length from the row's two nodal tensors). Returns the number of points that were not marked before. */
size_t MarkLongEdgeEnds(const OwnedCell& row, const BorderMeeting& meeting, std::vector<bool>& pulled) {
  size_t marked = 0;
  for (unsigned a = 0; a < 4; ++a)
    for (unsigned b = a + 1; b < 4; ++b) {
      if (!(NodalEdgeLength(row, a, b) > LongEdge)) continue;
      for (const unsigned end : {a, b}) {
        const auto* point = meeting.Find(row.cell.v[end].id);
        if (!point) continue;
        const size_t index = point - meeting.points.data();
        marked += !pulled[index];
        pulled[index] = true;
      }
    }
  return marked;
}
/*! Mode S BL opt-in: marks each surface meeting point that ends an edge of this owned row shorter than ShortEdge,
 *  so trapped fine surface strips along rank borders move strictly interior and can coarsen in the next pass. */
size_t MarkShortSurfaceEdgeEnds(const OwnedCell& row, const BorderMeeting& meeting, std::vector<bool>& pulled) {
  size_t marked = 0;
  for (unsigned a = 0; a < 4; ++a)
    for (unsigned b = a + 1; b < 4; ++b) {
      if (!(NodalEdgeLength(row, a, b) < ShortEdge)) continue;
      for (const unsigned end : {a, b}) {
        const auto* point = meeting.Find(row.cell.v[end].id);
        if (!point || !point->surface) continue;
        const size_t index = point - meeting.points.data();
        marked += !pulled[index];
        pulled[index] = true;
      }
    }
  return marked;
}
}  // namespace

static FocusStats Focus(World& world, Owned& owned, MemoryBudget& budget, bool report, size_t exchange_ceiling,
                        bool pull_long, bool pull_short_surface, bool pull_all_surface, const BlockedFaces* skin) {
  if (world.size == 1) return {};
  using transfer_memory::Add;
  using transfer_memory::Bytes;
  using transfer_memory::Mul;
  const FocusAllocationGuard guard;
  FocusStats stats;
  BorderMeeting focus;
  {
    const auto meeting = Meet(world, owned, budget, 0, report, skin);
    const auto base = Add(budget.caller_bytes, budget.OwnedBytes(owned.size()), meeting.Bytes());
    const auto points = meeting.points.size();
    // 1. Mark the border points of the bad owned cells (one bit per meeting point), with pull_long also the border
    //    points that end a long edge of an owned cell (PORT1A), then send each marked point to its lower and upper
    //    partner ranks (each point at most once to each of two partners). The marks use the admitted bitmap.
    budget.Require(world,
                   Add(base, Mul(transfer_memory::CeilDiv(points, 64), 8), Mul(world.size, sizeof(size_t)),
                       Mul(2, Mul(points, sizeof(BorderPoint))), Mul(world.size, sizeof(std::vector<BorderPoint>))),
                   "Native local focus pull marks exceed storage admission.");
    std::vector<bool> pulled;
    std::vector<std::vector<BorderPoint>> outgoing;
    LocalStep(world, [&] {
      pulled.assign(points, false);
      for (const auto& entry : owned) {
        if (!(NodalMargin(entry.second) < BadMargin)) continue;
        if (report) ++stats.bad;
        for (const auto& node : entry.second.cell.v)
          if (const auto* point = meeting.Find(node.id)) pulled[point - meeting.points.data()] = true;
      }
      // After the bad-cell marks, so the print-only count holds the points that only a long edge marks.
      if (pull_long)
        for (const auto& entry : owned) {
          const auto marked = MarkLongEdgeEnds(entry.second, meeting, pulled);
          if (report) stats.long_marked += marked;
        }
      if (pull_short_surface)
        for (const auto& entry : owned) MarkShortSurfaceEdgeEnds(entry.second, meeting, pulled);
      // CAD-4E: pull all physical surface border vertices strictly interior so coarse curved CAD faces
      // (whose flow metric is <= 1.8 but chordal Hausdorff error exceeds tol) can be refined in Pass 2.
      if (pull_all_surface) {
        for (const auto& entry : owned) {
          for (unsigned f = 0; f < 4; ++f) {
            if (!entry.second.physical[f].present) continue;
            for (unsigned k = 0; k < 4; ++k) {
              if (k == f) continue;
              if (const auto* point = meeting.Find(entry.second.cell.v[k].id))
                pulled[point - meeting.points.data()] = true;
            }
          }
        }
      }
      std::vector<size_t> sizes(world.size, 0);
      for (size_t k = 0; k < points; ++k) {
        if (!pulled[k]) continue;
        const auto& point = meeting.points[k];
        sizes[point.lower] += point.lower != world.rank;
        sizes[point.upper] += point.upper != world.rank;
      }
      outgoing.resize(world.size);
      for (int r = 0; r < world.size; ++r) outgoing[r].reserve(sizes[r]);
      for (size_t k = 0; k < points; ++k) {
        if (!pulled[k]) continue;
        const auto& point = meeting.points[k];
        if (point.lower != world.rank) outgoing[point.lower].push_back(point);
        if (point.upper != world.rank) outgoing[point.upper].push_back(point);
      }
    });
    // 2. The exchange admits its buckets, packed bytes and received rows itself; the marks are caller storage.
    //    (exchange_ceiling is a test hook: a lower ceiling on one rank refuses the exchange on every rank.)
    MemoryBudget exchange_budget = budget;
    exchange_budget.ceiling = std::min(budget.ceiling, exchange_ceiling);
    const auto received = Exchange(world, outgoing, exchange_budget, Add(base, Bytes(pulled)),
                                   "Native local focus pull exchange exceeds storage admission.");
    budget.maximum_bytes = std::max(budget.maximum_bytes, exchange_budget.maximum_bytes);
    std::vector<std::vector<BorderPoint>>().swap(outgoing);
    // 3. Mark the received points, then copy the marked points into the restricted meeting (the meeting's id order).
    budget.Require(world, Add(base, Bytes(pulled), Bytes(received), Mul(points, sizeof(BorderPoint))),
                   "Native local focus meeting exceeds storage admission.");
    LocalStep(world, [&] {
      for (const auto& point : received)
        if (const auto* found = meeting.Find(point.id)) pulled[found - meeting.points.data()] = true;
      size_t count = 0;
      for (size_t k = 0; k < points; ++k) count += pulled[k];
      focus.points.reserve(count);
      for (size_t k = 0; k < points; ++k)
        if (pulled[k]) focus.points.push_back(meeting.points[k]);
    });
  }  // The full meeting, the marks and the received rows are released before the migration.
  if (report) stats.pull = focus.points.size();
  // 4. A Lower shift on the restricted meeting (no rendezvous is needed): each owned cell goes to exactly one rank.
  stats.shift = ShiftBorders(world, owned, focus, Direction::Lower, budget, nullptr, report);
  return stats;
}

FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report, size_t exchange_ceiling,
                        bool pull_long, bool pull_short_surface, bool pull_all_surface) {
  return Focus(world, owned, budget, report, exchange_ceiling, pull_long, pull_short_surface, pull_all_surface, nullptr);
}

#include "CNativeLocalCore3DCADShift.inc"
}  // namespace SU2NativeLocal3D

#include "CNativeLocalBLCavity.inc"
