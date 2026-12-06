"""SURF1 Design 1 lab prototype (coordinator order 2026-12-06, after P0; N/SURF1/SURF1_PLAN.md section 3). SCRATCH,
never committed. The script edits four HEAD files in place and adds one new include (CNativeLocalCore3DSURF1D1.inc,
copied from this folder); the chain restores them with `git checkout` and removes the new file (also from its EXIT trap).
One prototype driver runs both variants through a scratch switch:

  SU2_NATIVE_SURF1 unset / 0 / other   HEAD behaviour; no new row                                             (variant 0)
  1                                    the SURF1 surface ladder sweep in the closure pass, before Port1Splits   (1)

Design 1 (details in the include's header): for every long surface edge (metric length > LongEdge) the rungs
  A  HEAD Mesh::SplitSurface + the surface progress test + the no-new-bad-cell rule (two added tests in SplitSurface,
     active only while Surf1Lab sets Mesh::surf1_checks_; HEAD callers never set it);
  B  the 2-2 surface flip (progress L(c-d) < L(e), altitude, far, entity, no-new-bad-cell; Prepare + exact signs);
  C  after a rule-2 refusal of A: side flips of the thin parents (B tests, L(new edge) < L(e)), then rung A.
The commits use the core paths only: SplitSurface (Commit, geometry.Accept, frozen row, the sweep stamp) and, for flips,
Mesh::RememberWorkPoints + Mesh::Commit with the sweep stamp + SurfaceGeometry::MarkSkinChanged. Rule 1 of SurfaceLength
orders the splits (Wait -> later sweep; Locked -> flip only). After the sweep, if anything changed, MarkUnresolved.
Only the closure branch runs it (options.port1_split, a surface geometry present); serial, OFF, CORE and 2D do not.

Print-only row (R11, report flag; variant 1 only): NATIVE3D_LOCAL_SURF1 rank stage pass sweeps tried accepted_A
accepted_B accepted_C side_flips refused (edges no rung resolved) border unresolved_before unresolved_after long_before
long_after cells_before cells_after seconds refused_A refused_B refused_C side_trials c_split (name:count lists; rung A
uses the SurfaceRefusal names plus progress / bad / locked).

Asserts: each edited file equals HEAD before the edit (HEAD read from this repository); each anchor occurs exactly once;
the new include does not exist yet (or holds the same text). Nothing is written before every anchor matched.
Usage: apply_s1d1.py [--list | --new] [--root <tree root>]
  --list  the edited tracked files, one per line;  --new  the added file;  --root  apply to another tree (dry check)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
PASS = 'Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp'
SURFACE = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp'
RUN = 'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc'
FILES = (HEADER, PASS, SURFACE, RUN)
NEW = 'Common/src/adaptation/native_local/CNativeLocalCore3DSURF1D1.inc'
NEW_SOURCE = HERE / 'CNativeLocalCore3DSURF1D1.inc'

# ---- CNativeLocalCore3D.hpp ------------------------------------------------------------------------------------------
H_COUNTERS_OLD = """/*! PORT1A print-only counters of the closure-pass splits (row NATIVE3D_LOCAL_PORT1, R11). No decision reads them. */
struct Port1SplitCounters {
"""
H_COUNTERS_NEW = """// ---- SURF1 D1 PROTOTYPE (scratch, never committed; N/SURF1/d1/apply_s1d1.py) ---------------------------------------
// Codes of the SURF1 rungs (index of the print-only counters below; the names are the row's list keys).
enum Surf1FlipCode : unsigned {
  Surf1FlipDone, Surf1FlipSeed, Surf1FlipBorder, Surf1FlipEndBorder, Surf1FlipIneligible, Surf1FlipFeature,
  Surf1FlipDegenerate, Surf1FlipMismatch, Surf1FlipProgress, Surf1FlipNewBorder, Surf1FlipExists, Surf1FlipPolygon,
  Surf1FlipMemory, Surf1FlipFlat, Surf1FlipDiagonal, Surf1FlipPhysical, Surf1FlipInvalid, Surf1FlipTopology,
  Surf1FlipInexact, Surf1FlipEntity, Surf1FlipSamples, Surf1FlipThin, Surf1FlipFar, Surf1FlipBad, Surf1FlipCount
};
inline constexpr const char* Surf1FlipNames[] = {
    "done", "seed", "border", "end_border", "ineligible", "feature", "degenerate", "mismatch", "progress", "new_border",
    "exists", "polygon", "memory", "flat", "diagonal", "physical", "invalid", "topology", "inexact", "entity", "samples",
    "thin", "far", "bad"};
static_assert(sizeof(Surf1FlipNames) / sizeof(Surf1FlipNames[0]) == Surf1FlipCount, "SURF1 flip names");
// Rung A: the SurfaceRefusal index (0 .. 14), then the two SURF1 tests and the rule-1 lock (flip only).
enum Surf1Reason : unsigned { Surf1ReasonProgress = 15, Surf1ReasonBad, Surf1ReasonLocked, Surf1ReasonCount };
static_assert(static_cast<unsigned>(SurfaceRefusal::Near) + 1 == Surf1ReasonProgress, "SURF1 rung-A codes");
inline constexpr const char* Surf1ReasonNames[] = {
    "none", "border", "ineligible", "walk", "protected", "feature", "trace", "duplicate", "outward", "size",
    "validity", "topology", "memory", "entity", "near", "progress", "bad", "locked"};
static_assert(sizeof(Surf1ReasonNames) / sizeof(Surf1ReasonNames[0]) == Surf1ReasonCount, "SURF1 reason names");
enum Surf1SideCode : unsigned {
  Surf1SideDone, Surf1SideIneligible, Surf1SideNoPlace, Surf1SideNotThin, Surf1SideNone, Surf1SideSplitFailed,
  Surf1SideCount
};
inline constexpr const char* Surf1SideNames[] = {"done", "ineligible", "no_place", "not_thin", "no_side",
                                                 "split_failed"};
static_assert(sizeof(Surf1SideNames) / sizeof(Surf1SideNames[0]) == Surf1SideCount, "SURF1 side names");

/*! SURF1 D1 print-only counters (row NATIVE3D_LOCAL_SURF1, R11). No decision reads them. */
struct Surf1Counters {
  bool on = false;
  size_t sweeps = 0, tried = 0, rung_a = 0, rung_b = 0, rung_c = 0, side_flips = 0, refused = 0, border = 0;
  size_t unresolved_before = 0, unresolved_after = 0, long_before = 0, long_after = 0, cells_before = 0,
         cells_after = 0;
  std::array<size_t, Surf1ReasonCount> a_codes{}, c_split_reasons{};
  std::array<size_t, Surf1FlipCount> b_codes{}, side_codes{};
  std::array<size_t, Surf1SideCount> c_codes{};
  double seconds = 0;
};

""" + H_COUNTERS_OLD
H_PORT1_OLD = """  size_t left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
};
"""
H_PORT1_NEW = """  size_t left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
  Surf1Counters s1;  // SURF1 D1 PROTOTYPE (scratch, never committed)
};
"""
H_MEMBER_OLD = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
};
"""
H_MEMBER_NEW = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
  // SURF1 D1 PROTOTYPE (scratch, never committed; N/SURF1/d1/apply_s1d1.py): the surface ladder sweep of the closure
  // pass (SU2_NATIVE_SURF1=1) and the two added split tests, active only while the sweep calls SplitSurface.
  friend struct Surf1Lab;
  void Surf1Sweep(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats);
  bool Surf1BadCell(const Vertices& vertices) const;
  bool surf1_checks_ = false;
  unsigned surf1_refusal_ = 0;
};
"""

# ---- CNativeLocalCore3DPass.cpp: the sweep before Port1Splits (closure branch only) --------------------------------
P_RUN_OLD = """    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""
P_RUN_NEW = """    if (options.port1_split && surface) Surf1Sweep(*surface, point_ids, cell_limit, stats);  // SURF1 D1 (scratch)
    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""

# ---- CNativeLocalCore3DSurface.cpp ----------------------------------------------------------------------------------
S_INCLUDE_OLD = '#include <algorithm>\n#include <cmath>\n'
S_INCLUDE_NEW = '#include <algorithm>\n#include <cmath>\n#include <cstdlib>  // SURF1 D1 PROTOTYPE (scratch): std::getenv\n#include <cstring>\n'
S_PROGRESS_OLD = """  if (progress_test && options_.split_progress) {
    const auto limit = Length(edge) * (1 - 1e-12);
"""
S_PROGRESS_NEW = """  // SURF1 D1 PROTOTYPE (scratch): the surface progress test of rung A (both halves and the two face spokes shorter
  // than the edge); only while the SURF1 sweep calls this function.
  if (surf1_checks_) {
    const auto limit = Length(edge) * (1 - 1e-12);
    bool shorter = TrialEdgeShorter(a, middle, limit) && TrialEdgeShorter(middle, b, limit);
    for (const auto& parent : parents)
      for (const auto vertex : OrientedFace(cells_[parent.cell].vertices, parent.face))
        if (vertex != edge[0] && vertex != edge[1]) shorter = shorter && TrialEdgeShorter(middle, points_[vertex], limit);
    if (!shorter) {
      surf1_refusal_ = Surf1ReasonProgress;
      return refuse(SurfaceRefusal::Size);
    }
  }
""" + S_PROGRESS_OLD
S_BAD_OLD = """    if (!plan.Accepted()) {
      restore();
      return refuse(SurfaceRefusal::Topology);
    }
    const auto entity_start = ReportClock(report);
"""
S_BAD_NEW = """    if (!plan.Accepted()) {
      restore();
      return refuse(SurfaceRefusal::Topology);
    }
    if (surf1_checks_) {  // SURF1 D1 PROTOTYPE (scratch): no more cells below BadMargin than in the ring
      size_t bad_old = 0, bad_new = 0;
      for (const auto cell : ring.cells) bad_old += Surf1BadCell(cells_[cell].vertices);
      for (const auto& child : plan.fresh) bad_new += Surf1BadCell(child.vertices);
      if (bad_new > bad_old) {
        restore();
        surf1_refusal_ = Surf1ReasonBad;
        return refuse(SurfaceRefusal::Size);
      }
    }
    const auto entity_start = ReportClock(report);
"""
S_END_OLD = """}  // namespace SU2NativeLocal3D
"""
S_END_NEW = """#include "CNativeLocalCore3DSURF1D1.inc"  // SURF1 D1 PROTOTYPE (scratch, never committed)
}  // namespace SU2NativeLocal3D
"""

# ---- NativeRemeshRun.inc: the print-only row ------------------------------------------------------------------------
R_PRINT_OLD = """        << " positivity=" << row.positivity << " split_other=" << row.split_other << '\\n';
    std::cout << out.str() << std::flush;
  }
