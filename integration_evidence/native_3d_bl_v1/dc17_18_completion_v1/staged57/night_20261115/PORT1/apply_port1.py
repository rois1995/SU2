"""PORT1 scratch prototype (N/PORT1/PORT1_PLAN.md rev 13): applies Part A (focus pulls long-edge endpoints, pass-6
SplitSweeps), Part B (the rank-local ladder in PatchRepair, CNativeLocalCore3DLadder.inc) and the print-only probes of
section 5.2 to the source tree. The variant is chosen at run time by SU2_NATIVE_PORT1 = 0 (QC1), A, AB, B, ABp, Bp.
Every edit asserts its anchor. The chain restores the clean files afterwards. Run from the repository root."""
from pathlib import Path
import shutil

HERE = Path(__file__).resolve().parent
L = Path('Common/src/adaptation/native_local')
HEADER = Path('Common/include/adaptation/CNativeLocalCore3D.hpp')
LADDER = L / 'CNativeLocalCore3DLadder.inc'


def edit(path, pairs):
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, f'{path}: anchor not unique or missing:\n{old}'
        text = text.replace(old, new)
    path.write_text(text)


# ---- Header --------------------------------------------------------------------------------------------------------
edit(HEADER, [
    ("""constexpr size_t PatchTraceBytes = size_t(64) << 10;
""", """constexpr size_t PatchTraceBytes = size_t(64) << 10;
// PORT1 Part B (scratch prototype): the rank-local repair ladder of the closure pass (plan sections 2.2 to 2.5).
constexpr size_t LadderCandidatesPerPass = 400;   // candidates that reach Copy, per rank and pass
constexpr size_t LadderQueueCapacity = 65536;     // queue entries; a new key without a free entry is dropped
constexpr size_t LadderEntryBytes = 160;          // one entry with its ordered-map node (scratch: map storage)
constexpr size_t LadderStarCells = 64;            // feature star bound
constexpr size_t LadderOptimizerWork = 160;       // optimizer and fine rungs
constexpr size_t LadderBytesPerCell = 8;          // the ladder generation of each cell slot
/*! The fixed ladder bytes (queue, one star scan, one key list, one measurement set), charged before pass 6. */
size_t LadderFixedBytes();
"""),
    ("""double NodalMargin(const OwnedCell& row);
""", """double NodalMargin(const OwnedCell& row);
/*! PORT1: the core metric length of an edge from its two nodal tensors (Mesh::Length on owned rows). */
double NodalLength(const Node& a, const Tensor& ma, const Node& b, const Tensor& mb);
/*! PORT1 probe: the hinge debt of an owned row under the core measure (mean nodal tensor). */
long double NodalHingeDebt(const OwnedCell& row);
"""),
    ("""  bool surface_rungs = false;
""", """  bool surface_rungs = false;
  // PORT1 (scratch prototype, closure pass only): port1 = any part; port1_split = Part A pass-6 splits before the
  // quality sweep; port1_ladder = Part B ladder after the patches; port1_prune = no topology and no fine rungs.
  bool port1 = false, port1_split = false, port1_ladder = false, port1_prune = false;
"""),
    ("""struct PassStats : SweepCounters {
""", """/*! PORT1 print-only counters of the closure pass (row NATIVE3D_LOCAL_PORT1); no decision reads them. */
struct Port1Counters {
  bool split = false, ladder = false;
  size_t split_tried = 0, split_done = 0, left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
  size_t spoke = 0, positivity = 0, split_other = 0;
  size_t seeds = 0, zero_debt = 0, ineligible = 0, oversize = 0, dropped_full = 0, entries = 0, deferred_dropped = 0;
  std::array<size_t, 4> cand{}, acc{};  // move, optimizer, topology, fine
  std::array<size_t, 8> ref{};          // geometry, shape, count, size, measure, capacity, screen, proposal
  bool cap_hit = false;
  double seconds = 0;
};
void PrintPort1Fields(std::ostream&, const Port1Counters&);

struct PassStats : SweepCounters {
"""),
    ("""  PatchCounters patch;
""", """  PatchCounters patch;
  Port1Counters port1;
"""),
    ("""  size_t bad = 0, pull = 0;
  ShiftStats shift;""", """  size_t bad = 0, pull = 0;
  size_t long_marked = 0;  // PORT1: points marked only as long-edge endpoints (print-only)
  ShiftStats shift;"""),
    ("""FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report = true,
                        size_t exchange_ceiling = SIZE_MAX);""",
     """FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report = true,
                        size_t exchange_ceiling = SIZE_MAX, bool pull_long = false);"""),
    ("""  size_t SplitSweeps(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
""", """  size_t SplitSweeps(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  void Port1Splits(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
"""),
])

