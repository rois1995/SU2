"""HP1 lab probe (coordinator order 2026-12-07, after N/SURF1A/NEXT_STUDY.txt; plan: HP1_PLAN.txt). SCRATCH, never
committed. Print-only: the probe writes rows and files only with options.timings AND SU2_NATIVE_HP1=1; no decision reads
any value it records, it adds no collective, no field to a travelling row and no timer operation. Written against HEAD
production = the build-698 source (SURF1A, ecf24bbce5; HEAD f1f8ca6264 has the same Common / SU2_CFD / UnitTests).

The script writes the new header Common/include/adaptation/CNativeHP1Probe3D.hpp and edits seven tracked files:
  core   CNativeLocalCore3DSurface.cpp   the include; SurfaceLength / SurfaceDistance tag the split step; SplitSurface
                                         records each refusal through its `refuse` lambda (edge, parent faces, each
                                         parent's own smallest altitude / resolution, the smallest rule-2 child altitude
                                         / resolution, the metric-floor flag; a validity refusal also records its edge)
         CNativeLocalCore3DSurfaceFlips.inc  each decided long surface edge (length, LongEdge, outcome name, sweep) and
                                         the two faces of an accepted flip
  worker NativeRemeshRun.inc             Begin(report, stage, pass) after the pass mesh is built; after the pass the
                                         records, the long physical edges and the rank-border surface points of the pass
                                         mesh are appended to hp1_core_r<rank>.txt (WritePass), then the records clear
         CNativeRemesher3D.cpp           the include
  engine CNativeEngine3D.cpp             the include (unity TU: EngineSelectionCensus.cpp, EngineControl.cpp)
         EngineSelectionCensus.cpp       MeasureGeometryDebt forgets the kept faces of the cell it measures again;
                                         MeasureGeometryFace keeps the last measurement of each census-bad physical face
                                         (cell id, face ids, facet, marker, error, allowed, face centroid) until the
                                         hand-over rows are printed
         EngineControl.cpp               at the first stage=length_collapse_exit row (the hand-over census), one
                                         NATIVE3D_HP1 row per kept bad face of each geometry-bad census cell and one
                                         NATIVE3D_HP1_SUM row per rank
Asserts: each tracked file equals HEAD before the edit (read from this repository); each anchor occurs exactly once;
the SurfaceRefusal enum line of CNativeLocalCore3D.hpp is the one analyse_hp1.py names (it is not edited); the header
does not exist. Nothing is written before every check passed.
Usage: apply_hp1.py [--list | --new | --diff] [--root <tree root>]
  --list  the edited tracked files;  --new  the added header;  --diff  print the edits as unified diffs, write nothing;
  --root  apply to another tree (the dry check)."""
from argparse import ArgumentParser
import difflib
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
A = 'Common/src/adaptation'
L = A + '/native_local'
E = A + '/native_engine3d'
NEW = 'Common/include/adaptation/CNativeHP1Probe3D.hpp'
ENUM_FILE = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
# analyse_hp1.py maps the recorded SurfaceRefusal integers with this exact enum line.
ENUM_LINE = ('  None, Border, Ineligible, Walk, Protected, Feature, Trace, Duplicate, Outward, Size, Validity, Topology, '
             'Memory, Entity, Near\n')
CORE_INCLUDE = '#include "../../../include/adaptation/CNativeHP1Probe3D.hpp"  // HP1 probe (print-only, scratch)\n'
TOP_INCLUDE = '#include "../../include/adaptation/CNativeHP1Probe3D.hpp"  // HP1 probe (print-only, scratch)\n'