"""
R_PRINT_NEW = R_PRINT_OLD + """
  // SURF1 D1 PROTOTYPE (scratch, never committed): print-only row of the surface ladder sweep (R11; variant 1 only).
  static void PrintLocalSurf1(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::Surf1Counters& s) {
    const auto list = [](const auto& counts, const char* const* names) {
      std::string text;
      for (size_t k = 0; k < counts.size(); ++k) {
        if (!counts[k]) continue;
        if (!text.empty()) text += ',';
        text += std::string(names[k]) + ':' + std::to_string(counts[k]);
      }
      return text.empty() ? std::string("-") : text;
    };
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_SURF1 rank=" << rank << " stage=" << stage << " pass=" << pass << " sweeps=" << s.sweeps
        << " tried=" << s.tried << " accepted_A=" << s.rung_a << " accepted_B=" << s.rung_b
        << " accepted_C=" << s.rung_c << " side_flips=" << s.side_flips << " refused=" << s.refused
        << " border=" << s.border << " unresolved_before=" << s.unresolved_before
        << " unresolved_after=" << s.unresolved_after << " long_before=" << s.long_before
        << " long_after=" << s.long_after << " cells_before=" << s.cells_before << " cells_after=" << s.cells_after
        << " seconds=" << s.seconds << " refused_A=" << list(s.a_codes, SU2NativeLocal3D::Surf1ReasonNames)
        << " refused_B=" << list(s.b_codes, SU2NativeLocal3D::Surf1FlipNames)
        << " refused_C=" << list(s.c_codes, SU2NativeLocal3D::Surf1SideNames)
        << " side_trials=" << list(s.side_codes, SU2NativeLocal3D::Surf1FlipNames)
        << " c_split=" << list(s.c_split_reasons, SU2NativeLocal3D::Surf1ReasonNames) << '\\n';
    std::cout << out.str() << std::flush;
  }
