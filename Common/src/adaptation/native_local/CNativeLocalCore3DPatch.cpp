/*!
 * \file CNativeLocalCore3DPatch.cpp
 * \brief Patch repair of off-surface and bad boundary cells with the engine optimizer (design ZR1).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 *
 * Single core edits judged alone cannot remove the cells whose physical face lies off the curved reference; the
 * engine removes them with its patch optimizer, mostly through a coupled boundary step. This step ports that repair
 * into the core: for each cell with an off-surface physical face, and then for each bad cell with a free surface
 * vertex, it copies a small patch, runs the engine optimizer on the copy (surface moves on the curved reference) and
 * installs the result only if the WHOLE patch is better under the core's measures and passes every check of the
 * engine's own patch caller and of the core. A refused patch leaves the core mesh, the surface geometry and the
 * certificates as they were.
 *
 * Each patch runs in three stages:
 *   A (pure)            copy, optimize, export, relabel, interface check, point staging and the core's checks;
 *   B (geometry trial)  publish the new surface points in an undoable trial and screen the new faces;
 *   C (commit)          keep the trial and replace the cells; no refusal after this point.
 */
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../include/adaptation/CNativeOptimize3D.hpp"
#include "../../../include/adaptation/CNativeEngine3D.hpp"
#include "../../../include/adaptation/CNativeCavity3D.hpp"
#include "../../../include/adaptation/CNativeCurvedReference.hpp"
#include "../../../include/adaptation/CNativeMetricTransport3D.hpp"

#include <unistd.h>

#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <queue>
#include <new>
#include <optional>
#include <ostream>
#include <set>
#include <stdexcept>
#include <tuple>
#include <typeinfo>

namespace SU2NativeLocal3D {
namespace {
namespace cert = SU2Native3D::geometry_certificates;
using SU2Native3D::Cell;
using SU2NativeGeometry::BoundaryCoverage;
using SU2NativeGeometry::EdgeTrace;
using SU2NativeGeometry::ExactBary;
using SU2NativeGeometry::ExactRatio;
using transfer_memory::Add;
using transfer_memory::Mul;
using Ids = std::array<Id, 3>;

// ---- Allocation failure (ZR1 2.6 step 8) -------------------------------------------------------------------------

/*! Ends the job at once with a named reason. It allocates nothing, so it is safe inside a failed operator new, and
 *  no catch block can turn the failure into a refused candidate or a cached score. */
[[noreturn]] void PatchAllocationFailure() {
  static const char line[] = "NATIVE3D_LOCAL_PATCH_ABORT reason=allocation_failure\n";
  const auto written = ::write(2, line, sizeof(line) - 1);
  (void)written;
#ifdef HAVE_MPI
  int initialized = 0;
  MPI_Initialized(&initialized);
  if (initialized) MPI_Abort(MPI_COMM_WORLD, 3);
#endif
  std::abort();
}

void PatchAllocationHandler() { PatchAllocationFailure(); }

/*! Installs the abort handler for operator new for one patch step. The ranks are single-threaded (OMP 1). */
class AllocationGuard {
 public:
  AllocationGuard() : previous_(std::set_new_handler(&PatchAllocationHandler)) {}
  ~AllocationGuard() { std::set_new_handler(previous_); }
  AllocationGuard(const AllocationGuard&) = delete;
  AllocationGuard& operator=(const AllocationGuard&) = delete;

 private:
  std::new_handler previous_;
};

// ---- Exception classes (ZR1 2.6 step 8) --------------------------------------------------------------------------

/*! Runs one geometry or optimizer call. Returns false when it threw a candidate refusal; rethrows the FATAL classes:
 *  an admission denial (std::length_error), an optimizer reservation invariant (exactly std::logic_error) and an
 *  explicit std::bad_alloc (handled at the step boundary). */
template <class Call>
bool CandidateCall(Call&& call) {
  try {
    call();
    return true;
  } catch (const std::bad_alloc&) {
    throw;
  } catch (const std::length_error&) {
    throw;
  } catch (const std::exception& error) {
    if (typeid(error) == typeid(std::logic_error)) throw;
    return false;
  }
}

/*! A sticky reservation means the event's atlas work, deadline or geometry failed: the core step fails. */
void CheckReservation(const SU2Native3D::PlanarReference& context) {
  const auto* reservation = context.AtlasReservation();
  if (!reservation) return;
  if (reservation->work_exhausted || reservation->time_exhausted || !reservation->geometry_failure.empty())
    throw std::length_error("Native local patch exhausted the surface geometry reservation.");
}

// ---- Faces, traces and the region hash -----------------------------------------------------------------------------

/*! The oriented face rotated to start at its least id (ZR1-17), so a face gives the same samples in any cell order. */
SurfaceFace Rotated(SurfaceFace face) {
  std::rotate(face.v.begin(), std::min_element(face.v.begin(), face.v.end()), face.v.end());
  return face;
}

std::array<double, 4> SampleLimits(double base_allowed, double geom_angle_deg,
                                   const std::array<Point, 3>* corners) {
  if (geom_angle_deg <= 0.0 || !corners) return {base_allowed, base_allowed, base_allowed, base_allowed};
  const double tan_quarter = 0.5 * std::tan(0.25 * std::min(geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0);
  std::array<double, 4> limits{};
  double min_len = std::numeric_limits<double>::infinity();
  for (size_t k = 0; k < 3; ++k) {
    const Point& a = (*corners)[k];
    const Point& b = (*corners)[(k + 1) % 3];
    const double len = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    min_len = std::min(min_len, len);
    limits[k + 1] = std::max(base_allowed, len * tan_quarter);
  }
  limits[0] = std::max(base_allowed, min_len * tan_quarter);
  return limits;
}

bool OffSurface(SurfaceGeometry& geometry, const SurfaceFace& face, double geom_angle_deg = 0.0,
                const std::array<Point, 3>* corners = nullptr) {
  const auto samples = geometry.Samples(face);
  const double allowed = geometry.Limit(face);
  if (geom_angle_deg <= 0.0 || !corners)
    return std::any_of(samples.distances.begin(), samples.distances.end(), [&](double d) { return !(d <= allowed); });
  const auto limits = SampleLimits(allowed, geom_angle_deg, corners);
  for (size_t k = 0; k < 4; ++k)
    if (!(samples.distances[k] <= limits[k])) return true;
  return false;
}

/*! QC1 2.3c: the largest sampled distance above the core limit (0 when every sample is inside; a sample that is not
 *  a number counts as infinite). The same samples decide OffSurface, so a face is off exactly when this is above 0. */
double SampledExcess(SurfaceGeometry& geometry, const SurfaceFace& face, double geom_angle_deg = 0.0,
                     const std::array<Point, 3>* corners = nullptr) {
  const auto samples = geometry.Samples(face);
  const double allowed = geometry.Limit(face);
  const auto limits = SampleLimits(allowed, geom_angle_deg, corners);
  double excess = 0;
  for (size_t k = 0; k < 4; ++k) {
    const double d = samples.distances[k];
    if (!(d <= limits[k])) excess = std::max(excess, std::isfinite(d) ? d - limits[k] : HUGE_VAL);
  }
  return excess;
}

SurfaceEdge EdgeOf(Id a, Id b) { return {std::min(a, b), std::max(a, b)}; }

bool SameRatio(const ExactRatio& a, const ExactRatio& b) {
  return a.negative == b.negative && a.numerator == b.numerator && a.denominator == b.denominator;
}

bool SameBary(const ExactBary& a, const ExactBary& b) { return SameRatio(a.u, b.u) && SameRatio(a.v, b.v); }

/*! Byte-for-byte equal traces, or both absent. */
bool SameTrace(const EdgeTrace* a, const EdgeTrace* b) {
  if (!a || !b) return !a && !b;
  if (a->pieces.size() != b->pieces.size()) return false;
  for (size_t i = 0; i < a->pieces.size(); ++i) {
    const auto& x = a->pieces[i];
    const auto& y = b->pieces[i];
    if (x.facet != y.facet || !SameBary(x.first, y.first) || !SameBary(x.last, y.last) || !SameRatio(x.end, y.end))
      return false;
  }
  return true;
}

/*! FNV-1a 64 over the bytes of the ids. */
uint64_t Fnv1a(uint64_t hash, Id id) {
  for (unsigned byte = 0; byte < sizeof(Id); ++byte) {
    hash ^= (id >> (8 * byte)) & 0xff;
    hash *= 1099511628211ULL;
  }
  return hash;
}

/*! Refusals that a later attempt on the same region would repeat (ZR1 2.8). Resource refusals are not remembered. */
bool Remembered(PatchRefusal refusal) {
  switch (refusal) {
    case PatchRefusal::NoChange: case PatchRefusal::Interface: case PatchRefusal::Traces:
    case PatchRefusal::RemovedFixed: case PatchRefusal::Long: case PatchRefusal::Prepare: case PatchRefusal::Exact:
    case PatchRefusal::Contact: case PatchRefusal::Geometry: case PatchRefusal::NoGain: case PatchRefusal::WorseBad:
    case PatchRefusal::SubError:
      return true;
    default:
      return false;
  }
}

template <class T>
bool Contains(const std::vector<T>& rows, const T& value) {
  return std::find(rows.begin(), rows.end(), value) != rows.end();
}

size_t Checked(size_t bytes) {
  if (bytes == SIZE_MAX) throw std::length_error("Native local patch byte model overflows.");
  return bytes;
}
}  // namespace

// ---- The patch step ----------------------------------------------------------------------------------------------

/*! Runs the patch step of one pass on one mesh (ZR1 2.5, 2.6). A friend of Mesh. */
class PatchRepair {
 public:
  PatchRepair(Mesh& mesh, SurfaceGeometry& geometry, IdSequence& ids, size_t cell_limit, PassStats& stats,
              RemoteSurface* remote, const CADWallTargets* targets = nullptr)
      : mesh_(mesh), geometry_(geometry), ids_(ids), cell_limit_(cell_limit), stats_(stats), counts_(stats.patch),
        remote_(remote), targets_(targets), report_(stats.report) {}

