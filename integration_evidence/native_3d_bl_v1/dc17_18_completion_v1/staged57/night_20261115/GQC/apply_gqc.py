"""GQC print-only probes P1 and P2 (PORT1A/ENGINE_BYPASS_SURVEY.txt, roadmap item 2 GQC, "Measure first").
Scratch only: gqc_chain.sh restores the clean files afterwards and deletes the new header. Written against production
ef1bfee226 (PORT1A adopted; HEAD 199e5203f9 has the same Common tree); every edit asserts that its anchor is unique.
All rows and files are written only with options.timings (control.timings = Selection::timings); no decision reads them.
The probe must leave the meshes unchanged: today 3ef2a8ae6d40, cyl a885a3a89b2b (the chain checks it).

P1 (geometry at the hand-over): why the engine census finds geometry-bad faces that the core handed over.
  Core side (every core pass, every stage): a face history in the new header CNativeGQCProbe3D.hpp.
    - Mesh::Commit records each physical face that the commit makes (a fresh physical face whose sorted ids were not a
      physical face of the old cells) with the operation tag set just before the commit: split (SplitSurface),
      collapse (surface collapse), patch optimizer / flip / move (PatchRepair::Install), cap (SplitCap), other.
    - StateSurfaceGeometry::WithinTolerance records each whole-face check: bound (EntityFaceError Classify), limit
      (Tolerance(facet)), result, certificate qualification, caller (surface collapse or patch trial) and, for a
      patch, whether the far rule (QC1 2.3c) was on. A birth keeps a copy of the last check of its key.
    - After each pass write-back, each rank appends to gqc_core_faces_r<rank>.txt one row for every live physical
      face of its pass mesh that this pass checked or made (columns: see WriteRecord), then clears the history.
  Engine side: Selection::MeasureGeometryFace prints one GQC_P1 row (stdout) for each census-bad face, the first time
    the rank sees that face bad after core stage s: the census value and limit (SurfaceDeviation Magnitude vs
    FaceTolerance), the seed flag (EngineCensus::MeasureCell seed census = the hand-over), the affine term, the
    certificate state, and the same face evaluated directly with EntityFaceError on a private copy of the atlas budget:
    with the census inputs (Magnitude and Classify) and with the core's inputs (canonical facet, face rotated to its
    least id, stored corners, Classify) and the core's limit.
P2 (border): after the closure pass of each stage, every core-bad cell (positive hinge debt, core measure) of the
  written-back rank mesh: hop distance over cell faces (cap 4; 5 = farther) to the nearest cell with a rank-border point,
  physical face / surface point, and its 14 ladder features (own border point; star with a border point = the PORT1
  ladder's ineligible rule; oversized star). Rows GQC_P2, one GQC_P2_SUM per rank. The engine writes the q/J-bad ids of
  its first quality census after each stage to gqc_engine_bad_r<rank>_s<stage>.txt (survivor attribution).
Usage: apply_gqc.py [root] [--list]   (root = repository root, default the current directory; a different root allows
a dry run on copies of the HEAD files; --list prints the tracked files that the probe edits and the new header)."""
from pathlib import Path
import sys

ARGS = [a for a in sys.argv[1:] if not a.startswith('--')]
ROOT = Path(ARGS[0]) if ARGS else Path('.')
A = 'Common/src/adaptation'
L = A + '/native_local'
E = A + '/native_engine3d'
HEADER = 'Common/include/adaptation/CNativeGQCProbe3D.hpp'
FILES = [L + '/CNativeLocalCore3DMesh.cpp', L + '/CNativeLocalCore3DPatch.cpp', L + '/CNativeLocalCore3DSurface.cpp',
         L + '/CNativeLocalCore3DCollapse.cpp', L + '/CNativeLocalCore3DCaps.cpp',
         L + '/CNativeLocalSurfaceGeometry3D.cpp', A + '/CNativeEngine3D.cpp', A + '/CNativeRemesher3D.cpp',
         E + '/EngineSelectionCensus.cpp', E + '/EngineCensus.cpp', E + '/EngineReports.cpp', E + '/NativeRemeshRun.inc']
if '--list' in sys.argv:
    print('\n'.join(FILES))
    print(HEADER)
    sys.exit(0)

done = set()


