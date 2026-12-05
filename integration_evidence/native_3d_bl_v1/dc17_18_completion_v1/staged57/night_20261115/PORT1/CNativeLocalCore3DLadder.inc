/*!
 * \file CNativeLocalCore3DLadder.inc
 * \brief PORT1 Part B (SCRATCH PROTOTYPE, design N/PORT1/PORT1_PLAN.md rev 13, sections 2.2 to 2.6): the engine's
 *        quality repair ladder, run rank-locally inside the closure-pass patch step after the QC1 seed loop, on the
 *        same PatchRepair instance (its contact index, allocation guard and transaction pipeline).
 *
 *        Each bad cell (positive hinge debt under the core measure) gives 14 features (4 vertices, 6 edges, 4 faces).
 *        A feature is a queue entry; its rungs are tried in the engine order (3 moves, 1 optimizer, 16 topology apexes,
 *        then a fine optimizer for stuck cells). Every rung is one private proposal through Copy, Relabel, Interface,
 *        staging, Screen and the geometry part of Trial, then the ladder decision (debt sum falls, no more bad cells,
 *        no more changed-edge size excess). No collective call; no clock in a decision.
 *        Included by CNativeLocalCore3DPatch.cpp inside namespace SU2NativeLocal3D.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

// ---- Rungs, keys and queue entries (2.2.2, 2.4) ---------------------------------------------------------------------

namespace {
// Rung bits: 0-2 move (steps 1, 1/2, 1/4), 3 optimizer, 4-19 topology apex k = 0..15, 20 fine optimizer.
constexpr unsigned LadderMoveRungs = 3, LadderOptimizerRung = 3, LadderTopologyFirst = 4, LadderTopologyRungs = 16;
constexpr unsigned LadderFineRung = 20;
constexpr uint32_t LadderOrdinaryMask = (uint32_t(1) << LadderFineRung) - 1;
constexpr uint32_t LadderPrunedMask = (uint32_t(1) << LadderTopologyFirst) - 1;  // moves and optimizer only
constexpr uint32_t LadderFineBit = uint32_t(1) << LadderFineRung;
constexpr long double LadderMoveSteps[] = {1.0L, 0.5L, 0.25L};
constexpr double LadderDebtStep = 1e-6;  // 2.3 step 3: relative debt decrease of an accepted ladder commit

// The refusal classes of the print-only row (2.6), plus `proposal` (operator or export refusals before staging).
enum class LadderReason : unsigned { Geometry, Shape, Count, Size, Measure, Capacity, Screen, Proposal };
constexpr unsigned Reason(LadderReason reason) { return static_cast<unsigned>(reason); }

/*! A repair feature: kind 1 vertex, 2 edge, 3 face, with its sorted global point ids (unused trailing ids are 0). */
struct LadderKey {
  uint8_t kind = 0;
  std::array<Id, 3> ids{};
  bool operator<(const LadderKey& other) const { return std::tie(kind, ids) < std::tie(other.kind, other.ids); }
  bool operator==(const LadderKey& other) const { return kind == other.kind && ids == other.ids; }
};

/*! A feature with the point slots of its ids (same order). */
struct LadderFeature {
  LadderKey key;
  std::array<Slot, 3> slots{NoSlot, NoSlot, NoSlot};
  bool operator<(const LadderFeature& other) const { return key < other.key; }
  bool operator==(const LadderFeature& other) const { return key == other.key; }
};

/*! One queue entry (2.4). No star list is stored; the star is scanned from the live mesh when it is needed. */
struct LadderEntry {
  enum class State : uint8_t { Open, Blocked, StarCapacity };
  std::array<Slot, 3> slots{NoSlot, NoSlot, NoSlot};
  uint64_t epoch = 0, fine_epoch = 0, seen = 0, capacity_since = 0;
  double demand = 0;
  State state = State::Open;
  uint32_t todo = 0;      // rungs still to run in this epoch (bit per rung)
  uint32_t deferred = 0;  // rungs refused once for capacity, waiting for a release (step 3)
  uint32_t retried = 0;   // rungs that have had their one capacity retry
  bool capacity_retried = false, fine_released = false;
};

/*! The measured debt, bad count and edge lengths of one cell set (2.3 step 2). */
struct LadderMeasure {
  long double debt = 0;
  size_t bad = 0;
  std::map<std::array<Id, 2>, double> edges;
  bool finite = true;
};
}  // namespace

