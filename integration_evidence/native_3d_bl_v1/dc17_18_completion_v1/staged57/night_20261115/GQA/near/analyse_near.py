"""NEAR prototype analysis (option 1 of GQA/NEAR_STUDY.txt: visible-cavity insertion at a split validity refusal).
Reads the runs GQA/near/run_<variant>_<target>_<k> (variant P = print-only probe, 0 = HEAD, 1 = cavity commit) and
writes results.txt:
  - per run: valid, mesh, H / U / S (GQA/analyse_gqa.py: H = summed `geometry_bad` of the first
    `NATIVE3D_STAGE stage=length_collapse_exit` row; U, S as PORT1/analyse.py), native time;
  - per run and pass (stage 0, summed over ranks): the NATIVE3D_LOCAL_CAVITY counters (tries, found, stop reasons,
    cavity cells, worst new core margin) and a summary of the NATIVE3D_LOCAL_CAVITY_TRY rows;
  - PROBE GATE (coordinator order): on cyl, the probe finds a cavity for >= 50 % of the validity refusals that it
    tried (P_cyl_1, all stage-0 passes). `--probe-gate` exits 0 when met, 10 when not (the reason is written);
  - GO RULE (coordinator order): per target, the two variant-1 repeats are valid and give the same mesh; both
    variant-0 runs give the PORT1A mesh; H of variant 1 is lower than H of variant 0; U and S of variant 1 are not
    higher; the mean native time of variant 1 is <= 1.05 x the mean of variant 0 of the same chain. Worst case of the
    repeats (largest variant-1 value against the smallest variant-0 value).
Usage: analyse_near.py [--probe-gate]"""
from argparse import ArgumentParser
from collections import defaultdict
import importlib.util
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location('gqa_analyse', HERE.parent / 'analyse_gqa.py')
GQA = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GQA)
PORT1 = GQA.PORT1

TARGETS = ('today', 'cyl')
VARIANTS = ('P', '0', '1')
REFERENCE = GQA.REFERENCE          # PORT1A meshes; GQC H; PORT1 A U/S
PROBE_SHARE = 0.50                 # probe gate: found / tried on cyl
TIME_FACTOR = 1.05
SUM_KEYS = ('tries', 'found', 'found_bad', 'committed', 'entity', 'stop_physical', 'stop_border', 'stop_cap',
            'stop_stamped', 'stop_memory', 'stop_topology', 'stop_exact', 'stop_error', 'cells_sum', 'refused_valid',
            'rows_left')
RUN = re.compile(r'run_(P|0|1)_(today|cyl)_(\d+)$')


def cavity_rows(case):
    """Stage-0 CAVITY counters per pass (summed over ranks; cells_max max, worst_new min) and the TRY rows."""
    passes = defaultdict(lambda: defaultdict(float))
    tries = []
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(case, rank):
            if 'NATIVE3D_LOCAL_CAVITY ' in line:
                f = PORT1.fields(line)
                if f.get('stage') != '0':
                    continue
                row = passes[int(f['pass'])]
                for key in SUM_KEYS:
                    row[key] += int(f.get(key, 0))
                row['cells_max'] = max(row['cells_max'], int(f['cells_max']))
                row['worst_new'] = min(row.get('worst_new', math.inf), float(f['worst_new']))
            elif 'NATIVE3D_LOCAL_CAVITY_TRY ' in line:
                f = PORT1.fields(line)
                if f.get('stage') == '0':
                    f['rank'] = rank
                    tries.append(f)
    return {p: dict(v) for p, v in sorted(passes.items())}, tries


def analyse(case):
    r = GQA.analyse(case)
    r['cavity'], r['tries'] = cavity_rows(case)
    total = defaultdict(float)
    for row in r['cavity'].values():
        for key in SUM_KEYS:
            total[key] += row[key]
        total['cells_max'] = max(total['cells_max'], row['cells_max'])
        total['worst_new'] = min(total.get('worst_new', math.inf), row['worst_new'])
    r['cavity_total'] = dict(total)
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


def number(value):
    return f'{value:.4g}' if isinstance(value, float) and not value.is_integer() else f'{value:g}'


def try_summary(tries):
    """Unique edges, found edges, cavity sizes and worst new margins of the printed TRY rows."""
    if not tries:
        return ['    TRY rows: none']
    edges = {t['edge'] for t in tries}
    found = [t for t in tries if t['found'] == '1']
    found_edges = {t['edge'] for t in found}
    sizes = sorted(int(t['cavity']) for t in found)
    margins = sorted(float(t['worst_new']) for t in found if t['worst_new'] not in ('nan', '-nan'))
    old = sorted(float(t['worst_old']) for t in found if t['worst_old'] not in ('nan', '-nan'))
    stops = defaultdict(int)
    for t in tries:
        stops[t['stop']] += 1

    def spread(values):
        if not values:
            return '-'
        return f'min {values[0]:.4g} median {values[len(values) // 2]:.4g} max {values[-1]:.4g}'

    better = sum(1 for t in found if float(t['worst_new']) > float(t['worst_old']))
    return [f'    TRY rows: {len(tries)} printed, {len(edges)} edges, cavity found on {len(found_edges)} edges; '
            f'stops {dict(stops)}',
            f'    found: cavity cells {spread(sizes)}; worst new margin {spread(margins)}; '
            f'worst old margin {spread(old)}; new worst better than old worst in {better} of {len(found)}']


