"""NEAR prototype (coordinator order after GQA/NEAR_STUDY.txt, option 1): visible-cavity insertion when the
validity test of a surface split refuses. The script edits the HEAD files in place; the chain restores them with
`git checkout` (also from its EXIT trap). One prototype driver runs every variant through a SCRATCH switch that is
never committed:

  SU2_NATIVE_NEAR unset / 0 / other   HEAD behaviour; no new row                                       (variant 0)
  P                                   print-only probe (R11: only with the report flag): at each validity refusal of
                                      Mesh::SplitSurface grow the visible cavity of the new point, test its cone with
                                      Prepare + ExactlyPositive, NO commit; rows NATIVE3D_LOCAL_CAVITY(_TRY)   (P)
  1                                   the same cavity is committed instead of the validity refusal; every other split
                                      test (border, placement, outward, rule 2, metric floor, size, entity) is the
                                      HEAD test, in the HEAD order                                             (1)

Cavity growth (Mesh::GrowVisibleCavity): start from the edge ring. A cavity face is seen when the cone cell (the face
plus the new point, the opposite vertex replaced) is positive by the trial test AND the exact orientation. The cell
behind a face that is not seen joins the cavity; a face that is not seen and lies on a physical face or on a rank-border
face ends the try (stop=physical / stop=border), and so does a cell that this sweep already changed (stop=stamped:
the sweeps edit a cell at most once and defer a candidate whose ring holds such a cell). The two parent faces are split by the new point (as in HEAD), so they
are never coned and never crossed. Bounds: at most NearCavityCells (256) cells (stop=cap) and the split's cell limit
(Fits; stop=memory). The cone of all faces is then given to Mesh::Prepare with the HEAD parent replacements
(stop=topology / stop=exact when it refuses). P computes the worst core margin (Mesh::Margin) of the new cells and of
the old cavity cells only for the report.

Asserts: each target file equals HEAD before the edit; each anchor occurs exactly once.
Usage: apply_near.py [--list] [--root <repo root>]  (--list prints the changed files, one per line)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
SURFACE = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp'
RUN = 'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc'
FILES = (HEADER, SURFACE, RUN)

# ---- CNativeLocalCore3D.hpp --------------------------------------------------------------------------------------------
H_MODE_OLD = 'CollapseProbe FP3Probe();\n'
H_MODE_NEW = H_MODE_OLD + """// NEAR PROTOTYPE (scratch, never committed): SU2_NATIVE_NEAR = P (print-only cavity probe) or 1 (cavity commit).
enum class NearMode { Off, Probe, Commit };
NearMode NearPrototypeMode();
/*! Why a visible-cavity try ended. None: the cone of the cavity is a valid local mesh (Prepare and exact signs). */
enum class NearStop { None, Physical, Border, Stamped, Cap, Memory, Topology, Exact, Error };
constexpr size_t NearStopCount = static_cast<size_t>(NearStop::Error) + 1;
const char* NearStopName(NearStop stop);
"""
H_COUNT_OLD = """  double seconds_c_contact = 0, seconds_c_contact_build = 0;
  std::string c_changes;
};
"""
H_COUNT_NEW = """  double seconds_c_contact = 0, seconds_c_contact_build = 0;
  std::string c_changes;
  // NEAR PROTOTYPE (scratch): print-only counters of the visible-cavity tries (rows NATIVE3D_LOCAL_CAVITY(_TRY)).
  size_t n_tries = 0, n_found = 0, n_found_bad = 0, n_committed = 0, n_entity = 0, n_cells_max = 0, n_cells_sum = 0;
  std::array<size_t, NearStopCount> n_stops{};
  double n_worst_new = std::numeric_limits<double>::infinity();
  std::vector<std::string> n_rows;
  size_t n_rows_left = 0;
};
"""
H_MESH_OLD = '  bool ExactlyPositive(const Plan& plan) const;\n'
H_MESH_NEW = H_MESH_OLD + """  // NEAR PROTOTYPE (scratch): the visible cavity of a new surface point: its cells, its cone cells, why it ended.
  struct NearCavity {
    std::vector<Slot> cells;
    std::vector<Vertices> fresh;
    NearStop stop = NearStop::None;
  };
  NearCavity GrowVisibleCavity(const Ring& ring, const std::vector<PhysicalFace>& parents, Slot point,
                               uint32_t stamp, size_t cell_limit) const;
  std::optional<Plan> TryNearCavity(Edge edge, const Ring& ring, const std::vector<PhysicalFace>& parents,
                                    const std::vector<ReplacedFace>& replaced, Slot point, uint32_t stamp,
                                    size_t cell_limit, SurfaceCounters& stats, bool report) const;
  void RecordNearTry(Edge edge, const Ring& ring, const NearCavity& cavity, Slot point,
                     SurfaceCounters& stats) const;