  template <class Accept>
  static bool FillCADRegion(const Mesh& mesh, SurfaceGeometry& geometry, const std::set<Slot>& core,
                            const std::map<Ids, Id>& replaced, const std::vector<SurfaceFace>& wall,
                            const SurfaceEdge* remove, double minimum_ratio, const Node* inserted, Accept accept,
                            Slot drop = NoSlot, bool preserve_metric = false);

  void Run();
  size_t ImproveBLWall(const std::function<bool(Id)>& wall_marker);
  bool ImproveWallFan(Slot center, const std::function<bool(Id)>& wall_marker, bool place);
  size_t RunCADPatches();
  size_t RunCADMultiApexReconnection(const std::vector<Slot>& standalone_defect_cells);

  static size_t StagingBytes();
  static size_t ScopeBytes() {
    constexpr auto cells = SU2Native3D::MaximumReplacementCells;
    return Checked(Add(Mul(cells, 8192), Mul(Mul(8, cells), 64), StagingBytes()));
  }
  static size_t ReserveBytes() {
    return Checked(Add(ScopeBytes(), Mul(Mul(2, SU2Native3D::MaximumReplacementCells), 8192)));
  }

 private:
  /*! One seed row (ZR1 2.5 step 1): off-surface cells (class A) before bad surface cells (class B). */
  struct Seed {
    bool bad;
    std::array<Id, 4> key;
    Slot cell;
    bool operator<(const Seed& other) const {
      return std::tie(bad, key, cell) < std::tie(other.bad, other.key, other.cell);
    }
  };

  /*! A physical face of the old patch or of the result, by rotated global ids and binding (the same-face rule). */
  struct SkinFace {
    Ids ids;
    FacetBinding binding;
    bool off = false;
    double excess = 0;  // QC1 2.3c (closure pass only): SampledExcess of an old face
    bool Same(const SkinFace& other) const {
      return ids == other.ids && binding.present == other.binding.present && binding.facet == other.binding.facet;
    }
  };

  /*! A new surface point to publish: its exported parameters with the real id. */
  using NewPoint = BoundaryPoint;

  /*! The state of one patch from its region to its commit. */
  struct Attempt {
    // Stage A: the copy and the optimizer result.
    std::vector<Slot> region;
    uint64_t hash = 0;
    SU2Native3D::Owned local;
    SU2Native3D::Patch input, proposal;
    std::vector<SU2Native3D::DonorCell> donors;
    std::vector<SkinFace> old_faces, final_faces;
    std::set<Id> old_skin;
    size_t off_before = 0, bad_before = 0, off_after = 0, bad_after = 0;
    PatchDecision decision;
    SU2Native3D::OptimizeReport report;
    // Relabel and staging.
    std::map<Id, Id> real;  // temporary id -> real id
    std::map<Id, Tensor> tensors;  // real id of a new point -> its sampled tensor
    std::set<Id> live_skin;  // real ids on the final physical faces
    std::vector<NewPoint> publish;
    std::vector<Vertices> fresh;
    std::vector<std::pair<Face, FacetBinding>> physical;
    Mesh::Plan plan;
    bool skin_changed = false;
    // QC1 2.5: an optimizer patch, or a surface rung (one surface edge flip or one surface-vertex move).
    enum class Kind { Optimizer, Flip, Move, Wall } kind = Kind::Optimizer;
  };

  /*! Undoes a refused patch: the open geometry trial, the certificate pushes of the trial and the staged point rows
   *  (ZR1 2.6 steps 13 and 17). Every refusal and exception before the commit boundary closes it; the commit releases
   *  it. Its undo never allocates. */
  class Transaction {
   public:
    Transaction(Mesh& mesh, SurfaceGeometry& geometry) : mesh_(mesh), geometry_(geometry) {}
    ~Transaction() { Undo(); }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void OpenPoints() {
      points_open_ = true;
      points_before_ = mesh_.points_.size();
    }
    /*! Stages one point row: a retired slot first (last first, as Split does), else an appended row. */
    Slot Stage(const PointRow& row) {
      auto& points = mesh_.points_;
      if (!mesh_.free_points_.empty()) {
        const auto slot = mesh_.free_points_.back();
        mesh_.free_points_.pop_back();
        taken_.push_back({slot, points[slot]});
        points[slot] = row;
        return slot;
      }
      if (points.size() == NoSlot) throw std::length_error("Too many native local core points.");
      points.push_back(row);
      return static_cast<Slot>(points.size() - 1);
    }
    void OpenTrial(size_t points) {
      events_ = cert::active;
      certificate_start_ = events_ ? events_->core.size() : 0;
      geometry_.ReserveTrial(points);
      geometry_.BeginTrial();
      trial_open_ = true;
    }
    /*! The commit boundary: the trial is kept and the taken slots are consumed. */
    void Keep() {
      trial_open_ = false;
      geometry_.EndTrial(true);
      points_open_ = false;
      taken_.clear();
    }
    void Undo() noexcept {
      if (trial_open_) {
        trial_open_ = false;
        try {
          geometry_.EndTrial(false);
        } catch (...) {
        }
        if (events_ && events_->core.size() > certificate_start_) events_->core.resize(certificate_start_);
      }
      if (!points_open_) return;
      points_open_ = false;
      // Restore each taken slot's row and return the slots in their original order; then drop appended rows.
      for (auto entry = taken_.rbegin(); entry != taken_.rend(); ++entry) {
        mesh_.points_[entry->first] = entry->second;
        mesh_.free_points_.push_back(entry->first);
      }
      taken_.clear();
      mesh_.points_.erase(mesh_.points_.begin() + points_before_, mesh_.points_.end());
    }

