"""SURF1 Design 1 lab prototype analysis (coordinator order 2026-12-06; N/SURF1/SURF1_PLAN.md section 3). Reads the runs
SURF1/d1/run_<variant>_<target>_<k> (variant 0 = HEAD, 1 = SU2_NATIVE_SURF1=1) and writes results.txt:
  - per run: valid, mesh, H / U / S (GQA/analyse_gqa.py: H = summed `geometry_bad` of the first
    `NATIVE3D_STAGE stage=length_collapse_exit` row; U, S as PORT1/analyse.py), final cells, native time;
  - per run, summed over ranks: the NATIVE3D_LOCAL_PORT1 row of the closure pass and (variant 1) the
    NATIVE3D_LOCAL_SURF1 row (edges tried, accepted per rung, refused per reason, unresolved points and long surface
    edges before / after, cells before / after, seconds);
  - GO RULE (coordinator order), worst case of the repeats (largest variant-1 value against the smallest variant-0
    value): the two variant-1 runs are valid and give the same mesh; both variant-0 runs give the PORT1A mesh;
    cyl: U and S of variant 1 below variant 0, H not higher; today: U, S and H not higher; final cells of variant 1
    at most 1.05 x variant 0; mean native time of variant 1 at most 1.05 x the mean of variant 0 of this chain;
  - the STOP RULE (the NEAR lesson): a variant-1 cyl run with U above 1.2 x the variant-0 cyl U.
Usage: analyse_s1d1.py                       (results.txt)
       analyse_s1d1.py --stop <run 1> <run 0>  (exit 0: continue; 1: U above 1.2 x; 2: U not known)"""
from collections import Counter, defaultdict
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
STOP_FACTOR = 1.2
PORT1_KEYS = ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked', 'left_refused', 'spoke',
              'positivity', 'split_other')
SURF1_KEYS = ('sweeps', 'tried', 'accepted_A', 'accepted_B', 'accepted_C', 'side_flips', 'refused', 'border',
              'unresolved_before', 'unresolved_after', 'long_before', 'long_after', 'cells_before', 'cells_after')
SURF1_LISTS = ('refused_A', 'refused_B', 'refused_C', 'side_trials', 'c_split')
RUN = re.compile(r'run_(0|1)_(today|cyl)_(\d+)$')


def rows(case, name, keys, lists=()):
    """The rows `name` of all ranks, summed per (stage, pass); list fields (name:count,...) summed per name."""
    table = defaultdict(lambda: defaultdict(int))
    merged = defaultdict(lambda: defaultdict(Counter))
    count = defaultdict(int)
    seconds = defaultdict(float)
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(case, rank):
            if f'{name} ' not in line:
                continue
            f = PORT1.fields(line)
            if 'stage' not in f or 'pass' not in f:
                continue   # a row cut by the output prefix
            key = (int(f['stage']), int(f['pass']))
            count[key] += 1
            for k in keys:
                table[key][k] += int(f.get(k, 0))
            seconds[key] = max(seconds[key], float(f.get('seconds', 0)))
            for k in lists:
                value = f.get(k, '-')
                if value == '-':
                    continue
                for item in value.split(','):
                    reason, _, n = item.partition(':')
                    if n.isdigit():
                        merged[key][k][reason] += int(n)
    out = {}
    for key in sorted(count):
        row = dict(table[key], ranks=count[key])
        if lists:
            row['seconds_max'] = round(seconds[key], 3)
            for k in lists:
                row[k] = dict(sorted(merged[key][k].items()))
        out[key] = row
    return out


def analyse(case):
    r = GQA.analyse(case)
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    r['final_cells'] = result.get('final_cells')
    r['port1'] = rows(case, 'NATIVE3D_LOCAL_PORT1', PORT1_KEYS)
    r['surf1'] = rows(case, 'NATIVE3D_LOCAL_SURF1', SURF1_KEYS, SURF1_LISTS)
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
    for (stage, p), row in r['surf1'].items():
        lines.append(f'    SURF1 stage {stage} pass {p}: ' + ' '.join(f'{k}={v}' for k, v in row.items()
                                                                       if k not in SURF1_LISTS))
        for k in SURF1_LISTS:
            lines.append(f'      {k}: {row[k]}')
    return lines


def worst(rows_, key, high):
    values = [r[key] for r in rows_]
    if any(v is None for v in values):
        return None
    return max(values) if high else min(values)


def stop_rule(run1, run0):
    """The NEAR lesson: (exceeded, U1, U0); exceeded is None when a U is not known."""
    u1, u0 = run1.get('U'), run0.get('U')
    if u1 is None or u0 is None or not run0.get('valid'):
        return None, u1, u0
    return u1 > STOP_FACTOR * u0, u1, u0


def decide(table, out):
    """Go rule of the coordinator order; worst case of the repeats."""
    verdict = True
    for target in TARGETS:
        ref = REFERENCE[target]
        base = table.get(('0', target), [])
        cand = table.get(('1', target), [])
        if target == 'cyl' and base:
            for r in cand:
                exceeded, u1, u0 = stop_rule(r, base[0])
                out.append(f"  cyl: stop rule {r['label']}: U {u1} vs {STOP_FACTOR} x {u0} -> "
                           f"{'STOP' if exceeded else 'not known' if exceeded is None else 'continue'}")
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
            for row in r['surf1'].values():
                for k in ('tried', 'accepted_A', 'accepted_B', 'accepted_C', 'side_flips', 'refused',
                          'unresolved_before', 'unresolved_after', 'long_before', 'long_after'):
                    total[k] += row[k]
                total['cell_growth'] += row['cells_after'] - row['cells_before']
            out.append(f"  {target}: report {r['label']} SURF1 rows (all ranks): {dict(total)}")
        verdict = verdict and all(checks.values())
    out.append(f'GO RULE: {"GO" if verdict else "NO-GO"}')


def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--stop':
        exceeded, u1, u0 = stop_rule(analyse(Path(sys.argv[2])), analyse(Path(sys.argv[3])))
        print(f'stop rule: U {u1} vs {STOP_FACTOR} x {u0} -> '
              f'{"STOP" if exceeded else "not known" if exceeded is None else "continue"}')
        sys.exit(2 if exceeded is None else 1 if exceeded else 0)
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