size_t LadderFixedBytes() {
  // 2.5: the reserved queue, one star scan, one key list and one measurement set (cells and their unique edges).
  constexpr size_t key_bytes = sizeof(LadderFeature);
  constexpr size_t cells = PatchMaximumCells + LadderStarCells;
  const auto queue = Mul(LadderQueueCapacity, LadderEntryBytes);
  const auto star = Mul(LadderStarCells, sizeof(Slot));
  const auto keys = Mul(Mul(14, cells), key_bytes);
  const auto measure = Mul(Mul(6, cells), Add(sizeof(std::array<Id, 2>), sizeof(double), 4 * sizeof(void*)));
  return Checked(Add(queue, star, keys, measure));
}

// ---- The ladder run ---------------------------------------------------------------------------------------------------

/*! One ladder of one closure pass on one rank. A nested class of PatchRepair, so it uses the patch step's pipeline. */
class PatchRepair::LadderRun {
 public:
  explicit LadderRun(PatchRepair& patch)
      : repair_(patch), mesh_(patch.mesh_), report_(patch.report_), row_(patch.stats_.port1),
        prune_(patch.mesh_.options_.port1_prune) {}

  void Run();

 private:
  enum class Scan { Fits, Oversize, Gone };
  enum class Outcome { NotRun, Refused, Capacity, Committed };
  struct Result {
    Outcome outcome = Outcome::NotRun;
    std::vector<Slot> retired, fresh;  // the commit's old slots and new slots
    std::vector<LadderFeature> retired_keys;  // collected before the commit recycles the old slots
  };

  // Features and stars.
  LadderFeature Feature(uint8_t kind, std::initializer_list<Slot> points) const;
  void AppendFeatures(Slot cell, std::vector<LadderFeature>& out) const;
  Scan StarOf(const LadderFeature& feature, std::vector<Slot>& star) const;
  long double CellDebt(Slot cell) const;
  bool TouchesBorder(const std::vector<Slot>& star) const;
  bool HasPhysicalFace(const std::vector<Slot>& star) const;
  std::vector<Id> StarNodes(const std::vector<Slot>& star) const;
  bool Interior(Slot point) const { return !mesh_.points_[point].surface && !mesh_.points_[point].border; }
  bool SurfaceMovable(Slot point) const;
  bool Stale(const LadderEntry& entry, const std::vector<Slot>& star) const;

  // Queue bookkeeping (2.4).
  void Seed();
  void Reseed(const LadderFeature& feature, bool allow_capacity);
  void Reset(LadderEntry& entry, const LadderFeature& feature, double demand) const;
  void AfterCommit(const Result& result);
  void Release();
  LadderEntry* Best(LadderFeature& feature);
  std::vector<LadderFeature> DrainSweep();

  // Rungs.
  Result RunEntry(const LadderFeature& feature, LadderEntry& entry);
  Result RunFine(const LadderFeature& feature);
  Result TryRung(const LadderFeature& feature, unsigned rung, const std::vector<Slot>& star);
  Result Candidate(unsigned kind_column, const std::vector<Slot>& star,
                 const std::function<PatchRefusal(PatchRepair::Attempt&)>& propose, bool optimizer_rows);
  bool CapReached();

  PatchRepair& repair_;
  Mesh& mesh_;
  bool report_;
  Port1Counters& row_;
  bool prune_;
  std::map<LadderKey, LadderEntry> entries_;
  std::vector<uint64_t> gen_;  // per cell slot: the ladder commit that last retired or created it
  uint64_t g_ = 1;             // ladder commit counter (2.4)
  size_t candidates_ = 0;      // every candidate that reached Copy; the cap reads this, not the row
  bool stop_ = false;
};

// ---- Features and stars -------------------------------------------------------------------------------------------

LadderFeature PatchRepair::LadderRun::Feature(uint8_t kind, std::initializer_list<Slot> points) const {
  // The key holds the global ids in ascending order, and the slots follow the same order.
  std::vector<std::pair<Id, Slot>> rows;
  for (auto slot : points) rows.emplace_back(mesh_.points_[slot].node.id, slot);
  std::sort(rows.begin(), rows.end());
  LadderFeature feature;
  feature.key.kind = kind;
  for (size_t k = 0; k < rows.size(); ++k) {
    feature.key.ids[k] = rows[k].first;
    feature.slots[k] = rows[k].second;
  }
  return feature;
}

void PatchRepair::LadderRun::AppendFeatures(Slot cell, std::vector<LadderFeature>& out) const {
  // The engine's RepairKeys order: 4 vertices, 6 edges, 4 faces (the face opposite each vertex).
  const auto v = mesh_.cells_[cell].vertices;
  for (unsigned i = 0; i < 4; ++i) out.push_back(Feature(1, {v[i]}));
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = i + 1; j < 4; ++j) out.push_back(Feature(2, {v[i], v[j]}));
  for (unsigned k = 0; k < 4; ++k) out.push_back(Feature(3, {v[(k + 1) % 4], v[(k + 2) % 4], v[(k + 3) % 4]}));
}

