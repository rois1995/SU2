"""D1 prototype (coordinator order after BORDER1/PROPOSAL_STUDY.txt, Design 1): in the closure pass only, the split
sweeps block a split only when its ring holds a cell of the shell of an unresolved surface edge. Every other split check
(closed ring, length > LongEdge, Fits, the spoke / progress test, the exact positivity) is the HEAD check, in the HEAD
order. The script edits the HEAD files in place; the chain restores them with `git checkout` (also from its EXIT trap).
One prototype driver runs both variants through a SCRATCH switch that is never committed:

  SU2_NATIVE_D1 unset / 0 / other   HEAD behaviour; no new row                                              (variant 0)
  1                                 the scoped block in Mesh::Port1Splits (the closure pass, PORT1A split step) (1)

The protected shells (Mesh::D1Protect, computed once at the start of Port1Splits from the core's own marks): every local
edge with BOTH ends marked `unresolved`, metric length > LongEdge, and an open ring (a physical face or a rank-border face
holds the edge). Its shell is the cells that hold both ends (Mesh::EdgeRing). These are the edges whose ends
MarkUnresolved / UnresolvedSurfacePoints marked (plus the local part of a long physical edge that a border meeting
marked). Each protected cell holds two unresolved points, so the scoped block refuses a subset of what the HEAD block
refuses: variant 1 only relaxes. The shells do not change during the sweeps: a split changes only its own ring, and a
ring that holds a protected cell is refused, so no protected cell dies and no new cell holds both ends of a protected
edge. The block in Mesh::Split and in the candidate filter of Mesh::SplitSweeps calls Mesh::SplitBlocked, which is the
HEAD Mesh::Blocked unless the scoped block is active. The quality sweep, the edge removal plans and the patches keep the
HEAD block; the scoped block is switched off at the end of Port1Splits.

Print-only row (R11, with the report flag; only in variant 1): NATIVE3D_LOCAL_D1 rank stage pass protected_edges
protected_cells unblocked_done (accepted splits that the HEAD block refuses) unblocked_refused (such splits refused by
another split check) still_blocked (long edges left after the sweeps whose ring the scoped block refuses = left_blocked
of the PORT1 row) left_head_blocked (long edges left that the HEAD block refuses but the scoped block allows; another
check refused them) cells_before cells_after cell_growth (live cells of the rank around the split step).

Asserts: each target file equals HEAD before the edit; each anchor occurs exactly once.
Usage: apply_d1.py [--list] [--root <repo root>]  (--list prints the changed files, one per line)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
PASS = 'Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp'
CHANGES = 'Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp'
RUN = 'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc'
FILES = (HEADER, PASS, CHANGES, RUN)

# ---- CNativeLocalCore3D.hpp --------------------------------------------------------------------------------------------
H_COUNT_OLD = """  size_t left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
};
"""
H_COUNT_NEW = """  size_t left_physical = 0, left_border = 0, left_blocked = 0, left_refused = 0;
  // D1 PROTOTYPE (scratch, never committed; BORDER1/d1/apply_d1.py): print-only counters of the scoped split block.
  bool d1_on = false;
  size_t d1_protected_edges = 0, d1_protected_cells = 0, d1_unblocked_done = 0, d1_unblocked_refused = 0,
         d1_left_head_blocked = 0, d1_cells_before = 0, d1_cells_after = 0;
};
"""
H_DECL_OLD = """  void Port1Splits(IdSequence& point_ids, size_t cell_limit, PassStats& stats);
"""
H_DECL_NEW = H_DECL_OLD + """  // D1 PROTOTYPE (scratch): the split block (HEAD Blocked, or the scoped block inside Port1Splits) and the shells.
  bool SplitBlocked(const std::vector<Slot>& cells) const;
  void D1Protect(Port1SplitCounters& row);