   private:
    Mesh& mesh_;
    SurfaceGeometry& geometry_;
    std::vector<std::pair<Slot, PointRow>> taken_;
    size_t points_before_ = 0, certificate_start_ = 0;
    cert::Event* events_ = nullptr;
    bool points_open_ = false, trial_open_ = false;
  };

  std::vector<Seed> Seeds();
  bool HasOffFace(Slot cell);
  bool BadSurfaceCell(Slot cell) const;
  bool Holds(const Seed& seed);
  void Count(PatchRefusal refusal, const Attempt& patch);

  PatchRefusal Repair(Slot seed);
  bool Region(Slot seed, std::vector<Slot>& region) const;
  bool CollectStars(const std::vector<Slot>& points, size_t bound, std::vector<Slot>& region) const;
  uint64_t Hash(const std::vector<Slot>& region) const;
  size_t LiveBytes() const;

  // Stage A.
  PatchRefusal Copy(Attempt& patch);
  std::set<Id> Frozen(const Attempt& patch) const;
  PatchRefusal Optimize(Attempt& patch);
  PatchRefusal Propose(Attempt& patch, const SU2Native3D::PlanarReference& context);
  PatchRefusal FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context);
  // The decision rules of one attempt (QC1 2.3c, 2.3b, 2.5).
  bool FarRule(const Attempt& patch) const {
    return mesh_.options_.closure || patch.kind != Attempt::Kind::Optimizer;
  }
  bool DebtRule(const Attempt& patch) const {
    return mesh_.options_.closure && patch.kind == Attempt::Kind::Optimizer;
  }
  // Surface rungs (QC1 2.5, CNativeLocalCore3DPatchRungs.inc).
  bool FlipRung(Slot seed);
  bool MoveRung(Slot seed);
  PatchRefusal RepairRung(Attempt& patch, const std::function<PatchRefusal(Attempt&)>& propose);
  PatchRefusal ProposeFlip(Attempt& patch, Id a, Id b, Id c, Id d, unsigned fan);
  PatchRefusal WallGain(const Attempt& patch) const;
  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
  void StageSurfaceCells(Attempt& patch, Transaction& transaction);
  bool ExportFits(const Attempt& patch, const SU2Native3D::PlanarReference& context) const;
  PatchRefusal Relabel(Attempt& patch);
  PatchRefusal CommitCADReconnection(const std::vector<Slot>& region, std::vector<Cell> cells,
                                     std::vector<SurfaceFace> surface, Slot drop = NoSlot);
  bool FillCADWall(const std::set<Slot>& core, const std::map<Ids, Id>& replaced, const std::vector<SurfaceFace>& wall,
                   size_t& max_in, size_t& max_out, const SurfaceEdge* remove = nullptr, double minimum_ratio = 0.,
                   Slot drop = NoSlot, bool preserve_metric = false);
  bool RecoverCADDisk(Slot u, Slot v, Id facet, double tol, std::set<SurfaceEdge>& visited, size_t* projections,
                      size_t& max_in, size_t& max_out, size_t& attempts, const Ids* isolated = nullptr);
  PatchRefusal Interface(Attempt& patch) const;
  void StageCells(Attempt& patch, Transaction& transaction);
  PatchRefusal Screen(Attempt& patch);
  bool RemovesFixedPoint(const Attempt& patch, Slot drop = NoSlot) const;
  bool AddsLongEdge(const Attempt& patch) const;
  double Debt(const std::vector<Vertices>& cells) const;
  void FinalFaces(Attempt& patch) const;
  // Stage B and C.
  PatchRefusal Trial(Attempt& patch, Transaction& transaction);
  void Install(Attempt& patch, Transaction& transaction);
  void UpdateSurfaceRows(const Attempt& patch, const std::set<Slot>& fixed_before);

  Mesh& mesh_;
  SurfaceGeometry& geometry_;
  IdSequence& ids_;
  size_t cell_limit_;
  PassStats& stats_;
  PatchCounters& counts_;
  RemoteSurface* remote_;
  const CADWallTargets* targets_;
  bool report_;
  std::optional<LocalContactIndex> index_;
  std::optional<ContactContext> contact_;
};

size_t PatchRepair::StagingBytes() {
  // Point rows and frozen rows of up to four new points per cell, the copied and staged cells with their faces, the
  // trial journal and pending rows, and the input trace copy and retained proposal coverage (each bounded by the cap).
  constexpr auto cells = PatchMaximumCells;
  const auto per_point = Add(sizeof(PointRow), sizeof(Mesh::FrozenPoint));
  const auto per_cell = Add(sizeof(OwnedCell), sizeof(DonorCell), sizeof(Vertices),
                            Mul(4, Add(sizeof(Face), sizeof(FacetBinding))));
  return Checked(Add(Mul(Mul(4, cells), per_point), Mul(cells, per_cell),
                     Mul(Mul(2 * 4, cells), sizeof(SurfaceTrialStep)), Mul(2, PatchTraceBytes)));
}

size_t Mesh::PatchScopeBytes() { return PatchRepair::ScopeBytes(); }
size_t Mesh::PatchReserveBytes() { return PatchRepair::ReserveBytes(); }

void Mesh::PatchWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                     RemoteSurface* remote) {
  // The allocation guard covers the whole step: the seed list, the contact index and every patch.
  const AllocationGuard guard;
  try {
    PatchRepair(*this, geometry, point_ids, cell_limit, stats, remote).Run();
  } catch (const std::bad_alloc&) {
    PatchAllocationFailure();  // An explicit bad_alloc never reaches the pass catch and its string formatting.
  }
}

// The patch step's allocation abort for a collective window outside it (SURF1A plan 2.2b): the same handler and the
// same abort as AllocationGuard and PatchWork above.
void AllocationAbort() { PatchAllocationFailure(); }

ScopedAllocationAbort::ScopedAllocationAbort() : previous_(std::set_new_handler(&PatchAllocationHandler)) {}

ScopedAllocationAbort::~ScopedAllocationAbort() { std::set_new_handler(previous_); }

// ---- Seeds (ZR1 2.5) -----------------------------------------------------------------------------------------------

void PatchRepair::Run() {
  ++mesh_.sweep_;
  const auto seeds = Seeds();
  // One contact index for the step, as the surface collapse step builds it; the pass's contact admission covers it.
  if (mesh_.options_.outward_collapses) {
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
    contact_.emplace(ContactContext{*index_, remote_});
  }
  size_t attempts = 0;
  if (report_) {
    counts_.closure = mesh_.options_.closure;
    counts_.rungs = mesh_.options_.surface_rungs;
  }
  for (auto seed = seeds.begin(); seed != seeds.end(); ++seed) {
    if (!Holds(*seed)) continue;
    // Every attempt counts, including memo skips and oversized regions.
    if (attempts == (mesh_.options_.closure ? PatchClosureAttempts : PatchAttemptsPerPass)) {
      if (report_) counts_.capped += seeds.end() - seed;
      break;
    }
    ++attempts;
    if (report_) ++counts_.attempts;
    // The cheap surface rungs first (QC1 2.5); a seed that a rung repaired gets no optimizer patch.
    if (mesh_.options_.surface_rungs && (FlipRung(seed->cell) || MoveRung(seed->cell))) continue;
    if (!mesh_.options_.skip_legacy_patch_optimizer) Repair(seed->cell);
  }
}