"""
R_CALL_OLD = """        if (options.port1_split) PrintLocalPort1(workers.rank, stage, pass, counts.port1);
"""
R_CALL_NEW = R_CALL_OLD + """        if (options.port1_split && counts.port1.s1.on) PrintLocalSurf1(workers.rank, stage, pass, counts.port1.s1);
"""

EDITS = {
    HEADER: ((H_COUNTERS_OLD, H_COUNTERS_NEW), (H_PORT1_OLD, H_PORT1_NEW), (H_MEMBER_OLD, H_MEMBER_NEW)),
    PASS: ((P_RUN_OLD, P_RUN_NEW),),
    SURFACE: ((S_INCLUDE_OLD, S_INCLUDE_NEW), (S_PROGRESS_OLD, S_PROGRESS_NEW), (S_BAD_OLD, S_BAD_NEW),
              (S_END_OLD, S_END_NEW)),
    RUN: ((R_PRINT_OLD, R_PRINT_NEW), (R_CALL_OLD, R_CALL_NEW)),
}


def replace_once(text, old, new, where):
    assert text.count(old) == 1, f'{where}: anchor occurs {text.count(old)} times: {old[:70]!r}'
    return text.replace(old, new)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--new', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    if args.list:
        print('\n'.join(sorted(FILES)))
        return
    if args.new:
        print(NEW)
        return
    root = Path(args.root)
    texts = {}
    for target in FILES:
        head = subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{target}'], capture_output=True, check=True).stdout
        assert (root / target).read_bytes() == head, f'{target} differs from HEAD'
        text = head.decode()
        for old, new in EDITS[target]:
            text = replace_once(text, old, new, target)
        texts[target] = text
    include = NEW_SOURCE.read_text()
    assert not (root / NEW).exists() or (root / NEW).read_text() == include, f'{NEW} exists with other text'
    for target, text in texts.items():   # write only after every anchor of every file matched
        (root / target).write_text(text)
    (root / NEW).write_text(include)
    print(f'SURF1 D1 prototype applied ({len(FILES)} files + {NEW})')


if __name__ == '__main__':
    main()
