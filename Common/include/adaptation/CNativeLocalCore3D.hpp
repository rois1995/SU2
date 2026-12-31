/*!
 * \file CNativeLocalCore3D.hpp
 * \brief Deterministic, validity-first local tetrahedral adaptation with a fixed boundary.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#pragma once

#include "CNativeDistributed3D.hpp"
#include "CNativeMetric3D.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <limits>
#include <map>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

namespace SU2NativeLocal3D {
using SU2Native3D::DonorCell;
using SU2Native3D::FacetBinding;
using SU2Native3D::Id;
using SU2Native3D::MetricMeasures;
using SU2Native3D::Node;
using SU2Native3D::Owned;
using SU2Native3D::OwnedCell;
using SU2Native3D::Point;
using SU2Native3D::Tensor;
using SU2Native3D::World;

using Slot = uint32_t;
using Vertices = std::array<Slot, 4>;
using Edge = std::array<Slot, 2>;
using Face = std::array<Slot, 3>;
constexpr Slot NoSlot = UINT32_MAX;
constexpr int32_t Physical = -1;
constexpr int32_t Border = -2;
constexpr double LongEdge = SU2Native3D::MaximumMetricEdge * (1 - 1e-12);
constexpr double ShortEdge = SU2Native3D::CoarseningMetricEdge;
// The lab's hand-over census (since FP2-B) requires every core edge to meet this metric length.
constexpr double HandoverMetricEdge = 1e-2;
constexpr double BadMargin = 1 + 1e-12;
constexpr unsigned PassCount = 2;
// ZR1 rev 19 (opt-in patch repair): two more border-shifted passes (Lower, Higher) and a patch-only last pass.
constexpr unsigned PatchPassCount = PassCount + 3;
// QC1 (closure of the rank-border leftovers): after the patch-only pass, two focus shifts pull the cells around the
// border points of bad cells to the lower rank, then one closure pass runs the quality sweep and the patches.
constexpr unsigned FocusShiftRounds = 2;
// Flat boundary cells ("caps"): two physical faces that are nearly coplanar and face the same side. Their shape comes
// only from the metric and their four boundary vertices cannot be smoothed, so the core removes those below
// CapMargin at each pass end by splitting the interior chord at an optimised point (design CAP1).
constexpr double CapMargin = 1.5;
constexpr double CapCosine = 0.86602540378443864676;  // cos(30 deg)
constexpr unsigned CapSweepLimit = 4;
constexpr size_t CapRingLimit = 16;
constexpr size_t CapEvaluations = 160;
// Patch repair (design ZR1): a small patch around an off-surface or bad boundary cell is optimised as a whole by the
// engine optimizer and installed only when the whole patch is better. The coupled boundary step needs <= 64 cells,
// and ValidatePrescribedInterface bounds a replacement by MaximumReplacementCells.
constexpr size_t PatchSeedCells = 64;
constexpr size_t PatchMaximumCells = SU2Native3D::MaximumReplacementCells;
constexpr size_t PatchAttemptsPerPass = 80;
constexpr size_t CADChordRequests = PatchAttemptsPerPass * 16;
constexpr size_t PatchClosureAttempts = 400;  // QC1 2.3a: the closure pass only
// QC1 2.5 (surface rungs): steps of a surface-vertex move toward the centroid of its surface neighbours, and the fan
// triangulations tried for one surface edge flip.
constexpr long double SurfaceMoveSteps[] = {1.0L, 0.5L, 0.25L};
constexpr unsigned SurfaceFlipFans = 4;
// QC1 2.4: the refused-region memo of one core call holds at most one entry per attempt; the closure pass admits the
// whole bound at this conservative size per entry (hash node and bucket).
constexpr size_t PatchMemoEntryBytes = 64;
constexpr size_t PatchMemoEntries = PatchAttemptsPerPass * (PatchPassCount - 1) + PatchClosureAttempts;
constexpr size_t PatchOptimizerWork = 200;
constexpr size_t PatchCacheEntries = 8 * SU2Native3D::MaximumReplacementCells;
constexpr Id PatchTemporaryIds = Id(1) << 60;
constexpr size_t PatchTraceBytes = size_t(64) << 10;

Face OrientedFace(Vertices vertices, unsigned face);
class SurfaceGeometry;
class StateSurfaceGeometry;
struct CADWallTargets;
class RemoteSurface;
class LocalContactIndex;
struct ContactContext;

enum class CollapseProbe { None, Core, Engine, FP3B, FP3D, SC1Off, SC1Count };
CollapseProbe FP3Probe();
MetricMeasures NodalMeasures(const OwnedCell& row);
double NodalMargin(const OwnedCell& row);
/*! PORT1A: the core metric length of the edge (a, b) of an owned row, from the row's two nodal tensors (the length
 *  that Mesh::Length gives the same edge inside a pass). */
double NodalEdgeLength(const OwnedCell& row, unsigned a, unsigned b);
/*! SURF1A (plan 2.2b): the allocation abort of the patch step (CNativeLocalCore3DPatch.cpp) for a collective window
 *  outside it. Prints NATIVE3D_LOCAL_PATCH_ABORT reason=allocation_failure and ends the job (MPI_Abort); it allocates
 *  nothing. */
[[noreturn]] void AllocationAbort();
/*! SURF1A (plan 2.2b): while it lives, a failed operator new calls AllocationAbort, so no rank can leave a collective
 *  window alone through an allocation failure. Construct it before the first allocation of the window (it allocates
 *  nothing itself, as the patch step's guard); catch an explicitly thrown std::bad_alloc inside the window and call
 *  AllocationAbort. The ranks are single-threaded (OMP 1). */