std::vector<PatchRepair::Seed> PatchRepair::Seeds() {
  std::vector<Seed> rows;
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live) continue;
    const auto key = mesh_.Key(mesh_.cells_[cell].vertices);
    if (HasOffFace(cell)) {
      rows.push_back({false, key, cell});
      if (report_) ++counts_.seeds_off;
    } else if (BadSurfaceCell(cell)) {
      rows.push_back({true, key, cell});
      if (report_) ++counts_.seeds_bad;
    }
  }
  std::sort(rows.begin(), rows.end());
  return rows;
}

bool PatchRepair::HasOffFace(Slot cell) {
  const auto& row = mesh_.cells_[cell];
  const double geom_angle = mesh_.options_.surface_geom_angle_deg;
  for (unsigned k = 0; k < 4; ++k) {
    if (row.neighbors[k] != Physical) continue;
    const auto face = Rotated(mesh_.SurfaceFaceAt({cell, k}));
    if (geom_angle <= 0.0) {
      if (OffSurface(geometry_, face)) return true;
    } else {
      const auto f_slots = OrientedFace(row.vertices, k);
      std::array<Point, 3> corners{};
      for (size_t j = 0; j < 3; ++j) {
        for (size_t s = 0; s < 3; ++s)
          if (mesh_.points_[f_slots[s]].node.id == face.v[j]) corners[j] = mesh_.points_[f_slots[s]].node.p;
      }
      if (OffSurface(geometry_, face, geom_angle, &corners)) return true;
    }
  }
  return false;
}

bool PatchRepair::BadSurfaceCell(Slot cell) const {
  const auto& vertices = mesh_.cells_[cell].vertices;
  const bool free_surface = std::any_of(vertices.begin(), vertices.end(), [this](Slot p) {
    return mesh_.points_[p].surface && !mesh_.points_[p].border;
  });
  return free_surface && mesh_.Margin(vertices) < BadMargin;
}

bool PatchRepair::Holds(const Seed& seed) {
  // Commit recycles slots, so a stored slot must still hold the same cell, and its class must still apply.
  const auto& row = mesh_.cells_[seed.cell];
  if (!row.live || mesh_.Key(row.vertices) != seed.key) return false;
  return seed.bad ? BadSurfaceCell(seed.cell) : HasOffFace(seed.cell);
}

void PatchRepair::Count(PatchRefusal refusal, const Attempt& patch) {
  if (!report_) return;
  counts_.atlas_work += patch.report.atlas_work;
  if (refusal != PatchRefusal::None) {
    ++counts_.refused[static_cast<size_t>(refusal)];
    // Only DecidePatch sets its refusal; an entity or trial refusal leaves the decision at None.
    counts_.far_refused += refusal == PatchRefusal::Geometry && patch.decision.refusal == PatchRefusal::Geometry;
    return;
  }
  ++counts_.accepted;
  counts_.debt_accepted += patch.decision.by_debt;
  counts_.far_faces += patch.decision.tally.far_faces;
  counts_.off_before += patch.off_before;
  counts_.off_after += patch.off_after;
  counts_.bad_before += patch.bad_before;
  counts_.bad_after += patch.bad_after;
  counts_.cells += patch.region.size();
  counts_.coupled += patch.report.boundary_flips;
}

// ---- One patch (ZR1 2.6) -------------------------------------------------------------------------------------------

PatchRefusal PatchRepair::Repair(Slot seed) {
  Attempt patch;
  auto refusal = PatchRefusal::None;
  auto* memo = mesh_.options_.patch_memo;
  if (!Region(seed, patch.region)) {
    refusal = PatchRefusal::TooBig;
  } else {
    patch.hash = Hash(patch.region);
    if (memo && memo->count(patch.hash)) refusal = PatchRefusal::MemoSkip;
  }
  if (refusal != PatchRefusal::None) {
    Count(refusal, patch);
    return refusal;
  }
  // The scope charges the live core arrays and this patch from before any copy until the patch ends.
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  refusal = Copy(patch);
  if (refusal == PatchRefusal::None) refusal = Optimize(patch);
  if (refusal == PatchRefusal::None) refusal = Relabel(patch);
  if (refusal == PatchRefusal::None) refusal = Interface(patch);
  if (refusal == PatchRefusal::None) {
    transaction.OpenPoints();
    StageCells(patch, transaction);
    refusal = Screen(patch);
  }
  if (refusal == PatchRefusal::None && mesh_.options_.patch_test_refusal == 1) refusal = PatchRefusal::NoGain;
  if (refusal == PatchRefusal::None) refusal = Trial(patch, transaction);
  if (refusal == PatchRefusal::None) Install(patch, transaction);
  transaction.Undo();  // A refused patch leaves the mesh and the geometry as they were; a no-op after Install.
  if (memo && Remembered(refusal)) memo->insert(patch.hash);
  Count(refusal, patch);
  return refusal;
}

bool PatchRepair::Region(Slot seed, std::vector<Slot>& region) const {
  // R1: the stars of the four seed vertices, kept when the coupled boundary step can still run on it (<= 64).
  const auto& vertices = mesh_.cells_[seed].vertices;
  if (!CollectStars(std::vector<Slot>(vertices.begin(), vertices.end()), PatchSeedCells, region)) {
    // R2: only the stars of the seed's surface vertices, bounded by the replacement admission.
    std::vector<Slot> surface;
    for (auto p : vertices)
      if (mesh_.points_[p].surface) surface.push_back(p);
    if (!CollectStars(surface, PatchMaximumCells, region)) return false;
  }
  if (region.empty()) return false;
  std::sort(region.begin(), region.end());
  return true;
}

bool PatchRepair::CollectStars(const std::vector<Slot>& points, size_t bound, std::vector<Slot>& region) const {
  // The traversal stops as soon as the union exceeds its bound, so a large star is never collected.
  region.clear();
  for (auto p : points) {
    const auto start = mesh_.points_[p].incident;
    if (start == NoSlot) continue;
    std::vector<Slot> star{start};
    for (size_t i = 0; i < star.size(); ++i) {
      if (!Contains(region, star[i])) {
        region.push_back(star[i]);
        if (region.size() > bound) return false;
      }
      const auto& cell = mesh_.cells_[star[i]];
      for (unsigned k = 0; k < 4; ++k) {
        const auto n = cell.neighbors[k];
        if (cell.vertices[k] == p || n < 0) continue;
        if (!Contains(star, static_cast<Slot>(n))) star.push_back(static_cast<Slot>(n));
      }
    }
  }
  return true;
}

uint64_t PatchRepair::Hash(const std::vector<Slot>& region) const {
  std::vector<std::array<Id, 4>> keys;
  keys.reserve(region.size());
  for (auto cell : region) keys.push_back(mesh_.Key(mesh_.cells_[cell].vertices));
  std::sort(keys.begin(), keys.end());
  uint64_t hash = 1469598103934665603ULL;
  for (const auto& key : keys)
    for (auto id : key) hash = Fnv1a(hash, id);
  return hash;
}

size_t PatchRepair::LiveBytes() const {
  // The live core arrays, as the surface collapse step charges them, and this adapter's own scope.
  const auto capacity = mesh_.cells_.capacity();
  return Add(Mesh::ArrayBytes(capacity), Mesh::SurfaceArrayBytes(capacity, false), ScopeBytes());
}

// ---- Stage A: copy (steps 3 and 4) ---------------------------------------------------------------------------------