PatchRepair::LadderRun::Scan PatchRepair::LadderRun::StarOf(const LadderFeature& feature,
                                                             std::vector<Slot>& star) const {
  // The star of a feature: every live cell that contains all its points. It lies in the vertex star of its first
  // point; the walk stops at MaximumDirectoryScan cells, and a star above LadderStarCells is reported as oversized.
  star.clear();
  const unsigned count = feature.key.kind;
  for (unsigned k = 0; k < count; ++k) {
    const auto slot = feature.slots[k];
    if (slot == NoSlot || slot >= mesh_.points_.size()) return Scan::Gone;
    const auto& point = mesh_.points_[slot];
    if (point.removed || point.node.id != feature.key.ids[k]) return Scan::Gone;
  }
  const auto first = feature.slots[0];
  const auto start = mesh_.points_[first].incident;
  if (start == NoSlot) return Scan::Gone;
  std::vector<Slot> walk{start};
  for (size_t i = 0; i < walk.size(); ++i) {
    if (walk.size() > SU2Native3D::MaximumDirectoryScan) return Scan::Oversize;
    const auto& cell = mesh_.cells_[walk[i]];
    bool all = true;
    for (unsigned k = 1; k < count; ++k)
      all = all && std::find(cell.vertices.begin(), cell.vertices.end(), feature.slots[k]) != cell.vertices.end();
    if (all) star.push_back(walk[i]);
    for (unsigned k = 0; k < 4; ++k) {
      const auto n = cell.neighbors[k];
      if (cell.vertices[k] == first || n < 0) continue;
      if (!Contains(walk, static_cast<Slot>(n))) walk.push_back(static_cast<Slot>(n));
    }
  }
  if (star.empty()) return Scan::Gone;
  std::sort(star.begin(), star.end());
  return star.size() > LadderStarCells ? Scan::Oversize : Scan::Fits;
}

long double PatchRepair::LadderRun::CellDebt(Slot cell) const {
  // The core measure (mean nodal tensor); an unrepresentable shape counts as infinite debt.
  try {
    const auto shape = mesh_.Shape(mesh_.cells_[cell].vertices);
    return SU2Native3D::NormalizedShapeHingeDebt(shape.mean_ratio, shape.minimum_scaled_jacobian);
  } catch (const std::runtime_error&) {
    return INFINITY;
  }
}

bool PatchRepair::LadderRun::TouchesBorder(const std::vector<Slot>& star) const {
  for (auto cell : star)
    for (auto p : mesh_.cells_[cell].vertices)
      if (mesh_.points_[p].border) return true;
  return false;
}

bool PatchRepair::LadderRun::HasPhysicalFace(const std::vector<Slot>& star) const {
  for (auto cell : star)
    for (auto n : mesh_.cells_[cell].neighbors)
      if (n == Physical) return true;
  return false;
}

std::vector<Id> PatchRepair::LadderRun::StarNodes(const std::vector<Slot>& star) const {
  std::vector<Id> nodes;
  for (auto cell : star)
    for (auto p : mesh_.cells_[cell].vertices) nodes.push_back(mesh_.points_[p].node.id);
  std::sort(nodes.begin(), nodes.end());
  nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());
  return nodes;
}

bool PatchRepair::LadderRun::SurfaceMovable(Slot slot) const {
  // The MoveRung predicate (QC1 2.5): surface, not border, not unresolved, on a sheet, not a frozen seam point.
  const auto& point = mesh_.points_[slot];
  const Id id = point.node.id;
  return point.surface && !point.border && !point.unresolved && repair_.geometry_.Dimension(id) == 2 &&
         !repair_.geometry_.FrozenSeamPoint(id);
}

bool PatchRepair::LadderRun::Stale(const LadderEntry& entry, const std::vector<Slot>& star) const {
  for (auto cell : star)
    if (cell < gen_.size() && gen_[cell] > entry.seen) return true;
  return false;
}

// ---- Queue bookkeeping ----------------------------------------------------------------------------------------------

void PatchRepair::LadderRun::Reset(LadderEntry& entry, const LadderFeature& feature, double demand) const {
  // A new or reseeded entry: every rung runs again, and older retries are cancelled.
  entry.slots = feature.slots;
  entry.epoch = g_;
  entry.seen = g_;
  entry.demand = demand;
  entry.state = LadderEntry::State::Open;
  entry.todo = prune_ ? LadderPrunedMask : LadderOrdinaryMask;
  entry.deferred = entry.retried = 0;
  entry.capacity_retried = entry.fine_released = false;
}