def edit(name, pairs):
    path = ROOT / name
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, f'{name}: anchor not unique or missing:\n{old}'
        text = text.replace(old, new)
    path.write_text(text)
    done.add(name)


def include_after(anchor, relative):
    return (anchor, anchor + f'#include "{relative}CNativeGQCProbe3D.hpp"  // GQC probe (print-only, scratch)\n')


CORE_INCLUDE = '../../../include/adaptation/'
TOP_INCLUDE = '../../include/adaptation/'

# ---- The new header: the core's face history and the probe state (C++17 inline variables, one instance). ----------
HEADER_TEXT = r"""/*!
 * \file CNativeGQCProbe3D.hpp
 * \brief GQC print-only probe (scratch; written by N/GQC/apply_gqc.py, deleted by N/GQC/gqc_chain.sh, never committed).
 *        P1: the local core's history of the physical faces it checks or makes in a pass (births with the operation
 *        tag, whole-face checks with bound and limit), dumped at each pass write-back, and the state of the engine-side
 *        rows. No decision reads any value of this header.
 */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <utility>

namespace SU2NativeGQC {
using FaceIds = std::array<uint64_t, 3>;

/*! The operation that commits a core edit: set just before Mesh::Commit, reset to OpOther by it. */
enum Op : int { OpNone = 0, OpSplit = 1, OpCollapse = 2, OpPatchOptimizer = 3, OpPatchFlip = 4, OpPatchMove = 5,
                OpCap = 6, OpOther = 7 };
/*! The caller of StateSurfaceGeometry::WithinTolerance. */
enum Site : int { SiteNone = 0, SiteCollapse = 1, SitePatch = 2 };

/*! One whole-face check (StateSurfaceGeometry::WithinTolerance). */
struct Check {
  double bound = NAN, allowed = NAN;
  int ok = -1, qualified = -1, site = SiteNone, far_rule = -1, stage = -1, pass = -1;
  uint64_t facet = 0, seq = 0;
};

/*! The history of one face key (sorted global ids) in the current pass. */
struct FaceRecord {
  Check last;      // the last check of this key in the pass
  Check at_birth;  // `last` at the commit that made the face (its seq and site tell whether it belongs to the commit)
  unsigned checks = 0, fails = 0;
  int birth_op = OpNone, birth_stage = -1, birth_pass = -1;
  uint64_t birth_seq = 0;
};

constexpr size_t MaximumBadRows = 4000;  // engine GQC_P1 rows per process

inline bool on = false;                     // the worker sets it with control.timings around each core pass
inline int stage = -1, pass = -1;           // the core stage and pass (the engine rows print the last core stage)
inline int op = OpOther;                    // the tag of the next Mesh::Commit
inline int site = SiteNone, far_rule = -1;  // the caller of the next WithinTolerance and its far rule (patches)
inline uint64_t seq = 0;                    // the order of checks and births in the process
inline std::map<FaceIds, FaceRecord> faces;  // the faces checked or made in this pass; cleared by the pass dump
inline int census_seed = -1, census_construction = -1;  // set by EngineCensus::MeasureCell around Selection::Add
inline std::set<std::pair<int, FaceIds>> bad_seen;       // the census-bad faces already printed, per core stage
inline size_t bad_rows = 0;
inline int engine_bad_stage = -1;  // the core stage whose first quality census has been written

inline FaceIds Key(FaceIds ids) {
  std::sort(ids.begin(), ids.end());
  return ids;
}

inline void RecordCheck(const FaceIds& ids, uint64_t facet, double bound, double allowed, bool qualified) {
  auto& row = faces[Key(ids)];
  const bool ok = bound <= allowed;
  row.last = {bound, allowed, ok ? 1 : 0, qualified ? 1 : 0, site, far_rule, stage, pass, facet, ++seq};
  ++row.checks;
  row.fails += ok ? 0 : 1;
}

inline void RecordBirth(const FaceIds& ids) {
  auto& row = faces[Key(ids)];
  row.at_birth = row.last;
  row.birth_op = op;
  row.birth_stage = stage;
  row.birth_pass = pass;
  row.birth_seq = ++seq;
}

inline void WriteCheck(std::FILE* file, const Check& c) {
  std::fprintf(file, " %d %.17g %.17g %d %d %d %d %d %llu %llu", c.ok, c.bound, c.allowed, c.qualified, c.site,
               c.far_rule, c.stage, c.pass, (unsigned long long)c.facet, (unsigned long long)c.seq);
}

/*! One row (31 columns): stage pass a b c checks fails birth_op birth_stage birth_pass birth_seq, then the check at
 *  birth and the last check, each as: ok bound allowed qualified site far_rule stage pass facet seq. */
inline void WriteRecord(std::FILE* file, const FaceIds& ids, const FaceRecord& r) {
  std::fprintf(file, "%d %d %llu %llu %llu %u %u %d %d %d %llu", stage, pass, (unsigned long long)ids[0],
               (unsigned long long)ids[1], (unsigned long long)ids[2], r.checks, r.fails, r.birth_op, r.birth_stage,
               r.birth_pass, (unsigned long long)r.birth_seq);
  WriteCheck(file, r.at_birth);
  WriteCheck(file, r.last);
  std::fputc('\n', file);
}
}  // namespace SU2NativeGQC
"""
header_path = ROOT / HEADER
assert not header_path.exists(), f'{HEADER} exists already'
header_path.write_text(HEADER_TEXT)