"""

# ---- CNativeLocalCore3DSurface.cpp -------------------------------------------------------------------------------------
S_INCLUDE_OLD = '#include <cmath>\n'
S_INCLUDE_NEW = '#include <cmath>\n#include <cstdlib>  // NEAR PROTOTYPE (scratch): std::getenv\n'
S_FUNCTIONS_OLD = 'SurfaceRefusal Mesh::SplitSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, IdSequence& point_ids,\n'
S_FUNCTIONS_NEW = r"""// ---- NEAR PROTOTYPE (scratch, never committed; GQA/near/apply_near.py) ---------------------------------------------
// SU2_NATIVE_NEAR = P: at a validity refusal of SplitSurface, grow the visible cavity of the new point and report it
// (print-only, R11). SU2_NATIVE_NEAR = 1: commit that cavity instead of the refusal. Any other value: HEAD.
NearMode NearPrototypeMode() {
  static const auto mode = [] {
    const char* value = std::getenv("SU2_NATIVE_NEAR");
    if (!value || !value[0] || value[1]) return NearMode::Off;
    if (value[0] == 'P') return NearMode::Probe;
    if (value[0] == '1') return NearMode::Commit;
    return NearMode::Off;
  }();
  return mode;
}

const char* NearStopName(NearStop stop) {
  switch (stop) {
    case NearStop::None: return "found";
    case NearStop::Physical: return "physical";
    case NearStop::Border: return "border";
    case NearStop::Stamped: return "stamped";
    case NearStop::Cap: return "cap";
    case NearStop::Memory: return "memory";
    case NearStop::Topology: return "topology";
    case NearStop::Exact: return "exact";
    case NearStop::Error: return "error";
  }
  return "unknown";
}

namespace {
constexpr size_t NearCavityCells = 256;  // Growth bound of one try (cells of the cavity, the edge ring included).
constexpr size_t NearRowLimit = 100;     // Printed tries per pass and rank; the rest is counted in rows_left.
}  // namespace

Mesh::NearCavity Mesh::GrowVisibleCavity(const Ring& ring, const std::vector<PhysicalFace>& parents, Slot point,
                                         uint32_t stamp, size_t cell_limit) const {
  NearCavity cavity;
  cavity.cells = ring.cells;
  std::set<Slot> inside(ring.cells.begin(), ring.cells.end());
  // The two parent faces are split by the point (HEAD replacements): never coned, never crossed.
  const auto parent = [&](Slot cell, unsigned face) {
    return std::any_of(parents.begin(), parents.end(),
                       [&](const PhysicalFace& p) { return p.cell == cell && p.face == face; });
  };
  const auto boundary = [&](Slot cell, unsigned face) {
    const auto neighbor = cells_[cell].neighbors[face];
    const bool inner = neighbor >= 0 && inside.count(static_cast<Slot>(neighbor));
    return !inner && !parent(cell, face);
  };
  // The cone cell of a cavity face keeps the face and its orientation; the opposite vertex becomes the point.
  const auto cone = [&](Slot cell, unsigned face) {
    const auto& vertices = cells_[cell].vertices;
    return Replace(vertices, vertices[face], point);
  };
  // Each face is tested once, when its cell joins. The point is fixed, so a seen face stays seen, and an inner
  // face stays inner because the cavity only grows.
  std::vector<std::pair<Slot, unsigned>> faces;
  for (const auto cell : cavity.cells)
    for (unsigned k = 0; k < 4; ++k) faces.emplace_back(cell, k);
  for (size_t next = 0; next < faces.size(); ++next) {
    const auto [cell, face] = faces[next];
    if (!boundary(cell, face)) continue;
    const auto vertices = cone(cell, face);
    if (TrialPositive(vertices) && Positive(vertices)) continue;
    const auto neighbor = cells_[cell].neighbors[face];
    if (neighbor == Physical) {
      cavity.stop = NearStop::Physical;
      return cavity;
    }
    if (neighbor < 0) {
      cavity.stop = NearStop::Border;
      return cavity;
    }
    if (cavity.cells.size() >= NearCavityCells) {
      cavity.stop = NearStop::Cap;
      return cavity;
    }
    const auto added = static_cast<Slot>(neighbor);
    // The sweeps edit a cell at most once (their candidates defer a stamped ring); the cavity keeps that rule.
    if (cells_[added].stamp == stamp) {
      cavity.stop = NearStop::Stamped;
      return cavity;
    }
    cavity.cells.push_back(added);
    inside.insert(added);
    for (unsigned k = 0; k < 4; ++k) faces.emplace_back(added, k);
  }
  for (const auto cell : cavity.cells)
    for (unsigned k = 0; k < 4; ++k)
      if (boundary(cell, k)) cavity.fresh.push_back(cone(cell, k));
  if (!Fits(cavity.cells.size(), cavity.fresh.size(), cell_limit)) cavity.stop = NearStop::Memory;
  return cavity;
}

