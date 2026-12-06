"""D1 prototype analysis (Design 1 of BORDER1/PROPOSAL_STUDY.txt: in the closure pass only, block a split only when its
ring holds a cell of the shell of an unresolved surface edge). Reads the runs BORDER1/d1/run_<variant>_<target>_<k>
(variant 0 = HEAD, 1 = scoped block) and writes results.txt:
  - per run: valid, mesh, H / U / S (GQA/analyse_gqa.py: H = summed `geometry_bad` of the first
    `NATIVE3D_STAGE stage=length_collapse_exit` row; U, S as PORT1/analyse.py), final cells, native time;
  - per run, summed over ranks: the NATIVE3D_LOCAL_PORT1 row of the closure pass and (variant 1) the NATIVE3D_LOCAL_D1
    row (protected edges and cells, splits unblocked, still blocked, cell growth of the split step);
  - GO RULE (coordinator order), worst case of the repeats (largest variant-1 value against the smallest variant-0
    value): the two variant-1 runs are valid and give the same mesh; both variant-0 runs give the PORT1A mesh;
    cyl: U and S of variant 1 below variant 0, H not higher; today: U, S and H not higher; final cells of variant 1
    at most 1.05 x variant 0; mean native time of variant 1 at most 1.05 x the mean of variant 0 of this chain.
Usage: analyse_d1.py"""
from collections import defaultdict
import importlib.util
import json
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parents[1]
SPEC = importlib.util.spec_from_file_location('gqa_analyse', NIGHT / 'GQA' / 'analyse_gqa.py')
GQA = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GQA)
PORT1 = GQA.PORT1

TARGETS = ('today', 'cyl')
VARIANTS = ('0', '1')
REFERENCE = GQA.REFERENCE          # PORT1A meshes; GQC H; PORT1 A U/S
STRICT = {'today': False, 'cyl': True}   # U and S must fall on cyl; on today they must not rise
CELL_FACTOR = 1.05
TIME_FACTOR = 1.05
PORT1_KEYS = ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked', 'left_refused', 'spoke',
              'positivity', 'split_other')
D1_KEYS = ('protected_edges', 'protected_cells', 'unblocked_done', 'unblocked_refused', 'still_blocked',
           'left_head_blocked', 'cells_before', 'cells_after', 'cell_growth')
RUN = re.compile(r'run_(0|1)_(today|cyl)_(\d+)$')


def rows(case, name, keys):
    """The rows `name` of all ranks, summed per (stage, pass)."""
    table = defaultdict(lambda: defaultdict(int))
    count = defaultdict(int)
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(case, rank):
            if f'{name} ' not in line:
                continue
            f = PORT1.fields(line)
            key = (int(f['stage']), int(f['pass']))
            count[key] += 1
            for k in keys:
                table[key][k] += int(f.get(k, 0))
    return {key: dict(v, ranks=count[key]) for key, v in sorted(table.items())}


def analyse(case):
    r = GQA.analyse(case)
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    r['final_cells'] = result.get('final_cells')
    r['port1'] = rows(case, 'NATIVE3D_LOCAL_PORT1', PORT1_KEYS)
    r['d1'] = rows(case, 'NATIVE3D_LOCAL_D1', D1_KEYS)
    return r


def runs():
    table = defaultdict(list)
    for case in sorted(HERE.glob('run_*')):
        match = RUN.match(case.name)
        if match and (case / 'launch.json').exists():
            table[(match.group(1), match.group(2))].append(analyse(case))
    return table


def mean(values):
    values = [v for v in values if v is not None]
    return sum(values) / len(values) if values else math.nan


def describe(r):
    lines = [f"  {r['label']}: valid={r['valid']} mesh={r['mesh']} H={r['H']} U={r['U']} S={r['S']} "
             f"final_cells={r['final_cells']} native_s={r['native_seconds']}"]
    for (stage, p), row in r['port1'].items():
        lines.append(f'    PORT1 stage {stage} pass {p}: ' + ' '.join(f'{k}={v}' for k, v in row.items()))
    for (stage, p), row in r['d1'].items():
        lines.append(f'    D1    stage {stage} pass {p}: ' + ' '.join(f'{k}={v}' for k, v in row.items()))
    return lines


def worst(rows_, key, high):
    values = [r[key] for r in rows_]
    if any(v is None for v in values):
        return None
    return max(values) if high else min(values)


def decide(table, out):
    """Go rule of the coordinator order; worst case of the repeats."""
    verdict = True
    for target in TARGETS:
        ref = REFERENCE[target]
        base = table.get(('0', target), [])
        cand = table.get(('1', target), [])
        if len(base) < 2 or len(cand) < 2:
            out.append(f'  {target}: MISSING runs (0: {len(base)}, 1: {len(cand)}) -> no decision')
            verdict = False
            continue
        head = all(r['valid'] and r['mesh'] == ref['mesh'] for r in base)
        pair = all(r['valid'] for r in cand) and len({r['mesh'] for r in cand}) == 1
        H, U, S, cells = (worst(cand, k, True) for k in ('H', 'U', 'S', 'final_cells'))
        H0, U0, S0, cells0 = (worst(base, k, False) for k in ('H', 'U', 'S', 'final_cells'))
        t0, t1 = mean(r['native_seconds'] for r in base), mean(r['native_seconds'] for r in cand)
        known = None not in (H, U, S, cells, H0, U0, S0, cells0)
        if STRICT[target]:
            u_name, u_ok = f'U {U} < {U0}', known and U < U0
            s_name, s_ok = f'S {S} < {S0}', known and S < S0
        else:
            u_name, u_ok = f'U {U} <= {U0}', known and U <= U0
            s_name, s_ok = f'S {S} <= {S0}', known and S <= S0
        checks = {
            'variant-1 repeats valid and equal (two-run rule)': pair,
            'variant 0 is HEAD (mesh = PORT1A reference, both runs)': head,
            u_name: u_ok,
            s_name: s_ok,
            f'H {H} <= {H0}': known and H <= H0,
            f'final cells {cells} <= {CELL_FACTOR} x {cells0}': known and cells <= CELL_FACTOR * cells0,
            f'time {t1:.1f} <= {TIME_FACTOR} x {t0:.1f}': t1 <= TIME_FACTOR * t0,
        }
        for name, ok in checks.items():
            out.append(f'  {target}: {"pass" if ok else "FAIL"}  {name}')
        same = all((r['H'], r['U'], r['S']) == (ref['H'], ref['U'], ref['S']) for r in base)
        out.append(f'  {target}: report variant 0 H/U/S = reference {ref["H"]}/{ref["U"]}/{ref["S"]}: {same}')
        for r in cand:
            total = defaultdict(int)
            for row in r['d1'].values():
                for k in ('protected_edges', 'unblocked_done', 'unblocked_refused', 'still_blocked', 'cell_growth'):
                    total[k] += row[k]
            out.append(f"  {target}: report {r['label']} D1 rows (all ranks): {dict(total)}")
        verdict = verdict and all(checks.values())
    out.append(f'GO RULE: {"GO" if verdict else "NO-GO"}')


def main():
    table = runs()
    out = []
    for target in TARGETS:
        out.append(f'==== {target} ====')
        for variant in VARIANTS:
            for r in table.get((variant, target), []):
                out.extend(describe(r))
    out.append('')
    out.append('==== go rule (worst case of the variant-1 repeats; time vs the variant-0 runs of this chain) ====')
    decide(table, out)
    text = '\n'.join(out) + '\n'
    (HERE / 'results.txt').write_text(text)
    sys.stdout.write(text)


if __name__ == '__main__':
    main()
