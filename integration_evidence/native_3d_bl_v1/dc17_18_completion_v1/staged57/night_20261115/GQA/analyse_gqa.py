"""GQA rev 1 prototype analysis (GQA_PLAN.md section 7). Reads the runs GQA/run_<variant>_<target>_<k> and writes
results.txt: per target and variant the hand-over geometry count H, the engine counts U and S (PORT1 analyse_run), the
native time, the mesh, the NATIVE3D_LOCAL_GQA rows (stall census and rule counters) and the patch far faces; then the
go rule of section 7.3 (worst case of the repeats; time against the variant-0 runs of the same chain).

H = sum over ranks of `geometry_bad` in the first `NATIVE3D_STAGE stage=length_collapse_exit` row (the engine census
of the core's hand-over; GQC: today 8, cyl 47). U = summed `bad_union` of the first stage-0 quality census; S = summed
`length_splits` of the first `stage=exit` row (both as PORT1/analyse.py)."""
from collections import defaultdict
import importlib.util
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
SPEC = importlib.util.spec_from_file_location('port1_analyse', NIGHT / 'PORT1' / 'analyse.py')
PORT1 = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PORT1)

TARGETS = ('today', 'cyl')
VARIANTS = ('0', 'SF', 'S', 'F')
REFERENCE = {'today': {'mesh': '3ef2a8ae6d40', 'H': 8, 'U': 78, 'S': 3},       # PORT1A mesh, GQC H, PORT1 A U/S
             'cyl': {'mesh': 'a885a3a89b2b', 'H': 47, 'U': 8690, 'S': 3547}}
H_SHARE = 0.10    # go: H <= 10 % of the variant-0 H (coordinator order)
TIME_FACTOR = 1.05
GQA_KEYS = ('left', 'left_border', 'left_near', 'left_near_flat', 'left_validity', 'left_entity', 'left_bound',
            'left_other', 'left_short', 'left_limit', 'left_locked', 'split_child_queries', 'split_parent_queries',
            'split_refused', 'split_out_kept', 'patch_old_queries', 'patch_far_refused')
RUN = re.compile(r'run_(0|SF|S|F)_(today|cyl)_(\d+)$')


def analyse(case):
    r = PORT1.analyse_run(case)
    H = 0
    gqa = defaultdict(lambda: defaultdict(int))   # pass -> key -> sum over ranks (stage 0)
    split_seconds = defaultdict(float)            # rank -> seconds of the split rule (all passes of stage 0)
    ratio_max = 0.0
    far_faces = 0
    for rank in range(PORT1.RANKS):
        seen_exit = False
        for line in PORT1.rank_lines(case, rank):
            if 'NATIVE3D_STAGE ' in line and ' stage=length_collapse_exit ' in line and not seen_exit:
                H += int(PORT1.fields(line).get('geometry_bad', 0))
                seen_exit = True
            elif 'NATIVE3D_LOCAL_GQA ' in line:
                f = PORT1.fields(line)
                if f.get('stage') != '0':
                    continue
                for key in GQA_KEYS:
                    gqa[int(f['pass'])][key] += int(f[key])
                split_seconds[rank] += float(f['split_seconds'])
                ratio_max = max(ratio_max, float(f['left_ratio_max']))
            elif 'NATIVE3D_LOCAL_PATCH ' in line and 'far_faces=' in line:
                far_faces += int(PORT1.fields(line)['far_faces'])
    r.update(H=H, gqa={p: dict(v) for p, v in sorted(gqa.items())}, split_seconds=max(split_seconds.values(), default=0),
             ratio_max=ratio_max, far_faces=far_faces)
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
             f"native_s={r['native_seconds']} split_rule_s(max rank)={r['split_seconds']:.1f} far_faces={r['far_faces']} "
             f"left_ratio_max={r['ratio_max']:.3g}"]
    for p, row in r['gqa'].items():
        lines.append(f"    pass {p}: " + ' '.join(f'{k}={v}' for k, v in row.items()))
    return lines


def decide(table, out):
    """Go rule (GQA_PLAN.md 7.3), worst case of the repeats of SF."""
    verdict = True
    for target in TARGETS:
        ref = REFERENCE[target]
        base = table.get(('0', target), [])
        cand = table.get(('SF', target), [])
        if len(base) < 2 or len(cand) < 2:
            out.append(f'  {target}: MISSING runs (0: {len(base)}, SF: {len(cand)}) -> no decision')
            verdict = False
            continue
        print_only = all(r['valid'] and r['mesh'] == ref['mesh'] for r in base)
        base_H = max(r['H'] for r in base)
        pair = all(r['valid'] for r in cand) and len({r['mesh'] for r in cand}) == 1
        H = max(r['H'] for r in cand)
        U, S = max(r['U'] for r in cand), max(r['S'] for r in cand)
        U0, S0 = max(r['U'] for r in base), max(r['S'] for r in base)
        t0, t1 = mean(r['native_seconds'] for r in base), mean(r['native_seconds'] for r in cand)
        checks = {
            'variant 0 is print-only (mesh = PORT1A reference)': print_only,
            f'variant 0 H/U/S = reference ({ref["H"]}/{ref["U"]}/{ref["S"]})':
                (base_H, U0, S0) == (ref['H'], ref['U'], ref['S']),
            'SF repeats valid and equal (two-run rule)': pair,
            f'H {H} <= {H_SHARE:.0%} of {base_H} ({math.floor(H_SHARE * base_H + 1e-9)})': H <= H_SHARE * base_H,
            f'U {U} <= {U0}': U <= U0,
            f'S {S} <= {S0}': S <= S0,
            f'time {t1:.1f} <= {TIME_FACTOR} x {t0:.1f}': t1 <= TIME_FACTOR * t0,
        }
        for name, ok in checks.items():
            out.append(f'  {target}: {"pass" if ok else "FAIL"}  {name}')
        verdict = verdict and all(checks.values())
    out.append(f'GO RULE: {"GO" if verdict else "NO-GO"}')
    # The lever for rev 2 (report): the stall census of variant 0, last pass before the closure with faces left.
    for target in TARGETS:
        base = table.get(('0', target), [])
        if not base:
            continue
        rows = base[0]['gqa']
        last = max((p for p, row in rows.items() if row.get('left', 0)), default=None)
        if last is None:
            out.append(f'  stall census {target}: no face left above the sampled limit')
            continue
        row = rows[last]
        causes = {k: row[k] for k in ('left_border', 'left_near', 'left_validity', 'left_entity', 'left_bound',
                                      'left_other', 'left_short', 'left_limit', 'left_locked')}
        top = max(causes, key=causes.get)
        out.append(f"  stall census {target} (variant 0, pass {last}): left={row['left']} {causes} "
                   f"near_flat={row['left_near_flat']} -> largest cause {top} "
                   f"({causes[top] / row['left']:.0%}); H at the hand-over {base[0]['H']}")


def main():
    table = runs()
    out = []
    for target in TARGETS:
        out.append(f'==== {target} ====')
        for variant in VARIANTS:
            for r in table.get((variant, target), []):
                out.extend(describe(r))
    out.append('')
    out.append('==== go rule (GQA_PLAN.md 7.3; worst case of the SF repeats, time vs the variant-0 runs) ====')
    decide(table, out)
    text = '\n'.join(out) + '\n'
    (HERE / 'results.txt').write_text(text)
    sys.stdout.write(text)


if __name__ == '__main__':
    main()