void PatchRepair::LadderRun::Reseed(const LadderFeature& feature, bool allow_capacity) {
  // Step 2 of 2.4: the 64-cell star scan first, then the bad users and the demand from the current mesh.
  auto found = entries_.find(feature.key);
  const bool existing = found != entries_.end();
  std::vector<Slot> star;
  const auto scan = StarOf(feature, star);
  if (scan == Scan::Gone) {
    if (existing) entries_.erase(found);
    return;
  }
  if (scan == Scan::Oversize) {
    if (!existing) {
      if (report_) ++row_.oversize;
    } else if (allow_capacity) {
      found->second.state = LadderEntry::State::StarCapacity;
      found->second.todo = 0;
      found->second.capacity_since = g_;
      found->second.capacity_retried = false;
    } else {
      found->second.state = LadderEntry::State::Blocked;
      found->second.todo = 0;
    }
    return;
  }
  if (TouchesBorder(star)) {  // a rank-border point in the star: engine work
    if (existing) entries_.erase(found);
    if (report_) ++row_.ineligible;
    return;
  }
  long double demand = 0;
  for (auto cell : star) {
    const auto debt = CellDebt(cell);
    if (debt > 0) demand += debt;
  }
  if (!(demand > 0)) {
    if (existing) entries_.erase(found);
    return;
  }
  if (!existing) {
    if (entries_.size() >= LadderQueueCapacity) {  // queue full: dropped, left to the engine
      if (report_) ++row_.dropped_full;
      return;
    }
    found = entries_.emplace(feature.key, LadderEntry{}).first;
  }
  Reset(found->second, feature, double(demand));
}

void PatchRepair::LadderRun::Seed() {
  // The seeds: every live cell with positive hinge debt; cells below BadMargin with zero debt stay with the engine.
  std::vector<LadderFeature> features;
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live) continue;
    if (CellDebt(cell) > 0) {
      if (report_) ++row_.seeds;
      AppendFeatures(cell, features);
    } else if (report_ && mesh_.Margin(mesh_.cells_[cell].vertices) < BadMargin) {
      ++row_.zero_debt;
    }
  }
  std::sort(features.begin(), features.end());
  features.erase(std::unique(features.begin(), features.end()), features.end());
  for (const auto& feature : features) Reseed(feature, true);
}

void PatchRepair::LadderRun::AfterCommit(const Result& result) {
  // The ladder generation advances; the commit's old and new slots carry it (2.4 "Ladder generation").
  ++g_;
  if (gen_.size() < mesh_.cells_.size()) gen_.resize(mesh_.cells_.size(), 0);
  for (auto slot : result.retired) gen_[slot] = g_;
  for (auto slot : result.fresh) gen_[slot] = g_;
  // Step 1: the feature keys of the retired and the fresh cells, sorted and unique.
  auto keys = result.retired_keys;
  for (auto slot : result.fresh) AppendFeatures(slot, keys);
  std::sort(keys.begin(), keys.end());
  keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
  // Step 2: reseed each key from the current mesh.
  for (const auto& feature : keys) Reseed(feature, true);
  // Step 3: release the waiting retries.
  Release();
}

void PatchRepair::LadderRun::Release() {
  // Step 3 of 2.4, in key order over all entries.
  std::vector<LadderKey> rescan;
  for (auto& [key, entry] : entries_) {
    const uint32_t released = entry.deferred & ~entry.retried;
    if (released) {
      entry.retried |= released;
      entry.deferred &= ~released;
      entry.todo |= released & LadderOrdinaryMask;
      entry.fine_released = entry.fine_released || (released & LadderFineBit);
      if (entry.state == LadderEntry::State::Blocked) entry.state = LadderEntry::State::Open;
    }
    if (entry.state == LadderEntry::State::StarCapacity && !entry.capacity_retried && g_ > entry.capacity_since)
      rescan.push_back(key);
  }
  // A star-capacity entry gets one new star scan: open again when its star fits, else blocked.
  for (const auto& key : rescan) {
    auto& entry = entries_.at(key);
    entry.capacity_retried = true;
    LadderFeature feature{key, entry.slots};
    Reseed(feature, false);
  }
}