std::optional<Mesh::Plan> Mesh::TryNearCavity(Edge edge, const Ring& ring, const std::vector<PhysicalFace>& parents,
                                              const std::vector<ReplacedFace>& replaced, Slot point,
                                              uint32_t stamp, size_t cell_limit, SurfaceCounters& stats,
                                              bool report) const {
  const auto mode = NearPrototypeMode();
  if (mode == NearMode::Off || (mode == NearMode::Probe && !report)) return std::nullopt;
  NearCavity cavity;
  Plan plan;
  try {
    cavity = GrowVisibleCavity(ring, parents, point, stamp, cell_limit);
    if (cavity.stop == NearStop::None) {
      // The HEAD replacements of the two parent faces; the cone must match every other cavity face.
      plan = Prepare(cavity.cells, cavity.fresh, replaced);
      if (plan.refusal == Refusal::Validity || (plan.Accepted() && !ExactlyPositive(plan)))
        cavity.stop = NearStop::Exact;
      else if (!plan.Accepted())
        cavity.stop = NearStop::Topology;
    }
  } catch (...) {
    if (mode == NearMode::Commit) throw;  // The split's own handler restores the point (as for HEAD's Prepare).
    cavity.stop = NearStop::Error;        // The probe never changes the run.
  }
  if (report) RecordNearTry(edge, ring, cavity, point, stats);
  if (mode == NearMode::Commit && cavity.stop == NearStop::None) return plan;
  return std::nullopt;
}

void Mesh::RecordNearTry(Edge edge, const Ring& ring, const NearCavity& cavity, Slot point,
                         SurfaceCounters& stats) const {
  const bool found = cavity.stop == NearStop::None;
  ++stats.n_tries;
  ++stats.n_stops[static_cast<size_t>(cavity.stop)];
  stats.n_found += found;
  stats.n_cells_max = std::max(stats.n_cells_max, cavity.cells.size());
  stats.n_cells_sum += cavity.cells.size();
  constexpr double none = std::numeric_limits<double>::quiet_NaN();
  double worst_new = none, worst_old = none;
  size_t bad_new = 0;
  try {
    worst_old = std::numeric_limits<double>::infinity();
    for (const auto cell : cavity.cells) worst_old = std::min(worst_old, Margin(cells_[cell].vertices));
    if (found) {
      worst_new = std::numeric_limits<double>::infinity();
      for (const auto& vertices : cavity.fresh) {
        const double margin = Margin(vertices);
        worst_new = std::min(worst_new, margin);
        bad_new += margin < BadMargin;
      }
      stats.n_worst_new = std::min(stats.n_worst_new, worst_new);
      stats.n_found_bad += worst_new < BadMargin;
    }
  } catch (...) {
    worst_new = worst_old = none;
  }
  if (stats.n_rows.size() >= NearRowLimit) {
    ++stats.n_rows_left;
    return;
  }
  try {
    std::ostringstream out;
    out << std::setprecision(6) << "edge=" << points_[edge[0]].node.id << ',' << points_[edge[1]].node.id
        << " m=" << points_[point].node.id << " found=" << found << " stop=" << NearStopName(cavity.stop)
        << " ring=" << ring.cells.size() << " cavity=" << cavity.cells.size() << " fresh=" << cavity.fresh.size()
        << " worst_new=" << worst_new << " bad_new=" << bad_new << " worst_old=" << worst_old;
    stats.n_rows.push_back(out.str());
  } catch (...) {
  }
}

