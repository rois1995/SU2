"""HP1 lab analysis (plan HP1_PLAN.txt). Reads the HP1 runs SURF1A/hp1/run_HC1 (cyl) and run_HT1 (today, if present),
the optional control run_HC0, and the reference runs SURF1A/run_SC1 / run_ST1; writes results.txt and results.json here.

Per run: valid, mesh, H / U / S (GQA/analyse_gqa.py), native time; the hand-over H per rank (the first
stage=length_collapse_exit row); the NATIVE3D_HP1 / NATIVE3D_HP1_SUM rows; the core records hp1_core_r<rank>.txt.
Per H cell (one table row; the cell's worst face = the largest error / allowed when it has several bad faces):
  rank, cell id, face, face centroid, region (HP1_PLAN.txt section 3), border flag (a face point is a rank-border
  surface point at the last core pass of stage 0), error / allowed, the face's last split refusal (stage 0, latest
  pass; name, step L / D, pass), for a near refusal: the parent's own smallest altitude / resolution (thin < 2), the
  smallest rule-2 child altitude / resolution, the metric-floor flag, and whether a validity-refused split edge is an
  edge of the face (`edge`) or shares one point with it (`touch`); whether a closure-pass flip made the face; for each
  long edge of the face (an L row of the last pass, or an F row): length / limit and its flip outcome.
Single cause per cell: the first rule of HP1_PLAN.txt section 4 that matches. Groups with counts, ranked; the largest
group listed with its evidence.
Checks (exit 0 only when all hold; a missing run is reported, not failed, unless --require <label>):
  run valid, run with SU2_NATIVE_HP1=1, mesh = the reference mesh (HC1 a667a6c1e267 = SC1, HT1 3ef2a8ae6d40 = ST1);
  one NATIVE3D_HP1_SUM per rank with census_bad_cells = stage_geometry_bad = the rank's hand-over H, and
  cells_without_face = 0; core records from every rank with a last-pass B or L row; hand-over H per rank = the
  reference run's.
Usage: analyse_hp1.py [--require HC1] [--require HT1] | --self-check"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SURF1A = HERE.parent
NIGHT = HERE.parents[1]
RANKS = 6
EXPECTED = {'HC1': 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8',
            'HT1': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9'}
REFERENCE = {'HC1': SURF1A / 'run_SC1', 'HT1': SURF1A / 'run_ST1', 'HC0': SURF1A / 'run_SC1'}
# The SurfaceRefusal enum of CNativeLocalCore3D.hpp, in order (apply_hp1.py asserts the HEAD line).
REFUSAL = ['none', 'border', 'ineligible', 'walk', 'protected', 'feature', 'trace', 'duplicate', 'outward', 'size',
           'validity', 'topology', 'memory', 'entity', 'near']
STEP = {0: '-', 1: 'L', 2: 'D'}
# Region rule (HP1_PLAN.txt section 3): ONERA M6 planform.
SEMISPAN, ROOT_CHORD = 1.1963, 0.8059
TAN_LE, TAN_TE = math.tan(math.radians(30.0)), math.tan(math.radians(15.8))
TIP_BAND, LE_BAND, TE_BAND = 0.01, 0.05, 0.95
THIN = 2.0  # a parent face is thin when its own smallest altitude is below 2 x the rule-2 resolution (near_flat)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def region(x, y):
    """(region, chord fraction xi, y) of a surface point."""
    yc = min(max(y, 0.0), SEMISPAN)
    x_le, x_te = TAN_LE * yc, ROOT_CHORD + TAN_TE * yc
    xi = (x - x_le) / (x_te - x_le)
    if y > SEMISPAN - TIP_BAND:
        return 'tip', xi
    return ('LE' if xi < LE_BAND else 'TE' if xi > TE_BAND else 'other'), xi


def fields(row):
    return dict(re.findall(r'(\w+)=(\S+)', row))


PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def rank_rows(case, rank):
    """The NATIVE rows of one rank stream. mpirun --timestamp-output puts its prefix before every flushed chunk, also in
    the middle of a row (HC1 rank 0: 'cel<prefix>ls_without_face=0'): every prefix is removed wherever it stands, a
    row start inside a line begins a new row, and a line that does not start a row continues the previous one."""
    path = case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
    if not path.is_file():
        return []
    rows, current = [], None
    text = re.sub(r'(?<=\S)(?=NATIVE3D_[A-Z0-9_]+ rank=)', '\n', PREFIX.sub('', path.read_text(errors='replace')))
    for body in text.splitlines():
        if body.startswith('NATIVE'):
            if current is not None:
                rows.append(current)
            current = body
        elif current is not None:
            current += body
    if current is not None:
        rows.append(current)
    return rows


def handover(case):
    """Per rank: the hand-over H (first stage=length_collapse_exit), the HP1 rows and the HP1 summary."""
    out = {}
    for rank in range(RANKS):
        h, cells, summary = None, [], None
        for row in rank_rows(case, rank):
            if row.startswith('NATIVE3D_STAGE ') and ' stage=length_collapse_exit ' in row and h is None:
                h = int(fields(row).get('geometry_bad', 0))
            elif row.startswith('NATIVE3D_HP1 '):
                cells.append(fields(row))
            elif row.startswith('NATIVE3D_HP1_SUM '):
                summary = fields(row)
        out[rank] = {'H': h, 'rows': cells, 'summary': summary}
    return out


def core_records(case):
    """The core files of all ranks: S / V / F / M / L / B rows of stage 0."""
    rec = {'S': [], 'V': [], 'F': [], 'M': [], 'L': [], 'B': []}
    ranks = set()
    for rank in range(RANKS):
        path = case / f'hp1_core_r{rank}.txt'
        if not path.is_file():
            continue
        for line in path.read_text().splitlines():
            w = line.split()
            if not w or w[1] != '0':
                continue
            kind, p = w[0], int(w[2])
            ranks.add(rank)
            if kind == 'S':
                rec['S'].append({'rank': rank, 'pass': p, 'step': int(w[3]), 'code': int(w[4]),
                                 'face': tuple(sorted(map(int, w[5:8]))), 'edge': tuple(sorted(map(int, w[8:10]))),
                                 'parent': float(w[10]), 'child': float(w[11]), 'metric': int(w[12]),
                                 'seq': int(w[13])})
            elif kind == 'V':
                rec['V'].append({'rank': rank, 'pass': p, 'step': int(w[3]), 'edge': tuple(sorted(map(int, w[4:6])))})
            elif kind == 'F':
                rec['F'].append({'rank': rank, 'pass': p, 'sweep': int(w[3]), 'edge': tuple(sorted(map(int, w[4:6]))),
                                 'length': float(w[6]), 'limit': float(w[7]), 'outcome': w[8], 'seq': int(w[9])})
            elif kind == 'M':
                rec['M'].append({'rank': rank, 'pass': p, 'face': tuple(sorted(map(int, w[3:6]))),
                                 'flipped': tuple(sorted(map(int, w[6:8])))})
            elif kind == 'L':
                rec['L'].append({'rank': rank, 'pass': p, 'edge': tuple(sorted(map(int, w[3:5]))),
                                 'length': float(w[5]), 'limit': float(w[6])})
            elif kind == 'B':
                rec['B'].append({'rank': rank, 'pass': p, 'point': int(w[3])})
    rec['ranks'] = sorted(ranks)
    rec['last_pass'] = max((r['pass'] for kind in 'LB' for r in rec[kind]), default=None)
    return rec


def latest(rows):
    """The latest record: highest pass, then highest process sequence (records of one face on two ranks in the same
    pass are flagged)."""
    if not rows:
        return None, False
    best = max(rows, key=lambda r: (r['pass'], r.get('seq', 0)))
    same = [r for r in rows if r['pass'] == best['pass']]
    return best, len({r['rank'] for r in same}) > 1


def face_edges(face):
    a, b, c = face
    return [tuple(sorted(e)) for e in ((a, b), (b, c), (a, c))]


def describe_cell(cell_rows, core):
    """One H cell: its worst face, the joined core records and the single cause."""
    faces = [r for r in cell_rows if r.get('face') != 'none']
    if not faces:
        return {'cause': 'no face row', 'face': None}
    worst = max(faces, key=lambda r: float(r['ratio']) if r['ratio'] not in ('nan', '-nan') else math.inf)
    face = tuple(sorted(map(int, worst['face'].split(','))))
    fx, fy, fz = float(worst['fx']), float(worst['fy']), float(worst['fz'])
    where, xi = region(fx, fy)
    last = core['last_pass']
    border_points = {r['point'] for r in core['B'] if r['pass'] == last}
    split, split_multi = latest([r for r in core['S'] if r['face'] == face])
    made = [r for r in core['M'] if r['face'] == face]
    validity_edges = {r['edge'] for r in core['V']}
    edge_set = set(face_edges(face))
    chord = 'edge' if validity_edges & edge_set else (
        'touch' if any(len(set(e) & set(face)) == 1 for e in validity_edges) else 'no')
    long_edges = []
    for e in face_edges(face):
        lrow = next((r for r in core['L'] if r['edge'] == e and r['pass'] == last), None)
        frow, _ = latest([r for r in core['F'] if r['edge'] == e])
        if lrow or frow:
            src = lrow or frow
            long_edges.append({'edge': e, 'length_over_limit': src['length'] / src['limit'],
                               'long_at_last_pass': bool(lrow), 'flip': frow['outcome'] if frow else 'not decided'})
    out = {'face': face, 'ratio': float(worst['ratio']), 'x': fx, 'y': fy, 'z': fz, 'region': where, 'xi': xi,
           'border': bool(border_points & set(face)), 'bad_faces': len(faces), 'made_by_flip': bool(made),
           'long_edges': long_edges, 'validity_chord': chord, 'split_multi_rank': split_multi}
    if split:
        name = REFUSAL[split['code']] if 0 <= split['code'] < len(REFUSAL) else f"code{split['code']}"
        out['split'] = {'reason': name, 'step': STEP.get(split['step'], '?'), 'pass': split['pass'],
                        'parent_altitude': split['parent'], 'child_altitude': split['child'],
                        'metric_floor': split['metric'], 'edge': split['edge']}
    out['cause'] = cause(out)
    return out


def cause(c):
    """HP1_PLAN.txt section 4: the first matching rule."""
    s = c.get('split')
    beside = c['validity_chord'] != 'no'
    if s:
        if s['reason'] == 'near':
            if s['metric_floor']:
                return 'near: metric floor'
            thin = s['parent_altitude'] < THIN
            if thin and beside:
                return 'near: thin parent beside a validity chord'
            if thin:
                return 'near: thin parent'
            if beside:
                return 'near: thin child beside a validity chord'
            return 'near: thin child'
        return s['reason']
    if c['made_by_flip']:
        return 'no split record: face made by a closure flip'
    refused = [e['flip'] for e in c['long_edges'] if e['flip'] not in ('flipped', 'not decided')]
    if refused:
        return 'no split record: long edge, flip refused ' + ('remote_gap' if 'remote_gap' in refused else 'local')
    return 'no split record'


def analyse_run(label, case, reference):
    run = {'label': label, 'case': str(case), 'present': case.is_dir()}
    if not run['present']:
        return run, []
    result = case / 'construction_result.json'
    run['result'] = json.loads(result.read_text()) if result.is_file() else None
    mesh = case / 'frozen_geometry_accepted.su2'
    run['mesh'] = sha(mesh) if mesh.is_file() else None
    launch = json.loads((case / 'launch.json').read_text()) if (case / 'launch.json').is_file() else {}
    run['extra_env'] = launch.get('extra_env')
    hand = handover(case)
    ref = handover(reference) if reference.is_dir() else {}
    run['H'] = {r: hand[r]['H'] for r in hand}
    run['H_reference'] = {r: ref[r]['H'] for r in ref}
    run['summary'] = {r: hand[r]['summary'] for r in hand}
    core = core_records(case)
    run['core_ranks'] = core['ranks']
    run['core_last_pass'] = core['last_pass']
    run['core_counts'] = {k: len(core[k]) for k in 'SVFMLB'}
    cells = []
    for rank, data in hand.items():
        by_cell = defaultdict(list)
        for row in data['rows']:
            by_cell[row['cell']].append(row)
        for cell, rows in by_cell.items():
            d = describe_cell(rows, core)
            d.update(rank=rank, cell=cell)
            cells.append(d)
    return run, cells


def checks_for(label, run):
    c = {}
    if not run['present']:
        return c
    c[f'{label} valid'] = bool(run['result'] and run['result'].get('accepted'))
    if label in EXPECTED:
        c[f'{label} mesh = reference'] = run['mesh'] == EXPECTED[label]
        c[f'{label} run with SU2_NATIVE_HP1=1'] = run['extra_env'] == {'SU2_NATIVE_HP1': '1'}
        c[f'{label} HP1 summary on every rank'] = all(run['summary'][r] for r in range(RANKS))
        c[f'{label} summary = hand-over H'] = all(
            s and int(s['census_bad_cells']) == int(s['stage_geometry_bad']) == run['H'][r]
            for r, s in run['summary'].items())
        c[f'{label} every H cell has a face row'] = all(
            s and int(s['cells_without_face']) == 0 for s in run['summary'].values())
        c[f'{label} core records from every rank'] = run['core_ranks'] == list(range(RANKS))
        c[f'{label} hand-over H = reference'] = run['H'] == run['H_reference']
    return c


def report(runs, tables, checks):
    lines = ['HP1 results (analyse_hp1.py; plan HP1_PLAN.txt).', '']
    for label, run in runs.items():
        if not run['present']:
            lines.append(f'{label}: absent')
            continue
        res = run['result'] or {}
        lines.append(f"{label}: accepted={res.get('accepted')} seconds={res.get('seconds')} "
                     f"final_cells={res.get('final_cells')} mesh={(run['mesh'] or '-')[:12]} env={run['extra_env']}")
        lines.append(f"  hand-over H per rank {run['H']} (sum {sum(v or 0 for v in run['H'].values())}); "
                     f"reference {run['H_reference']}")
        lines.append(f"  core records: ranks {run['core_ranks']}, last pass {run['core_last_pass']}, "
                     f"rows {run['core_counts']}")
    for label, cells in tables.items():
        if not cells:
            continue
        lines += ['', f'==== {label}: {len(cells)} H cells (one row per cell; worst face)', '']
        lines.append('rank cell        region  xi     y      border ratio  split(reason/step/pass) parent child '
                     'chord  flipmade long edges (len/limit:flip)                cause')
        for c in sorted(cells, key=lambda c: (c['cause'], c['rank'], c['cell'])):
            s = c.get('split') or {}
            edges = ' '.join(f"{e['length_over_limit']:.2f}:{e['flip']}" for e in c.get('long_edges', [])) or '-'
            lines.append(
                f"{c['rank']:>4} {c['cell']:<11} {c.get('region', '-'):<7} {c.get('xi', math.nan):6.3f} "
                f"{c.get('y', math.nan):6.3f} {int(c.get('border', 0)):>6} {c.get('ratio', math.nan):6.2f} "
                f"{(s.get('reason', '-') + '/' + s.get('step', '-') + '/' + str(s.get('pass', '-'))):<23} "
                f"{s.get('parent_altitude', math.nan):6.2f} {s.get('child_altitude', math.nan):6.2f} "
                f"{c.get('validity_chord', '-'):<6} {int(c.get('made_by_flip', 0)):>8} {edges:<44} {c['cause']}")
        groups = Counter(c['cause'] for c in cells)
        lines += ['', f'{label} groups (single cause, ranked):']
        for name, count in groups.most_common():
            regions = Counter(c.get('region') for c in cells if c['cause'] == name)
            lines.append(f'  {count:>3}  {name}   regions {dict(regions)}')
        top, count = groups.most_common(1)[0]
        lines += ['', f'{label} largest group: {top} ({count} of {len(cells)}); evidence per cell:']
        for c in cells:
            if c['cause'] == top:
                lines.append(f"  rank {c['rank']} cell {c['cell']} face {c.get('face')} at ({c.get('x', math.nan):.4f}, "
                             f"{c.get('y', math.nan):.4f}, {c.get('z', math.nan):.4f}) {c.get('region')}: error/allowed "
                             f"{c.get('ratio', math.nan):.2f}, border {c.get('border')}, split {c.get('split')}, "
                             f"validity chord {c.get('validity_chord')}, made by flip {c.get('made_by_flip')}, "
                             f"long edges {c.get('long_edges')}")
    lines += ['', 'Checks:'] + [f"  {'ok  ' if v else 'FAIL'} {k}" for k, v in checks.items()]
    return '\n'.join(lines) + '\n'


def main(argv=None):
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--require', action='append', default=[])
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--root', default=str(HERE), help='folder of the run_<label> folders (self-check)')
    args = parser.parse_args(argv)
    if args.self_check:
        return self_check()
    root = Path(args.root)
    runs, tables, checks = {}, {}, {}
    for label in ('HC1', 'HT1', 'HC0'):
        run, cells = analyse_run(label, root / f'run_{label}', REFERENCE[label])
        runs[label], tables[label] = run, cells
        checks.update(checks_for(label, run))
        if label in args.require and not run['present']:
            checks[f'{label} present'] = False
    if runs['HC0']['present'] and runs['HC1']['present']:
        checks['HC0 control: HC1 mesh = HC0 mesh (probe changes nothing)'] = runs['HC1']['mesh'] == runs['HC0']['mesh']
    passed = all(checks.values()) and bool(checks)
    text = report(runs, tables, checks)
    (root / 'results.txt').write_text(text)
    (root / 'results.json').write_text(json.dumps(
        {'passed': passed, 'checks': checks, 'runs': runs,
         'groups': {label: Counter(c['cause'] for c in cells) for label, cells in tables.items()},
         'cells': tables}, indent=1, sort_keys=True, default=str) + '\n')
    print(text)
    return 0 if passed else 1


def self_check():
    """Synthetic run: rank 0 holds three H cells (near beside a validity chord with a thin parent; validity; a
    flip-made face) and rank 1 one (no split record, long edge refused remote_gap); the join, the region rule and the
    cause rule must give these causes."""
    with tempfile.TemporaryDirectory() as temp:
        case = Path(temp) / 'run_HC1'
        for rank in range(RANKS):
            (case / 'rank_output' / '1' / f'rank.{rank}').mkdir(parents=True)
        h = {0: 3, 1: 1}
        rows = {0: [('11', '1,2,3', 0.30, 0.52, 0.0), ('12', '4,5,6', 0.70, 0.40, 0.0), ('13', '7,8,9', 0.60, 1.20, 0.0)],
                1: [('21', '10,11,12', 1.10, 0.70, 0.0)]}
        for rank in range(RANKS):
            lines = [f'Mon Dec  7 01:25:39 2026<stdout>:NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction '
                     f'geometry_bad={h.get(rank, 0)} x=1']
            for cell, face, x, y, z in rows.get(rank, []):
                body = (f'NATIVE3D_HP1 rank={rank} cell={cell} face={face} facet=1 marker=1 error=3e-4 allowed=1e-4 '
                        f'ratio=3 fx={x} fy={y} fz={z} cx={x} cy={y} cz={z}')
                stamp = 'Mon Dec  7 01:25:39 2026<stdout>:'
                lines += [f'{stamp}{body[:50]}', f'{stamp}{body[50:]}']  # a row split over two lines
            stamp = 'Mon Dec  7 01:25:39 2026<stdout>:'
            lines.append(f'{stamp}NATIVE3D_HP1_SUM rank={rank} stage_geometry_bad={h.get(rank, 0)} '
                         f'census_bad_cells={h.get(rank, 0)} rows={h.get(rank, 0)} cel{stamp}ls_without_face=0')  # HC1
            (case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text('\n'.join(lines) + '\n')
            core = [f'B 0 6 {1000 + rank}']
            if rank == 0:
                core += ['S 0 4 2 14 1 2 3 1 2 1.5 0.4 0 10', 'V 0 4 2 3 50 11', 'S 0 4 2 10 4 5 6 4 5 9 inf 0 12',
                         'M 0 6 7 8 9 7 99 13', 'B 0 6 6']
            if rank == 1:
                core += ['F 0 6 0 10 11 1.6 1.4142 remote_gap 5', 'L 0 6 10 11 1.6 1.4142 0 0']
            (case / f'hp1_core_r{rank}.txt').write_text('\n'.join(core) + '\n')
        run, cells = analyse_run('HC1', case, case)
        got = {c['cell']: c['cause'] for c in cells}
        want = {'11': 'near: thin parent beside a validity chord', '12': 'validity',
                '13': 'no split record: face made by a closure flip',
                '21': 'no split record: long edge, flip refused remote_gap'}
        assert got == want, got
        regions = {c['cell']: c['region'] for c in cells}
        assert regions == {'11': 'LE', '12': 'other', '13': 'tip', '21': 'TE'}, regions
        border = {c['cell']: c['border'] for c in cells}
        assert border == {'11': False, '12': True, '13': False, '21': False}, border
        assert run['H'] == {0: 3, 1: 1, 2: 0, 3: 0, 4: 0, 5: 0}
    print('analyse_hp1 self-check passed: causes, regions, border flags and split rows as expected')
    return 0


if __name__ == '__main__':
    sys.exit(main())
