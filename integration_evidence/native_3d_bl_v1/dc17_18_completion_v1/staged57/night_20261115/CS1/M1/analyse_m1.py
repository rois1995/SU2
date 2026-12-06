"""CS1 M1: analyse the print-only probe rows of the replays PORT1/run_m1_today and PORT1/run_m1_cyl (apply_m1.py) and
apply the M1 go rule of CS1/CS1_FIX_RESEARCH.txt:
  - A#B (affine-invariant mean) passes >= 60 % of the cyl spoke refusals          -> Option 1 prototype;
  - else the relaxed rule rho <= 1.25 passes >= 60 % of the cyl spoke refusals     -> Option 2 prototype;
  - else: the spoke rule is not the lever; stop and write it.
The shares use the UNSAMPLED per-pass counts (CS1M1_PASS rows, volume + surface, all ranks, all passes); the sampled
detail rows (CS1M1_REF, one in four) give the distributions. The today numbers are a report beside the cyl numbers.
Mesh identity (the probe is print-only) is checked here too: today 3ef2a8ae6d40, cyl a885a3a89b2b.
Usage: analyse_m1.py [--runs <folder with run_m1_*>]"""
from argparse import ArgumentParser
import collections
import hashlib
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
PORT1 = HERE.parent.parent / 'PORT1'
REFERENCE = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}
FIELDS = ('refused', 'pass_ai', 'pass_le', 'ai_math', 'le_math', 'ring_longest', 'rho110', 'rho125', 'rho150')
GO_SHARE = 0.6
STAMP = re.compile(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:')


def rows(case):
    found = collections.defaultdict(list)
    for rank_dir in sorted((case / 'rank_output/1').glob('rank.*')):
        rank = int(rank_dir.name.split('.')[1])
        text = STAMP.sub('', (rank_dir / 'stderr').read_text(errors='replace'))
        for line in text.splitlines():
            m = re.search(r'(CS1M1_[A-Z]+) (.*)', line)
            if m:
                d = dict(re.findall(r'(\w+)=(\S+)', m.group(2)))
                d['rank'] = rank
                found[m.group(1)].append(d)
    return found


def quantiles(values):
    if not values:
        return '-'
    values = sorted(values)
    pick = lambda f: values[min(len(values) - 1, int(f * (len(values) - 1) + 0.5))]
    return ' '.join(f'{pick(f):.3g}' for f in (.1, .5, .9))


def summary(target, case):
    mesh = hashlib.sha256((case / 'frozen_geometry_accepted.su2').read_bytes()).hexdigest()[:12]
    result = json.loads((case / 'construction_result.json').read_text())
    found = rows(case)
    totals = {kind: dict.fromkeys(FIELDS, 0) for kind in ('volume', 'surface')}
    for d in found['CS1M1_PASS']:
        for key in FIELDS:
            totals[d['kind']][key] += int(d[key])
    both = {key: totals['volume'][key] + totals['surface'][key] for key in FIELDS}
    print(f'==== {target}: mesh={mesh} (reference {REFERENCE[target]}, '
          f'{"equal" if mesh == REFERENCE[target] else "DIFFERS"}) accepted={result.get("accepted")} '
          f'cells={result.get("final_cells")} seconds={result.get("seconds")}')
    print(f'  pass rows {len(found["CS1M1_PASS"])}, detail rows {len(found["CS1M1_REF"])}')
    for kind, t in (*totals.items(), ('all', both)):
        n = t['refused']
        share = lambda key: f'{t[key] / n:.3f}' if n else '-'
        print(f'  {kind:7s} refused={n} A#B={share("pass_ai")} LE={share("pass_le")} rho1.10={share("rho110")} '
              f'rho1.25={share("rho125")} rho1.50={share("rho150")} ring_longest={share("ring_longest")} '
              f'math_fail AI/LE={t["ai_math"]}/{t["le_math"]}')
    for kind in ('volume', 'surface'):
        detail = [d for d in found['CS1M1_REF'] if d['kind'] == kind]
        if not detail:
            continue
        ratio = [float(d['worst_avg']) / float(d['len']) for d in detail]
        swell = [float(d['swell']) for d in detail]
        ai_fail = [r for r, d in zip(ratio, detail) if d['pass_ai'] == '0']
        print(f'  {kind} detail (1 in 4): worst/old p10/50/90 {quantiles(ratio)}; swell p10/50/90 {quantiles(swell)}; '
              f'worst/old where A#B still refuses {quantiles(ai_fail)} (n={len(ai_fail)})')
    return mesh == REFERENCE[target], both


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--runs', default=str(PORT1))
    runs = Path(parser.parse_args().runs)
    same, totals = {}, {}
    for target in ('today', 'cyl'):
        case = runs / f'run_m1_{target}'
        if not case.is_dir():
            print(f'==== {target}: {case} missing')
            same[target] = False
            continue
        same[target], totals[target] = summary(target, case)
    print('==== M1 go rule (CS1_FIX_RESEARCH.txt)')
    if not all(same.values()):
        print('NO DECISION: a replay is missing or its mesh differs from the reference; the probe counts are not valid.')
        return
    cyl = totals['cyl']
    if not cyl['refused']:
        print('NO DECISION: no spoke refusal on cyl.')
        return
    ai, rho = cyl['pass_ai'] / cyl['refused'], cyl['rho125'] / cyl['refused']
    print(f'cyl: refusals {cyl["refused"]}, A#B passes {ai:.3f}, rho <= 1.25 passes {rho:.3f} (go share {GO_SHARE})')
    if ai >= GO_SHARE:
        print('DECISION: Option 1 (A#B midpoint tensor) -> prototype M2.')
    elif rho >= GO_SHARE:
        print('DECISION: Option 2 (keep the average, spokes < 1.25 L) -> prototype M2.')
    else:
        print('DECISION: stop. Neither A#B nor rho <= 1.25 passes 60 % of the cyl refusals: the spoke rule is not the lever.')


if __name__ == '__main__':
    main()