"""
H_MEMBER_OLD = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
};
"""
H_MEMBER_NEW = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
  // D1 PROTOTYPE (scratch): the scoped block is active only inside Port1Splits; one mark per protected cell slot.
  bool d1_active_ = false;
  std::vector<char> d1_protected_;
};
"""

# ---- CNativeLocalCore3DPass.cpp ----------------------------------------------------------------------------------------
P_INCLUDE_OLD = '#include <algorithm>\n'
P_INCLUDE_NEW = '#include <algorithm>\n#include <cstdlib>  // D1 PROTOTYPE (scratch): std::getenv\n#include <cstring>\n'
P_MODE_OLD = 'double ReportClock(const PassStats& stats) { return stats.report ? SU2_MPI::Wtime() : 0.0; }\n'
P_MODE_NEW = P_MODE_OLD + """
// D1 PROTOTYPE (scratch, never committed): SU2_NATIVE_D1=1 selects the scoped split block of the closure pass.
bool D1PrototypeMode() {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_D1");
    return value && std::strcmp(value, "1") == 0;
  }();
  return on;
}
"""
P_FUNCTIONS_OLD = 'size_t Mesh::SplitSweeps(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {\n'
P_FUNCTIONS_NEW = """// ---- D1 PROTOTYPE (scratch, never committed; BORDER1/d1/apply_d1.py) -----------------------------------------------
// The HEAD block outside Port1Splits. Inside it (variant 1): refuse only a ring that holds a protected cell.
bool Mesh::SplitBlocked(const std::vector<Slot>& cells) const {
  if (!d1_active_) return Blocked(cells);
  return options_.surface_first && std::any_of(cells.begin(), cells.end(), [this](Slot c) {
           return c < d1_protected_.size() && d1_protected_[c];
         });
}

// Mark the shell of every unresolved surface edge: both ends marked unresolved (the core's own marks), metric length
// above LongEdge, and an open ring (a physical or a rank-border face holds the edge).
void Mesh::D1Protect(Port1SplitCounters& row) {
  d1_protected_.assign(cells_.size(), 0);
  for (const auto& use : Edges()) {
    const auto edge = use.edge;
    if (!points_[edge[0]].unresolved || !points_[edge[1]].unresolved || Length(edge) <= LongEdge) continue;
    const auto ring = EdgeRing(edge, use.cell);
    if (!ring.surface && !ring.border) continue;
    ++row.d1_protected_edges;
    for (const auto cell : ring.cells) {
      row.d1_protected_cells += d1_protected_[cell] ? 0 : 1;
      d1_protected_[cell] = 1;
    }
  }
}

""" + P_FUNCTIONS_OLD
P_FILTER_OLD = """      if (Blocked(ring.cells)) {
        stats.Increment(stats.blocked);
        continue;
      }
      candidates.push_back({-length, {points_[edge[0]].node.id, points_[edge[1]].node.id}, use});
"""
P_FILTER_NEW = """      if (SplitBlocked(ring.cells)) {  // D1 PROTOTYPE (scratch): HEAD Blocked unless the scoped block is active
        stats.Increment(stats.blocked);
        continue;
      }
      candidates.push_back({-length, {points_[edge[0]].node.id, points_[edge[1]].node.id}, use});
"""
P_CALL_OLD = """      stats.Increment(stats.evaluated_split);
      if (Split(edge, seed, point_ids, sweep_, cell_limit, stats) == Refusal::None) ++accepted;
"""
P_CALL_NEW = """      // D1 PROTOTYPE (scratch, print-only): a split that the HEAD block would refuse.
      const bool unblocked = d1_active_ && stats.report && Blocked(ring.cells);
      stats.Increment(stats.evaluated_split);
      const bool done = Split(edge, seed, point_ids, sweep_, cell_limit, stats) == Refusal::None;
      if (done) ++accepted;
      if (unblocked) ++(done ? stats.port1.d1_unblocked_done : stats.port1.d1_unblocked_refused);
"""
P_PORT1_OLD = """  const SweepCounters before = stats;
  const auto done = SplitSweeps(point_ids, cell_limit, stats);
  if (!stats.report) return;
"""
P_PORT1_NEW = """  const SweepCounters before = stats;
  // D1 PROTOTYPE (scratch): with SU2_NATIVE_D1=1 the split sweeps of this step use the scoped block (SplitBlocked).
  d1_active_ = D1PrototypeMode() && options_.surface_first;
  auto& d1 = stats.port1;
  d1.d1_on = d1_active_;
  if (d1_active_) D1Protect(d1);
  d1.d1_cells_before = live_cells_;
  const auto done = SplitSweeps(point_ids, cell_limit, stats);
  d1.d1_cells_after = live_cells_;
  // The scoped block ends with this step (the census below still reads it); the quality sweep uses the HEAD block.
  struct D1Release {
    Mesh& mesh;
    ~D1Release() {
      mesh.d1_active_ = false;
      mesh.d1_protected_.clear();
    }
  } release{*this};
  if (!stats.report) return;
