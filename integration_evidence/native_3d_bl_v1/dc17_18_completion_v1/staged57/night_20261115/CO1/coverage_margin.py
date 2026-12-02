"""CO1 timer-coverage margin (Codex CO1 pass 1 blocker 4, pass 2 blocker 4).

The standing gate (the G5 controller's check_timer_tree.py) requires 95 % named coverage on the boundary=final
summaries of every rank. CO1 removes seconds only where `Determinant()` runs: inside the existing `geometry_bound`
scopes and, through `PlanarReference` construction, inside `import` and `output` (the sidecar validation rebuilds the
reference; Codex CO1 pass 3, blocker 2). It adds no scope, timer call or row. This script uses the STANDING parser (check_timer_tree.snapshots / assess, with its MPI
stamp stripping) and computes, for every final summary, the named coverage if ALL `geometry_bound`, `import` and
`output` seconds of that summary vanished:
    worst = (named - removable) / (root - removable),  removable = geometry_bound + import + output exclusive seconds.
This per-scope bound is a report (a root made only of these scopes, e.g. mesh_output, gives 0). The GATE (Codex CO1
pass 4, blocker 2) gives each final summary a saving allowance s and an unattributed allowance: s = twice the largest
saving measured for its root in the A/B replays (--ab; the replays measure the remesh root), and s = 90 % for every
root without a measurement (replace, metric); for mesh_output the whole reference phase (the sidecar write and its
validation, which rebuilds the planar reference) may vanish and only the profiled plain mesh write (`mesh` of the
`NATIVE3D_STAGE stage=mesh_output` row of the same rank and occurrence) is retained; its unattributed seconds may
double. Coverage after the
change is then at least 1 - 2 u / (root (1 - s)), which must be >= 0.95 for every final summary.

Usage: coverage_margin.py --ab CLEAN CHANGED [--expect N] CASE_FOLDER...
"""

from argparse import ArgumentParser
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
STANDING = HERE.parent / 'ZR2' / 'G5' / 'build693' / 'S1' / 'trial1' / 'check_timer_tree.py'
TREE = runpy.run_path(str(STANDING), run_name='co1_timer_tree')
REMOVABLE = ('geometry_bound', 'import', 'output')


def mesh_write_profiles(run_folder):
    """(Codex CO1 pass 5) Per (rank, occurrence): the `mesh` seconds of the `NATIVE3D_STAGE stage=mesh_output` profile
    rows (the plain mesh write, before the reference sidecar and its validation), printed by rank 0 for every rank."""
    import re
    out, seen = {}, {}
    for path in sorted(Path(run_folder).glob('rank_output/*/rank.0/stdout')):
        for raw in path.open(errors='replace'):
            line = TREE['strip_mpi_prefixes'](raw)
            for part in re.split(r'(?=NATIVE3D_STAGE )', line):
                if not part.startswith('NATIVE3D_STAGE stage=mesh_output '):
                    continue
                fields = dict(re.findall(r'(\w+)=([^\s]+)', part))
                rank = fields['rank']
                seen[rank] = seen.get(rank, 0) + 1
                out[(rank, seen[rank])] = float(fields['mesh'])
    return out


def margins(case):
    rows = []
    for path in sorted(Path(case).glob('**/rank_output/*/rank.*/stdout')):
        profiles = mesh_write_profiles(path.parents[3])  # the run folder above rank_output/<n>/rank.<r>
        occurrence = {}
        for snapshot in TREE['snapshots'](path.read_text(errors='replace')):
            if snapshot['summary']['boundary'] != 'final':
                continue
            checked = TREE['assess'](snapshot)
            root = float(snapshot['summary']['root_seconds'])
            removable = sum(float(row['exclusive_seconds']) for row in snapshot['rows'] if row['operation'] in REMOVABLE)
            rest = root - removable
            worst = (checked['named_seconds'] - removable) / rest if rest > 0 else 1.0
            unattributed = root - checked['named_seconds']
            needed_cut = (root - 20 * unattributed) / root
            mesh_write = None
            if snapshot['summary']['root'] == 'mesh_output':
                key = snapshot['summary']['rank']
                occurrence[key] = occurrence.get(key, 0) + 1
                mesh_write = profiles[(key, occurrence[key])]  # every mesh_output summary has its profile row
            rows.append({'log': str(path), 'root': snapshot['summary']['root'], 'needed_cut': needed_cut,
                         'mesh_write': mesh_write,
                         'coverage': checked['named_seconds'] / root,
                         'standing_passed': checked['passed'], 'worst': worst, 'removable': removable,
                         'root_seconds': root})
    return rows