SurfaceRefusal Mesh::SplitSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, IdSequence& point_ids,
"""
S_PREPARE_OLD = """  Plan plan;
  try {
    plan = Prepare(ring.cells, fresh, replaced);
    if (plan.refusal == Refusal::Validity || (plan.Accepted() && !ExactlyPositive(plan))) {
      restore();
      return refuse(SurfaceRefusal::Validity);
    }
"""
S_PREPARE_NEW = """  Plan plan;
  bool near_cavity = false;  // NEAR PROTOTYPE (scratch)
  try {
    plan = Prepare(ring.cells, fresh, replaced);
    if (plan.refusal == Refusal::Validity || (plan.Accepted() && !ExactlyPositive(plan))) {
      // NEAR PROTOTYPE (scratch): P reports the visible cavity of the point; 1 commits it instead of this refusal.
      auto cavity = TryNearCavity(edge, ring, parents, replaced, slot, stamp, cell_limit, stats, report);
      if (!cavity) {
        restore();
        return refuse(SurfaceRefusal::Validity);
      }
      plan = std::move(*cavity);
      near_cavity = true;
    }
"""
S_ENTITY_OLD = """          if (report) stats.seconds_entity += ReportClock(report) - entity_start;
          restore();
          return refuse(SurfaceRefusal::Entity);
"""
S_ENTITY_NEW = """          if (report) stats.seconds_entity += ReportClock(report) - entity_start;
          if (report && near_cavity) ++stats.n_entity;  // NEAR PROTOTYPE (scratch)
          restore();
          return refuse(SurfaceRefusal::Entity);
"""
S_COMMIT_OLD = """  Commit(plan, stamp);
  geometry.Accept(std::move(placement));
"""
S_COMMIT_NEW = """  Commit(plan, stamp);
  if (report && near_cavity) ++stats.n_committed;  // NEAR PROTOTYPE (scratch)
  geometry.Accept(std::move(placement));
"""

# ---- NativeRemeshRun.inc -----------------------------------------------------------------------------------------------
R_PRINT_OLD = """  bool InstallLocalSurface(ReferencePreparation& preparation, const Owned& working, WorkerTrial& trial,
"""
R_PRINT_NEW = """  // NEAR PROTOTYPE (scratch, never committed): print-only rows of the visible-cavity tries of one pass (R11).
  static void PrintLocalCavity(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::SurfaceCounters& counts) {
    namespace core = SU2NativeLocal3D;
    const auto mode = core::NearPrototypeMode();
    if (mode == core::NearMode::Off) return;
    try {
      std::ostringstream out;
      out << "NATIVE3D_LOCAL_CAVITY rank=" << rank << " stage=" << stage << " pass=" << pass
          << " mode=" << (mode == core::NearMode::Probe ? 'P' : '1') << " tries=" << counts.n_tries
          << " found=" << counts.n_found << " found_bad=" << counts.n_found_bad << " committed=" << counts.n_committed
          << " entity=" << counts.n_entity;
      for (size_t k = 1; k < core::NearStopCount; ++k)
        out << " stop_" << core::NearStopName(static_cast<core::NearStop>(k)) << '=' << counts.n_stops[k];
      out << " cells_max=" << counts.n_cells_max << " cells_sum=" << counts.n_cells_sum
          << " worst_new=" << counts.n_worst_new << " refused_valid=" << counts.refused_valid
          << " rows_left=" << counts.n_rows_left << '\\n';
      for (const auto& row : counts.n_rows)
        out << "NATIVE3D_LOCAL_CAVITY_TRY rank=" << rank << " stage=" << stage << " pass=" << pass << ' ' << row << '\\n';
      std::cout << out.str() << std::flush;
    } catch (...) {
    }
  }

  bool InstallLocalSurface(ReferencePreparation& preparation, const Owned& working, WorkerTrial& trial,
"""
R_CALL_OLD = """          PrintLocalSurfacePass(workers.rank, pass, counts.surface);
"""
R_CALL_NEW = """          PrintLocalSurfacePass(workers.rank, pass, counts.surface);
          PrintLocalCavity(workers.rank, stage, pass, counts.surface);  // NEAR PROTOTYPE (scratch)
"""

EDITS = {
    HEADER: ((H_MODE_OLD, H_MODE_NEW), (H_COUNT_OLD, H_COUNT_NEW), (H_MESH_OLD, H_MESH_NEW)),
    SURFACE: ((S_INCLUDE_OLD, S_INCLUDE_NEW), (S_FUNCTIONS_OLD, S_FUNCTIONS_NEW), (S_PREPARE_OLD, S_PREPARE_NEW),
              (S_ENTITY_OLD, S_ENTITY_NEW), (S_COMMIT_OLD, S_COMMIT_NEW)),
    RUN: ((R_PRINT_OLD, R_PRINT_NEW), (R_CALL_OLD, R_CALL_NEW)),
}


def replace_once(text, old, new, where):
    assert text.count(old) == 1, f'{where}: anchor occurs {text.count(old)} times: {old[:70]!r}'
    return text.replace(old, new)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    if args.list:
        print('\n'.join(sorted(FILES)))
        return
    root = Path(args.root)
    texts = {}
    for target in FILES:
        head = subprocess.run(['git', '-C', str(root), 'show', f'HEAD:{target}'], capture_output=True, check=True).stdout
        assert (root / target).read_bytes() == head, f'{target} differs from HEAD'
        text = head.decode()
        for old, new in EDITS[target]:
            text = replace_once(text, old, new, target)
        texts[target] = text
    for target, text in texts.items():   # write only after every anchor of every file matched
        (root / target).write_text(text)
    print(f'NEAR prototype applied ({len(FILES)} files)')


if __name__ == '__main__':
    main()