HEADER = r"""/*!
 * \file CNativeHP1Probe3D.hpp
 * \brief HP1 print-only probe (scratch; written by N/SURF1A/hp1/apply_hp1.py, removed by hp1_chain.sh, never
 *        committed). Active only with options.timings and SU2_NATIVE_HP1=1.
 *        Core side, per pass: the last split refusal of each parent surface face, the validity-refused split edges,
 *        the outcome of each long surface edge that the flip sweep decided, and the faces that accepted flips made;
 *        WritePass appends them, with the long physical edges and the rank-border surface points of the pass mesh, to
 *        hp1_core_r<rank>.txt and clears them.
 *        Engine side: the last measurement of each census-bad physical face, printed as NATIVE3D_HP1 rows for the
 *        geometry-bad cells of the hand-over census (the first stage=length_collapse_exit row).
 *        No decision reads any value of this header; it adds no collective.
 */
#pragma once
#include "CNativeLocalCore3D.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace SU2NativeHP1 {
using Ids2 = std::array<uint64_t, 2>;
using Ids3 = std::array<uint64_t, 3>;

/*! SU2_NATIVE_HP1=1, read once per process; mpirun -x passes the same value to every rank. */
inline bool Enabled() {
  static const bool enabled = [] {
    const char* value = std::getenv("SU2_NATIVE_HP1");
    return value != nullptr && std::string(value) == "1";
  }();
  return enabled;
}

inline Ids2 Key2(uint64_t a, uint64_t b) { return a < b ? Ids2{a, b} : Ids2{b, a}; }
inline Ids3 Key3(uint64_t a, uint64_t b, uint64_t c) {
  Ids3 ids{a, b, c};
  std::sort(ids.begin(), ids.end());
  return ids;
}

/*! The surface step that called Mesh::SplitSurface. */
enum Step : int { StepNone = 0, StepLength = 1, StepDistance = 2 };

/*! What one SplitSurface call knows when it refuses: the split edge, its parent faces (global ids), each parent's own
 *  smallest altitude over the rule-2 resolution, the smallest child altitude over the resolution that rule 2 evaluated
 *  (infinity if rule 2 was not reached) and whether the metric floor refused. */
struct SplitTrial {
  Ids2 edge{};
  std::vector<Ids3> faces;
  std::vector<double> parent_altitude;
  double child_altitude = std::numeric_limits<double>::infinity();
  int metric_floor = 0;
};

struct SplitRecord {
  int code = -1, step = StepNone, metric_floor = 0;
  Ids2 edge{};
  double parent_altitude = NAN, child_altitude = NAN;
  uint64_t seq = 0;
};

struct FlipRecord {
  int outcome = -1;  // the SurfaceFlipRefusal index; 0 (none) = flipped
  const char* name = "";
  unsigned sweep = 0;
  double length = NAN, limit = NAN;
  uint64_t seq = 0;
};

struct MadeFace {
  Ids2 flipped{};  // the long edge whose flip made the face
  uint64_t seq = 0;
};

/*! The last measurement of one census-bad physical face of the engine. */
struct BadFace {
  uint64_t facet = 0;
  int marker = -1;
  double error = NAN, allowed = NAN;
  std::array<double, 3> centroid{};
};

inline bool on = false;  // core side: set by the worker for one pass (timings and the switch)
inline size_t stage = 0;
inline unsigned pass = 0;
inline int step = StepNone;
inline uint64_t seq = 0;  // record order within the process
inline std::map<Ids3, SplitRecord> splits;   // parent face -> its last split refusal in the pass
inline std::map<Ids2, SplitRecord> validity;  // split edge -> its last validity refusal in the pass
inline std::map<Ids2, FlipRecord> flips;     // long surface edge -> its flip outcome in the pass
inline std::map<Ids3, MadeFace> made;        // faces made by accepted flips in the pass
inline std::map<std::pair<uint64_t, Ids3>, BadFace> engine_bad;  // engine side: (cell id, face) -> last bad measure
inline bool handover_printed = false;

inline void Begin(bool report, size_t core_stage, unsigned core_pass) noexcept {
  on = report && Enabled();
  stage = core_stage;
  pass = core_pass;
  step = StepNone;
}

inline void RecordSplit(const SplitTrial& trial, int code, bool validity_refusal) noexcept {
  try {
    for (size_t i = 0; i < trial.faces.size(); ++i)
      splits[trial.faces[i]] = {code, step, trial.metric_floor, trial.edge, trial.parent_altitude[i],
                                trial.child_altitude, ++seq};
    if (validity_refusal)
      validity[trial.edge] = {code, step, trial.metric_floor, trial.edge, NAN, trial.child_altitude, ++seq};
  } catch (...) {}
}

inline void RecordFlip(uint64_t a, uint64_t b, double length, double limit, int outcome, const char* name,
                       unsigned sweep) noexcept {
  try {
    flips[Key2(a, b)] = {outcome, name, sweep, length, limit, ++seq};
  } catch (...) {}
}

inline void RecordMade(uint64_t a, uint64_t b, uint64_t c, Ids2 flipped) noexcept {
  try {
    made[Key3(a, b, c)] = {flipped, ++seq};
  } catch (...) {}
}

/*! A new geometry measurement of a cell starts from no kept face of that cell id (a stale entry cannot survive). */
inline void ForgetCell(uint64_t cell) noexcept {
  try {
    engine_bad.erase(engine_bad.lower_bound({cell, Ids3{}}), engine_bad.lower_bound({cell + 1, Ids3{}}));
  } catch (...) {}
}

/*! The engine census keeps a bad face until the hand-over rows are printed; a later good measurement removes it. */
inline void NoteEngineFace(uint64_t cell, const Ids3& face, uint64_t facet, int marker, double error, double allowed,
                           const std::array<double, 3>& centroid) noexcept {
  try {
    const auto key = std::make_pair(cell, face);
    if (error <= allowed)
      engine_bad.erase(key);
    else
      engine_bad[key] = {facet, marker, error, allowed, centroid};
  } catch (...) {}
}

/*! Appends this pass's records, the long physical edges (core metric length over LongEdge) and the rank-border
 *  surface points of the pass mesh to hp1_core_r<rank>.txt, then clears the records. Columns: see HP1_PLAN.txt. */
inline void WritePass(const SU2NativeLocal3D::Mesh& mesh, int rank) noexcept {
  namespace core = SU2NativeLocal3D;
  try {
    char name[64];
    std::snprintf(name, sizeof name, "hp1_core_r%d.txt", rank);
    if (std::FILE* file = std::fopen(name, "a")) {
      const unsigned long long s = stage;
      for (const auto& [f, r] : splits)
        std::fprintf(file, "S %llu %u %d %d %llu %llu %llu %llu %llu %.17g %.17g %d %llu\n", s, pass, r.step, r.code,
                     (unsigned long long)f[0], (unsigned long long)f[1], (unsigned long long)f[2],
                     (unsigned long long)r.edge[0], (unsigned long long)r.edge[1], r.parent_altitude,
                     r.child_altitude, r.metric_floor, (unsigned long long)r.seq);
      for (const auto& [e, r] : validity)
        std::fprintf(file, "V %llu %u %d %llu %llu %llu\n", s, pass, r.step, (unsigned long long)e[0],
                     (unsigned long long)e[1], (unsigned long long)r.seq);
      for (const auto& [e, r] : flips)
        std::fprintf(file, "F %llu %u %u %llu %llu %.17g %.17g %s %llu\n", s, pass, r.sweep, (unsigned long long)e[0],
                     (unsigned long long)e[1], r.length, r.limit, r.name, (unsigned long long)r.seq);
      for (const auto& [f, r] : made)
        std::fprintf(file, "M %llu %u %llu %llu %llu %llu %llu %llu\n", s, pass, (unsigned long long)f[0],
                     (unsigned long long)f[1], (unsigned long long)f[2], (unsigned long long)r.flipped[0],
                     (unsigned long long)r.flipped[1], (unsigned long long)r.seq);
      const auto& points = mesh.Points();
      std::set<Ids2> seen;
      for (const auto& cell : mesh.Cells()) {
        if (!cell.live) continue;
        for (unsigned k = 0; k < 4; ++k) {
          if (cell.neighbors[k] != core::Physical) continue;
          std::array<core::Slot, 3> v{};
          unsigned n = 0;
          for (unsigned j = 0; j < 4; ++j)
            if (j != k) v[n++] = cell.vertices[j];
          for (unsigned i = 0; i < 3; ++i) {
            const core::Edge edge{v[i], v[(i + 1) % 3]};
            const auto key = Key2(points[edge[0]].node.id, points[edge[1]].node.id);
            if (!seen.insert(key).second) continue;
            double length = NAN;
            try {
              length = mesh.Length(edge);
            } catch (...) {}
            if (!(length <= core::LongEdge))
              std::fprintf(file, "L %llu %u %llu %llu %.17g %.17g %d %d\n", s, pass, (unsigned long long)key[0],
                           (unsigned long long)key[1], length, core::LongEdge, int(points[edge[0]].border),
                           int(points[edge[1]].border));
          }
        }
      }
      for (const auto& point : points)
        if (point.surface && point.border && !point.removed)
          std::fprintf(file, "B %llu %u %llu\n", s, pass, (unsigned long long)point.node.id);
      std::fclose(file);
    }
  } catch (...) {}
  splits.clear();
  validity.clear();
  flips.clear();
  made.clear();
}
}  // namespace SU2NativeHP1
"""

