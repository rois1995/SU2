"""ORD1 lab check (coordinator order 2026-12-06, after N/SURF1A/DIAG_rev8b_time.txt). SCRATCH, never committed.
The script puts the SURF1A rev-8b staged code (eleven files of N/SURF1A/staged_code, pinned by
reviews/staged_code_scratch8b.sha256) into a tree and adds ONE scratch edit to
Common/src/adaptation/native_engine3d/EngineControl.cpp (RoundHead::StartMetricCleanup), switched by SU2_NATIVE_ORD1:

  SU2_NATIVE_ORD1 unset / 0 / other   HEAD order (the edit computes the same values and makes the same collectives)
  1                                   fine repair before the optional metric cleanup (below)

The cause (DIAG_rev8b_time.txt): one stuck shape cell is left; RoundHead::Decide calls StartMetricCleanup (order 19)
before RequestFineRepair (order 21); the cleanup sets repairing=false and costs 249 s; after it, the fine move repairs
the cell in 3 rounds.

The edit, inside StartMetricCleanup, only where HEAD would START the cleanup (all HEAD guards passed: bidirectional,
no cleanup yet, Improvement, no candidate, quality not clean, census complete, no geometry / size / height debt, a
short edge on some rank):
  - with SU2_NATIVE_ORD1=1 the existing reduction `world.maximum(blocked)` becomes ONE reduction of
    2 * blocked + (j_bad_cells != 0); MAX >= 2 = blocked on some rank (HEAD's test), 1 = J debt on some rank. With the
    switch off the reduction is HEAD's. No new collective on this path;
  - when no rank has J debt (the remaining debt is q-bad shape cells only: quality not clean, no size / J / geometry /
    height debt), RequestFineRepair() runs first (its own guards: repairing, no surface target, no geometry or size
    repair mode, no cleanup). If it reopens a fine move on any rank, `any` is true and the cleanup does not start in
    this round; the reopened moves run as they do after the cleanup in HEAD. If no rank reopens one (none stuck, or
    every requested move is Done after a failed attempt), the cleanup starts in this round as in HEAD.
  - the extra RequestFineRepair call has the one Allreduce that HEAD's call at order 21 has; it runs only in rounds
    where HEAD starts the cleanup. All its inputs are rank-agreed (the guards above are reductions; `repairing`,
    `metric_cleanup`, the phase and the surface target are global); the switch is read once per process and is passed
    to every rank by mpirun -x, so all ranks take the same branch.
  - print-only (R11, timings): NATIVE3D_ORD1 rank round fine_first=1 reopened_any=<0|1> finished=<0|1>.
A fine-move attempt is made once per feature (FineRepairState Requested -> Done after a failed attempt), so the
fine-first branch can delay the cleanup only by the rounds of those attempts.

Asserts: each staged file equals its pinned digest; EngineControl.cpp equals HEAD before the edit (HEAD read from this
repository); the ten tracked targets exist and the new include does not; each anchor occurs exactly once. Nothing is
written before every check passed.
Usage: apply_ord1.py [--list | --new | --diff] [--root <tree root>]
  --list  the edited tracked files (ten staged + EngineControl.cpp), one per line;  --new  the added file;
  --diff  print the EngineControl.cpp edit as a unified diff and write nothing;  --root  apply to another tree."""
from argparse import ArgumentParser
import difflib
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SURF1A = HERE.parent
REPO = HERE.parents[6]
STAGED = SURF1A / 'staged_code'
MANIFEST = SURF1A / 'reviews/staged_code_scratch8b.sha256'
MANIFEST_SHA = '0cf518a9433b07d076b68570595073441be327df40e732d47bf72800e96b3484'
TARGET = {'CNativeLocalCore3D.hpp': 'Common/include/adaptation',
          'CNativeLocalCore3DPass.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalCore3DPatch.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalContact3D.hpp': 'Common/include/adaptation',
          'CNativeLocalContact3D.cpp': 'Common/src/adaptation/native_local',
          'CNativeMarkerTolerance3D.hpp': 'Common/include/adaptation',
          'CNativeLocalCore3DSurface.cpp': 'Common/src/adaptation/native_local',
          'CNativeLocalCore3DSurfaceFlips.inc': 'Common/src/adaptation/native_local',
          'NativeRemeshRun.inc': 'Common/src/adaptation/native_engine3d',
          'CNativeLocalCore3DSurface_tests.cpp': 'UnitTests/Common/adaptation',
          'native_local_fixture_access.hpp': 'UnitTests/Common/adaptation'}
NEW = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurfaceFlips.inc'
CONTROL = 'Common/src/adaptation/native_engine3d/EngineControl.cpp'