LadderEntry* PatchRepair::LadderRun::Best(LadderFeature& feature) {
  // Queue order: oldest epoch, then highest demand, then the key (the map order). Runnable: open with a rung left.
  LadderEntry* best = nullptr;
  for (auto& [key, entry] : entries_) {
    if (entry.state != LadderEntry::State::Open || !(entry.todo & LadderOrdinaryMask)) continue;
    if (best && std::tie(best->epoch, entry.demand) <= std::tie(entry.epoch, best->demand)) continue;
    best = &entry;
    feature = {key, entry.slots};
  }
  return best;
}

std::vector<LadderFeature> PatchRepair::LadderRun::DrainSweep() {
  // No runnable ordinary work is left, so every bad cell is stuck. Collect ALL interior vertex features of bad cells
  // that have an admitted entry and may take a fine candidate, before any of them runs (RequestFineMoves).
  std::vector<LadderFeature> fine;
  if (prune_) return fine;
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live || !(CellDebt(cell) > 0)) continue;
    for (auto p : mesh_.cells_[cell].vertices) {
      if (!Interior(p)) continue;
      const auto feature = Feature(1, {p});
      const auto found = entries_.find(feature.key);
      if (found == entries_.end() || found->second.state == LadderEntry::State::StarCapacity) continue;
      const auto& entry = found->second;
      if (entry.deferred & LadderFineBit) continue;  // waiting for its release
      if (entry.fine_released || entry.fine_epoch < entry.epoch) fine.push_back(feature);
    }
  }
  std::sort(fine.begin(), fine.end());
  fine.erase(std::unique(fine.begin(), fine.end()), fine.end());
  return fine;
}

bool PatchRepair::LadderRun::CapReached() {
  if (candidates_ < LadderCandidatesPerPass) return false;
  stop_ = true;
  if (report_) row_.cap_hit = true;
  return true;
}

// ---- The main loop --------------------------------------------------------------------------------------------------

void PatchRepair::LadderRun::Run() {
  const double start = report_ ? SU2_MPI::Wtime() : 0;
  if (report_) row_.ladder = true;
  gen_.assign(mesh_.cells_.size(), 0);
  Seed();
  std::vector<LadderFeature> fine;
  size_t next_fine = 0;
  while (!stop_) {
    LadderFeature feature;
    Result result;
    if (auto* entry = Best(feature)) {
      result = RunEntry(feature, *entry);
    } else {
      // Ordinary work drained: the fine candidates of one sweep, then a new sweep; the ladder ends when it is empty.
      if (next_fine == fine.size()) {
        fine = DrainSweep();
        next_fine = 0;
        if (fine.empty()) break;
      }
      result = RunFine(fine[next_fine++]);
      if (result.outcome == Outcome::Committed) {
        fine.clear();  // the ordinary queue runs again; the next drain sweeps again
        next_fine = 0;
      }
    }
    if (result.outcome == Outcome::Committed) AfterCommit(result);
  }
  if (report_) {
    row_.entries = entries_.size();
    for (const auto& [key, entry] : entries_) row_.deferred_dropped += __builtin_popcount(entry.deferred);
    row_.seconds += SU2_MPI::Wtime() - start;
  }
}

PatchRepair::LadderRun::Result PatchRepair::LadderRun::RunEntry(const LadderFeature& feature, LadderEntry& entry) {
  Result result;
  std::vector<Slot> star;
  if (StarOf(feature, star) != Scan::Fits || Stale(entry, star)) {
    // Defensive: a star that changed since the entry was seeded is seeded again from the current mesh.
    Reseed(feature, true);
    return result;
  }
  // One feature = all its eligible rungs in order; a refused rung moves to the next one.
  while (entry.todo & LadderOrdinaryMask) {
    const unsigned rung = __builtin_ctz(entry.todo & LadderOrdinaryMask);
    const uint32_t bit = uint32_t(1) << rung;
    entry.todo &= ~bit;
    if (CapReached()) return result;
    result = TryRung(feature, rung, star);
    if (result.outcome == Outcome::Committed) return result;  // the entry is reseeded by AfterCommit
    if (result.outcome == Outcome::Capacity && !(entry.retried & bit)) entry.deferred |= bit;
  }
  entry.state = LadderEntry::State::Blocked;
  return result;
}

PatchRepair::LadderRun::Result PatchRepair::LadderRun::RunFine(const LadderFeature& feature) {
  // One fine candidate per support (fine_epoch < epoch), or one released capacity retry in the same epoch.
  Result result;
  const auto found = entries_.find(feature.key);
  if (found == entries_.end()) return result;
  auto& entry = found->second;
  if (entry.fine_released) {
    entry.fine_released = false;
  } else if (entry.fine_epoch < entry.epoch) {
    entry.fine_epoch = entry.epoch;
  } else {
    return result;
  }
  std::vector<Slot> star;
  if (StarOf(feature, star) != Scan::Fits || !Interior(feature.slots[0]) || CapReached()) return result;
  result = TryRung(feature, LadderFineRung, star);
  if (result.outcome == Outcome::Capacity && !(entry.retried & LadderFineBit)) entry.deferred |= LadderFineBit;
  return result;
}

