"""CS1 M2: analyse the prototype replays PORT1/run_m2_<variant>_<target>_<k> (apply_m2.py, m2_chain.sh) and apply the M2
go rule (CS1/CS1_FIX_RESEARCH.txt, with the today limits of PORT1A as given by the coordinator on 2026-12-06).

Measures (PORT1/analyse.py analyse_run, unchanged): U = summed bad_union at the first stage-0 quality census,
S = summed terminal length_splits, E = deduplicated engine-measure long edges at the first collapse-generation boundary
(port1_engine_long_r*_0.txt, all 6 ranks), valid = return code 0 + 'All tests passed' on every rank + accepted.
Go rule for a variant (worst of its two repeats):
  - the two repeats are valid and give the same mesh; the HEAD control (variant 0) is valid and gives the reference mesh;
  - cyl  : E <= 700, S <= 1830, U <= 6091;
  - today: U <= 78, S <= 3, E <= 0 (no worse than PORT1A);
  - final cells within +-5 % of the HEAD control of the same target;
  - native seconds <= 1.05 x the HEAD control of the same target (same session, run just before).
Report only: the CS1M2_PASS counters (rescued splits, churn, class of the longest ring edge at a HEAD refusal) and the
M1 runs (PORT1/run_m1_*; a different probe binary without the E probe) beside the controls.
Usage: analyse_m2.py [--runs <folder with the run_m2_* folders>]"""
from argparse import ArgumentParser
import collections
import importlib.util
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
PORT1 = HERE.parent.parent / 'PORT1'
REFERENCE = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}
LIMITS = {'cyl': {'E': 700, 'S': 1830, 'U': 6091}, 'today': {'U': 78, 'S': 3, 'E': 0}}
CELLS_BAND, TIME_FACTOR = 0.05, 1.05
VARIANTS = ('RMAX', 'R125')
COUNTERS = ('tested', 'head_refused', 'rescued', 'rescued_done', 'variant_refused', 'ringmax_surface',
            'ringmax_border', 'ringmax_interior', 'collapses', 'churn')
STAMP = re.compile(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:')

spec = importlib.util.spec_from_file_location('port1_analyse', PORT1 / 'analyse.py')
port1 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(port1)


def counters(case):
    total = dict.fromkeys(COUNTERS, 0)
    variants = set()
    for stderr in sorted((case / 'rank_output/1').glob('rank.*/stderr')):
        for line in STAMP.sub('', stderr.read_text(errors='replace')).splitlines():
            m = re.search(r'CS1M2_PASS (.*)', line)
            if m:
                d = dict(re.findall(r'(\w+)=(\S+)', m.group(1)))
                variants.add(d['variant'])
                for key in COUNTERS:
                    total[key] += int(d[key])
    total['variant_rows'] = ','.join(sorted(variants)) or '-'
    return total


def run(case):
    if not (case / 'launch.json').exists():
        return None
    r = port1.analyse_run(case)
    result_path = case / 'construction_result.json'
    r['cells'] = json.loads(result_path.read_text()).get('final_cells') if result_path.exists() else None
    r.update(counters(case))
    return r


def line(r):
    return (f"  {r['label']}: valid={r['valid']} mesh={r['mesh']} U={r['U']} S={r['S']} E={r['E']} cells={r['cells']} "
            f"native_s={r['native_seconds']} q_bad={r['q_bad']} j_bad={r['j_bad']}\n"
            f"      core: rows={r['variant_rows']} tested={r['tested']} head_refused={r['head_refused']} "
            f"rescued={r['rescued']} rescued_done={r['rescued_done']} variant_refused={r['variant_refused']} "
            f"longest ring edge at HEAD refusal surface/border/interior={r['ringmax_surface']}/{r['ringmax_border']}/"
            f"{r['ringmax_interior']} collapses={r['collapses']} churn={r['churn']}")


def judge(target, control, reps):
    """The failed items of one variant on one target (empty list = pass)."""
    failed = []
    if control is None or not control['valid'] or control['mesh'] != REFERENCE[target]:
        return ['HEAD control missing, invalid or not the reference mesh']
    if len(reps) != 2 or not all(r['valid'] for r in reps):
        return ['two valid repeats required']
    if len({r['mesh'] for r in reps}) != 1:
        failed.append('repeats give different meshes')
    for key, limit in LIMITS[target].items():
        values = [r[key] for r in reps]
        if any(v is None for v in values):
            failed.append(f'{key} not measured')
        elif max(values) > limit:
            failed.append(f'{key}={max(values)} > {limit}')
    deviation = max(abs(r['cells'] / control['cells'] - 1) for r in reps)
    if deviation > CELLS_BAND:
        failed.append(f'cells off by {deviation:.3f} > {CELLS_BAND}')
    ratio = max(r['native_seconds'] / control['native_seconds'] for r in reps)
    if ratio > TIME_FACTOR:
        failed.append(f'native time {ratio:.3f} x control > {TIME_FACTOR}')
    return failed


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--runs', default=str(PORT1))
    runs = Path(parser.parse_args().runs)
    verdict = collections.defaultdict(list)
    for target in ('today', 'cyl'):
        print(f'==== {target} (reference mesh {REFERENCE[target]}; limits {LIMITS[target]})')
        for m1 in (run(runs / f'run_m1_{target}'),):
            if m1:
                print('  [M1 probe run, report only]')
                print(line(m1))
        control = run(runs / f'run_m2_0_{target}_1')
        if control:
            print(line(control))
        else:
            print(f'  run_m2_0_{target}_1 missing')
        for variant in VARIANTS:
            reps = [r for r in (run(runs / f'run_m2_{variant}_{target}_{k}') for k in (1, 2)) if r]
            for r in reps:
                print(line(r))
            failed = judge(target, control, reps)
            verdict[variant].extend(f'{target}: {item}' for item in failed)
            if control and reps and control['valid']:
                print(f'  {variant}/{target}: worst U={max(r["U"] for r in reps)} S={max(r["S"] for r in reps)} '
                      f'E={max((r["E"] for r in reps), key=lambda v: -1 if v is None else v)} '
                      f'cells/control={max(r["cells"] for r in reps) / control["cells"]:.4f} '
                      f'time/control={max(r["native_seconds"] for r in reps) / control["native_seconds"]:.3f} '
                      f'-> {"pass" if not failed else "FAIL: " + "; ".join(failed)}')
    print('==== M2 go rule')
    for variant in VARIANTS:
        print(f'{variant}: {"PASS" if not verdict[variant] else "FAIL (" + "; ".join(verdict[variant]) + ")"}')
    if not verdict['RMAX']:
        print('DECISION: RMAX (derived rule: the longest edge of the cavity does not grow) passes -> candidate for an order.')
    elif not verdict['R125']:
        print('DECISION: only R125 (tuned factor 1.25) passes -> the user decides whether a tuned factor is acceptable.')
    else:
        print('DECISION: no variant passes the M2 go rule.')


if __name__ == '__main__':
    main()