def ab_savings(clean, changed):
    """Measured saving fraction of the change per root: the largest over the summaries (rank, root, boundary,
    occurrence) above 1 s of a clean replay against the same summary with the change (same inputs, back to back)."""
    def roots(case):
        out = {}
        for path in sorted(Path(case).glob('rank_output/*/rank.*/stdout')):
            for snapshot in TREE['snapshots'](path.read_text(errors='replace')):
                fields = snapshot['summary']
                out.setdefault((fields['rank'], fields['root'], fields['boundary']), []).append(float(fields['root_seconds']))
        return out
    a, b = roots(clean), roots(changed)
    assert a.keys() == b.keys() and all(len(a[k]) == len(b[k]) for k in a), 'the two replays print different summaries'
    saving = {}
    for key in a:
        for x, y in zip(a[key], b[key]):
            if x > 1:
                saving[key[1]] = max(saving.get(key[1], 0.0), (x - y) / x)
    return saving


UNMEASURED_SAVING = 0.9    # a root without an A/B measurement: assume the change may remove up to 90 % of it
MEASURED_FACTOR = 2.0      # a measured root: twice the largest measured saving
UNATTRIBUTED_FACTOR = 2.0  # the unattributed seconds of a summary may double (CO1 adds no code outside scopes)


def bound(row, saving):
    """Lowest coverage of one final summary after the change under the allowances above. mesh_output: the whole
    reference phase (sidecar write and validation) may vanish; only the profiled plain mesh write is retained."""
    unattributed = row['root_seconds'] * (1 - row['coverage'])
    if row['root'] == 'mesh_output':
        retained = row['mesh_write']
        return 1 - UNATTRIBUTED_FACTOR * unattributed / retained, 1 - retained / row['root_seconds']
    s = min(0.99, MEASURED_FACTOR * saving[row['root']]) if row['root'] in saving else UNMEASURED_SAVING
    return 1 - UNATTRIBUTED_FACTOR * unattributed / (row['root_seconds'] * (1 - s)), s


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('cases', nargs='+')
    parser.add_argument('--expect', type=int)
    parser.add_argument('--ab', nargs=2, metavar=('CLEAN', 'CHANGED'), required=True,
                        help='clean and changed replays (back to back) for the measured savings')
    args = parser.parse_args()
    rows = [row for case in args.cases for row in margins(case)]
    saving = ab_savings(*args.ab)
    bounds = sorted(((*bound(row, saving), row) for row in rows), key=lambda item: item[0])
    print(f"{len(rows)} final summaries (standing parser; all passed now: {all(r['standing_passed'] for r in rows)}); "
          f"roots {sorted({r['root'] for r in rows})}; lowest coverage now {min(r['coverage'] for r in rows):.4f}.")
    print(f"Measured savings per root (A/B replays): {{{', '.join(f'{k}: {v:.1%}' for k, v in sorted(saving.items()))}}}; "
          f"other roots assume {UNMEASURED_SAVING:.0%}; unattributed allowance x{UNATTRIBUTED_FACTOR:g}.")
    for root in sorted({r['root'] for r in rows}):
        value, s, row = next(item for item in bounds if item[2]['root'] == root)
        print(f"  root {root}: lowest bound {value:.4f} (saving allowed {s:.0%}; root {row['root_seconds']:.1f} s, "
              f"coverage now {row['coverage']:.6f}; {row['log']})")
    low = bounds[0]
    print(f"GATE: lowest coverage after the change under these allowances {low[0]:.4f} (>= 0.95 required).")
    print(f"REPORT (per scope): if all geometry_bound + import + output seconds vanished: "
          f"{min(r['worst'] for r in rows):.4f} (0 for a root made only of these scopes).")
    ok = low[0] >= 0.95 and (args.expect is None or len(rows) == args.expect)
    raise SystemExit(0 if ok else 1)