class ScopedAllocationAbort {
 public:
  ScopedAllocationAbort();
  ~ScopedAllocationAbort();
  ScopedAllocationAbort(const ScopedAllocationAbort&) = delete;
  ScopedAllocationAbort& operator=(const ScopedAllocationAbort&) = delete;

 private:
  std::new_handler previous_;
};
/*! SURF1A (plan 2.2b): what the flip exchange did on this rank: the cell limit for the rest of the pass (SIZE_MAX:
 *  unchanged; a larger remote set lowers it), the collective decision (FlipDecision) and the rows received. */
struct FlipExchangeResult {
  size_t cell_limit = SIZE_MAX;
  int decision = 0;
  size_t received = 0;
};
/*! SURF1A: the two collectives of the closure-pass flip stage that the worker installs (both through FlipDecision).
 *  Every rank calls each once, in this order (Mesh::SurfaceFlipStage). */
struct FlipExchange {
  /*! Rev 8 (plan 2.2a), before the sweep: the MAX over the ranks of `wedge`, this rank's largest wedge height of the
   *  pass start (Mesh::SurfaceFlipWedge; a rank that failed sends 0). The same value on every rank. */
  std::function<double(bool failed, double wedge)> bound;
  /*! Plan 2.2b, after the sweep: the live cells that the flips made on this rank, whether the flips threw, and the live
   *  cell count. */
  std::function<FlipExchangeResult(std::vector<SU2Native3D::Cell> made, bool failed, size_t live_cells)> exchange;
};

// A pre-BL group has one physical wall check, after surface and volume edits finish.
enum class CADWallStage : uint8_t { Off, Adapt, Close };

struct CoreOptions {
  bool memory = true;
  bool shape_test = true;
  bool float_trials = true;
  bool surface_first = true;
  bool work_list = true;
  bool split_progress = true;
  double short_edge = ShortEdge;
  bool surface_splits = false;
  bool wall_collapses = false;
  bool surface_collapses = false;
  bool distance_error_cut = false;
  bool outward_collapses = false;
  bool cap_repair = false;
  // Patch repair (ZR1). patch_skip: the pass runs without it (the border moves after the pass); patch_only: the
  // pass runs only the patch step, its check and its report. patch_memo: refused regions of one RunLocalCore call.
  bool patch_repair = false, patch_skip = false, patch_only = false;
  // When true (CAD-promoted curved CubicNets), run cheap surface rungs (FlipRung/MoveRung) without invoking the
  // legacy OptimizeMetricMesh exact-interval QuerySurfaceUnion loop. Default false keeps non-CAD runs bit-identical.
  bool skip_legacy_patch_optimizer = false;
  // QC1 closure pass (with patch_only): the quality sweep runs before the patches, and the patches use the closure
  // rules (attempt cap, debt acceptance, far faces with bounded sampled excess).
  bool closure = false;
  // QC1 2.5: before the optimizer, each patch seed tries surface edge flips, then surface-vertex moves (set with the
  // closure, i.e. patch repair on more than one rank, in every pass that runs patches).
  bool surface_rungs = false;
  // PORT1A (PORT1 plan 2.1, Part A): in the closure pass (with patch_only), the split sweeps run on the closed local
  // rings of long edges before the quality sweep. The worker sets it exactly with `closure`.
  bool port1_split = false;
  // SURF1A (SURF1 plan rev 1, section 3, rung B only): in the closure pass (with patch_only), one sweep flips the long
  // surface edges before the PORT1A splits. The worker sets it exactly with `closure`.
  bool surface_flips = false;
  std::unordered_set<uint64_t>* patch_memo = nullptr;
  // BL-5b (opt-in, default OFF so Euler Mode S is byte-identical): reject surface collapses that create a 2D
  // surface triangle with interior angle cosine below this threshold (e.g. cos(135 deg) = -0.7071) or valence > 10.
  double surface_collapse_min_cos = -2.0;
  // Opt-in 2D surface edge-swap (default OFF so Euler Mode S is byte-identical): flip interior surface diagonals
  // (a,b) -> (c,d) with their 3D volumetric shell when 2D anisotropic metric quality improves or obtuse angles (>145 deg)
  // are relieved while preserving exact positive 3D volumes, shell quality, Hausdorff, entity and MPI contact safety.
  bool enable_surface_swap = false;
  // Opt-in anisotropic Hausdorff curvature metric + angular turning floor (default OFF so Euler Mode S is byte-identical).
  bool surface_hausd_aniso = false;
  double surface_geom_angle_deg = 0.0;
  // Opt-in Euclidean altitude-to-max-edge floor (hmin / lmax) preventing 1e-14 slivers in outer/pre-BL volume passes (0 = OFF).
  double min_euclidean_tet_ratio = 0.0;
  // TEST ONLY (fixture P4), never set in production: 1 refuses after staging, 2 refuses inside the geometry trial.
  unsigned patch_test_refusal = 0;
  CADWallStage cad_wall = CADWallStage::Off;
};

struct PointRow {
  Node node;
  Tensor tensor;
  Slot incident = NoSlot;
  bool surface = false, border = false, removed = false, wall_near = false, unresolved = false;
  uint64_t changed_at = 0;
  bool Free() const { return !surface && !border && !removed; }
};

