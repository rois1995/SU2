"""BORDER1 probe P0 (N/BORDER1_STUDY.txt section 7; coordinator order 2026-12-06): a PRINT-ONLY scratch probe, never
committed. The script edits three HEAD files in place and adds one new include (CNativeLocalCore3DB1P0.inc, copied from
this folder); the chain restores them with `git checkout` and removes the new file (also from its EXIT trap).

The probe runs only when the worker sets CoreOptions::b1p0_rank (timings on, the closure pass, stage 0), at the end of
the closure-pass patch step after the QC1 seed loop:
  P0a  feature classes S / F / O / X of every core-bad cell;
  P0b  a dry PORT1 ladder (pruned rungs: three moves, the optimizer with work 160; PORT1 decision 2.3; Option 1 rule B3)
       on the S and F features: every candidate is undone, no Install, ids from a private sequence (base 2^59);
  P0c  every long edge with its reason and, for a refused split, the spoke test and the longest other ring edge;
  P0d  every live cell (sorted point ids, bad flag) for the offline claim simulation.
Files b1p0_{features,badcells,edges,cells,summary}_r<rank>.txt in the run folder; one stdout row NATIVE3D_B1P0.
Every other path is HEAD: Attempt::dry is false outside the probe, so FarRule, DebtRule, the optimizer work, Relabel
and Trial take their HEAD branches; b1p0_rank stays -1 without timings, outside the closure pass and after stage 0.

Asserts: each edited file equals HEAD before the edit (HEAD read from this repository); each anchor occurs exactly once;
the new include does not exist yet (or holds the same text). Nothing is written before every anchor matched.
Usage: apply_b1p0.py [--list | --new] [--root <tree root>]
  --list  the edited tracked files, one per line;  --new  the added file;  --root  apply to another tree (dry check)."""
from argparse import ArgumentParser
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
HEADER = 'Common/include/adaptation/CNativeLocalCore3D.hpp'
PATCH = 'Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp'
RUN = 'Common/src/adaptation/native_engine3d/NativeRemeshRun.inc'
FILES = (HEADER, PATCH, RUN)
NEW = 'Common/src/adaptation/native_local/CNativeLocalCore3DB1P0.inc'
NEW_SOURCE = HERE / 'CNativeLocalCore3DB1P0.inc'

# ---- CNativeLocalCore3D.hpp: the probe switch in CoreOptions ----------------------------------------------------------
H_OPTION_OLD = '  bool port1_split = false;\n'
H_OPTION_NEW = H_OPTION_OLD + """  // BORDER1 P0 (SCRATCH, never committed): the rank of the print-only probe at the end of the closure-pass patch step;
  // -1 = off. The worker sets it only with timings, in the closure pass of stage 0.
  int b1p0_rank = -1;
"""