def describe(r):
    t = r['cavity_total']
    lines = [f"  {r['label']}: valid={r['valid']} mesh={r['mesh']} H={r['H']} U={r['U']} S={r['S']} "
             f"native_s={r['native_seconds']} far_faces={r['far_faces']}"]
    if t:
        lines.append('    cavity (all passes): ' + ' '.join(f'{k}={number(t[k])}' for k in
                                                          SUM_KEYS + ('cells_max', 'worst_new')))
        for p, row in r['cavity'].items():
            lines.append(f'    pass {p}: ' + ' '.join(f'{k}={number(row[k])}' for k in
                                                     ('tries', 'found', 'found_bad', 'committed', 'entity',
                                                      'stop_physical', 'stop_border', 'stop_stamped', 'stop_cap', 'stop_memory',
                                                      'stop_topology', 'stop_exact', 'stop_error', 'cells_max',
                                                      'worst_new', 'refused_valid', 'rows_left')))
        lines.extend(try_summary(r['tries']))
    return lines


def probe_gate(table, out):
    """Coordinator order: variant 1 runs only if the probe finds a cavity for >= 50 % of the validity refusals on cyl."""
    probe = table.get(('P', 'cyl'), [])
    if not probe:
        out.append('PROBE GATE: NOT MET (no P_cyl run)')
        return False
    r = probe[0]
    t = r['cavity_total']
    if not r['valid'] or r['mesh'] != REFERENCE['cyl']['mesh']:
        out.append(f"PROBE GATE: NOT MET (P_cyl is not the print-only reference: valid={r['valid']} mesh={r['mesh']})")
        return False
    tried, found = t.get('tries', 0), t.get('found', 0)
    if not tried:
        out.append(f"PROBE GATE: NOT MET (no cavity try on cyl; refused_valid={number(t.get('refused_valid', 0))}: "
                   'the probe saw no validity refusal of the split Prepare / exact test)')
        return False
    share = found / tried
    stops = {k: number(t[k]) for k in SUM_KEYS if k.startswith('stop_') and t[k]}
    if share >= PROBE_SHARE:
        out.append(f'PROBE GATE: MET (cyl: cavity found for {number(found)} of {number(tried)} tries = {share:.0%} '
                   f'>= {PROBE_SHARE:.0%}; other stops {stops})')
        return True
    top = max(stops, key=lambda k: float(stops[k])) if stops else 'none'
    reason = {'stop_physical': 'the cavity must cross a physical face (a face of a surface cell is not seen)',
              'stop_border': 'the cavity must cross a rank-border face',
              'stop_stamped': 'the cavity must take a cell that this sweep already changed',
              'stop_cap': 'the cavity grows past the bound of 256 cells',
              'stop_memory': 'the cone does not fit the cell limit',
              'stop_topology': 'Prepare refuses the cone (boundary does not match)',
              'stop_exact': 'a cone cell is not exactly positive in Prepare',
              'stop_error': 'an exception in the probe'}.get(top, 'unknown')
    out.append(f'PROBE GATE: NOT MET (cyl: cavity found for {number(found)} of {number(tried)} tries = {share:.0%} '
               f'< {PROBE_SHARE:.0%}; largest stop {top}: {reason}; stops {stops})')
    return False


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
        print_only = all(r['valid'] and r['mesh'] == ref['mesh'] for r in base)
        pair = all(r['valid'] for r in cand) and len({r['mesh'] for r in cand}) == 1
        H, U, S = (max(r[k] for r in cand) for k in ('H', 'U', 'S'))
        H0, U0, S0 = (min(r[k] for r in base) for k in ('H', 'U', 'S'))
        t0, t1 = mean(r['native_seconds'] for r in base), mean(r['native_seconds'] for r in cand)
        checks = {
            'variant-1 repeats valid and equal (two-run rule)': pair,
            'variant 0 is HEAD (mesh = PORT1A reference, both runs)': print_only,
            f'H {H} < {H0}': H < H0,
            f'U {U} <= {U0}': U <= U0,
            f'S {S} <= {S0}': S <= S0,
            f'time {t1:.1f} <= {TIME_FACTOR} x {t0:.1f}': t1 <= TIME_FACTOR * t0,
        }
        for name, ok in checks.items():
            out.append(f'  {target}: {"pass" if ok else "FAIL"}  {name}')
        same = all((r['H'], r['U'], r['S']) == (ref['H'], ref['U'], ref['S']) for r in base)
        out.append(f'  {target}: report variant 0 H/U/S = reference {ref["H"]}/{ref["U"]}/{ref["S"]}: {same}')
        committed = [r['cavity_total'].get('committed', 0) for r in cand]
        out.append(f'  {target}: report committed cavities per variant-1 run: {[number(c) for c in committed]}')
        verdict = verdict and all(checks.values())
    out.append(f'GO RULE: {"GO" if verdict else "NO-GO"}')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--probe-gate', action='store_true', help='exit 0 when the probe gate is met, else 10')
    args = parser.parse_args()
    table = runs()
    out = []
    for target in TARGETS:
        out.append(f'==== {target} ====')
        for variant in VARIANTS:
            for r in table.get((variant, target), []):
                out.extend(describe(r))
    out.append('')
    out.append('==== probe gate (P_cyl_1: cavity found / validity refusals tried >= 50 %) ====')
    met = probe_gate(table, out)
    out.append('')
    out.append('==== go rule (worst case of the variant-1 repeats; time vs the variant-0 runs of this chain) ====')
    decide(table, out)
    text = '\n'.join(out) + '\n'
    (HERE / 'results.txt').write_text(text)
    sys.stdout.write(text)
    if args.probe_gate:
        raise SystemExit(0 if met else 10)


if __name__ == '__main__':
    main()