// ---- Rungs (2.2.2) ------------------------------------------------------------------------------------------------

PatchRepair::LadderRun::Result PatchRepair::LadderRun::TryRung(const LadderFeature& feature, unsigned rung,
                                                               const std::vector<Slot>& star) {
  const bool vertex = feature.key.kind == 1;
  const Slot v = feature.slots[0];
  const Id vid = feature.key.ids[0];
  if (rung < LadderMoveRungs) {
    if (!vertex) return {};
    const long double step = LadderMoveSteps[rung];
    if (Interior(v))
      return Candidate(0, star, [&](PatchRepair::Attempt& p) { return repair_.ProposeInteriorMove(p, vid, step); },
                     false);
    if (!SurfaceMovable(v)) return {};
    return Candidate(0, star, [&](PatchRepair::Attempt& p) { return repair_.ProposeMove(p, vid, step); }, false);
  }
  if (rung == LadderOptimizerRung)
    return Candidate(1, star,
                   [&](PatchRepair::Attempt& p) { return repair_.Optimize(p, LadderOptimizerWork, false); }, true);
  if (rung == LadderFineRung) {
    if (!vertex || !Interior(v)) return {};
    return Candidate(3, star,
                   [&](PatchRepair::Attempt& p) { return repair_.Optimize(p, LadderOptimizerWork, true); }, true);
  }
  // Topology: apex = k-th star node in id order.
  const unsigned k = rung - LadderTopologyFirst;
  if (k >= LadderTopologyRungs) return {};
  const auto nodes = StarNodes(star);
  if (k >= nodes.size()) return {};
  const Id apex = nodes[k];
  if (vertex) {
    // Interior vertex only: collapse it onto the apex (the engine skips the apex equal to the vertex).
    if (!Interior(v) || apex == vid) return {};
    return Candidate(2, star,
                   [&](PatchRepair::Attempt& p) { return repair_.ProposeCollapse(p, vid, apex); }, false);
  }
  // Edge and face features: a cone reconnect from the apex, only when the star has no physical face.
  if (HasPhysicalFace(star)) return {};
  return Candidate(2, star, [&](PatchRepair::Attempt& p) { return repair_.ProposeReconnect(p, apex); }, false);
}

PatchRepair::LadderRun::Result PatchRepair::LadderRun::Candidate(
    unsigned kind_column, const std::vector<Slot>& star,
    const std::function<PatchRefusal(PatchRepair::Attempt&)>& propose, bool optimizer_rows) {
  // One candidate: the patch pipeline on the feature star, with the ladder decision and the commit bookkeeping.
  Result result;
  ++candidates_;
  if (report_) ++row_.cand[kind_column];
  PatchRepair::Attempt patch;
  patch.ladder = true;
  patch.region = star;
  const auto collect = [&] {
    // The retired keys are collected before the commit recycles the old slots (2.4).
    result.retired = patch.region;
    for (auto cell : patch.region) AppendFeatures(cell, result.retired_keys);
  };
  unsigned stage = 0;
  const auto refusal = repair_.LadderAttempt(patch, propose, optimizer_rows, collect, result.fresh, stage);
  if (refusal == PatchRefusal::None) {
    if (report_) ++row_.acc[kind_column];
    result.outcome = Outcome::Committed;
    return result;
  }
  // Classify the refusal for the row; a cell-cap refusal in Screen is a capacity refusal (one retry, 2.4).
  auto reason = LadderReason::Proposal;
  if (stage == 1) reason = refusal == PatchRefusal::Memory ? LadderReason::Capacity : LadderReason::Screen;
  if (stage == 2) reason = static_cast<LadderReason>(patch.ladder_reason);
  if (report_) ++row_.ref[Reason(reason)];
  result.outcome = reason == LadderReason::Capacity ? Outcome::Capacity : Outcome::Refused;
  result.retired.clear();
  result.retired_keys.clear();
  return result;
}

void PatchRepair::Ladder() { LadderRun(*this).Run(); }

// ---- The ladder pipeline and its proposals --------------------------------------------------------------------------