struct CellRow {
  Vertices vertices{};
  std::array<int32_t, 4> neighbors{};
  Id id = 0;
  uint64_t version = 0;
  int32_t binding = -1;
  uint32_t stamp = 0;
  bool live = true, changed = false;
  uint64_t failed_at = 0;
};

struct EdgeUse {
  Edge edge;
  Slot cell;
};

enum class Refusal { None, Ineligible, Validity, Size, Topology, Memory, Numeric, Shape, Blocked };
enum class SurfaceRefusal {
  None, Border, Ineligible, Walk, Protected, Feature, Trace, Duplicate, Outward, Size, Validity, Topology, Memory, Entity, Near
};
enum class SurfaceCollapseRefusal {
  None, Protected, Border, Ineligible, BorderKeeper, FeatureChord, Link, Near, Outward, Reverse, Topology,
  Size, Shape, Validity, Distance, Entity, Bound, ContactRemote, Contact
};

bool SampleMovedTensor(const std::vector<DonorCell>& donors, Point point, Tensor& tensor);
bool SampleMovedTensorFloat(const std::vector<DonorCell>& donors, Point point, Tensor& tensor, size_t* chosen = nullptr);
bool EvenOrder(const Vertices& cell, Vertices order);
std::vector<Id> UnresolvedSurfacePoints(const Owned& owned);

struct SweepCounters {
  size_t collapses = 0, splits = 0, edge_removals = 0, face_swaps = 0, moves = 0;
  size_t deferred = 0, skipped_memory = 0, blocked = 0;
  size_t refused_numeric = 0, refused_valid = 0, refused_size = 0, refused_topology = 0, refused_memory = 0,
         refused_shape = 0, refused_exact = 0;
  size_t evaluated_collapse = 0, evaluated_split = 0, evaluated_quality = 0;
};

using SurfaceSweepOutcomes = std::array<size_t, static_cast<size_t>(SurfaceRefusal::Near) + 1>;

enum class SurfaceRemaining { Limit, Border, Refused, Short, NeighborLocked };

struct SweepRow {
  const char* kind;
  unsigned round, sweep;
  size_t candidates, live_cells, bad_listed;
  double seconds;
  SweepCounters counters;
  std::optional<SurfaceSweepOutcomes> surface = std::nullopt;
};

void PrintSweepFields(std::ostream& output, const SweepRow& row);
void PrintSurfaceSweepFields(std::ostream&, const SweepRow&);

struct SurfaceCounters {
  size_t faces_in = 0, faces_out = 0, points_in = 0, points_out = 0;
  size_t splits_length = 0, splits_distance = 0, splits_feature = 0, sweeps_length = 0, sweeps_distance = 0;
  size_t left_long = 0, left_border = 0, left_distance = 0, left_all_feature = 0, left_refused = 0, left_limit = 0;
  size_t left_short = 0, left_neighbor_locked = 0, chord_unknown = 0, samples = 0, samples_unconverged = 0;
  size_t waits_neighbor = 0, path_splits = 0, path_max = 0;
  size_t left_long_neighbor = 0, waits_length = 0;
  size_t star_max = 0, star_gt100 = 0, star_gt1000 = 0;
  size_t refused_walk = 0, refused_protected = 0, refused_feature = 0, refused_trace = 0, refused_duplicate = 0;
  size_t refused_outward = 0, refused_size = 0, refused_valid = 0, refused_topology = 0, refused_memory = 0;
  size_t refused_entity = 0, refused_near = 0;
  size_t walk_tol8 = 0, walk_far = 0, walk_no_start = 0, walk_exception = 0;
  double outward_max = 0, seconds_length = 0, seconds_distance = 0, seconds_samples = 0, seconds_place = 0;
  double seconds_entity = 0;
  std::string first_feature_reason, first_trace_reason;
  size_t v_rounds = 0, v_limit = 0, v_collapses = 0, v_splits = 0, bad_before_v = 0;
  double seconds_v = 0;
  std::string v_changes;
  size_t collapses_surface = 0, c_sweeps = 0, c_candidates = 0, c_deferred = 0;
  std::array<size_t, static_cast<size_t>(SurfaceCollapseRefusal::Contact) + 1> c_refusals{};
  double c_reverse_max = 0, seconds_c = 0, seconds_c_samples = 0, seconds_c_entity = 0, seconds_c_bound = 0;
  size_t c_bound_queries = 0, query_scratch_max = 0;
  size_t faces_before_c = 0, points_before_c = 0;
  size_t d_error_edges = 0, d_marks_error = 0, d_marks_longest = 0, d_centroid_only = 0, d_nonfinite = 0;
  size_t d_short_metric = 0, d_refused_metric = 0;
  size_t c_outward_tried = 0, collapses_outward = 0, c_contact_directions = 0;
  size_t c_contact_candidates = 0, c_contact_calls = 0, c_contact_rebuilds = 0, c_contact_fresh_max = 0;
  size_t c_refused_metric = 0;
  std::optional<size_t> short_after_l{0}, short_after_d{0}, short_after_c{0};
  double seconds_c_contact = 0, seconds_c_contact_build = 0;
  std::string c_changes;
};

void PrintSurfaceFields(std::ostream&, const SurfaceCounters&);

/*! Result of one cap trial. A dry trial that would succeed reports Split (a deferred cap). */
enum class CapOutcome { Split, Open, Oversize, Blocked, Memory, Tensor, Progress, Prepare, Exact };
constexpr size_t CapOutcomeCount = static_cast<size_t>(CapOutcome::Exact) + 1;