# ---- Measures: nodal length and nodal hinge debt ------------------------------------------------------------------
edit(L / 'CNativeLocalCore3DMeasures.cpp', [
    ("""  return ShapeMargin(NodalShape(tet, tensors));
}
""", """  return ShapeMargin(NodalShape(tet, tensors));
}

double NodalLength(const Node& a, const Tensor& ma, const Node& b, const Tensor& mb) {
  return MetricLength(a.p, b.p, ma, mb);
}

long double NodalHingeDebt(const OwnedCell& row) {
  SU2Native3D::Tetrahedron tet;
  std::array<const Tensor*, 4> tensors;
  for (unsigned k = 0; k < 4; ++k) {
    tet[k] = row.cell.v[k].p;
    tensors[k] = &row.sensor[k];
  }
  const auto shape = NodalShape(tet, tensors);
  return SU2Native3D::NormalizedShapeHingeDebt(shape.mean_ratio, shape.minimum_scaled_jacobian);
}
"""),
])

# ---- Shift: Part A step 1 (focus also pulls long-edge endpoints) ----------------------------------------------------
edit(L / 'CNativeLocalCore3DShift.cpp', [
    ("""}  // namespace

FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report, size_t exchange_ceiling) {""",
     """/*! PORT1 2.1 step 1: marks each meeting point that ends an edge of this owned cell longer than LongEdge (the core
 *  length from the row's two nodal tensors). Returns the number of points this call marked first. */
size_t MarkLongEdgeEnds(const SU2Native3D::OwnedCell& row, const BorderMeeting& meeting, std::vector<bool>& pulled) {
  size_t marked = 0;
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = i + 1; j < 4; ++j) {
      if (!(NodalLength(row.cell.v[i], row.sensor[i], row.cell.v[j], row.sensor[j]) > LongEdge)) continue;
      for (const unsigned k : {i, j}) {
        const auto* point = meeting.Find(row.cell.v[k].id);
        if (!point) continue;
        const size_t index = point - meeting.points.data();
        marked += !pulled[index];
        pulled[index] = true;
      }
    }
  return marked;
}
}  // namespace

FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report, size_t exchange_ceiling,
                        bool pull_long) {"""),
    ("""      for (const auto& entry : owned) {
        if (!(NodalMargin(entry.second) < BadMargin)) continue;
        if (report) ++stats.bad;""",
     """      for (const auto& entry : owned) {
        if (pull_long) {
          const auto marked = MarkLongEdgeEnds(entry.second, meeting, pulled);
          if (report) stats.long_marked += marked;
        }
        if (!(NodalMargin(entry.second) < BadMargin)) continue;
        if (report) ++stats.bad;"""),
])