# ---- Core: Mesh::Commit records the births. ----------------------------------------------------------------------
edit(L + '/CNativeLocalCore3DMesh.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n', CORE_INCLUDE),
    ("""std::vector<Slot> Mesh::Commit(const Plan& plan, uint32_t stamp) {
  ++change_;
""", """std::vector<Slot> Mesh::Commit(const Plan& plan, uint32_t stamp) {
  // GQC P1 probe (print-only, scratch): the physical faces of the old cells, so that a kept face is not a birth.
  const auto gqc_face = [this](const Vertices& v, unsigned k) {
    SU2NativeGQC::FaceIds ids{};
    unsigned n = 0;
    for (unsigned j = 0; j < 4; ++j)
      if (j != k) ids[n++] = points_[v[j]].node.id;
    return SU2NativeGQC::Key(ids);
  };
  std::set<SU2NativeGQC::FaceIds> gqc_old;
  if (SU2NativeGQC::on)
    for (auto cell : plan.old)
      for (unsigned k = 0; k < 4; ++k)
        if (cells_[cell].neighbors[k] == Physical) gqc_old.insert(gqc_face(cells_[cell].vertices, k));
  ++change_;
"""),
    ("""  live_cells_ = live_cells_ - plan.old.size() + plan.fresh.size();
""", """  if (SU2NativeGQC::on)  // GQC P1 probe: every fresh physical face that was not a face of the old cells
    for (const auto slot : slots)
      for (unsigned k = 0; k < 4; ++k)
        if (cells_[slot].neighbors[k] == Physical) {
          const auto ids = gqc_face(cells_[slot].vertices, k);
          if (!gqc_old.count(ids)) SU2NativeGQC::RecordBirth(ids);
        }
  SU2NativeGQC::op = SU2NativeGQC::OpOther;
  live_cells_ = live_cells_ - plan.old.size() + plan.fresh.size();
"""),
])

# ---- Core: the operation tags and the WithinTolerance callers. -----------------------------------------------------
edit(L + '/CNativeLocalCore3DPatch.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n', CORE_INCLUDE),
    ("""          const bool within = geometry_.WithinTolerance(query);
""", """          SU2NativeGQC::site = SU2NativeGQC::SitePatch;  // GQC P1 probe (print-only): the caller and its far rule
          SU2NativeGQC::far_rule = far ? 1 : 0;
          const bool within = geometry_.WithinTolerance(query);
"""),
    ("""  const auto slots = mesh_.Commit(patch.plan, mesh_.sweep_);
""", """  // GQC P1 probe (print-only, scratch): the operation tag of this commit.
  SU2NativeGQC::op = patch.kind == Attempt::Kind::Optimizer ? SU2NativeGQC::OpPatchOptimizer
                     : patch.kind == Attempt::Kind::Flip    ? SU2NativeGQC::OpPatchFlip
                                                            : SU2NativeGQC::OpPatchMove;
  const auto slots = mesh_.Commit(patch.plan, mesh_.sweep_);
"""),
])

edit(L + '/CNativeLocalCore3DSurface.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"\n', CORE_INCLUDE),
    ("""  point_ids.Take();
  Commit(plan, stamp);
  geometry.Accept(std::move(placement));
""", """  point_ids.Take();
  SU2NativeGQC::op = SU2NativeGQC::OpSplit;  // GQC P1 probe (print-only): the operation tag of this commit
  Commit(plan, stamp);
  geometry.Accept(std::move(placement));
"""),
])