/*! One accepted cap split, for the print-only row. */
struct CapSplitRow {
  std::array<Id, 2> chord{};
  std::array<Id, 4> cap{};
  double margin = 0, old_worst = 0, new_worst = 0;
  size_t ring = 0;
  Id point = 0;
  Point x{};
};

/*! Print-only cap counters of one pass and the first accepted split for the write-back check. */
struct CapCounters {
  size_t caps_in = 0, caps_out = 0, splits = 0, skipped = 0, junction_low = 0;
  std::array<size_t, CapOutcomeCount> left{};  // Residual classes; left[Split] counts deferred caps.
  bool first = false;
  Id first_point = 0;
  std::array<Id, 4> first_cap{};
};
void PrintCapFields(std::ostream&, const CapCounters&);
void CheckCapWriteBack(const Owned& owned, const CapCounters& caps);

/*! Result of one patch attempt (ZR1 2.6). MemoSkip is a region refused earlier in the same RunLocalCore call. */
enum class PatchRefusal {
  None, MemoSkip, TooBig, TracesBig, Params, NoGeometry, SubError, NoChange, Traces, Interface, RemovedFixed, Memory,
  Long, Prepare, Exact, Contact, Geometry, NoGain, WorseBad
};
constexpr size_t PatchRefusalCount = static_cast<size_t>(PatchRefusal::WorseBad) + 1;

/*! Print-only counters of the patch step of one pass (row NATIVE3D_LOCAL_PATCH); no decision reads them. */
struct PatchCounters {
  size_t seeds_off = 0, seeds_bad = 0, attempts = 0, capped = 0, accepted = 0;
  std::array<size_t, PatchRefusalCount> refused{};
  size_t off_before = 0, off_after = 0, bad_before = 0, bad_after = 0, cells = 0, coupled = 0;
  uint64_t atlas_work = 0;
  double optimizer_seconds = 0;
  bool closure = false;                     // QC1: the counters below are printed for the closure pass only
  size_t debt_accepted = 0, far_faces = 0;  // accepted patches by the debt rule; far faces in accepted patches
  size_t far_refused = 0;                   // patches refused by the far-face excess bound (in `geometry` too)
  bool rungs = false;                       // QC1 2.5: the rung counters below are printed when the rungs ran
  size_t flips_tried = 0, flips_accepted = 0, moves_tried = 0, moves_accepted = 0;
  size_t flips_border = 0, flips_existing = 0;  // flips refused before a fan: both new-edge ends on the border; edge exists
};
void PrintPatchFields(std::ostream&, const PatchCounters&);

/*! The counts that decide one patch after its geometry trial (ZR1 2.6 step 17; QC1 2.3 in the closure pass). */
struct PatchTally {
  // far_rule: a new face beyond the whole-face bound counts as off, bounded by the removed faces' sampled excess
  // (closure-pass patches and every surface rung); debt_rule: a lower shape debt is progress (closure-pass optimizer
  // patches only). Without either rule the decision is the standing one (ZR1).
  bool far_rule = false, debt_rule = false;
  size_t off_before = 0, off_after = 0, bad_before = 0, bad_after = 0;
  size_t far_faces = 0;                     // new faces beyond the whole-face bound (far_rule only)
  double new_excess = 0, removed_excess = 0;  // largest sampled excess of the new / the removed faces
  double debt_before = 0, debt_after = 0;     // shape debt of the region / of the fresh cells (debt_rule only)
};
struct PatchDecision {
  PatchRefusal refusal = PatchRefusal::None;
  bool by_debt = false;
  PatchTally tally;
};
PatchDecision DecidePatch(const PatchTally& tally);

/*! One undo step of a surface geometry trial (ZR1 2.7), written before its Accept changes the geometry. */
struct SurfaceTrialStep {
  Id id = 0;
  bool support_inserted = false, coordinate_inserted = false;
  size_t pending_points = 0, pending_traces = 0, pending_erased = 0, local_splits = 0;
};

/*! PORT1A print-only counters of the closure-pass splits (row NATIVE3D_LOCAL_PORT1, R11). No decision reads them. */
struct Port1SplitCounters {
  // The split sweeps: split evaluations, accepted splits, and the refusals of Split by reason (spoke = an added edge
  // not shorter than the split edge, positivity = an invalid cell, other = topology, memory, numeric or shape).
  size_t split_tried = 0, split_done = 0, spoke = 0, positivity = 0, split_other = 0;
  // The long edges left to the engine after the sweeps, by the first reason that keeps them out of the sweeps: the
  // edge is physical, its ring is still distributed over ranks, its ring is blocked, or its split was refused.
  size_t left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
};

/*! SURF1A: the first test that refused the 2-2 flip of a long surface edge (index of the print-only counters). */
enum class SurfaceFlipRefusal {
  None, Seed, Oversize, Border, EndBorder, Ineligible, Feature, Degenerate, Progress, NewBorder, Exists, Polygon,
  Memory, Flat, Diagonal, Physical, Invalid, Topology, Inexact, Entity, Samples, Thin, Far, Bad, Contact, Height,
  RemoteGap, Orientation
};
constexpr size_t SurfaceFlipRefusalCount = static_cast<size_t>(SurfaceFlipRefusal::Orientation) + 1;

/*! SURF1A print-only counters of the closure-pass surface flip sweep (row NATIVE3D_LOCAL_SURF1, R11). No decision reads
 *  them; with report off they stay zero and nothing is measured for them. */
