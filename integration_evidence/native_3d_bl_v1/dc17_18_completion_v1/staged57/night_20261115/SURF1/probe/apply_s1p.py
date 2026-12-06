"""SURF1 probe P0 (N/SURF1/SURF1_PLAN.md section 7): a PRINT-ONLY scratch probe, never committed. The script edits three
HEAD files in place and adds one new include (CNativeLocalCore3DSURF1P0.inc, copied from this folder); the chain
restores them with `git checkout` and removes the new file (also from its EXIT trap).

Where it runs: only with the report flag (options.timings -> PassStats::report) and only in the closure pass of the QC1
branch (options.port1_split), right BEFORE Mesh::Port1Splits, i.e. where SURF1 would run. RunPass calls
Mesh::S1PCensus there. What it prints: see the include (one NATIVE3D_SURF1_P0 row per long surface edge with the dry
ladder A/B/C/D, one uncapped NATIVE3D_SURF1_P0_SUM row per call with the unresolved points and the bad-cell reach
before and after).
Print-only: no decision reads these values. Every trial is evaluated on copies (Mesh::Prepare is const); the shared
calls are SurfaceGeometry::Place (never accepted), Samples and OnEntityFace (queries), and one temporary point row
appended and removed without reallocation.

Asserts: each edited file equals HEAD before the edit (HEAD read from this repository); each anchor occurs exactly once;
the new include does not exist yet (or holds the same text). Nothing is written before every anchor matched.
Usage: apply_s1p.py [--list | --new] [--root <tree root>]
  --list  the edited tracked files, one per line;  --new  the added file;  --root  apply to another tree (dry check)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
PASS = 'Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp'
SURFACE = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurface.cpp'
FILES = (HEADER, PASS, SURFACE)
NEW = 'Common/src/adaptation/native_local/CNativeLocalCore3DSURF1P0.inc'
NEW_SOURCE = HERE / 'CNativeLocalCore3DSURF1P0.inc'

# ---- CNativeLocalCore3D.hpp: the probe's friend and its entry (private, after the last data member of Mesh) ---------
H_MEMBER_OLD = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
};
"""
H_MEMBER_NEW = """  uint64_t work_start_ = 0;
  std::vector<Slot> work_points_;
  // SURF1 PROBE P0 (scratch, never committed; N/SURF1/probe/apply_s1p.py): print-only, report flag, closure pass.
  friend struct Surf1Probe;
  void S1PCensus(SurfaceGeometry* geometry, IdSequence& point_ids, size_t cell_limit);
};
"""

# ---- CNativeLocalCore3DPass.cpp: the census call in RunPass, before Port1Splits ------------------------------------
P_RUN_OLD = """    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""
P_RUN_NEW = """    if (options.port1_split && stats.report) S1PCensus(surface, point_ids, cell_limit);  // SURF1 PROBE P0 (scratch)
    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
"""

# ---- CNativeLocalCore3DSurface.cpp: the probe include at the end of the namespace ------------------------------------
S_END_OLD = """}  // namespace SU2NativeLocal3D
"""
S_END_NEW = """#include "CNativeLocalCore3DSURF1P0.inc"  // SURF1 PROBE P0 (scratch, never committed)
}  // namespace SU2NativeLocal3D
"""

EDITS = {
    HEADER: ((H_MEMBER_OLD, H_MEMBER_NEW),),
    PASS: ((P_RUN_OLD, P_RUN_NEW),),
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
    print(f'SURF1 P0 probe applied ({len(FILES)} files + {NEW})')


if __name__ == '__main__':
    main()