SURFACE_REFUSE_OLD = """  const auto refuse = [&](SurfaceRefusal code) {
    if (report) ++(stats.*RefusalCount(code));
    return code;
  };
  edge = ById(edge);
  auto ring = EdgeRing(edge, seed);
  if (ring.border) return refuse(SurfaceRefusal::Border);
  const auto parents = SurfaceParents(edge, ring);
"""
SURFACE_REFUSE_NEW = """  // HP1 probe (print-only, scratch): what the refusal record of this split holds; filled only with the probe on.
  SU2NativeHP1::SplitTrial hp1_trial;
  const auto refuse = [&](SurfaceRefusal code) {
    if (report) ++(stats.*RefusalCount(code));
    if (SU2NativeHP1::on) SU2NativeHP1::RecordSplit(hp1_trial, static_cast<int>(code), code == SurfaceRefusal::Validity);
    return code;
  };
  edge = ById(edge);
  auto ring = EdgeRing(edge, seed);
  if (SU2NativeHP1::on) hp1_trial.edge = SU2NativeHP1::Key2(points_[edge[0]].node.id, points_[edge[1]].node.id);
  if (ring.border) return refuse(SurfaceRefusal::Border);
  const auto parents = SurfaceParents(edge, ring);
  if (SU2NativeHP1::on) try {  // HP1 probe: the parent faces and their own smallest altitude over the resolution
      for (const auto& parent : parents) {
        const auto f = OrientedFace(cells_[parent.cell].vertices, parent.face);
        hp1_trial.faces.push_back(
            SU2NativeHP1::Key3(points_[f[0]].node.id, points_[f[1]].node.id, points_[f[2]].node.id));
        hp1_trial.parent_altitude.push_back(
            SmallestAltitude(points_[f[0]].node.p, points_[f[1]].node.p, points_[f[2]].node.p) / geometry.Limit());
      }
    } catch (...) {
      hp1_trial.faces.resize(hp1_trial.parent_altitude.size());
    }
"""
SECOND_OLD = """    const double second = SmallestAltitude(point.node.p, b.node.p, c);
"""
SECOND_NEW = """    const double second = SmallestAltitude(point.node.p, b.node.p, c);
    if (SU2NativeHP1::on)  // HP1 probe (print-only): the smallest child altitude that rule 2 evaluated
      hp1_trial.child_altitude = std::min({hp1_trial.child_altitude, first / resolution, second / resolution});
"""
METRIC_OLD = """    const auto refuse_metric = [&](SurfaceRefusal code) {
      if (report) ++stats.d_refused_metric;
"""
METRIC_NEW = """    const auto refuse_metric = [&](SurfaceRefusal code) {
      if (report) ++stats.d_refused_metric;
      hp1_trial.metric_floor = 1;  // HP1 probe (print-only): this refusal is the metric floor's
"""
LENGTH_OLD = """void Mesh::SurfaceLength(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
"""
LENGTH_NEW = LENGTH_OLD + """  SU2NativeHP1::step = SU2NativeHP1::StepLength;  // HP1 probe (print-only): the caller of SplitSurface
"""
DISTANCE_OLD = """void Mesh::SurfaceDistance(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
"""
DISTANCE_NEW = DISTANCE_OLD + """  SU2NativeHP1::step = SU2NativeHP1::StepDistance;  // HP1 probe (print-only): the caller of SplitSurface
"""