PatchRefusal PatchRepair::Copy(Attempt& patch) {
  const auto& cells = mesh_.cells_;
  const auto& points = mesh_.points_;
  for (Id index = 0; index < patch.region.size(); ++index) {
    const auto slot = patch.region[index];
    OwnedCell row;
    row.cell.id = index;
    row.physical = mesh_.Bindings(slot);
    row.sensor_present = true;
    DonorCell donor;
    donor.cell.id = index;
    for (unsigned k = 0; k < 4; ++k) {
      const auto& point = points[cells[slot].vertices[k]];
      if (point.node.id >= PatchTemporaryIds) throw std::logic_error("Native local patch point id is reserved.");
      row.cell.v[k] = donor.cell.v[k] = point.node;
      row.sensor[k] = donor.sensor[k] = point.tensor;
      if (cells[slot].neighbors[k] != Physical) continue;
      const auto face = Rotated(mesh_.SurfaceFaceAt({slot, k}));
      const double geom_angle = mesh_.options_.surface_geom_angle_deg;
      std::array<Point, 3> corners{};
      const std::array<Point, 3>* corners_ptr = nullptr;
      if (geom_angle > 0.0) {
        const auto f_slots = OrientedFace(cells[slot].vertices, k);
        for (size_t j = 0; j < 3; ++j)
          for (size_t s = 0; s < 3; ++s)
            if (points[f_slots[s]].node.id == face.v[j]) corners[j] = points[f_slots[s]].node.p;
        corners_ptr = &corners;
      }
      patch.input.surface.push_back(face);
      patch.old_faces.push_back({face.v, row.physical[k], OffSurface(geometry_, face, geom_angle, corners_ptr)});
      if (FarRule(patch)) patch.old_faces.back().excess = SampledExcess(geometry_, face, geom_angle, corners_ptr);
      patch.off_before += patch.old_faces.back().off;
      patch.old_skin.insert(face.v.begin(), face.v.end());
    }
    patch.bad_before += mesh_.Margin(cells[slot].vertices) < BadMargin;
    patch.input.cells.push_back(row.cell);
    patch.donors.push_back(donor);
    patch.local.emplace(index, row);
  }
  for (auto id : patch.old_skin) {
    const auto* parameters = geometry_.Find(id);
    if (!parameters) return PatchRefusal::Params;
    patch.input.parameters.emplace(id, *parameters);
  }
  // The deep trace payload is measured before anything is copied.
  std::set<SurfaceEdge> edges;
  for (const auto& face : patch.old_faces)
    for (unsigned k = 0; k < 3; ++k) edges.insert(EdgeOf(face.ids[k], face.ids[(k + 1) % 3]));
  size_t bytes = 0;
  for (const auto& edge : edges)
    if (const auto* trace = geometry_.FindTrace(edge)) bytes = Add(bytes, SU2Native3D::EdgeTraceBytes(*trace));
  if (bytes > PatchTraceBytes) return PatchRefusal::TracesBig;
  for (const auto& edge : edges)
    if (const auto* trace = geometry_.FindTrace(edge)) patch.input.coverage.traces.emplace(edge, *trace);
  return PatchRefusal::None;
}

std::set<Id> PatchRepair::Frozen(const Attempt& patch) const {
  // Rank-border and unresolved vertices stay, and so do surface vertices that cannot slide on a sheet.
  std::set<Id> frozen;
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices) {
      const auto& point = mesh_.points_[slot];
      const Id id = point.node.id;
      if (point.border || point.unresolved ||
          (point.surface && (geometry_.Dimension(id) != 2 || geometry_.FrozenSeamPoint(id))))
        frozen.insert(id);
    }
  return frozen;
}

// ---- Stage A: optimize and propose (steps 5 to 10) -----------------------------------------------------------------

PatchRefusal PatchRepair::Optimize(Attempt& patch) {
  // The core tensors are the composed target; the optimizer measures points and edges in them.
  const auto& donors = patch.donors;
  const SU2Native3D::RegionMetric target(
      [&donors](Point p) { return SU2Native3D::EvaluateCavitySensor(donors, p); },
      [&donors](Point a, Point b) -> long double {
        const PointRow x{{0, a}, SU2Native3D::EvaluateCavitySensor(donors, a)};
        const PointRow y{{0, b}, SU2Native3D::EvaluateCavitySensor(donors, b)};
        return Mesh::Length(x, y);
      });
  // The private context stands on the surface geometry's own reservation and on the open patch scope.
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;

  SU2Native3D::OptimizeOptions options;
  options.maximum_cells = PatchMaximumCells;  // the private mesh never exceeds the replacement bound
  options.maximum_work = PatchOptimizerWork;
  options.maximum_seconds = 0;  // no clock in a decision
  options.cache_entries = PatchCacheEntries;
  options.boundary = false;
  // Used only without a marker table; stage B enforces the core limit per face either way.
  options.surface_tolerance = geometry_.Limit();
  options.frozen_vertices = Frozen(patch);
  options.phase_scope = false;  // the core's time stays in the construction phase
  options.geometry = context.get();
  // The core runs under ValidityOnly admission, which the optimizer's coupled boundary step requires.
  Id next_node = PatchTemporaryIds, next_cell = patch.local.size();
  bool changed = false;
  const double start = report_ ? SU2_MPI::Wtime() : 0;
  const bool ran = CandidateCall([&] {
    changed = SU2Native3D::OptimizeMetricMesh(patch.local, target, next_node, next_cell, options, patch.report);
  });
  if (report_) counts_.optimizer_seconds += SU2_MPI::Wtime() - start;
  CheckReservation(*context);
  if (!ran) return PatchRefusal::SubError;
  if (patch.report.trials > PatchOptimizerWork || next_node - PatchTemporaryIds > patch.report.trials)
    throw std::logic_error("Native local patch optimizer exceeded its work or node reservation.");
  if (!changed) return PatchRefusal::NoChange;
  return Propose(patch, *context);
}

PatchRefusal PatchRepair::Propose(Attempt& patch, const SU2Native3D::PlanarReference& context) {
  // As the engine's patch caller: the optimizer's cells and faces with the old parameters and coverage overwritten
  // by the optimizer's; the coverage is moved, not copied, since the input patch is not used again.
  if (patch.local.size() > SU2Native3D::MaximumReplacementCells)
    throw std::logic_error("Native local patch optimizer exceeded its cell cap.");
  auto& proposal = patch.proposal;
  proposal.parameters = std::move(patch.input.parameters);
  for (const auto& row : patch.report.parameters) proposal.parameters.insert_or_assign(row.first, row.second);
  const Id first = patch.region.size();
  for (const auto& row : patch.local) {
    auto cell = row.second.cell;
    cell.id = first + proposal.cells.size();
    proposal.cells.push_back(cell);
    for (unsigned k = 0; k < 4; ++k) {
      if (!row.second.physical[k].present) continue;
      const auto face = OrientedFace({0, 1, 2, 3}, k);
      proposal.surface.push_back({{cell.v[face[0]].id, cell.v[face[1]].id, cell.v[face[2]].id},
                                  row.second.physical[k].facet});
    }
  }
  proposal.coverage = std::move(patch.input.coverage);
  for (auto& row : patch.report.coverage.traces)
    proposal.coverage.traces.insert_or_assign(row.first, std::move(row.second));
  for (auto& row : patch.report.coverage.faces)
    proposal.coverage.faces.insert_or_assign(row.first, std::move(row.second));
  return FinishProposal(patch, context);
}