edit(L + '/CNativeLocalCore3DCollapse.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalContact3D.hpp"\n', CORE_INCLUDE),
    ("""      if (report) ++counters.c_bound_queries;
      return geometry.WithinTolerance(face);
""", """      if (report) ++counters.c_bound_queries;
      SU2NativeGQC::site = SU2NativeGQC::SiteCollapse;  // GQC P1 probe (print-only): the caller
      SU2NativeGQC::far_rule = -1;
      return geometry.WithinTolerance(face);
"""),
    ("""    const auto slots = Commit(trial.plan, stamp);
""", """    SU2NativeGQC::op = SU2NativeGQC::OpCollapse;  // GQC P1 probe (print-only): the operation tag of this commit
    const auto slots = Commit(trial.plan, stamp);
"""),
])

edit(L + '/CNativeLocalCore3DCaps.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n', CORE_INCLUDE),
    ("""  const auto point_id = point_ids.Take();
  Commit(plan, sweep_);
""", """  const auto point_id = point_ids.Take();
  SU2NativeGQC::op = SU2NativeGQC::OpCap;  // GQC P1 probe (print-only): the operation tag of this commit
  Commit(plan, sweep_);
"""),
])

edit(L + '/CNativeLocalSurfaceGeometry3D.cpp', [
    include_after('#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"\n', CORE_INCLUDE),
    ("""  return bound <= allowed;
}

void StateSurfaceGeometry::Exchange(World& world, MemoryBudget& budget, size_t caller) {""",
     """  if (SU2NativeGQC::on)  // GQC P1 probe (print-only): the core's whole-face verdict of this face key
    SU2NativeGQC::RecordCheck({face.v[0], face.v[1], face.v[2]}, facet, bound, allowed, cert::Qualified(bound, allowed));
  return bound <= allowed;
}

void StateSurfaceGeometry::Exchange(World& world, MemoryBudget& budget, size_t caller) {"""),
])

# ---- Engine (unity TU CNativeEngine3D.cpp): the header at global scope, the census rows, the seed flag, bad ids. ----
edit(A + '/CNativeEngine3D.cpp', [include_after('#include "native_engine3d/EngineQualityStall.hpp"\n', TOP_INCLUDE)])