"""
P_CENSUS_OLD = """    else if (Blocked(ring.cells))
      ++row.left_blocked;
    else
      ++row.left_refused;
"""
P_CENSUS_NEW = """    else if (SplitBlocked(ring.cells))  // D1 PROTOTYPE (scratch): the block in force
      ++row.left_blocked;
    else {
      ++row.left_refused;
      if (d1_active_ && Blocked(ring.cells)) ++row.d1_left_head_blocked;
    }
"""

# ---- CNativeLocalCore3DChanges.cpp -------------------------------------------------------------------------------------
C_SPLIT_OLD = """  if (old_length <= LongEdge) return Refusal::Ineligible;
  if (Blocked(ring.cells)) {
    stats.Count(Refusal::Blocked);
    return Refusal::Blocked;
  }
"""
C_SPLIT_NEW = """  if (old_length <= LongEdge) return Refusal::Ineligible;
  if (SplitBlocked(ring.cells)) {  // D1 PROTOTYPE (scratch): HEAD Blocked unless the scoped block is active
    stats.Count(Refusal::Blocked);
    return Refusal::Blocked;
  }
"""

# ---- NativeRemeshRun.inc -----------------------------------------------------------------------------------------------
R_PRINT_OLD = """        << " positivity=" << row.positivity << " split_other=" << row.split_other << '\\n';
    std::cout << out.str() << std::flush;
  }
"""
R_PRINT_NEW = R_PRINT_OLD + """
  // D1 PROTOTYPE (scratch, never committed): print-only row of the scoped split block (R11; variant 1 only).
  static void PrintLocalD1(int rank, size_t stage, unsigned pass, const SU2NativeLocal3D::Port1SplitCounters& row) {
    std::ostringstream out;
    out << "NATIVE3D_LOCAL_D1 rank=" << rank << " stage=" << stage << " pass=" << pass
        << " protected_edges=" << row.d1_protected_edges << " protected_cells=" << row.d1_protected_cells
        << " unblocked_done=" << row.d1_unblocked_done << " unblocked_refused=" << row.d1_unblocked_refused
        << " still_blocked=" << row.left_blocked << " left_head_blocked=" << row.d1_left_head_blocked
        << " cells_before=" << row.d1_cells_before << " cells_after=" << row.d1_cells_after
        << " cell_growth=" << static_cast<long long>(row.d1_cells_after) - static_cast<long long>(row.d1_cells_before)
        << '\\n';
    std::cout << out.str() << std::flush;
  }
"""
R_CALL_OLD = """        if (options.port1_split) PrintLocalPort1(workers.rank, stage, pass, counts.port1);
"""
R_CALL_NEW = R_CALL_OLD + """        if (options.port1_split && counts.port1.d1_on) PrintLocalD1(workers.rank, stage, pass, counts.port1);  // D1
"""

EDITS = {
    HEADER: ((H_COUNT_OLD, H_COUNT_NEW), (H_DECL_OLD, H_DECL_NEW), (H_MEMBER_OLD, H_MEMBER_NEW)),
    PASS: ((P_INCLUDE_OLD, P_INCLUDE_NEW), (P_MODE_OLD, P_MODE_NEW), (P_FUNCTIONS_OLD, P_FUNCTIONS_NEW),
           (P_FILTER_OLD, P_FILTER_NEW), (P_CALL_OLD, P_CALL_NEW), (P_PORT1_OLD, P_PORT1_NEW),
           (P_CENSUS_OLD, P_CENSUS_NEW)),
    CHANGES: ((C_SPLIT_OLD, C_SPLIT_NEW),),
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
        head = subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{target}'], capture_output=True, check=True).stdout
        assert (root / target).read_bytes() == head, f'{target} differs from HEAD'
        text = head.decode()
        for old, new in EDITS[target]:
            text = replace_once(text, old, new, target)
        texts[target] = text
    for target, text in texts.items():   # write only after every anchor of every file matched
        (root / target).write_text(text)
    print(f'D1 prototype applied ({len(FILES)} files)')


if __name__ == '__main__':
    main()