SWITCH_OLD = """// Admits the single optional short-edge pass after quality stalls.
RoundDecision RoundHead::StartMetricCleanup() {
"""
SWITCH_NEW = """// SCRATCH ORD1 (lab switch, never committed): SU2_NATIVE_ORD1=1 tries the fine repair of stuck shape cells before
// the optional metric cleanup. Read once per process; mpirun passes the same value to every rank.
static bool Ord1FineFirst() {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_ORD1");
    return value != nullptr && std::string(value) == "1";
  }();
  return on;
}

// Admits the single optional short-edge pass after quality stalls.
RoundDecision RoundHead::StartMetricCleanup() {
"""
GUARD_OLD = """    const auto progress = selection.Progress(working.size());
    if (!world.maximum(!progress.complete || progress.geometry_bad_cells || progress.size_bad_cells ||
                       progress.height_bad_cells || progress.height_unresolved_cells)) {
      bool short_edges = false;
      for (const auto& edge : selection.census.edges) short_edges |= edge.second.measure.length < CoarseningMetricEdge;
      if (world.maximum(short_edges)) {
"""
GUARD_NEW = """    const auto progress = selection.Progress(working.size());
    const bool blocked = !progress.complete || progress.geometry_bad_cells || progress.size_bad_cells ||
                         progress.height_bad_cells || progress.height_unresolved_cells;
    // SCRATCH ORD1: with the switch, the same single reduction also carries the J debt. MAX >= 2: some rank is
    // blocked (HEAD's test); MAX == 1: no rank is blocked and some rank has J debt; MAX == 0: q-bad cells only.
    const bool fine_first = Ord1FineFirst();
    const int cleanup_state =
        fine_first ? world.maximum(2 * int(blocked) + int(progress.j_bad_cells != 0)) : 2 * world.maximum(blocked);
    if (cleanup_state < 2) {
      bool short_edges = false;
      for (const auto& edge : selection.census.edges) short_edges |= edge.second.measure.length < CoarseningMetricEdge;
      if (world.maximum(short_edges)) {
        // SCRATCH ORD1: HEAD would start the cleanup here. When only q-bad shape cells are left, the fine repair is
        // tried first; the cleanup starts only when no rank reopened a fine move (none stuck, or all attempts Done).
        if (fine_first && cleanup_state == 0) {
          const auto fine = RequestFineRepair();
          if (context.options.timings)
            std::cout << "NATIVE3D_ORD1 rank=" << world.rank << " round=" << stats.rounds
                      << " fine_first=1 reopened_any=" << int(any)
                      << " finished=" << int(fine != RoundDecision::Proceed) << '\\n';
          if (fine != RoundDecision::Proceed) return fine;
          if (any) return RoundDecision::Proceed;
        }
"""
EDITS = ((SWITCH_OLD, SWITCH_NEW), (GUARD_OLD, GUARD_NEW))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pinned_staged():
    """The eleven staged files, checked against the pinned rev-8b manifest (its own digest is pinned here)."""
    manifest = MANIFEST.read_bytes()
    assert sha(manifest) == MANIFEST_SHA, f'{MANIFEST} is not the rev-8b scratch manifest'
    pins = {name: digest for digest, name in (line.split() for line in manifest.decode().splitlines() if line.strip())}
    assert sorted(pins) == sorted(TARGET), f'the manifest names {sorted(pins)}'
    files = {}
    for name, digest in pins.items():
        data = (STAGED / name).read_bytes()
        assert sha(data) == digest, f'staged_code/{name} is not the pinned rev-8b file'
        files[f'{TARGET[name]}/{name}'] = data
    return files


def edited_control():
    """EngineControl.cpp of HEAD with the two ORD1 edits (each anchor exactly once)."""
    text = subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{CONTROL}'], capture_output=True, text=True,
                          check=True).stdout
    head = text
    for old, new in EDITS:
        assert text.count(old) == 1, f'anchor occurs {text.count(old)} times: {old.splitlines()[1]!r}'
        text = text.replace(old, new)
    return head, text


def main():
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--new', action='store_true')
    parser.add_argument('--diff', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    tracked = sorted([path for path in (f'{folder}/{name}' for name, folder in TARGET.items()) if path != NEW] +
                     [CONTROL])
    if args.list:
        print('\n'.join(tracked))
        return 0
    if args.new:
        print(NEW)
        return 0
    head, control = edited_control()
    if args.diff:
        sys.stdout.writelines(difflib.unified_diff(head.splitlines(True), control.splitlines(True),
                                                   f'a/{CONTROL}', f'b/{CONTROL}'))
        return 0
    staged = pinned_staged()
    root = Path(args.root).resolve()
    current = (root / CONTROL).read_text()
    assert current == head, f'{root / CONTROL} is not the HEAD file'
    for path in staged:
        assert (root / path).exists() == (path != NEW), f'{root / path}: existence is not as staged (rev 8b)'
    for path, data in staged.items():
        (root / path).write_bytes(data)
    (root / CONTROL).write_text(control)
    print(f'ORD1 applied to {root}: {len(staged)} staged rev-8b files (new: {NEW}) + {CONTROL} '
          f'(sha256 {sha(control.encode())})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