P1_ENGINE = r"""// ---- GQC probe P1 (print-only, scratch; N/GQC/apply_gqc.py) --------------------------------------------------------
// One GQC_P1 row per census-bad physical face, the first time this rank sees the face bad after core stage gqc::stage.
// Beside the census value: the affine term that ParameterError adds; the certificate state; the face evaluated directly
// with EntityFaceError (a) on the census inputs (cell-row facet, cell face order, cell coordinates, bindings of the
// state points with these ids; Magnitude and Classify; no affine term, no certificate path) and (b) on the core's
// inputs as StateSurfaceGeometry::WithinTolerance makes them (canonical facet, face rotated to its least id, stored
// corners, Classify) with the core's limit. The queries charge a private copy of the atlas budget; -1 = it threw.
static void GQCPrintBadFace(const PlanarReference& geometry, const OwnedCell& owned, const Face& face, size_t slot,
                            const std::array<Point, 3>& triangle, double error, double allowed, double tolerance,
                            bool coarsening) {
  namespace gqc = SU2NativeGQC;
  namespace cert = geometry_certificates;
  using Need = SU2NativeGeometry::SurfaceQueryNeed;
  using Binding = SU2NativeGeometry::SurfaceBinding;
  if (gqc::bad_rows >= gqc::MaximumBadRows || !gqc::bad_seen.insert({gqc::stage, gqc::Key({face[0], face[1], face[2]})}).second)
    return;
  ++gqc::bad_rows;
  const Id facet = owned.physical[slot].facet;
  std::ostringstream row;
  row << std::setprecision(17) << "GQC_P1 stage=" << gqc::stage << " seed=" << gqc::census_seed
      << " construction=" << gqc::census_construction << " coarsening=" << int(coarsening) << " cell=" << owned.cell.id
      << " slot=" << slot << " a=" << face[0] << " b=" << face[1] << " c=" << face[2] << " facet=" << facet
      << " marker=" << geometry.Get(facet).marker << " affine=" << geometry.Affine().count(facet)
      << " analytic=" << geometry.Analytic().count(facet) << " error=" << error << " allowed=" << allowed
      << " tolerance=" << tolerance << " reader=" << int(cert::reader_tolerance != nullptr)
      << " x=" << (triangle[0].x + triangle[1].x + triangle[2].x) / 3
      << " y=" << (triangle[0].y + triangle[1].y + triangle[2].y) / 3
      << " z=" << (triangle[0].z + triangle[1].z + triangle[2].z) / 3;
  const auto finish = [&row](const char* status) {
    row << " twin=" << status << '\n';
    std::cout << row.str() << std::flush;
  };
  const auto* state = geometry.Parameters();
  if (!state || !state->EntityGeometry()) return finish("no_state");
  std::array<Binding, 3> census_bindings;
  std::array<Point, 3> stored;
  for (size_t i = 0; i < 3; ++i) {
    const auto* point = state->Find(face[i]);
    if (!point) return finish("unbound");
    census_bindings[i] = point->binding;
    stored[i] = point->node.p;
  }
  double affine_term = 0;
  try {
    const auto plane = geometry.Affine().find(facet);
    if (plane != geometry.Affine().end())
      for (const auto& p : triangle)
        affine_term = std::max(affine_term, SU2NativeGeometry::AffineChart(plane->second).ErrorBound(p));
  } catch (const std::exception&) {
    affine_term = -1;
  }
  row << " state_tolerance=" << state->GeometryTolerance() << " affine_term=" << affine_term << " same_position=";
  for (size_t i = 0; i < 3; ++i)
    row << int(cert::Bits(stored[i].x) == cert::Bits(triangle[i].x) && cert::Bits(stored[i].y) == cert::Bits(triangle[i].y) &&
               cert::Bits(stored[i].z) == cert::Bits(triangle[i].z));
  row << " dims=" << census_bindings[0].dimension << ',' << census_bindings[1].dimension << ','
      << census_bindings[2].dimension;
  auto* reservation = geometry.AtlasReservation();
  if (!reservation) return finish("no_reservation");
  SU2NativeGeometry::AtlasBudget budget = *reservation;  // private copy: the census budget is not charged
  const auto query = [&](Id f, const std::array<Binding, 3>& b, const std::array<Point, 3>& p, Need need) {
    try {
      return state->EntityFaceError(f, b, p, &budget, need);
    } catch (const std::exception&) {
      return -1.;
    }
  };
  const double census_mag = query(facet, census_bindings, triangle, Need::Magnitude().ForMarker());
  const double census_cls = query(facet, census_bindings, triangle, Need::Classify().ForMarker());
  const size_t first = size_t(std::min_element(face.begin(), face.end()) - face.begin());
  std::array<Binding, 3> core_bindings;
  std::array<Point, 3> core_points;
  for (size_t k = 0; k < 3; ++k) {
    core_bindings[k] = census_bindings[(first + k) % 3];
    core_points[k] = stored[(first + k) % 3];
  }
  const Id core_facet = state->Geometry().Canonical(facet);
  const double core_cls = query(core_facet, core_bindings, core_points, Need::Classify().ForMarker());
  const double core_allowed = FaceTolerance(state->Geometry().Reference(), core_facet, state->GeometryTolerance());
  row << " census_mag=" << census_mag << " census_cls=" << census_cls << " core_facet=" << core_facet
      << " core_cls=" << core_cls << " core_allowed=" << core_allowed;
  if (const auto* event = cert::active) {
    const bool same = event->SameStage(*state);
    const auto* hit = same ? event->Find(cert::FaceKey(*state, facet, census_bindings, triangle)) : nullptr;
    const auto* core_hit = same ? event->Find(cert::FaceKey(*state, core_facet, core_bindings, core_points)) : nullptr;
    row << " cert_eligible=" << int(event->eligible) << " cert_stage=" << int(same)
        << " cert_hit=" << (hit ? int(hit->origin) : -1) << " cert_core_hit=" << (core_hit ? int(core_hit->origin) : -1);
  }
  finish("ok");
}

"""
edit(E + '/EngineSelectionCensus.cpp', [
    ("""// Measures one physical face and records its contribution to geometry debt.
void Selection::MeasureGeometryFace(""", P1_ENGINE + """// Measures one physical face and records its contribution to geometry debt.
void Selection::MeasureGeometryFace("""),
    ("""  if (error <= allowed) return;
  unsigned type = 0;
""", """  if (error <= allowed) return;
  if (timings) try {  // GQC P1 probe (print-only): no exception of the probe may reach the census
      GQCPrintBadFace(geometry, owned, face, slot, triangle, error, allowed, tolerance, coarsening);
    } catch (...) {}
  unsigned type = 0;
"""),
])