PatchRefusal PatchRepair::FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context) {
  // The proposal's physical coverage, export preflight, the final export and the unchanged-trace rule (shared by the
  // optimizer patches and the surface rungs).
  auto& proposal = patch.proposal;
  SU2Native3D::RetainPhysicalCoverage(proposal);
  if (!ExportFits(patch, context)) return PatchRefusal::TracesBig;

  // The final context exports the live parameters and coverage of the final skin only.
  std::unique_ptr<SU2Native3D::PlanarReference> final_context;
  if (!CandidateCall([&] {
        final_context = context.PrivateParameters(proposal);
        if (final_context) final_context->ExportParameters(proposal);
      }))
    return PatchRefusal::SubError;

  // The core cannot publish trace changes: every final skin edge keeps its old trace, or has none in both.
  bool same = true;
  for (const auto& face : proposal.surface)
    for (unsigned k = 0; k < 3 && same; ++k) {
      const auto edge = EdgeOf(face.v[k], face.v[(k + 1) % 3]);
      const auto found = proposal.coverage.traces.find(edge);
      same = SameTrace(found == proposal.coverage.traces.end() ? nullptr : &found->second, geometry_.FindTrace(edge));
    }
  // The proposal coverage is released before stage B; the contexts are released on return.
  proposal.coverage.traces.clear();
  proposal.coverage.faces.clear();
  BoundaryCoverage().traces.swap(proposal.coverage.traces);
  return same ? PatchRefusal::None : PatchRefusal::Traces;
}

bool PatchRepair::ExportFits(const Attempt& patch, const SU2Native3D::PlanarReference& context) const {
  // Export preflight (ZR1-03): the coverage the proposal will hold after the export. The records already present
  // count with their map rows; a final edge without a record gets the accepted state's record, read in place. The
  // context's private coverage is the input patch coverage, all of whose final-skin records are in the proposal,
  // and an entity state holds no face records, so no other record can be added.
  const auto& proposal = patch.proposal;
  size_t bytes = SU2Native3D::BoundaryCoverageBytes(proposal.coverage);
  const auto* accepted = context.Parameters();
  if (accepted) {
    std::set<SurfaceEdge> edges;
    for (const auto& face : proposal.surface)
      for (unsigned k = 0; k < 3; ++k) edges.insert(EdgeOf(face.v[k], face.v[(k + 1) % 3]));
    for (const auto& edge : edges) {
      if (proposal.coverage.traces.count(edge)) continue;
      const auto found = accepted->Coverage().traces.find(edge);
      if (found != accepted->Coverage().traces.end()) bytes = Add(bytes, SU2Native3D::EdgeTraceBytes(found->second));
    }
  }
  return bytes <= PatchTraceBytes;
}

// ---- Stage A: relabel and interface (steps 11 and 12) --------------------------------------------------------------

PatchRefusal PatchRepair::Relabel(Attempt& patch) {
  // Temporary ids get real ids in ascending order; a refused patch burns them (ids stay unique, not dense).
  std::set<Id> temporary;
  for (const auto& cell : patch.proposal.cells)
    for (const auto& node : cell.v)
      if (node.id >= PatchTemporaryIds) temporary.insert(node.id);
  for (auto id : temporary) {
    const Id real = ids_.Take();
    if (real >= PatchTemporaryIds) throw std::logic_error("Native local patch real id enters the temporary range.");
    patch.real.emplace(id, real);
  }
  const auto real = [&](Id id) { return id >= PatchTemporaryIds ? patch.real.at(id) : id; };
  // New points sample the composed target as every core edit does.
  std::map<Id, Point> positions;
  for (const auto& cell : patch.proposal.cells)
    for (const auto& node : cell.v)
      if (node.id >= PatchTemporaryIds) positions.emplace(real(node.id), node.p);
  if (!CandidateCall([&] {
        for (const auto& [id, p] : positions) patch.tensors.emplace(id, SU2Native3D::EvaluateCavitySensor(patch.donors, p));
      }))
    return PatchRefusal::SubError;
  for (auto& cell : patch.proposal.cells)
    for (auto& node : cell.v) node.id = real(node.id);
  for (auto& face : patch.proposal.surface) {
    for (auto& id : face.v) {
      const Id exported = id;
      id = real(id);
      if (!patch.live_skin.insert(id).second) continue;
      // A live skin point without an association before the trial is new: publish its exported parameters.
      if (geometry_.Find(id)) continue;
      const auto parameters = patch.proposal.parameters.find(exported);
      if (parameters == patch.proposal.parameters.end())
        throw std::logic_error("Native local patch export omitted a new surface point.");
      auto point = parameters->second;
      point.node.id = id;
      patch.publish.push_back(point);
    }
  }
  return PatchRefusal::None;
}

PatchRefusal PatchRepair::Interface(Attempt& patch) const {
  // As the engine's patch caller: the old non-physical skin is fixed and the final physical faces replace the old.
  std::vector<Cell> old;
  for (const auto& cell : patch.input.cells) old.push_back(cell);
  std::set<SU2Native3D::Face> old_physical;
  for (const auto& face : patch.old_faces) {
    auto key = face.ids;
    std::sort(key.begin(), key.end());
    old_physical.insert(key);
  }
  std::map<SU2Native3D::Face, SU2Native3D::Face> expected;
  const auto add = [&expected](SU2Native3D::Face face) {
    std::rotate(face.begin(), std::min_element(face.begin(), face.end()), face.end());
    auto key = face;
    std::sort(key.begin(), key.end());
    expected.emplace(key, face);
  };
  for (const auto& face : SU2Native3D::Incidence(old).Boundary()) {
    auto key = face;
    std::sort(key.begin(), key.end());
    if (!old_physical.count(key)) expected.emplace(key, face);
  }
  for (const auto& face : patch.proposal.surface) add(face.v);
  std::vector<SU2Native3D::Face> skin;
  for (const auto& row : expected) skin.push_back(row.second);
  std::string reason;
  return SU2Native3D::ValidatePrescribedInterface(old, patch.proposal.cells, skin, reason, nullptr, PatchMaximumCells)
             ? PatchRefusal::None
             : PatchRefusal::Interface;
}

// ---- Stage A: staging and the core's checks (steps 13 and 14) ------------------------------------------------------

void PatchRepair::StageCells(Attempt& patch, Transaction& transaction) {
  std::map<Id, Slot> slot_of;
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices) slot_of.emplace(mesh_.points_[slot].node.id, slot);
  const auto slot = [&](const Node& node) {
    const auto found = slot_of.find(node.id);
    if (found != slot_of.end()) return found->second;
    PointRow row{node, patch.tensors.at(node.id)};
    row.surface = patch.live_skin.count(node.id) > 0;
    const auto staged = transaction.Stage(row);
    slot_of.emplace(node.id, staged);
    return staged;
  };
  // The optimizer's cells in their identity order; their bindings carry the final physical skin.
  size_t index = 0;
  for (const auto& row : patch.local) {
    const auto& cell = patch.proposal.cells.at(index++);
    Vertices vertices;
    for (unsigned k = 0; k < 4; ++k) vertices[k] = slot(cell.v[k]);
    for (unsigned k = 0; k < 4; ++k)
      if (row.second.physical[k].present) patch.physical.push_back({OrientedFace(vertices, k), row.second.physical[k]});
    patch.fresh.push_back(vertices);
  }
  FinalFaces(patch);
}