# ---- CNativeLocalCore3DPatch.cpp ------------------------------------------------------------------------------------------
P_INCLUDE_OLD = '#include <ostream>\n'
P_INCLUDE_NEW = P_INCLUDE_OLD + '#include <cstdio>    // BORDER1 P0 (scratch): probe files\n#include <iostream>  // BORDER1 P0\n#include <sstream>   // BORDER1 P0\n'
P_WORK_OLD = 'using Ids = std::array<Id, 3>;\n'
P_WORK_NEW = P_WORK_OLD + 'constexpr size_t B1P0OptimizerWork = 160;  // BORDER1 P0 (scratch): the PORT1 ladder optimizer work\n'
P_ATTEMPT_OLD = '    enum class Kind { Optimizer, Flip, Move } kind = Kind::Optimizer;\n'
P_ATTEMPT_NEW = P_ATTEMPT_OLD + """    // BORDER1 P0 (scratch): a dry probe candidate (PORT1 ladder decision, never installed), its refusal class and its
    // private id sequence. False for every production attempt.
    bool dry = false;
    unsigned dry_reason = 0;
    IdSequence* dry_ids = nullptr;
"""
P_FAR_OLD = '    return mesh_.options_.closure || patch.kind != Attempt::Kind::Optimizer;\n'
P_FAR_NEW = '    return !patch.dry && (mesh_.options_.closure || patch.kind != Attempt::Kind::Optimizer);  // BORDER1 P0: dry\n'
P_DEBT_OLD = '    return mesh_.options_.closure && patch.kind == Attempt::Kind::Optimizer;\n'
P_DEBT_NEW = '    return !patch.dry && mesh_.options_.closure && patch.kind == Attempt::Kind::Optimizer;  // BORDER1 P0: dry\n'
P_DECL_OLD = '  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);\n'
P_DECL_NEW = P_DECL_OLD + """  // BORDER1 P0 (SCRATCH, CNativeLocalCore3DB1P0.inc): the print-only dry ladder and dumps of the closure pass.
  class B1P0Probe;
  void B1P0Run();
  PatchRefusal B1P0Decision(Attempt& patch);
  PatchRefusal ProposeInteriorMove(Attempt& patch, Id vertex, long double step);
"""
P_RUN_OLD = '    Repair(seed->cell);\n  }\n}\n'
P_RUN_NEW = """    Repair(seed->cell);
  }
  // BORDER1 P0 (scratch, print-only): after the seed loop; it never installs a change.
  if (mesh_.options_.b1p0_rank >= 0) B1P0Run();
}
"""
P_OPT_WORK_OLD = '  options.maximum_work = PatchOptimizerWork;\n'
P_OPT_WORK_NEW = '  options.maximum_work = patch.dry ? B1P0OptimizerWork : PatchOptimizerWork;  // BORDER1 P0: dry work\n'
P_OPT_CHECK_OLD = '  if (patch.report.trials > PatchOptimizerWork ||'
P_OPT_CHECK_NEW = '  if (patch.report.trials > (patch.dry ? B1P0OptimizerWork : PatchOptimizerWork) ||'
P_IDS_OLD = '    const Id real = ids_.Take();\n'
P_IDS_NEW = '    const Id real = (patch.dry_ids ? *patch.dry_ids : ids_).Take();  // BORDER1 P0: private dry ids\n'
P_TRIAL_OLD = '  tally.bad_after = patch.bad_after;\n'
P_TRIAL_NEW = P_TRIAL_OLD + '  if (patch.dry) return B1P0Decision(patch);  // BORDER1 P0: the PORT1 ladder decision (2.3)\n'
P_INC_OLD = '#include "CNativeLocalCore3DPatchRungs.inc"\n'
P_INC_NEW = P_INC_OLD + '#include "CNativeLocalCore3DB1P0.inc"  // BORDER1 P0 (scratch)\n'

# ---- NativeRemeshRun.inc: set the probe rank ------------------------------------------------------------------------------
R_OPTION_OLD = '      options.port1_split = options.closure;\n'
R_OPTION_NEW = R_OPTION_OLD + """      // BORDER1 P0 (SCRATCH, never committed): the print-only probe, timings only, closure pass of stage 0.
      options.b1p0_rank = report && options.closure && stage == 0 ? workers.rank : -1;
"""

EDITS = {
    HEADER: ((H_OPTION_OLD, H_OPTION_NEW),),
    PATCH: ((P_INCLUDE_OLD, P_INCLUDE_NEW), (P_WORK_OLD, P_WORK_NEW), (P_ATTEMPT_OLD, P_ATTEMPT_NEW),
            (P_FAR_OLD, P_FAR_NEW), (P_DEBT_OLD, P_DEBT_NEW), (P_DECL_OLD, P_DECL_NEW), (P_RUN_OLD, P_RUN_NEW),
            (P_OPT_WORK_OLD, P_OPT_WORK_NEW), (P_OPT_CHECK_OLD, P_OPT_CHECK_NEW), (P_IDS_OLD, P_IDS_NEW),
            (P_TRIAL_OLD, P_TRIAL_NEW), (P_INC_OLD, P_INC_NEW)),
    RUN: ((R_OPTION_OLD, R_OPTION_NEW),),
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
    print(f'BORDER1 P0 probe applied ({len(FILES)} files + {NEW})')


if __name__ == '__main__':
    main()