PatchRefusal PatchRepair::LadderAttempt(Attempt& patch, const std::function<PatchRefusal(Attempt&)>& propose,
                                        bool optimizer_rows, const std::function<void()>& before_install,
                                        std::vector<Slot>& fresh_slots, unsigned& stage) {
  // As Repair / RepairRung: optimizer rungs are staged from the optimizer rows, direct rungs from the proposal.
  // stage: 0 before staging, 1 in Screen, 2 in the geometry trial and the ladder decision.
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  auto refusal = Copy(patch);
  if (refusal == PatchRefusal::None) refusal = propose(patch);
  if (refusal == PatchRefusal::None) refusal = Relabel(patch);
  if (refusal == PatchRefusal::None) refusal = Interface(patch);
  if (refusal == PatchRefusal::None) {
    stage = 1;
    transaction.OpenPoints();
    if (optimizer_rows)
      StageCells(patch, transaction);
    else
      StageSurfaceCells(patch, transaction);
    refusal = Screen(patch);
  }
  if (refusal == PatchRefusal::None) {
    stage = 2;
    patch.ladder_reason = Reason(LadderReason::Geometry);
    refusal = Trial(patch, transaction);
  }
  if (refusal == PatchRefusal::None) {
    before_install();
    fresh_slots = Install(patch, transaction);
  }
  transaction.Undo();  // a refused rung leaves the mesh and the geometry as they were; a no-op after Install
  return refusal;
}

PatchRefusal PatchRepair::ProposeInteriorMove(Attempt& patch, Id vertex, long double step) {
  // The engine's interior move: toward the centroid of all other star nodes. The moved vertex takes a temporary id
  // (Relabel gives it a real id and samples its tensor on the patch donors); the skin is unchanged.
  std::map<Id, Point> nodes;
  for (const auto& cell : patch.input.cells)
    for (const auto& node : cell.v) nodes.emplace(node.id, node.p);
  if (!nodes.count(vertex) || nodes.size() < 2) return PatchRefusal::NoChange;
  long double x = 0, y = 0, z = 0;
  for (const auto& [id, q] : nodes) {
    if (id == vertex) continue;
    x += q.x, y += q.y, z += q.z;
  }
  const long double count = nodes.size() - 1;
  const auto p = nodes.at(vertex);
  const Node moved{PatchTemporaryIds, {double(p.x + step * (x / count - p.x)), double(p.y + step * (y / count - p.y)),
                                       double(p.z + step * (z / count - p.z))}};
  auto& proposal = patch.proposal;
  Id next_cell = patch.region.size();
  for (auto cell : patch.input.cells) {
    cell.id = next_cell++;
    for (auto& node : cell.v)
      if (node.id == vertex) node = moved;
    proposal.cells.push_back(cell);
  }
  proposal.surface = patch.input.surface;
  proposal.parameters = patch.input.parameters;
  proposal.coverage = patch.input.coverage;
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  return FinishProposal(patch, *context);
}

PatchRefusal PatchRepair::ProposeCollapse(Attempt& patch, Id vertex, Id apex) {
  // Topology rung of an interior vertex: CollapseVertex onto the apex (the shared operator, ContractionAllowed).
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  SU2Native3D::Patch fresh;
  std::string reason;
  bool ok = false;
  if (!CandidateCall([&] {
        ok = SU2Native3D::CollapseVertex(patch.input, vertex, apex, patch.region.size(), *context, fresh, reason);
      }))
    return PatchRefusal::SubError;
  CheckReservation(*context);
  if (!ok) return PatchRefusal::Prepare;
  patch.proposal = std::move(fresh);
  return FinishProposal(patch, *context);
}

PatchRefusal PatchRepair::ProposeReconnect(Attempt& patch, Id apex) {
  // Topology rung of an edge or face star without a physical face: the cone of the star skin from the apex.
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  SU2Native3D::Patch fresh;
  std::string reason;
  bool ok = false;
  if (!CandidateCall([&] {
        ok = SU2Native3D::Reconnect(patch.input, apex, patch.region.size(), *context, fresh, reason);
      }))
    return PatchRefusal::SubError;
  CheckReservation(*context);
  if (!ok) return PatchRefusal::Prepare;
  patch.proposal = std::move(fresh);
  return FinishProposal(patch, *context);
}

// ---- The ladder decision (2.3) ----------------------------------------------------------------------------------------