void PatchRepair::FinalFaces(Attempt& patch) const {
  for (const auto& [face, binding] : patch.physical) {
    SurfaceFace ids{{mesh_.points_[face[0]].node.id, mesh_.points_[face[1]].node.id, mesh_.points_[face[2]].node.id},
                    binding.facet};
    patch.final_faces.push_back({Rotated(ids).v, binding});
  }
  // The changed skin (step 18 flag): old faces that are not final faces, or final faces that are not old faces.
  const auto include = [&](const Ids&) { patch.skin_changed = true; };
  const auto among = [](const SkinFace& face, const std::vector<SkinFace>& faces) {
    return std::any_of(faces.begin(), faces.end(), [&](const SkinFace& other) { return face.Same(other); });
  };
  for (const auto& face : patch.old_faces)
    if (!among(face, patch.final_faces)) include(face.ids);
  for (const auto& face : patch.final_faces)
    if (!among(face, patch.old_faces)) include(face.ids);
}

PatchRefusal PatchRepair::Screen(Attempt& patch) {
  if (RemovesFixedPoint(patch)) return PatchRefusal::RemovedFixed;
  if (!mesh_.Fits(patch.region.size(), patch.fresh.size(), cell_limit_)) return PatchRefusal::Memory;
  if (AddsLongEdge(patch)) return PatchRefusal::Long;
  patch.plan = mesh_.Prepare(patch.region, patch.fresh, {}, &patch.physical);
  if (!patch.plan.Accepted()) return PatchRefusal::Prepare;
  if (!mesh_.ExactlyPositive(patch.plan)) return PatchRefusal::Exact;
  auto* exchange_contacts = report_ ? &stats_.surface_flips.exchange_contacts : nullptr;
  if (mesh_.FreshCellsTouch(patch.fresh, patch.region, index_ ? &*index_ : nullptr, remote_, stats_.surface, report_,
                            exchange_contacts))
    return PatchRefusal::Contact;
  return PatchRefusal::None;
}

bool PatchRepair::RemovesFixedPoint(const Attempt& patch, Slot drop) const {
  // Only a checked CAD fan may remove its own regular center without a replacement identity.
  std::set<Slot> used;
  for (const auto& vertices : patch.fresh) used.insert(vertices.begin(), vertices.end());
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices) {
      const auto& point = mesh_.points_[slot];
      if (point.Free() || used.count(slot)) continue;
      if (slot == drop && point.surface && !point.border && !point.unresolved &&
          !geometry_.FrozenSeamPoint(point.node.id) && geometry_.Dimension(point.node.id) == 2) continue;
      if (point.surface && patch.report.relabel.count(point.node.id)) continue;
      return true;
    }
  return false;
}

bool PatchRepair::AddsLongEdge(const Attempt& patch) const {
  // The optimizer may keep an existing long edge; only new edges must meet the core's long-edge limit.
  std::set<std::pair<Slot, Slot>> old_edges;
  for (auto cell : patch.region) {
    const auto& v = mesh_.cells_[cell].vertices;
    for (unsigned i = 0; i < 4; ++i)
      for (unsigned j = i + 1; j < 4; ++j) old_edges.insert(std::minmax(v[i], v[j]));
  }
  for (const auto& v : patch.fresh)
    for (unsigned i = 0; i < 4; ++i)
      for (unsigned j = i + 1; j < 4; ++j)
        if (!old_edges.count(std::minmax(v[i], v[j])) && !(mesh_.Length(Edge{v[i], v[j]}) <= LongEdge)) return true;
  return false;
}

// ---- The contact screen (shared with the SURF1A surface flips) ----------------------------------------------------

bool Mesh::FreshCellsTouch(const std::vector<Vertices>& fresh, const std::vector<Slot>& replaced,
                           LocalContactIndex* index, RemoteSurface* remote, SurfaceCounters& counters,
                           bool report, size_t* exchange_contacts) const {
  // Local contact as the surface collapse tests it: only new/new and new/kept pairs can change.
  if (index && (!index->NewCellsDisjoint(fresh, counters, report) ||
                !index->KeptCellsDisjoint(fresh, replaced, counters, report)))
    return true;
  // Prefilter (ZR1 rev 13, step 14b): every fresh cell must be exactly disjoint from the remote physical-face owners
  // whose grown cell boxes meet it, with the pass-end verifier's predicate. That verifier stays the contact gate.
  if (!remote) return false;
  // SURF1A (plan 2.2b), print-only: with exchange_contacts, a touch by exchanged rows only goes on to the other fresh
  // cells; a pass-start row ends the screen as before. The result is the same.
  bool exchange_only = false;
  for (const auto& vertices : fresh) {
    Cell cell;  // the fresh cell with the core's point rows (ids and coordinates), for the exact contact predicate
    for (unsigned i = 0; i < 4; ++i) cell.v[i] = points_[vertices[i]].node;
    if (!exchange_contacts) {
      if (!remote->Disjoint(cell)) return true;
      continue;
    }
    bool exchanged = false;
    if (remote->Disjoint(cell, &exchanged)) continue;
    if (!exchanged) return true;
    exchange_only = true;
  }
  if (exchange_only) ++*exchange_contacts;
  return exchange_only;
}

// ---- Stage B: the geometry trial (steps 15 to 17) ------------------------------------------------------------------

PatchRefusal PatchRepair::Trial(Attempt& patch, Transaction& transaction) {
  transaction.OpenTrial(patch.publish.size());
  if (!CandidateCall([&] {
        for (const auto& point : patch.publish) {
          SurfacePlacement placement;
          placement.point = point;
          geometry_.Accept(std::move(placement));
        }
      }))
    return PatchRefusal::SubError;
  // New faces must lie inside the whole-face bound and on their entity (ZR1 rev 14 step 16). A new face above the
  // core limit counts as off, so the patch must lower the off count (or keep it and lower the bad count) as a whole.
  // In the closure pass (QC1 2.3c) a new face beyond the whole-face bound counts as off instead (a far face), and the
  // decision bounds its sampled excess by the faces that the patch removes.
  const bool far = FarRule(patch);
  auto& tally = patch.decision.tally;
  tally.far_rule = far;
  tally.debt_rule = DebtRule(patch);
  bool inside = true;
  size_t new_off = 0;
  const double geom_angle = mesh_.options_.surface_geom_angle_deg;
  std::unordered_map<Id, Point> id_to_pos;
  if (geom_angle > 0.0) {
    for (const auto& cell : patch.input.cells)
      for (const auto& node : cell.v) id_to_pos.emplace(node.id, node.p);
    for (const auto& pt : patch.publish) id_to_pos[pt.node.id] = pt.node.p;
  }
  if (!CandidateCall([&] {
        for (const auto& face : patch.final_faces) {
          const bool old = std::any_of(patch.old_faces.begin(), patch.old_faces.end(),
                                       [&](const SkinFace& other) { return face.Same(other); });
          if (old) continue;
          const SurfaceFace query{face.ids, face.binding.facet};
          std::array<Point, 3> corners{};
          const std::array<Point, 3>* corners_ptr = nullptr;
          if (geom_angle > 0.0) {
            bool all_found = true;
            for (size_t j = 0; j < 3; ++j) {
              const auto it = id_to_pos.find(query.v[j]);
              if (it == id_to_pos.end()) { all_found = false; break; }
              corners[j] = it->second;
            }
            if (all_found) corners_ptr = &corners;
          }
          const bool off = OffSurface(geometry_, query, geom_angle, corners_ptr);
          const bool within = (corners_ptr && !off) || geometry_.WithinTolerance(query);
          if ((!within && !far) || !geometry_.OnEntityFace(query)) {
            inside = false;
            return;
          }
          tally.far_faces += !within;
          new_off += !within || off;
          if (far) tally.new_excess = std::max(tally.new_excess, SampledExcess(geometry_, query, geom_angle, corners_ptr));
        }
      }))
    return PatchRefusal::SubError;
  if (!inside) return PatchRefusal::Geometry;
  if (mesh_.options_.patch_test_refusal == 2) return PatchRefusal::NoGain;
  patch.off_after += new_off;
  for (const auto& face : patch.old_faces) {
    const bool kept = std::any_of(patch.final_faces.begin(), patch.final_faces.end(),
                                  [&](const SkinFace& other) { return face.Same(other); });
    if (kept)
      patch.off_after += face.off;
    else
      tally.removed_excess = std::max(tally.removed_excess, face.excess);
  }
  for (const auto& vertices : patch.fresh) patch.bad_after += mesh_.Margin(vertices) < BadMargin;
  tally.off_before = patch.off_before;
  tally.off_after = patch.off_after;
  tally.bad_before = patch.bad_before;
  tally.bad_after = patch.bad_after;
  if (tally.debt_rule) {
    std::vector<Vertices> region;
    for (auto cell : patch.region) region.push_back(mesh_.cells_[cell].vertices);
    tally.debt_before = Debt(region);
    tally.debt_after = Debt(patch.fresh);
  }
  if (patch.kind == Attempt::Kind::Wall) return WallGain(patch);
  patch.decision = DecidePatch(tally);
  return patch.decision.refusal;
}