# ---- Pass: Part A step 2 (pass-6 splits before the quality sweep) ---------------------------------------------------
edit(L / 'CNativeLocalCore3DPass.cpp', [
    ("""    quality_start = ReportClock(stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);""",
     """    quality_start = ReportClock(stats);
    // PORT1 2.1 step 3: splits -> quality sweep -> patches (-> ladder inside the patch step).
    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);"""),
    ("""void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {""",
     """void Mesh::Port1Splits(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  // PORT1 2.1 step 2: the existing split sweeps (closed, unblocked rings of local long edges), then a print-only count
  // of the long edges left to the engine by the reason that kept them out of the sweeps.
  const SweepCounters before = stats;
  const auto done = SplitSweeps(point_ids, cell_limit, stats);
  if (!stats.report) return;
  auto& row = stats.port1;
  row.split = true;
  row.split_done = done;
  row.split_tried = stats.evaluated_split - before.evaluated_split;
  row.spoke = stats.refused_size - before.refused_size;
  row.positivity = stats.refused_valid - before.refused_valid;
  row.split_other = (stats.refused_topology - before.refused_topology) + (stats.refused_memory - before.refused_memory) +
                    (stats.refused_numeric - before.refused_numeric) + (stats.refused_shape - before.refused_shape);
  for (const auto& use : Edges()) {
    if (Length(use.edge) <= LongEdge) continue;
    const auto ring = EdgeRing(use.edge, use.cell);
    if (ring.surface)
      ++row.left_physical;
    else if (ring.border)
      ++row.left_border;
    else if (Blocked(ring.cells))
      ++row.left_blocked;
    else
      ++row.left_refused;
  }
}

void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {"""),
])

# ---- Patch: the ladder hooks --------------------------------------------------------------------------------------
edit(L / 'CNativeLocalCore3DPatch.cpp', [
    ("""    enum class Kind { Optimizer, Flip, Move } kind = Kind::Optimizer;
""", """    enum class Kind { Optimizer, Flip, Move } kind = Kind::Optimizer;
    // PORT1 2.3: a ladder candidate is decided by LadderDecision (no far rule, no debt rule); its refusal class.
    bool ladder = false;
    unsigned ladder_reason = 0;
"""),
    ("""    return mesh_.options_.closure || patch.kind != Attempt::Kind::Optimizer;""",
     """    return !patch.ladder && (mesh_.options_.closure || patch.kind != Attempt::Kind::Optimizer);"""),
    ("""    return mesh_.options_.closure && patch.kind == Attempt::Kind::Optimizer;""",
     """    return !patch.ladder && mesh_.options_.closure && patch.kind == Attempt::Kind::Optimizer;"""),
    ("""  PatchRefusal Optimize(Attempt& patch);
""", """  PatchRefusal Optimize(Attempt& patch, size_t work = PatchOptimizerWork, bool fine = false);
"""),
    ("""  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
""", """  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
  // PORT1 Part B (CNativeLocalCore3DLadder.inc): the rank-local repair ladder after the QC1 seed loop.
  class LadderRun;
  void Ladder();
  PatchRefusal LadderAttempt(Attempt& patch, const std::function<PatchRefusal(Attempt&)>& propose, bool optimizer_rows,
                             const std::function<void()>& before_install, std::vector<Slot>& fresh_slots,
                             unsigned& stage);
  PatchRefusal LadderDecision(Attempt& patch);
  PatchRefusal ProposeInteriorMove(Attempt& patch, Id vertex, long double step);
  PatchRefusal ProposeCollapse(Attempt& patch, Id vertex, Id apex);
  PatchRefusal ProposeReconnect(Attempt& patch, Id apex);
"""),
    ("""  void Install(Attempt& patch, Transaction& transaction);
""", """  std::vector<Slot> Install(Attempt& patch, Transaction& transaction);
"""),
    ("""    if (mesh_.options_.surface_rungs && (FlipRung(seed->cell) || MoveRung(seed->cell))) continue;
    Repair(seed->cell);
  }
}
""", """    if (mesh_.options_.surface_rungs && (FlipRung(seed->cell) || MoveRung(seed->cell))) continue;
    Repair(seed->cell);
  }
  // PORT1 2.2: the ladder runs last, on this instance (live contact index, allocation guard, transaction).
  if (mesh_.options_.port1_ladder) Ladder();
}
"""),
    ("""PatchRefusal PatchRepair::Optimize(Attempt& patch) {""",
     """PatchRefusal PatchRepair::Optimize(Attempt& patch, size_t work, bool fine) {"""),
    ("""  options.maximum_work = PatchOptimizerWork;
""", """  options.maximum_work = work;
  options.fine_placement = fine;  // PORT1: the ladder's fine rung only
"""),
    ("""  if (patch.report.trials > PatchOptimizerWork || next_node - PatchTemporaryIds > patch.report.trials)""",
     """  if (patch.report.trials > work || next_node - PatchTemporaryIds > patch.report.trials)"""),
    ("""  tally.bad_after = patch.bad_after;
""", """  tally.bad_after = patch.bad_after;
  if (patch.ladder) return LadderDecision(patch);  // PORT1 2.3 replaces DecidePatch for ladder candidates
"""),
    ("""void PatchRepair::Install(Attempt& patch, Transaction& transaction) {""",
     """std::vector<Slot> PatchRepair::Install(Attempt& patch, Transaction& transaction) {"""),
    ("""  if (contact_) index_->Committed(slots, stats_.surface, report_);
}
""", """  if (contact_) index_->Committed(slots, stats_.surface, report_);
  return slots;
}
"""),
    ("""#include "CNativeLocalCore3DPatchRungs.inc"
""", """#include "CNativeLocalCore3DPatchRungs.inc"
#include "CNativeLocalCore3DLadder.inc"
"""),
])
shutil.copy(HERE / 'CNativeLocalCore3DLadder.inc', LADDER)