edit(E + '/EngineCensus.cpp', [
    ("""    selection.Add(working.at(id), metric, strict, quality_valid, reason,
                  phase == Phase::Improvement && !options.wall_heights.empty() ? &height : nullptr, height_valid);
""", """    SU2NativeGQC::census_seed = seed ? 1 : 0;  // GQC P1 probe (print-only): the census context of the rows
    SU2NativeGQC::census_construction = phase == Phase::Construction ? 1 : 0;
    selection.Add(working.at(id), metric, strict, quality_valid, reason,
                  phase == Phase::Improvement && !options.wall_heights.empty() ? &height : nullptr, height_valid);
    SU2NativeGQC::census_seed = SU2NativeGQC::census_construction = -1;
"""),
])

ENGINE_BAD = r"""// GQC probe (print-only, scratch; N/GQC/apply_gqc.py): the q- or J-bad cells of the first quality census after each
// core stage (id, q, J, surface flag, centroid), one file per rank and stage: P2 tells the core-bad survivors from them.
static void GQCWriteEngineBad(EngineContext& context, Selection& selection) {
  namespace gqc = SU2NativeGQC;
  if (!context.options.timings || gqc::engine_bad_stage == gqc::stage) return;
  gqc::engine_bad_stage = gqc::stage;
  char name[64];
  std::snprintf(name, sizeof name, "gqc_engine_bad_r%d_s%d.txt", int(context.world.rank), gqc::stage);
  std::FILE* file = std::fopen(name, "w");
  if (!file) return;
  const auto& working = *context.ownership.working;
  for (const auto& [id, row] : selection.census.cells) {
    if (!row.debt.q_bad && !row.debt.j_bad) continue;
    const auto found = working.find(id);
    if (found == working.end()) continue;
    const auto& v = found->second.cell.v;
    std::fprintf(file, "%llu %.9g %.9g %d %.17g %.17g %.17g\n", (unsigned long long)id, double(row.q_value),
                 double(row.j_value), int(row.surface), double(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) / 4,
                 double(v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) / 4,
                 double(v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) / 4);
  }
  std::fclose(file);
}

"""
edit(E + '/EngineReports.cpp', [
    ("""// Times, collects, prints, and advances the live quality window.
void EngineReports::EmitQualityCensus(""", ENGINE_BAD + """// Times, collects, prints, and advances the live quality window.
void EngineReports::EmitQualityCensus("""),
    ("""  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,
                       geometry_types, bad_total,""", """  try {  // GQC probe (print-only)
    GQCWriteEngineBad(context, selection);
  } catch (...) {}
  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,
                       geometry_types, bad_total,"""),
])

# ---- Worker (CNativeRemesher3D.cpp includes NativeRemeshRun.inc inside its class): pass state, dumps, P2. ---------
edit(A + '/CNativeRemesher3D.cpp', [include_after('#include "../../include/adaptation/CNativeLocalCore3D.hpp"\n',
                                                   TOP_INCLUDE)])