FLIP_DONE_OLD = """      if (trial.refusal == SurfaceFlipRefusal::None) {
        Install(trial);
"""
FLIP_DONE_NEW = """      if (trial.refusal == SurfaceFlipRefusal::None) {
        if (SU2NativeHP1::on) {  // HP1 probe (print-only, scratch): the flipped edge and the two faces it makes
          SU2NativeHP1::RecordFlip(candidate.ids[0], candidate.ids[1], -candidate.order, LongEdge, 0, "flipped", sweep);
          for (const auto& face : trial.created)
            SU2NativeHP1::RecordMade(mesh_.points_[face[0]].node.id, mesh_.points_[face[1]].node.id,
                                     mesh_.points_[face[2]].node.id, SU2NativeHP1::Key2(candidate.ids[0], candidate.ids[1]));
        }
        Install(trial);
"""
FLIP_REFUSED_OLD = """      if (report_) ++row_.refusals[static_cast<size_t>(trial.refusal)];
"""
FLIP_REFUSED_NEW = FLIP_REFUSED_OLD + """      if (SU2NativeHP1::on)  // HP1 probe (print-only): the refused long edge, its length, LongEdge and the reason
        SU2NativeHP1::RecordFlip(candidate.ids[0], candidate.ids[1], -candidate.order, LongEdge,
                                 static_cast<int>(trial.refusal),
                                 SurfaceFlipRefusalNames[static_cast<size_t>(trial.refusal)], sweep);
"""