# ---- Worker: variant, options, admission, focus, PORT1 row and the core probes ---------------------------------------
RUN = Path('Common/src/adaptation/native_engine3d/NativeRemeshRun.inc')
edit(RUN, [
    ("""#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
""", """#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include <cstdio>
#include <cstdlib>
"""),
    ("""  static bool LocalSurfaceEligible(const ReferencePreparation& preparation) {""",
     """  // ---- PORT1 scratch prototype -------------------------------------------------------------------------------------
  /*! The variant from SU2_NATIVE_PORT1 (the same on every rank): 0 = QC1, A = Part A, B = Part B, AB both; a trailing
   *  p prunes the ladder (no topology and no fine rungs). */
  struct Port1Variant {
    bool split = false, ladder = false, prune = false;
  };
  static Port1Variant ReadPort1Variant() {
    const char* value = std::getenv("SU2_NATIVE_PORT1");
    const std::string text = value ? value : "0";
    if (text == "0") return {};
    if (text == "A") return {true, false, false};
    if (text == "AB") return {true, true, false};
    if (text == "B") return {false, true, false};
    if (text == "ABp") return {true, true, true};
    if (text == "Bp") return {false, true, true};
    throw std::invalid_argument("SU2_NATIVE_PORT1 must be 0, A, AB, B, ABp or Bp.");
  }

  static void PrintLocalPort1(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::Port1Counters& row) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_PORT1 rank=" << rank << " stage=" << stage << " pass=" << pass;
    SU2NativeLocal3D::PrintPort1Fields(out, row);
    out << '\\n';
    std::cout << out.str() << std::flush;
  }

  /*! Print-only probe (PORT1 5.2): the sorted global endpoint pairs of the core long edges at the pass-6 exit. */
  static void Port1WriteCoreLongEdges(const SU2NativeLocal3D::Mesh& mesh, int rank) {
    std::vector<std::pair<unsigned long long, unsigned long long>> rows;
    const auto& points = mesh.Points();
    for (const auto& use : mesh.Edges()) {
      if (!(mesh.Length(use.edge) > SU2NativeLocal3D::LongEdge)) continue;
      const unsigned long long a = points[use.edge[0]].node.id, b = points[use.edge[1]].node.id;
      rows.emplace_back(std::min(a, b), std::max(a, b));
    }
    std::sort(rows.begin(), rows.end());
    char name[64];
    std::snprintf(name, sizeof name, "port1_core_long_r%d.txt", rank);
    if (std::FILE* file = std::fopen(name, "w")) {
      for (const auto& [a, b] : rows) std::fprintf(file, "%llu %llu\\n", a, b);
      std::fclose(file);
    }
  }

  /*! Print-only probe (PORT1 5.2): every live cell id with its core debt flag and its owner at the final stage-0
   *  write-back (and its centroid, for a cross-check of the id join). */
  static void Port1WriteCoreSnapshot(const Owned& working, int rank) {
    char name[64];
    std::snprintf(name, sizeof name, "port1_core_snapshot_r%d.txt", rank);
    std::FILE* file = std::fopen(name, "w");
    if (!file) return;
    for (const auto& entry : working) {
      const auto& v = entry.second.cell.v;
      const bool debt = SU2NativeLocal3D::NodalHingeDebt(entry.second) > 0;
      std::fprintf(file, "%llu %d %d %.17g %.17g %.17g\\n", (unsigned long long)entry.first, int(debt), rank,
                   double(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) / 4,
                   double(v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) / 4,
                   double(v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) / 4);
    }
    std::fclose(file);
  }

  static bool LocalSurfaceEligible(const ReferencePreparation& preparation) {"""),
    ("""    if (patch_enabled) options.patch_memo = &*patch_memo;
    for (unsigned pass = 1; pass <= last; ++pass) {""",
     """    if (patch_enabled) options.patch_memo = &*patch_memo;
    const auto port1 = ReadPort1Variant();  // PORT1 scratch: the run-time variant
    for (unsigned pass = 1; pass <= last; ++pass) {"""),
    ("""      options.surface_rungs = closure;  // QC1 2.5: surface flips and moves in every pass that runs patches
""", """      options.surface_rungs = closure;  // QC1 2.5: surface flips and moves in every pass that runs patches
      // PORT1 2.0: only in the closure pass, exactly where QC1 derives `closure`.
      options.port1 = options.closure && (port1.split || port1.ladder);
      options.port1_split = options.closure && port1.split;
      options.port1_ladder = options.closure && port1.ladder;
      options.port1_prune = options.closure && port1.prune;
"""),
    ("""      const size_t patch_bytes = options.patch_repair && !options.patch_skip ? core::Mesh::PatchReserveBytes() : 0;
""", """      const size_t patch_bytes = options.patch_repair && !options.patch_skip ? core::Mesh::PatchReserveBytes() : 0;
      // PORT1 2.5: the ladder's fixed bytes and its 8 bytes per admitted cell, known before the pass starts.
      const size_t ladder_fixed = options.port1_ladder ? core::LadderFixedBytes() : 0;
      const size_t ladder_per_cell = options.port1_ladder ? core::LadderBytesPerCell : 0;
"""),
    ("""        const auto fixed = transfer_memory::Add(held, surface->ResidentBytes(), screen_bytes, patch_bytes);
        const auto per_cell = owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true);""",
     """        const auto fixed = transfer_memory::Add(held, surface->ResidentBytes(), screen_bytes, patch_bytes, ladder_fixed);
        const auto per_cell =
            owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true) + ladder_per_cell;"""),
    ("""                                     patch_bytes);
        const auto reserved = transfer_memory::Add(budget.caller_bytes, patch_bytes);""",
     """                                     patch_bytes, ladder_fixed, transfer_memory::Mul(ladder_per_cell, working.size()));
        const auto reserved = transfer_memory::Add(budget.caller_bytes, patch_bytes, ladder_fixed);"""),
    ("""                     (owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true));""",
     """                     (owned_row_bytes + core::Mesh::BytesPerCell + core::Mesh::SurfaceArrayBytes(1, true) +
                      ladder_per_cell);"""),
    ("""          surface->SetCallerBytes(transfer_memory::Add(geometry_caller, OwnedStorageBytes(working),
                                                      contact_bytes, screen_bytes));""",
     """          surface->SetCallerBytes(transfer_memory::Add(geometry_caller, OwnedStorageBytes(working),
                                                      contact_bytes, screen_bytes, ladder_fixed,
                                                      transfer_memory::Mul(ladder_per_cell, cell_limit)));"""),
    ("""          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),
                                     remote ? &*remote : nullptr);
""", """          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),
                                     remote ? &*remote : nullptr);
          if (report && options.closure && stage == 0) Port1WriteCoreLongEdges(pass_mesh, workers.rank);
"""),
    ("""        pass_mesh.WriteBack(working, cell_ids);
""", """        pass_mesh.WriteBack(working, cell_ids);
        if (report && options.closure && stage == 0) Port1WriteCoreSnapshot(working, workers.rank);
"""),
    ("""        if (options.patch_repair) PrintLocalPatch(workers.rank, pass, counts.patch);
""", """        if (options.patch_repair) PrintLocalPatch(workers.rank, pass, counts.patch);
        if (options.port1) PrintLocalPort1(workers.rank, stage, pass, counts.port1);
"""),
    ("""          const auto focus = core::FocusBorders(workers, working, budget, report);""",
     """          const auto focus = core::FocusBorders(workers, working, budget, report, SIZE_MAX, port1.split);
          if (report && port1.split)
            std::cout << "NATIVE3D_LOCAL_PORT1_FOCUS rank=" << workers.rank << " stage=" << stage << " round=" << round
                      << " bad=" << focus.bad << " pull=" << focus.pull << " long_marked=" << focus.long_marked
                      << " sent=" << focus.shift.sent << " received=" << focus.shift.received << std::endl;"""),
])