struct SurfaceFlipCounters {
  size_t sweeps = 0, tried = 0, flipped = 0;
  size_t refused = 0;  // long surface edges that no flip resolved in this call (each is tried once per call)
  // Before and after the sweep: unresolved surface points, long surface edges and live cells of this rank.
  size_t unresolved_before = 0, unresolved_after = 0, long_before = 0, long_after = 0;
  size_t cells_before = 0, cells_after = 0;
  // The flip exchange (plan 2.2b): the decision (0 no flip, 1 flipped, 2 failed), the cells sent and the rows received
  // by this rank, and the screen refusals of the later patch step (all rungs) that only exchanged rows caused.
  size_t exchange = 0, exchange_sent = 0, exchange_rows = 0, exchange_contacts = 0;
  // Rev 8 (plan 2.2a), with a remote set: the bound D of the sweep, this rank's largest wedge of the pass start, and
  // the largest drift of an accepted flip; the fans that the orientation test skipped in accepted trials.
  double bound = 0, wedge = 0, drift_max = 0;
  size_t orientation_fans = 0;
  std::array<size_t, SurfaceFlipRefusalCount> refusals{};
  double seconds = 0;
};
void PrintSurfaceFlipFields(std::ostream&, const SurfaceFlipCounters&);

struct PassStats : SweepCounters {
  SurfaceCounters surface;
  size_t cells_in = 0, cells_out = 0, points_in = 0, points_out = 0;
  size_t surface_points = 0, border_points = 0, wall_near_points = 0;
  double seconds_build = 0, seconds_collapse = 0, seconds_split = 0, seconds_quality = 0, seconds_check = 0,
         seconds_write = 0;
  std::string round_changes, quality_changes;
  size_t long_left_surface = 0, long_left_border = 0, short_out = 0, edges_out = 0;
  size_t bad_in = 0, bad_out = 0, bad_out_free = 0;
  size_t collapses_wall_near = 0;
  size_t refused_size_wall = 0, refused_shape_wall = 0, refused_topology_wall = 0, refused_valid_wall = 0,
         blocked_wall = 0;
  size_t four_surface_cells = 0;
  CapCounters caps;
  PatchCounters patch;
  Port1SplitCounters port1;
  SurfaceFlipCounters surface_flips;
  size_t short_free = 0, short_wall_near = 0, short_border = 0, short_surface = 0;
  unsigned sweeps_collapse = 0, sweeps_split = 0, sweeps_quality = 0, rounds = 0;
  bool limit = false;
  bool report = true;
  std::function<void(const SweepRow&)> sink;
  std::function<void(const SurfaceCounters&)> surface_sink;
  std::function<void(char step, const std::string& row)> surface_near_sink;
  std::function<void(const std::array<Id, 3>&, SurfaceRemaining)> surface_remaining_sink;
  std::function<void(const char*, const std::array<Id, 2>&, SurfaceRefusal)> surface_refusal_sink;
  std::function<void(const SU2Native3D::SurfaceFace&)> surface_collapse_sink;
  std::function<void(const CapSplitRow&)> cap_sink;

  template <class CountType>
  void Increment(CountType& value) {
    if (report) ++value;
  }
  void Count(Refusal refusal);
  void CountExact() {
    Increment(refused_valid);
    Increment(refused_exact);
  }
};

/*! Each rank owns a disjoint progression above the greatest input id. */
class IdSequence {
 public:
  explicit IdSequence(Id base, int rank = 0, int ranks = 1);
  Id Peek() const;
  Id Take();

 private:
  Id last_, stride_, ranks_;
};

/*! The worker supplies the retained storage and the production Owned row charge. */
struct MemoryBudget {
  size_t ceiling, caller_bytes, owned_row_bytes, maximum_bytes = 0;
  size_t OwnedBytes(size_t cells) const;
  void Require(const World& world, size_t bytes, const char* reason);
};

struct BorderPoint {
  Id id = 0;
  int lower = 0, upper = 0;
  bool surface = false, unresolved = false;

  template <class Stream>
  void Fields(Stream& stream) {
    stream(id, lower, upper, surface, unresolved);
  }
};

struct BorderMeeting {
  std::vector<BorderPoint> points;
  std::vector<Id> rendezvous;
  const BorderPoint* Find(Id id) const;
  size_t Bytes() const;
};

enum class Direction { Lower, Higher };

struct ShiftStats {
  size_t cells_before = 0, cells_after = 0, sent = 0, received = 0;
  size_t border_points = 0, frozen_in_both = 0;
};

BorderMeeting MeetBorderPoints(World& world, const Owned& owned, MemoryBudget& budget, size_t retained = 0,
                               bool report = true);
ShiftStats ShiftBorders(World& world, Owned& owned, const BorderMeeting& meeting, Direction direction,
                        MemoryBudget& budget, const BorderMeeting* previous = nullptr, bool report = true);

/*! One focus shift (QC1 2.2): a Lower shift restricted to the border points of bad owned cells, together with the same
 *  points that partner ranks pull. Collective; every rank makes the same calls, also with no bad cell. */
struct FocusStats {
  size_t bad = 0, pull = 0;
  size_t long_marked = 0;  // PORT1A (print-only): meeting points marked only as ends of long edges
  ShiftStats shift;
};
/*! exchange_ceiling: TEST ONLY (fixture), never set in production; a lower value on one rank refuses the focus
 *  exchange on every rank.
 *  pull_long (PORT1A, PORT1 plan 2.1 step 1): the round also marks the border points that end a long edge of an owned
 *  cell, so the cells around long border edges move to one rank when no other mark competes (best effort). */
FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report = true,
                        size_t exchange_ceiling = SIZE_MAX, bool pull_long = false,
                        bool pull_short_surface = false, bool pull_all_surface = false);

/*! One pass owns its arrays. Slots may be reused, while point ids are never reused. */
class Mesh {
 public:
  explicit Mesh(const Owned& owned, bool allow_border = false, CoreOptions options = {});

  const std::vector<PointRow>& Points() const { return points_; }
  const std::vector<CellRow>& Cells() const { return cells_; }
  std::array<FacetBinding, 4> Bindings(Slot cell) const;
  std::vector<EdgeUse> Edges() const;
  bool ClosedRing(Edge edge, Slot seed) const;
  void RepairCADWall(const CADWallTargets& targets, StateSurfaceGeometry& geometry, IdSequence& point_ids,
                     size_t cell_limit, PassStats& stats, RemoteSurface* remote);
  void ImproveBLWall(SurfaceGeometry& geometry, IdSequence& ids, size_t limit, PassStats& stats,
                     RemoteSurface* remote, const std::function<bool(Id)>& wall_marker);
  void CADChordWork(StateSurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                    RemoteSurface* remote, std::vector<SU2Native3D::Edge>& border);
  void MarkWallNear();
  void MarkBorderSurface(const BorderMeeting& meeting);
  /*! QC1 2.5: why a surface flip may not create the edge c-d: FlipNewEdge::Border when both ends are rank-border
   *  points (the edge could exist on another rank); FlipNewEdge::Exists when the complete local star of a non-border
   *  end (at most `bound` cells; a larger star counts as Exists) holds a cell with both; FlipNewEdge::Free otherwise. */
  enum class FlipNewEdge { Free, Border, Exists };
  FlipNewEdge FlipEdgeRefusal(Slot c, Slot d, size_t bound) const;

  double Length(Edge edge) const;
  MetricMeasures Shape(Vertices vertices) const;
  double Margin(Vertices vertices) const;
  void ReportHandoverSurface(const StateSurfaceGeometry&, int rank, unsigned stage) const noexcept;
  void Check() const;
  void WriteBack(Owned& owned, IdSequence& ids) const;