BEGIN_OLD = """        pass_mesh.MarkBorderSurface(meeting);
"""
BEGIN_NEW = BEGIN_OLD + """        SU2NativeHP1::Begin(report, stage, pass);  // HP1 probe (print-only, scratch): records of this pass
"""
DUMP_OLD = """        counts.surface_near_sink = {};
"""
DUMP_NEW = DUMP_OLD + """        // HP1 probe (print-only, scratch): this pass's records, the long physical edges and the rank-border surface
        // points of the pass mesh, appended to hp1_core_r<rank>.txt.
        if (SU2NativeHP1::on) SU2NativeHP1::WritePass(pass_mesh, workers.rank);
        SU2NativeHP1::on = false;
"""

DEBT_OLD = """void Selection::MeasureGeometryDebt(const OwnedCell& owned, const BoundaryParameterState* parameters, CellState& row,
                                    std::map<Edge, long double>& geometry_scores) {
  const auto& cell = owned.cell;
"""
DEBT_NEW = DEBT_OLD + """  if (timings && SU2NativeHP1::Enabled() && !SU2NativeHP1::handover_printed)  // HP1 probe (print-only)
    SU2NativeHP1::ForgetCell(cell.id);
"""
MEASURE_OLD = """  if (error <= allowed) return;
  unsigned type = 0;
"""
MEASURE_NEW = """  if (timings && SU2NativeHP1::Enabled() && !SU2NativeHP1::handover_printed) try {  // HP1 probe (print-only)
      const Id facet = owned.physical[slot].facet;
      SU2NativeHP1::NoteEngineFace(
          owned.cell.id, SU2NativeHP1::Key3(face[0], face[1], face[2]), facet, int(geometry.Get(facet).marker), error,
          allowed,
          {(triangle[0].x + triangle[1].x + triangle[2].x) / 3, (triangle[0].y + triangle[1].y + triangle[2].y) / 3,
           (triangle[0].z + triangle[1].z + triangle[2].z) / 3});
    } catch (...) {}
""" + MEASURE_OLD

PRINT_FUNCTION = r"""// HP1 probe (print-only, scratch; N/SURF1A/hp1/apply_hp1.py): at the hand-over census, one NATIVE3D_HP1 row per kept
// bad face of each geometry-bad census cell (a cell without a kept face prints face=none) and one NATIVE3D_HP1_SUM row.
static void HP1PrintHandover(int rank, const Selection& selection, const Owned& working, size_t stage_geometry_bad) {
  namespace hp1 = SU2NativeHP1;
  hp1::handover_printed = true;
  std::ostringstream out;
  out << std::setprecision(17);
  size_t cells = 0, rows = 0, without = 0;
  for (const auto& [id, row] : selection.census.cells) {
    if (!row.geometry_invalid) continue;
    ++cells;
    std::array<double, 3> centre{NAN, NAN, NAN};
    const auto found = working.find(id);
    if (found != working.end()) {
      const auto& v = found->second.cell.v;
      centre = {(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) / 4, (v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) / 4,
                (v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) / 4};
    }
    size_t faces = 0;
    for (auto it = hp1::engine_bad.lower_bound({id, hp1::Ids3{}}); it != hp1::engine_bad.end() && it->first.first == id;
         ++it) {
      const auto& ids = it->first.second;
      const auto& f = it->second;
      out << "NATIVE3D_HP1 rank=" << rank << " cell=" << id << " face=" << ids[0] << ',' << ids[1] << ',' << ids[2]
          << " facet=" << f.facet << " marker=" << f.marker << " error=" << f.error << " allowed=" << f.allowed
          << " ratio=" << f.error / f.allowed << " fx=" << f.centroid[0] << " fy=" << f.centroid[1]
          << " fz=" << f.centroid[2] << " cx=" << centre[0] << " cy=" << centre[1] << " cz=" << centre[2] << '\n';
      ++faces;
      ++rows;
    }
    if (!faces) {
      ++without;
      out << "NATIVE3D_HP1 rank=" << rank << " cell=" << id << " face=none cx=" << centre[0] << " cy=" << centre[1]
          << " cz=" << centre[2] << '\n';
    }
  }
  out << "NATIVE3D_HP1_SUM rank=" << rank << " stage_geometry_bad=" << stage_geometry_bad
      << " census_bad_cells=" << cells << " rows=" << rows << " cells_without_face=" << without << '\n';
  std::cout << out.str() << std::flush;
  hp1::engine_bad.clear();
}

"""
OBSERVE_OLD = """bool EngineControl::ObserveProgress(EngineContext& context, Owned& working,
"""
STAGE_OLD = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
  }
  return NotifyStageObserver(context, stage, working);