double PatchRepair::Debt(const std::vector<Vertices>& cells) const {
  // QC1 2.3b: the shape debt of a cell set is the sum of max(0, 1 - margin) over its cells.
  double debt = 0;
  for (const auto& vertices : cells) debt += std::max(0.0, 1.0 - mesh_.Margin(vertices));
  return debt;
}

PatchDecision DecidePatch(const PatchTally& tally) {
  PatchDecision decision;
  decision.tally = tally;
  // QC1 2.3c: no far face may have more sampled excess than the worst face that the patch removes.
  if (tally.far_rule && tally.far_faces > 0 && tally.new_excess > tally.removed_excess) {
    decision.refusal = PatchRefusal::Geometry;
    return decision;
  }
  const bool fewer_off = tally.off_after < tally.off_before && tally.bad_after <= tally.bad_before;
  const bool fewer_bad = tally.off_after <= tally.off_before && tally.bad_after < tally.bad_before;
  if (fewer_off || fewer_bad) return decision;
  // QC1 2.3b: in the closure pass a lower shape debt with no more off or bad cells is progress too.
  if (tally.debt_rule && tally.off_after <= tally.off_before && tally.bad_after <= tally.bad_before &&
      tally.debt_after < tally.debt_before * (1 - 1e-6)) {
    decision.by_debt = true;
    return decision;
  }
  decision.refusal = tally.off_after >= tally.off_before ? PatchRefusal::NoGain : PatchRefusal::WorseBad;
  return decision;
}

// ---- Stage C: commit (step 18) -------------------------------------------------------------------------------------

void PatchRepair::Install(Attempt& patch, Transaction& transaction) {
  // No refusal after this point: an exception here fails the core step on this rank.
  transaction.Keep();
  for (auto id : patch.old_skin)
    if (!patch.live_skin.count(id)) geometry_.Remove(id);
  if (patch.skin_changed) geometry_.MarkSkinChanged();
  // The region's fixed points before the commit are exactly its rows in the frozen list.
  std::set<Slot> fixed_before;
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices)
      if (!mesh_.points_[slot].Free()) fixed_before.insert(slot);
  mesh_.RememberWorkPoints(patch.plan);
  const auto slots = mesh_.Commit(patch.plan, mesh_.sweep_);
  UpdateSurfaceRows(patch, fixed_before);
  if (contact_) index_->Committed(slots, stats_.surface, report_);
}

void PatchRepair::UpdateSurfaceRows(const Attempt& patch, const std::set<Slot>& fixed_before) {
  // A point is a surface point exactly when it lies on a physical face, and the frozen rows are the fixed points.
  auto& points = mesh_.points_;
  std::set<Slot> touched(fixed_before);
  for (const auto& vertices : patch.fresh) touched.insert(vertices.begin(), vertices.end());
  for (auto cell : patch.region)
    for (auto slot : mesh_.cells_[cell].vertices) touched.insert(slot);
  for (auto slot : touched) {
    auto& point = points[slot];
    if (point.removed) continue;
    if (patch.live_skin.count(point.node.id))
      point.surface = true;
    else if (patch.old_skin.count(point.node.id))
      point.surface = false;
  }
  std::set<Slot> dropped;
  for (auto slot : fixed_before)
    if (points[slot].removed || points[slot].Free()) dropped.insert(slot);
  auto& frozen = mesh_.frozen_;
  if (!dropped.empty())
    frozen.erase(std::remove_if(frozen.begin(), frozen.end(),
                                [&](const Mesh::FrozenPoint& row) { return dropped.count(row.slot) > 0; }),
                 frozen.end());
  for (auto slot : touched) {
    const auto& point = points[slot];
    if (!point.removed && !point.Free() && !fixed_before.count(slot)) frozen.push_back({slot, point.node, point.tensor});
  }
}

// ---- Print-only row (ZR1 2.12) -------------------------------------------------------------------------------------

void PrintPatchFields(std::ostream& out, const PatchCounters& counts) {
  const auto refused = [&counts](PatchRefusal refusal) { return counts.refused[static_cast<size_t>(refusal)]; };
  out << " seeds_off=" << counts.seeds_off << " seeds_bad=" << counts.seeds_bad << " attempts=" << counts.attempts
      << " capped=" << counts.capped << " memo_skips=" << refused(PatchRefusal::MemoSkip)
      << " too_big=" << refused(PatchRefusal::TooBig) << " traces_big=" << refused(PatchRefusal::TracesBig)
      << " params=" << refused(PatchRefusal::Params) << " no_geometry=" << refused(PatchRefusal::NoGeometry)
      << " sub_error=" << refused(PatchRefusal::SubError) << " no_change=" << refused(PatchRefusal::NoChange)
      << " traces=" << refused(PatchRefusal::Traces) << " interface=" << refused(PatchRefusal::Interface)
      << " removed_fixed=" << refused(PatchRefusal::RemovedFixed) << " memory=" << refused(PatchRefusal::Memory)
      << " long=" << refused(PatchRefusal::Long) << " prepare=" << refused(PatchRefusal::Prepare)
      << " exact=" << refused(PatchRefusal::Exact) << " contact=" << refused(PatchRefusal::Contact)
      << " geometry=" << refused(PatchRefusal::Geometry) << " no_gain=" << refused(PatchRefusal::NoGain)
      << " worse_bad=" << refused(PatchRefusal::WorseBad) << " accepted=" << counts.accepted
      << " off_before=" << counts.off_before << " off_after=" << counts.off_after
      << " bad_before=" << counts.bad_before << " bad_after=" << counts.bad_after << " cells=" << counts.cells
      << " coupled=" << counts.coupled << " atlas_work=" << counts.atlas_work
      << " optimizer_seconds=" << counts.optimizer_seconds;
  // QC1: only the closure pass prints its rule counters, so every other patch row keeps its fields.
  if (counts.closure)
    out << " debt_accepted=" << counts.debt_accepted << " far_faces=" << counts.far_faces
        << " far_refused=" << counts.far_refused;
  if (counts.rungs)
    out << " flips_tried=" << counts.flips_tried << " flips_accepted=" << counts.flips_accepted
        << " moves_tried=" << counts.moves_tried << " moves_accepted=" << counts.moves_accepted
        << " flips_border=" << counts.flips_border << " flips_existing=" << counts.flips_existing;
}
#include "CNativeLocalCore3DPatchRungs.inc"
#include "CNativeLocalCore3DCADPatch.inc"
}  // namespace SU2NativeLocal3D