  Refusal ReplaceCells(const std::vector<Slot>& old, const std::vector<Vertices>& fresh, uint32_t stamp);
  Refusal Collapse(Edge edge, uint32_t stamp, PassStats& stats, bool apply = true);
  Refusal Split(Edge edge, Slot seed, IdSequence& point_ids, uint32_t stamp, size_t cell_limit, PassStats& stats);
  SurfaceRefusal SplitSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, IdSequence& point_ids,
                              uint32_t stamp, size_t cell_limit, SurfaceCounters& stats, bool progress_test,
                              bool report = true, std::string* near_row = nullptr, double metric_floor = 0,
                              ContactContext* contact = nullptr, double fraction = 0.5);
  SurfaceCollapseRefusal CollapseSurface(
      Edge edge, Slot seed, SurfaceGeometry& geometry, uint32_t stamp, SurfaceCounters& counters, bool report,
      const std::function<void(const SU2Native3D::SurfaceFace&)>& sink = {}, ContactContext* contact = nullptr);
  Refusal RemoveEdge(Edge edge, Slot seed, uint32_t stamp, size_t cell_limit, PassStats& stats);
  Refusal SwapFace(Slot cell, unsigned face, uint32_t stamp, size_t cell_limit, PassStats& stats);
  Refusal MovePoint(Slot point, IdSequence& ids, uint32_t stamp, PassStats& stats, bool* exact_refusal = nullptr);

  size_t CollapseSweeps(PassStats& stats);
  void LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  void QualityWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  void CapWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  static double TrialLength(const PointRow& a, const PointRow& b);
  PassStats RunPass(IdSequence& point_ids, size_t cell_limit, bool report, CoreOptions options = {},
                    SurfaceGeometry* surface = nullptr, RemoteSurface* remote = nullptr);
  // exchange (SURF1A, plan 2.2b): when set, the closure pass calls it once on every rank after its surface flips,
  // with the live flip cells and whether the flips threw (the failure is rethrown after the call); the rest of the
  // pass uses the cell limit that it returns.
  PassStats RunPass(IdSequence& point_ids, size_t cell_limit, PassStats stats, CoreOptions options = {},
                    SurfaceGeometry* surface = nullptr, RemoteSurface* remote = nullptr,
                    const FlipExchange* exchange = nullptr);

  static size_t ArrayBytes(size_t cells);
  static size_t SurfaceArrayBytes(size_t cells, bool error_table = false, bool contact_index = false);
  static const size_t BytesPerCell;
  /*! ZR1 2.1: the bytes one patch holds in the adapter (scope) and with the optimizer's coupled window (reserve). */
  static size_t PatchScopeBytes();
  static size_t PatchReserveBytes();

 private:
  friend struct SurfaceFixtureAccess;
  friend class PatchRepair;
  friend class SurfaceFlipSweep;
  struct PhysicalFace {
    Slot cell;
    unsigned face;
  };
  using SurfaceEdgeSet = std::set<SU2Native3D::Edge>;
  using SurfaceChords = std::map<SU2Native3D::Edge, std::optional<double>>;
  using SurfaceErrors = std::map<SU2Native3D::Edge, double>;
  struct DistanceChoice {
    Edge edge;
    bool feature_chord;
    std::optional<SurfaceRemaining> reason;
    size_t steps = 0;
  };
  struct DistancePath {
    Edge edge;
    size_t steps;
    bool locked;
  };
  struct ReplacedFace {
    Slot cell;
    unsigned face;
    // Replace each present end with m. A parent already containing m has no child.
    Slot a, b, m;
  };
  struct Ring {
    std::vector<Slot> cells;
    bool surface = false, border = false, oversize = false;
    bool Closed() const { return !cells.empty() && !surface && !border && !oversize; }
  };

  struct Link {
    int32_t cell = Border;
    unsigned face = 0;
    bool fresh = false;
  };

  struct FreshCell {
    Vertices vertices;
    std::array<Link, 4> links{};
    std::array<FacetBinding, 4> bindings{};
  };

  struct Plan {
    std::vector<Slot> old;
    std::vector<FreshCell> fresh;
    Refusal refusal = Refusal::Ineligible;
    double score = 0;
    double shortest = std::numeric_limits<double>::infinity();
    bool Accepted() const { return refusal == Refusal::None; }
  };

  struct SurfaceCollapseTrial {
    Plan plan;
    std::vector<SU2Native3D::SurfaceFace> children;
    std::vector<std::array<double, 3>> child_edge_lens;
    std::vector<Vertices> outward_caps;
    double reverse_max = 0;
    SurfaceCollapseRefusal refusal = SurfaceCollapseRefusal::None;
    unsigned failure_order = 0;
    bool short_metric = false;
  };

  void BuildFaces(bool allow_border);
  bool Positive(Vertices vertices) const;
  bool FloatPositive(Vertices vertices) const;
  bool TrialPositive(Vertices vertices) const;
  bool ExactlyPositive(const Plan& plan) const;
  double EuclideanTetRatio(Vertices vertices) const;
  static bool TrialEdgeShorter(const PointRow& a, const PointRow& b, double limit);
  bool Blocked(Vertices vertices) const;
  bool Blocked(const std::vector<Slot>& cells) const;
  Edge ById(Edge edge) const;
  std::array<Id, 4> Key(Vertices vertices) const;
  std::vector<Slot> Star(Slot point) const;
  Ring EdgeRing(Edge edge, Slot seed, size_t limit = SIZE_MAX) const;
  std::vector<PhysicalFace> SurfaceParents(Edge edge, const Ring& ring) const;
  std::vector<Slot> OrderedRim(Edge edge, const Ring& ring) const;
  bool CanCollapse(Slot point) const;
  bool Fits(size_t old, size_t fresh, size_t cell_limit) const;
  double Worst(const std::vector<Slot>& cells) const;
  bool EditableVolumeCavity(const std::vector<Slot>& old) const;
  std::set<Edge> VolumeEdges(const std::vector<Slot>& cells) const;
  std::optional<double> ImprovedVolumeMargin(const std::vector<Slot>& old, const std::vector<Vertices>& fresh,
                                             const std::set<Edge>& edges, double worst_old, size_t cell_limit) const;
  bool SplitInside(Slot seed, IdSequence& point_ids, size_t cell_limit);
  bool CollapseNear(Slot seed, size_t cell_limit);
  void RepairRounds(IdSequence& point_ids, size_t cell_limit, PassStats& stats);

  // `physical` (ZR1 2.6a): the oriented faces with bindings that replace every physical face of the cavity.
  Plan Prepare(const std::vector<Slot>& old, const std::vector<Vertices>& fresh,
               const std::vector<ReplacedFace>& replaced = {},
               const std::vector<std::pair<Face, FacetBinding>>* physical = nullptr) const;
  void PatchWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                 RemoteSurface* remote);
  bool WallPlacementWithin(const std::vector<Face>& before, Slot to, double limit) const;
  bool WallFanWithin(Slot center, const std::vector<Face>& old, const std::vector<Face>& wall, double limit) const;
  size_t CADPatchWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                      RemoteSurface* remote, const CADWallTargets* targets = nullptr);
  // The contact screen of a replacement before its commit (the patch rung's screen, shared with the SURF1A flips): true
  // when a fresh cell meets another fresh cell or a kept local cell (`index`, when the step built one) or a remote
  // physical-face owner (`remote`, when gathered). The pass-end verifier stays the contact gate.
  // exchange_contacts (SURF1A 2.2b, print-only, report only): counts a touch that only rows of the flip exchange
  // cause (the rev-3 screen would have passed it).
  bool FreshCellsTouch(const std::vector<Vertices>& fresh, const std::vector<Slot>& replaced, LocalContactIndex* index,
                       RemoteSurface* remote, SurfaceCounters& counters, bool report,
                       size_t* exchange_contacts = nullptr) const;
  Plan CADSplitPlan(const Ring& ring, const std::vector<ReplacedFace>& replaced, SurfaceGeometry& geometry,
                    size_t cell_limit) const;
  Plan CollapsePlan(Slot remove, Slot keep) const;
  void MeasureCollapse(Plan& plan, Slot keep, const std::vector<Slot>& incident, double longest_child = 0.) const;
  static double SmallestAltitude(Point a, Point b, Point c);
  SurfaceCollapseTrial PrepareSurfaceCollapse(Edge direction, const Ring& ring,
                                              const std::vector<PhysicalFace>& parents,
                                              const SurfaceGeometry& geometry) const;
  Plan RemoveEdgePlan(Edge edge, Slot seed, size_t cell_limit) const;
  Plan SwapFacePlan(Slot cell, unsigned face, size_t cell_limit) const;
  std::vector<Slot> Commit(const Plan& plan, uint32_t stamp);
  void MarkChanged(CellRow& row, uint32_t stamp);
  int32_t SaveBindings(const std::array<FacetBinding, 4>& binding);
  size_t SplitSweeps(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  // PORT1A: the split sweeps of the closure pass, then (with report) the print-only count of the long edges left.
  void Port1Splits(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  // SURF1A: the surface flip sweep of the closure pass (CNativeLocalCore3DSurfaceFlips.inc); returns the live cells
  // that the flips made. `wedge_bound`: the agreed largest wedge of the pass start (rev 8; the bound D is the larger
  // of it and the largest marker tolerance).
  std::vector<SU2Native3D::Cell> SurfaceFlips(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats,
                                              RemoteSurface* remote, double wedge_bound);
  // SURF1A rev 8: this rank's largest wedge height over the long surface edges that two physical faces hold.
  double SurfaceFlipWedge() const;
  size_t SurfaceFlipStage(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats, RemoteSurface* remote,
                          const FlipExchange* exchange);
  // Opt-in quality-driven 2D surface edge-swap (CNativeLocalCore3DSurfaceFlips.inc); rank-local, returns flips made.
  size_t SurfaceQualitySwaps(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats, RemoteSurface* remote);
  std::vector<PhysicalFace> PhysicalFaces() const;
  SU2Native3D::SurfaceFace SurfaceFaceAt(PhysicalFace face) const;
  std::pair<Edge, double> LongestSurfaceEdge(const std::array<Edge, 3>& edges) const;
  Edge LongestSurfaceEdge(PhysicalFace face) const;
  static double Length(const PointRow& a, const PointRow& b);
  bool DistanceMetricTooShort(Edge edge, PassStats& stats) const;
  std::pair<Edge, double> ChosenSurfaceEdge(PhysicalFace face, const SurfaceErrors& errors) const;
  DistancePath FollowDistancePath(Edge edge, PhysicalFace face, const SurfaceGeometry& geometry,
                                  const SurfaceEdgeSet& refused,
                                  const SurfaceEdgeSet& border, const SurfaceErrors& errors, double floor,
                                  size_t face_count, bool check_first, PassStats& stats) const;
  double SurfaceChordLimit(Edge edge, Slot seed, const SurfaceGeometry& geometry, double strict) const;
  DistanceChoice ChooseDistanceEdge(PhysicalFace face, const SurfaceGeometry& geometry, double limit,
                                    const SurfaceChords& chords, const SurfaceEdgeSet& refused,
                                    const SurfaceEdgeSet& border, const SurfaceErrors& errors, size_t face_count,
                                    PassStats& stats) const;
  void WriteSurfaceNear(Edge edge, Slot slot, const SurfaceGeometry& geometry,
                        const std::array<SU2Native3D::SurfaceFace, 2>& old_faces, bool feature,
                        std::string& row) const noexcept;
  enum class LengthChoice { Split, Wait, Locked };
  // `ring_limit` bounds the ring of each longer neighbour edge (SURF1A); a ring that reaches it counts as locked and
  // sets `*truncated`. The split callers keep the unbounded default.
  LengthChoice ChooseLengthEdge(Edge edge, const Ring& ring, const SurfaceEdgeSet& refused,
                                const SurfaceEdgeSet& border, const SurfaceEdgeSet& neighbor_locked,
                                size_t ring_limit = SIZE_MAX, bool* truncated = nullptr) const;
  void SurfaceLength(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  void SurfaceDistance(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                       const std::set<Slot>* restrict_verts = nullptr);
  void SurfaceCollapseWork(SurfaceGeometry& geometry, PassStats& stats, RemoteSurface* remote = nullptr);
  void SurfaceWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                   RemoteSurface* remote);
  void MarkUnresolved();
  bool QualitySweep(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  bool FlatCap(Slot cell, std::array<unsigned, 2>* physical = nullptr) const;
  size_t PhysicalFaceCount(Slot cell) const;
  bool CapSweep(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  CapOutcome SplitCap(Slot cell, IdSequence& point_ids, size_t cell_limit, PassStats& stats, bool dry);
  struct BoundaryRow {
    std::array<Id, 3> face;
    int32_t kind;
    FacetBinding binding;
  };
  std::vector<BoundaryRow> BoundarySignature() const;
  void ReportResult(PassStats& stats) const;
  void RememberWorkPoints(const Plan& plan);
  std::vector<EdgeUse> NextEdges(const std::vector<Edge>& deferred);

  struct FrozenPoint {
    Slot slot;
    Node node;
    Tensor tensor;
  };

  std::vector<PointRow> points_;
  std::vector<CellRow> cells_;
  std::vector<std::array<FacetBinding, 4>> bindings_;
  std::vector<Slot> free_cells_, free_points_, free_bindings_;
  std::vector<Id> erased_ids_;
  std::vector<FrozenPoint> frozen_;
  size_t live_cells_ = 0;
  uint32_t sweep_ = 0;
  bool allow_border_;
  CoreOptions options_;
  uint64_t change_ = 1;
  std::map<std::array<Id, 2>, uint64_t> collapse_refusals_;
  struct CADDefectCandidate {
    Slot cell = NoSlot;
    unsigned face = 0;
    int fid = -1;
    double err = 0.0;
    double tol = 0.0;
    double area = 0.0;
    SurfaceRefusal refusal = SurfaceRefusal::None;
  };
  bool cad_candidates_populated_ = false;
  std::vector<CADDefectCandidate> cad_defect_candidates_;
  std::set<uint64_t> cad_patch_memo_;
  std::set<Slot> cad_modified_verts_;
  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
};
}  // namespace SU2NativeLocal3D