namespace {
/*! Measures one cell set: hinge debt, positive-debt cells and the metric length of each unique edge. */
template <class CellsOf>
LadderMeasure MeasureCells(const Mesh& mesh, size_t count, const CellsOf& cell_of) {
  LadderMeasure measure;
  const auto& points = mesh.Points();
  for (size_t i = 0; i < count; ++i) {
    const Vertices v = cell_of(i);
    try {
      const auto shape = mesh.Shape(v);
      const auto debt = SU2Native3D::NormalizedShapeHingeDebt(shape.mean_ratio, shape.minimum_scaled_jacobian);
      measure.finite = measure.finite && std::isfinite(double(debt));
      measure.debt += debt;
      measure.bad += debt > 0;
    } catch (const std::runtime_error&) {
      measure.finite = false;
    }
    for (unsigned a = 0; a < 4; ++a)
      for (unsigned b = a + 1; b < 4; ++b) {
        const auto x = points[v[a]].node.id, y = points[v[b]].node.id;
        const std::array<Id, 2> key{std::min(x, y), std::max(x, y)};
        if (measure.edges.count(key)) continue;
        const double length = mesh.Length(Edge{v[a], v[b]});
        measure.finite = measure.finite && std::isfinite(length);
        measure.edges.emplace(key, length);
      }
  }
  return measure;
}

/*! Size excess sum max(0, L - MaximumMetricEdge)^2 over the edges of `from` that are not edges of `other`. */
double ChangedExcess(const LadderMeasure& from, const LadderMeasure& other) {
  double excess = 0;
  for (const auto& [key, length] : from.edges) {
    if (other.edges.count(key)) continue;
    const double over = std::max(0.0, length - SU2Native3D::MaximumMetricEdge);
    excess += over * over;
  }
  return excess;
}
}  // namespace

PatchRefusal PatchRepair::LadderDecision(Attempt& patch) {
  // 1. Geometry: every new face already passed WithinTolerance (no far rule); the off count must not rise.
  if (patch.off_after > patch.off_before) {
    patch.ladder_reason = Reason(LadderReason::Geometry);
    return PatchRefusal::Geometry;
  }
  // 2. Measurement of the removed cells (old points) and of the staged cells, edges by canonical global id pairs.
  const auto old = MeasureCells(mesh_, patch.region.size(), [&](size_t i) { return mesh_.cells_[patch.region[i]].vertices; });
  const auto fresh = MeasureCells(mesh_, patch.fresh.size(), [&](size_t i) { return patch.fresh[i]; });
  if (!old.finite || !fresh.finite) {
    patch.ladder_reason = Reason(LadderReason::Measure);
    return PatchRefusal::NoGain;
  }
  // 3. The debt sum must fall by the fixed relative step.
  if (!(fresh.debt < old.debt * (1 - LadderDebtStep))) {
    patch.ladder_reason = Reason(LadderReason::Shape);
    return PatchRefusal::NoGain;
  }
  // 4. No more positive-debt cells.
  if (fresh.bad > old.bad) {
    patch.ladder_reason = Reason(LadderReason::Count);
    return PatchRefusal::WorseBad;
  }
  // 5. The changed-edge size excess must not rise.
  if (ChangedExcess(fresh, old) > ChangedExcess(old, fresh)) {
    patch.ladder_reason = Reason(LadderReason::Size);
    return PatchRefusal::NoGain;
  }
  // 6. The replacement bound.
  if (patch.fresh.size() > PatchMaximumCells) {
    patch.ladder_reason = Reason(LadderReason::Count);
    return PatchRefusal::WorseBad;
  }
  return PatchRefusal::None;
}

// ---- Print-only row (2.6) -----------------------------------------------------------------------------------------

void PrintPort1Fields(std::ostream& out, const Port1Counters& row) {
  const auto list = [&out](const char* name, const auto& values) {
    out << ' ' << name << '=';
    for (size_t i = 0; i < values.size(); ++i) out << (i ? "," : "") << values[i];
  };
  out << " split_tried=" << row.split_tried << " split_done=" << row.split_done << " left_physical=" << row.left_physical
      << " left_border=" << row.left_border << " left_blocked=" << row.left_blocked << " left_refused=" << row.left_refused
      << " spoke=" << row.spoke << " positivity=" << row.positivity << " split_other=" << row.split_other
      << " seeds=" << row.seeds << " zero_debt=" << row.zero_debt << " ineligible=" << row.ineligible
      << " oversize=" << row.oversize << " dropped_full=" << row.dropped_full << " entries=" << row.entries
      << " deferred_dropped=" << row.deferred_dropped;
  list("cand[move,opt,topo,fine]", row.cand);
  list("acc[move,opt,topo,fine]", row.acc);
  list("ref[geometry,shape,count,size,measure,capacity,screen,proposal]", row.ref);
  out << " cap_hit=" << row.cap_hit << " seconds=" << row.seconds;
}