"""
STAGE_NEW = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
    // HP1 probe (print-only, scratch): the geometry-bad cells of the hand-over census, once per process.
    if (SU2NativeHP1::Enabled() && !SU2NativeHP1::handover_printed && std::strcmp(stage, "length_collapse_exit") == 0)
      try {
        HP1PrintHandover(world.rank, selection, working, p.geometry_bad_cells);
      } catch (...) {}
  }
  return NotifyStageObserver(context, stage, working);
"""

EDITS = {
    L + '/CNativeLocalCore3DSurface.cpp': [
        ('#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"\n',
         '#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"\n' + CORE_INCLUDE),
        (SURFACE_REFUSE_OLD, SURFACE_REFUSE_NEW), (SECOND_OLD, SECOND_NEW), (METRIC_OLD, METRIC_NEW),
        (LENGTH_OLD, LENGTH_NEW), (DISTANCE_OLD, DISTANCE_NEW)],
    L + '/CNativeLocalCore3DSurfaceFlips.inc': [(FLIP_DONE_OLD, FLIP_DONE_NEW), (FLIP_REFUSED_OLD, FLIP_REFUSED_NEW)],
    E + '/NativeRemeshRun.inc': [(BEGIN_OLD, BEGIN_NEW), (DUMP_OLD, DUMP_NEW)],
    A + '/CNativeRemesher3D.cpp': [('#include "../../include/adaptation/CNativeLocalCore3D.hpp"\n',
                                    '#include "../../include/adaptation/CNativeLocalCore3D.hpp"\n' + TOP_INCLUDE)],
    A + '/CNativeEngine3D.cpp': [('#include "native_engine3d/EngineQualityStall.hpp"\n',
                                  '#include "native_engine3d/EngineQualityStall.hpp"\n' + TOP_INCLUDE)],
    E + '/EngineSelectionCensus.cpp': [(DEBT_OLD, DEBT_NEW), (MEASURE_OLD, MEASURE_NEW)],
    E + '/EngineControl.cpp': [(OBSERVE_OLD, PRINT_FUNCTION + OBSERVE_OLD), (STAGE_OLD, STAGE_NEW)],
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def head_text(path):
    return subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{path}'], capture_output=True, text=True,
                          check=True).stdout


def edited():
    """{path: (HEAD text, edited text)}; each anchor exactly once, in order."""
    assert head_text(ENUM_FILE).count(ENUM_LINE) == 1, f'{ENUM_FILE}: the SurfaceRefusal enum line changed'
    out = {}
    for path, pairs in EDITS.items():
        head = text = head_text(path)
        for old, new in pairs:
            assert text.count(old) == 1, f'{path}: anchor occurs {text.count(old)} times: {old.splitlines()[0]!r}'
            text = text.replace(old, new)
        out[path] = (head, text)
    return out


def main():
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--new', action='store_true')
    parser.add_argument('--diff', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    if args.list:
        print('\n'.join(sorted(EDITS)))
        return 0
    if args.new:
        print(NEW)
        return 0
    files = edited()
    if args.diff:
        for path, (head, text) in files.items():
            sys.stdout.writelines(difflib.unified_diff(head.splitlines(True), text.splitlines(True), f'a/{path}',
                                                       f'b/{path}'))
        sys.stdout.writelines(difflib.unified_diff([], HEADER.splitlines(True), '/dev/null', f'b/{NEW}'))
        return 0
    root = Path(args.root).resolve()
    for path, (head, _) in files.items():
        assert (root / path).read_text() == head, f'{root / path} is not the HEAD file'
    assert not (root / NEW).exists(), f'{root / NEW} exists already'
    for path, (_, text) in files.items():
        (root / path).write_text(text)
    (root / NEW).write_text(HEADER)
    print(f'HP1 applied to {root}: {len(files)} edited files + {NEW} (header sha256 {sha(HEADER.encode())[:16]})')
    for path, (_, text) in sorted(files.items()):
        print(f'  {path} sha256 {sha(text.encode())[:16]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
