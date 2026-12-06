"""LEPP1 probe P1 (N/LEPP1/LEPP1_PLAN.md section 9; coordinator order 2026-12-06): a PRINT-ONLY scratch probe, never
committed. The script edits four HEAD files in place and adds one new include (CNativeLocalCore3DLEPP1P1.inc, copied
from this folder); the chain restores them with `git checkout` and removes the new file (also from its EXIT trap).

Where it runs: only with the report flag (options.timings -> PassStats::report) and only in the closure-pass split
step. Mesh::Port1Splits sets the Split hook active around its SplitSweeps call (P1Begin(stats.report)) and clears it
after (also by a scope guard); RunPass calls the census Mesh::P1Census right after Port1Splits when port1_split and
report are set. Port1Splits runs only with options.port1_split (= the closure pass of the QC1 branch).
What it prints (see the include): at each spoke (Size) and positivity (Validity) refusal of Mesh::Split during those
sweeps (first refusal per edge), at each long edge left after the sweeps, and at each long surface edge (a dry
SplitSurface trial with the progress test on; the closure pass runs no SplitSurface, so the trial is the only way to
get its refusal reason): the edge, L, the class (wall / interior / surface), the failing rim point, and for three
placements (HEAD point + average; metric midpoint + linear tensor; HEAD point + A#B) max new edge / L, the spoke pass
and the exact positivity. At most 2000 rows per rank; one uncapped NATIVE3D_LEPP1_P1_SUM row per census.
Print-only: no decision reads these values. The hook and the census evaluate placements on copies; Split's own
refusal path (restore of the point slot) runs before the hook. The only shared call is SurfaceGeometry::Place
(never accepted), the same call that every refused SplitSurface makes.

Asserts: each edited file equals HEAD before the edit (HEAD read from this repository); each anchor occurs exactly once;
the new include does not exist yet (or holds the same text). Nothing is written before every anchor matched.
Usage: apply_p1.py [--list | --new] [--root <tree root>]
  --list  the edited tracked files, one per line;  --new  the added file;  --root  apply to another tree (dry check)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
CHANGES = 'Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp'
PASS = 'Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp'
SURFACE = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp'
FILES = (HEADER, CHANGES, PASS, SURFACE)
NEW = 'Common/src/adaptation/native_local/CNativeLocalCore3DLEPP1P1.inc'
NEW_SOURCE = HERE / 'CNativeLocalCore3DLEPP1P1.inc'

# ---- CNativeLocalCore3D.hpp: the probe members (private, after the last data member) ---------------------------------
H_MEMBER_OLD = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
};
"""
H_MEMBER_NEW = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
  // LEPP1 PROBE P1 (scratch, never committed; N/LEPP1/p1/apply_p1.py): print-only, report flag, closure split step.
  struct P1Placement {
    double ratio = 0;
    bool spoke = false, positive = false;
    Slot worst = NoSlot;
  };
  void P1Begin(bool on);
  void P1Evaluate(Edge edge, const Ring& ring, Point p, const Tensor& tensor, double length, P1Placement& out) const;
  std::string P1Row(const char* kind, const char* reason, Edge edge, const Ring& ring, const Point* head) const;
  void P1SplitRefused(Edge edge, const Ring& ring, const char* reason);
  const char* P1SurfaceTrial(Edge edge, const Ring& ring, SurfaceGeometry* geometry, IdSequence& point_ids,
                             size_t cell_limit, Point& head, bool& placed);
  void P1Census(SurfaceGeometry* geometry, IdSequence& point_ids, size_t cell_limit);
  bool p1_active_ = false;
  std::vector<std::string> p1_split_rows_;
  std::set<std::array<Id, 2>> p1_split_seen_;
};
"""

# ---- CNativeLocalCore3DChanges.cpp: the Split hooks (spoke refusal; positivity refusal after the slot restore) --------
C_SPOKE_OLD = """        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);
      return Refusal::Size;
    }
"""
C_SPOKE_NEW = """        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);
      if (p1_active_) P1SplitRefused(edge, ring, "spoke");  // LEPP1 PROBE P1 (scratch, print-only)
      return Refusal::Size;
    }
"""
C_VALID_OLD = """  if (refusal != Refusal::None) {
    if (append)
      points_.pop_back();
    else
      points_[slot] = previous;
    return refusal;
  }
  RememberWorkPoints(plan);
  if (!append) free_points_.pop_back();
  point_ids.Take();
  Commit(plan, stamp);
  stats.Increment(stats.splits);
"""
C_VALID_NEW = """  if (refusal != Refusal::None) {
    if (append)
      points_.pop_back();
    else
      points_[slot] = previous;
    if (p1_active_ && refusal == Refusal::Validity) P1SplitRefused(edge, ring, "positivity");  // LEPP1 PROBE P1
    return refusal;
  }
  RememberWorkPoints(plan);
  if (!append) free_points_.pop_back();
  point_ids.Take();
  Commit(plan, stamp);
  stats.Increment(stats.splits);
"""

# ---- CNativeLocalCore3DPass.cpp: the hook window in Port1Splits and the census call in RunPass ----------------------
P_PORT1_OLD = """  const SweepCounters before = stats;
  const auto done = SplitSweeps(point_ids, cell_limit, stats);
  if (!stats.report) return;
"""
P_PORT1_NEW = """  const SweepCounters before = stats;
  // LEPP1 PROBE P1 (scratch, print-only): the Split hook is active only during these sweeps and only with report.
  struct P1End {
    Mesh& mesh;
    ~P1End() { mesh.P1Begin(false); }
  } p1_end{*this};
  P1Begin(stats.report);
  const auto done = SplitSweeps(point_ids, cell_limit, stats);
  P1Begin(false);
  if (!stats.report) return;
"""
P_RUN_OLD = """    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""
P_RUN_NEW = """    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.port1_split && stats.report) P1Census(surface, point_ids, cell_limit);  // LEPP1 PROBE P1 (scratch)
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""

# ---- CNativeLocalCore3DSurface.cpp: the probe include at the end of the namespace ------------------------------------
S_END_OLD = """}  // namespace SU2NativeLocal3D
"""
S_END_NEW = """#include "CNativeLocalCore3DLEPP1P1.inc"  // LEPP1 PROBE P1 (scratch, never committed)
}  // namespace SU2NativeLocal3D
"""

EDITS = {
    HEADER: ((H_MEMBER_OLD, H_MEMBER_NEW),),
    CHANGES: ((C_SPOKE_OLD, C_SPOKE_NEW), (C_VALID_OLD, C_VALID_NEW)),
    PASS: ((P_PORT1_OLD, P_PORT1_NEW), (P_RUN_OLD, P_RUN_NEW)),
    SURFACE: ((S_END_OLD, S_END_NEW),),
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
    print(f'LEPP1 P1 probe applied ({len(FILES)} files + {NEW})')


if __name__ == '__main__':
    main()