WORKER = r"""  // ---- GQC probes (print-only, scratch; N/GQC/apply_gqc.py) -------------------------------------------------------
  /*! P1: the core's history rows of the live physical faces of this pass mesh that the pass checked or made. */
  static void GQCWritePass(const SU2NativeLocal3D::Mesh& mesh, int rank) {
    namespace gqc = SU2NativeGQC;
    char name[64];
    std::snprintf(name, sizeof name, "gqc_core_faces_r%d.txt", rank);
    if (std::FILE* file = std::fopen(name, "a")) {
      const auto& points = mesh.Points();
      for (const auto& cell : mesh.Cells()) {
        if (!cell.live) continue;
        for (unsigned k = 0; k < 4; ++k) {
          if (cell.neighbors[k] != SU2NativeLocal3D::Physical) continue;
          gqc::FaceIds ids{};
          unsigned n = 0;
          for (unsigned j = 0; j < 4; ++j)
            if (j != k) ids[n++] = points[cell.vertices[j]].node.id;
          const auto found = gqc::faces.find(gqc::Key(ids));
          if (found != gqc::faces.end()) gqc::WriteRecord(file, found->first, found->second);
        }
      }
      std::fclose(file);
    }
    gqc::faces.clear();
  }

  /*! P2: the vertex-star walk of the PORT1 ladder (StarOf): the live cells holding every point of `feature`, found from
   *  the incident cell of its first point; `oversize` past MaximumDirectoryScan walked cells or 64 star cells. */
  static std::vector<SU2NativeLocal3D::Slot> GQCStar(const SU2NativeLocal3D::Mesh& mesh,
                                                      const std::vector<SU2NativeLocal3D::Slot>& feature,
                                                      bool& oversize) {
    using SU2NativeLocal3D::Slot;
    const auto& cells = mesh.Cells();
    const Slot first = feature[0];
    std::vector<Slot> walk{mesh.Points()[first].incident}, star;
    std::set<Slot> seen(walk.begin(), walk.end());
    oversize = false;
    for (size_t i = 0; i < walk.size(); ++i) {
      if (walk.size() > SU2Native3D::MaximumDirectoryScan) {
        oversize = true;
        break;
      }
      const auto& cell = cells[walk[i]];
      bool all = true;
      for (size_t k = 1; k < feature.size(); ++k)
        all = all && std::find(cell.vertices.begin(), cell.vertices.end(), feature[k]) != cell.vertices.end();
      if (all) star.push_back(walk[i]);
      for (unsigned k = 0; k < 4; ++k) {
        const auto n = cell.neighbors[k];
        if (cell.vertices[k] == first || n < 0) continue;
        if (seen.insert(Slot(n)).second) walk.push_back(Slot(n));
      }
    }
    oversize = oversize || star.size() > 64;  // PORT1 LadderStarCells
    return star;
  }

  /*! P2: each core-bad cell (positive hinge debt, core measure) of the written-back rank mesh after the closure pass:
   *  the hop distance over cell faces (cap 4; 5 = farther) to the nearest cell with a rank-border point, its contact
   *  with the physical surface, and its 14 ladder features (4 vertices, 6 edges, 4 faces): how many have a border point
   *  of their own, how many have a star with a border point (the PORT1 ladder's ineligible rule), how many stars are
   *  oversized. One GQC_P2 row per core-bad cell and one GQC_P2_SUM row per rank. */
  static void GQCWriteBadCells(const Owned& working, int rank, size_t stage) {
    namespace core = SU2NativeLocal3D;
    using core::Slot;
    try {
      const core::Mesh mesh(working, true);
      const auto& cells = mesh.Cells();
      const auto& points = mesh.Points();
      const auto border_cell = [&](Slot c) {
        for (auto v : cells[c].vertices)
          if (points[v].border) return true;
        return false;
      };
      size_t border_cells = 0, bad = 0;
      std::array<size_t, 6> histogram{};
      for (Slot c = 0; c < cells.size(); ++c) border_cells += border_cell(c) ? 1 : 0;
      for (Slot c = 0; c < cells.size(); ++c) {
        double debt = 0, q = 0, j = 0;
        try {
          const auto shape = mesh.Shape(cells[c].vertices);
          q = shape.mean_ratio;
          j = shape.minimum_scaled_jacobian;
          debt = double(SU2Native3D::NormalizedShapeHingeDebt(q, j));
        } catch (const std::exception&) {
          debt = INFINITY;
        }
        if (!(debt > 0)) continue;
        ++bad;
        // Breadth first over face neighbours until a layer holds a cell with a border point.
        unsigned distance = 5;
        std::vector<Slot> layer{c};
        std::set<Slot> seen{c};
        for (unsigned d = 0; d <= 4 && !layer.empty(); ++d) {
          if (std::any_of(layer.begin(), layer.end(), border_cell)) {
            distance = d;
            break;
          }
          std::vector<Slot> next;
          for (auto s : layer)
            for (auto n : cells[s].neighbors)
              if (n >= 0 && seen.insert(Slot(n)).second) next.push_back(Slot(n));
          layer.swap(next);
        }
        ++histogram[distance];
        const auto& v = cells[c].vertices;
        bool surface_face = false, surface_point = false;
        for (unsigned k = 0; k < 4; ++k) {
          surface_face = surface_face || cells[c].neighbors[k] == core::Physical;
          surface_point = surface_point || points[v[k]].surface;
        }
        // The 14 ladder features in the engine's RepairKeys order, each sorted by global id as the ladder keys are.
        std::vector<std::vector<Slot>> features;
        for (unsigned a = 0; a < 4; ++a) features.push_back({v[a]});
        for (unsigned a = 0; a < 4; ++a)
          for (unsigned b = a + 1; b < 4; ++b) features.push_back({v[a], v[b]});
        for (unsigned k = 0; k < 4; ++k) features.push_back({v[(k + 1) % 4], v[(k + 2) % 4], v[(k + 3) % 4]});
        unsigned own_border = 0, star_border = 0, oversize = 0;
        size_t star_max = 0;
        for (auto& feature : features) {
          std::sort(feature.begin(), feature.end(),
                    [&](Slot x, Slot y) { return points[x].node.id < points[y].node.id; });
          own_border += std::any_of(feature.begin(), feature.end(), [&](Slot p) { return points[p].border; }) ? 1 : 0;
          bool big = false;
          const auto star = GQCStar(mesh, feature, big);
          oversize += big ? 1 : 0;
          star_max = std::max(star_max, star.size());
          star_border += std::any_of(star.begin(), star.end(), border_cell) ? 1 : 0;
        }
        double x = 0, y = 0, z = 0;
        for (auto p : v) {
          x += points[p].node.p.x / 4;
          y += points[p].node.p.y / 4;
          z += points[p].node.p.z / 4;
        }
        std::ostringstream row;
        row << std::setprecision(17) << "GQC_P2 rank=" << rank << " stage=" << stage << " cell=" << cells[c].id
            << " debt=" << debt << " q=" << q << " j=" << j << " distance=" << distance
            << " border_point=" << int(border_cell(c)) << " surface_face=" << int(surface_face)
            << " surface_point=" << int(surface_point) << " own_border=" << own_border
            << " star_border=" << star_border << " oversize=" << oversize << " star_max=" << star_max << " x=" << x
            << " y=" << y << " z=" << z << '\n';
        std::cout << row.str() << std::flush;
      }
      std::ostringstream sum;
      sum << "GQC_P2_SUM rank=" << rank << " stage=" << stage << " cells=" << cells.size()
          << " border_cells=" << border_cells << " bad=" << bad << " distance=";
      for (size_t d = 0; d < histogram.size(); ++d) sum << (d ? "," : "") << histogram[d];
      sum << '\n';
      std::cout << sum.str() << std::flush;
    } catch (const std::exception& e) {
      std::cout << "GQC_P2_SUM rank=" << rank << " stage=" << stage << " error=" << std::quoted(e.what()) << std::endl;
    }
  }

"""
edit(E + '/NativeRemeshRun.inc', [
    ("""  std::unique_ptr<SU2NativeLocal3D::StateSurfaceGeometry> BeginLocalSurface(const ReferencePreparation& preparation,""",
     WORKER + """  std::unique_ptr<SU2NativeLocal3D::StateSurfaceGeometry> BeginLocalSurface(const ReferencePreparation& preparation,"""),
    ("""        core::Mesh pass_mesh(working, workers.size > 1);
""", """        core::Mesh pass_mesh(working, workers.size > 1);
        // GQC probes (print-only, scratch): the core's face history of this pass.
        SU2NativeGQC::on = report;
        SU2NativeGQC::stage = int(stage);
        SU2NativeGQC::pass = int(pass);
        SU2NativeGQC::faces.clear();
"""),
    ("""        pass_mesh.WriteBack(working, cell_ids);
""", """        pass_mesh.WriteBack(working, cell_ids);
        if (report) try {  // GQC probes (print-only, scratch): P1 core face history; P2 after the closure pass
            GQCWritePass(pass_mesh, workers.rank);
            if (options.closure) GQCWriteBadCells(working, workers.rank, stage);
          } catch (...) {}
        SU2NativeGQC::on = false;
"""),
])

assert done == set(FILES), sorted(set(FILES) ^ done)
print(f'GQC probe applied ({len(done)} files and {HEADER})')