# ---- Engine probes: long edges at the pre-split hand-over, bad ids at the first quality census -----------------------
ENGINE = Path('Common/src/adaptation/native_engine3d/EngineReports.cpp')
edit(ENGINE, [
    ("""void EngineReports::EmitQualityCensus(EngineContext& context, const char* stage, const StageProgress& p) {""",
     """// PORT1 scratch probe (print-only): the q- or J-bad cells of the first quality census of the process (stage 0), with
// id, q, J, surface flag and centroid, one file per rank.
static void Port1WriteEngineBad(EngineContext& context, Selection& selection, uint64_t serial) {
  static bool written = false;
  if (written || serial != 0 || !context.options.timings) return;
  written = true;
  char name[64];
  std::snprintf(name, sizeof name, "port1_engine_bad_r%d.txt", int(context.world.rank));
  std::FILE* file = std::fopen(name, "w");
  if (!file) return;
  const auto& working = *context.ownership.working;
  for (const auto& [id, row] : selection.census.cells) {
    if (!row.debt.q_bad && !row.debt.j_bad) continue;
    const auto found = working.find(id);
    if (found == working.end()) continue;
    const auto& v = found->second.cell.v;
    std::fprintf(file, "%llu %.9g %.9g %d %.17g %.17g %.17g\\n", (unsigned long long)id, double(row.q_value),
                 double(row.j_value), int(row.surface), double(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) / 4,
                 double(v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) / 4,
                 double(v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) / 4);
  }
  std::fclose(file);
}

// PORT1 scratch probe (print-only): the sorted endpoint pairs of the edges above MaximumMetricEdge at each
// collapse-generation boundary (the hand-over before the split generation); one file per call and rank.
template <class Edges>
static void Port1WriteEngineLongEdges(int rank, const Edges& edges) {
  static unsigned serial = 0;
  std::vector<std::pair<unsigned long long, unsigned long long>> rows;
  for (const auto& edge : edges) {
    if (!(edge.second.measure.length > MaximumMetricEdge)) continue;
    const unsigned long long a = edge.first[0], b = edge.first[1];
    rows.emplace_back(std::min(a, b), std::max(a, b));
  }
  std::sort(rows.begin(), rows.end());
  char name[64];
  std::snprintf(name, sizeof name, "port1_engine_long_r%d_%u.txt", rank, serial++);
  if (std::FILE* file = std::fopen(name, "w")) {
    for (const auto& [a, b] : rows) std::fprintf(file, "%llu %llu\\n", a, b);
    std::fclose(file);
  }
}

void EngineReports::EmitQualityCensus(EngineContext& context, const char* stage, const StageProgress& p) {"""),
    ("""  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,
                       geometry_types,""",
     """  Port1WriteEngineBad(context, selection, quality_census_serial);
  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,
                       geometry_types,"""),
    ("""      maximum = std::max(maximum, length);
    }
    std::cout << std::setprecision(17) << "NATIVE3D_LENGTH rank=\"""",
     """      maximum = std::max(maximum, length);
    }
    if (coarsening) Port1WriteEngineLongEdges(world.rank, selection.census.edges);
    std::cout << std::setprecision(17) << "NATIVE3D_LENGTH rank=\""""),
])
print('PORT1 prototype applied')
