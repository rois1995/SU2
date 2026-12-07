"""GB1 lab analysis (plan GB1_PLAN.txt). Reads the GB1 runs SURF1A/gb1/run_GT1 (the S1 event-1 sensor), run_GC1 (cyl,
optional) and the optional control run_GT0 / run_GC0, and the reference runs SURF1A/run_ST1 / run_SC1; writes
results.txt and results.json here.

Per run and rank: the hand-over timer rows (the TIMER rows before the first TIMER_SUMMARY boundary=length_collapse_exit),
the hand-over H, the NATIVE3D_GB1_SUM row, the query records gb1_calls_r<rank>.txt (Q rows) and the pass-mesh faces
gb1_faces_r<rank>.txt (A rows). Columns: GB1_PLAN.txt section 3.
Tables:
  1. per rank: probe seconds and calls, timer construction|geometry_bound at the hand-over (exclusive, inclusive
     (nonadditive: nested frames count again), calls), coverage = probe seconds / timer exclusive seconds (a report:
     an outermost call also holds nested non-geometry operations, and engine GeometryBound scopes that reach no
     probe entry are missing), construction|communication;
  2. sites (caller path : entry) ranked by seconds on the slowest rank (largest timer geometry_bound): calls, seconds,
     mean / p90 / max per call (ms), memo hits / misses / bypasses, direct face queries, seconds of the computed misses,
     repeated calls inside a pass and across passes (same exact key: entry, facet, ids and coordinates) with seconds;
     the same per pass;
  3. regions (LE / tip / TE / other, HP1 rule, on the query centroid) and face size (longest edge / tolerance) per rank;
  4. imbalance: per rank and region the pass-mesh physical faces (A rows; pass 1 and the sum over passes), the rank's
     share of all LE faces, queries per face and seconds per query;
  5. repeated or avoidable work: per site the repeated exact queries (inside a pass, across passes) and the
     same-face queries with other coordinates; the largest candidate on the slowest rank and over all ranks.
Checks (exit 0 only when all hold; a missing run is reported, not failed, unless --require <label>):
  run valid; run with the expected switch; mesh = the reference mesh (GT1 / GT0 3ef2a8ae6d40 = ST1, GC1 / GC0
  a667a6c1e267 = SC1); for the probe runs: one NATIVE3D_GB1_SUM per rank with dropped=0 and written=calls, the Q rows
  in the file = written, the A rows = face_rows, Q rows from every rank, hand-over H per rank = the reference run's.
Usage: analyse_gb1.py [--require GT1] [--require GC1] | --self-check"""
from argparse import ArgumentParser
from collections import defaultdict
import gzip
import hashlib
import json
import math
from pathlib import Path
import re
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SURF1A = HERE.parent
RANKS = 6
TODAY = '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9'
CYL = 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'
LABELS = ('GT1', 'GC1', 'GT0', 'GC0')
EXPECTED = {'GT1': TODAY, 'GT0': TODAY, 'GC1': CYL, 'GC0': CYL}
REFERENCE = {'GT1': SURF1A / 'run_ST1', 'GT0': SURF1A / 'run_ST1', 'GC1': SURF1A / 'run_SC1', 'GC0': SURF1A / 'run_SC1'}
ENV = {'GT1': {'SU2_NATIVE_GB1': '1'}, 'GC1': {'SU2_NATIVE_GB1': '1'}, 'GT0': {}, 'GC0': {}}
PROBE = ('GT1', 'GC1')
ENTRY = {'S': 'Samples', 'C': 'Chord', 'P': 'Place', 'W': 'WithinTolerance', 'B': 'BoundPhysicalSurface',
         'E': 'EntityFaceError'}
# Region rule (HP1_PLAN.txt section 3): ONERA M6 planform.
SEMISPAN, ROOT_CHORD = 1.1963, 0.8059
TAN_LE, TAN_TE = math.tan(math.radians(30.0)), math.tan(math.radians(15.8))
TIP_BAND, LE_BAND, TE_BAND = 0.01, 0.05, 0.95
REGIONS = ('LE', 'tip', 'TE', 'other', 'unknown')
SIZE_BINS = ((10.0, '<10'), (100.0, '10-100'), (1e3, '100-1e3'), (1e4, '1e3-1e4'), (math.inf, '>=1e4'))
TOLERANCE = 1e-4  # scalar ADAP_HAUSD of the standing configuration: the face size bins of the A rows
POST = 99         # the post-core pass label (SetPass before the surface install)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def region(x, y):
    """The HP1 region of a surface point ('unknown' when the centroid is not a number)."""
    if not (math.isfinite(x) and math.isfinite(y)):
        return 'unknown'
    yc = min(max(y, 0.0), SEMISPAN)
    x_le, x_te = TAN_LE * yc, ROOT_CHORD + TAN_TE * yc
    xi = (x - x_le) / (x_te - x_le)
    if y > SEMISPAN - TIP_BAND:
        return 'tip'
    return 'LE' if xi < LE_BAND else 'TE' if xi > TE_BAND else 'other'


def size_bin(longest, tolerance):
    if not (math.isfinite(longest) and math.isfinite(tolerance) and tolerance > 0):
        return 'unknown'
    ratio = longest / tolerance
    for upper, name in SIZE_BINS:
        if ratio < upper:
            return name
    return SIZE_BINS[-1][1]


def fields(row):
    return dict(re.findall(r'(\w+)=(\S+)', row))


PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def rank_rows(case, rank):
    """The NATIVE rows of one rank stream. mpirun --timestamp-output puts its prefix before every flushed chunk, also in
    the middle of a row: every prefix is removed wherever it stands, a row start inside a line (NATIVE3D_<NAME> followed
    by rank=, root= or stage=) begins a new row, and a line that does not start a row continues the previous one."""
    path = case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
    if not path.is_file():
        return []
    rows, current = [], None
    text = re.sub(r'(?<=\S)(?=NATIVE3D_[A-Z0-9_]+ (?:rank|root|stage)=)', '\n',
                  PREFIX.sub('', path.read_text(errors='replace')))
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


def stream(case, rank):
    """Hand-over timer rows {(phase, operation): (exclusive, inclusive, calls)}, hand-over H and the GB1 summary."""
    timer, pending, handover, h, summary = None, {}, None, None, None
    for row in rank_rows(case, rank):
        if row.startswith('NATIVE3D_TIMER ') and timer is None:
            f = fields(row)
            if f.get('root') == 'remesh':
                pending[(f['phase'], f['operation'])] = (float(f['exclusive_seconds']),
                                                         float(f['inclusive_call_seconds']), int(f['calls']))
        elif row.startswith('NATIVE3D_TIMER_SUMMARY ') and timer is None:
            f = fields(row)
            if f.get('root') == 'remesh':
                if f.get('boundary') == 'length_collapse_exit':
                    timer, handover = pending, float(f['root_seconds'])
                pending = {}
        elif row.startswith('NATIVE3D_STAGE ') and ' stage=length_collapse_exit ' in row and h is None:
            h = int(fields(row).get('geometry_bad', 0))
        elif row.startswith('NATIVE3D_GB1_SUM '):
            summary = fields(row)
    return {'timer': timer or {}, 'handover_seconds': handover, 'H': h, 'summary': summary}


def open_text(path):
    gz = path.with_name(path.name + '.gz')
    if path.is_file():
        return path.open()
    if gz.is_file():
        return gzip.open(gz, 'rt')
    return None


def read_calls(case, rank):
    """Q rows: pass entry path seconds work hit miss bypass direct miss_seconds miss_work id_key exact_key cx cy cz
    longest tolerance."""
    handle = open_text(case / f'gb1_calls_r{rank}.txt')
    if handle is None:
        return None
    calls = []
    with handle:
        for line in handle:
            w = line.split()
            if not w or w[0] != 'Q':
                continue
            calls.append({'pass': int(w[1]), 'entry': w[2], 'path': w[3], 'seconds': float(w[4]), 'work': int(w[5]),
                          'hit': int(w[6]), 'miss': int(w[7]), 'bypass': int(w[8]), 'direct': int(w[9]),
                          'miss_seconds': float(w[10]), 'miss_work': int(w[11]), 'id_key': w[12], 'exact_key': w[13],
                          'x': float(w[14]), 'y': float(w[15]), 'z': float(w[16]), 'longest': float(w[17]),
                          'tolerance': float(w[18])})
    return calls


def read_faces(case, rank):
    """A rows: pass id0 id1 id2 cx cy cz longest border."""
    handle = open_text(case / f'gb1_faces_r{rank}.txt')
    if handle is None:
        return None
    faces = []
    with handle:
        for line in handle:
            w = line.split()
            if w and w[0] == 'A':
                faces.append({'pass': int(w[1]), 'x': float(w[5]), 'y': float(w[6]), 'longest': float(w[8]),
                              'border': w[9] == '1'})
    return faces


def p90(values):
    if not values:
        return math.nan
    ordered = sorted(values)
    return ordered[max(0, math.ceil(0.9 * len(ordered)) - 1)]


def site_table(calls):
    """{site: aggregate} with site = path:entry; repeats are counted on the exact key (inside the pass, and from an
    earlier pass at its first use in this pass) and on the id key (the same face or edge, other coordinates)."""
    table = defaultdict(lambda: {'calls': 0, 'seconds': 0.0, 'hit': 0, 'miss': 0, 'bypass': 0, 'direct': 0,
                                 'miss_seconds': 0.0, 'work': 0, 'times': [], 'repeat_pass': 0,
                                 'repeat_pass_seconds': 0.0, 'repeat_across': 0, 'repeat_across_seconds': 0.0,
                                 'same_face_moved': 0, 'same_face_moved_seconds': 0.0})
    seen_pass, seen_any, ids_any = set(), {}, set()
    for c in calls:
        site = f"{c['path']}:{c['entry']}"
        t = table[site]
        t['calls'] += 1
        t['seconds'] += c['seconds']
        t['times'].append(c['seconds'])
        for k in ('hit', 'miss', 'bypass', 'direct', 'work'):
            t[k] += c[k]
        t['miss_seconds'] += c['miss_seconds']
        exact = (c['pass'], c['exact_key'])
        if exact in seen_pass:
            t['repeat_pass'] += 1
            t['repeat_pass_seconds'] += c['seconds']
        elif c['exact_key'] in seen_any and seen_any[c['exact_key']] < c['pass']:
            t['repeat_across'] += 1
            t['repeat_across_seconds'] += c['seconds']
        elif c['id_key'] != '0000000000000000' and c['id_key'] in ids_any:
            t['same_face_moved'] += 1
            t['same_face_moved_seconds'] += c['seconds']
        seen_pass.add(exact)
        seen_any.setdefault(c['exact_key'], c['pass'])
        if c['id_key'] != '0000000000000000':
            ids_any.add(c['id_key'])
    out = {}
    for site, t in table.items():
        times = t.pop('times')
        t['mean_ms'] = 1e3 * t['seconds'] / t['calls']
        t['p90_ms'] = 1e3 * p90(times)
        t['max_ms'] = 1e3 * max(times)
        out[site] = t
    return out


def analyse_run(label, case, reference):
    run = {'present': case.is_dir(), 'label': label}
    if not run['present']:
        return run
    result = case / 'construction_result.json'
    launch = case / 'launch.json'
    mesh = case / 'frozen_geometry_accepted.su2'
    run['result'] = json.loads(result.read_text()) if result.is_file() else None
    run['extra_env'] = json.loads(launch.read_text()).get('extra_env') if launch.is_file() else None
    run['mesh'] = sha(mesh) if mesh.is_file() else None
    run['ranks'] = {}
    for rank in range(RANKS):
        s = stream(case, rank)
        ref = stream(reference, rank) if reference.is_dir() else {'H': None}
        calls, faces = read_calls(case, rank), read_faces(case, rank)
        gb = s['timer'].get(('construction', 'geometry_bound'), (math.nan, math.nan, 0))
        comm = s['timer'].get(('construction', 'communication'), (math.nan, math.nan, 0))
        r = {'H': s['H'], 'H_reference': ref['H'], 'summary': s['summary'], 'handover_seconds': s['handover_seconds'],
             'timer_geometry_bound': gb[0], 'timer_geometry_bound_calls': gb[2], 'timer_communication': comm[0],
             'timer_geometry_bound_inclusive': gb[1],
             'q_rows': None if calls is None else len(calls), 'a_rows': None if faces is None else len(faces)}
        if calls is not None:
            seconds = sum(c['seconds'] for c in calls)
            r['probe_seconds'], r['probe_calls'] = seconds, len(calls)
            r['coverage'] = seconds / gb[0] if gb[0] and math.isfinite(gb[0]) else math.nan
            r['sites'] = site_table(calls)
            r['passes'] = {p: site_table([c for c in calls if c['pass'] == p])
                           for p in sorted({c['pass'] for c in calls})}
            reg, size = defaultdict(lambda: [0, 0.0]), defaultdict(lambda: [0, 0.0])
            for c in calls:
                reg[region(c['x'], c['y'])][0] += 1
                reg[region(c['x'], c['y'])][1] += c['seconds']
                size[size_bin(c['longest'], c['tolerance'])][0] += 1
                size[size_bin(c['longest'], c['tolerance'])][1] += c['seconds']
            r['regions'], r['sizes'] = dict(reg), dict(size)
        if faces is not None:
            first = min((f['pass'] for f in faces), default=None)
            per = defaultdict(lambda: {'pass1': 0, 'all': 0, 'border_pass1': 0})
            sizes = defaultdict(int)
            for f in faces:
                name = region(f['x'], f['y'])
                per[name]['all'] += 1
                if f['pass'] == first:
                    per[name]['pass1'] += 1
                    per[name]['border_pass1'] += f['border']
                    sizes[size_bin(f['longest'], TOLERANCE)] += 1
            r['faces'], r['face_sizes_pass1'] = dict(per), dict(sizes)
        run['ranks'][rank] = r
    timers = {k: v['timer_geometry_bound'] for k, v in run['ranks'].items() if math.isfinite(v['timer_geometry_bound'])}
    run['slowest_rank'] = max(timers, key=timers.get) if timers else None
    le_total = sum(r.get('faces', {}).get('LE', {}).get('pass1', 0) for r in run['ranks'].values())
    for r in run['ranks'].values():
        if 'faces' in r:
            r['le_share_pass1'] = r['faces'].get('LE', {}).get('pass1', 0) / le_total if le_total else math.nan
    return run


def checks_for(label, run, expected=EXPECTED):
    c = {}
    if not run['present']:
        return c
    c[f'{label} valid'] = bool(run['result'] and run['result'].get('accepted'))
    c[f'{label} mesh = reference'] = run['mesh'] == expected[label]
    c[f'{label} run with {ENV[label] or "no switch"}'] = run['extra_env'] == ENV[label]
    if label in PROBE:
        ranks = run['ranks'].values()
        c[f'{label} GB1 summary on every rank'] = all(r['summary'] for r in ranks)
        c[f'{label} no dropped record'] = all(r['summary'] and int(r['summary']['dropped']) == 0 for r in ranks)
        c[f'{label} written = calls'] = all(
            r['summary'] and int(r['summary']['written']) == int(r['summary']['calls']) for r in ranks)
        c[f'{label} Q rows = written'] = all(
            r['summary'] and r['q_rows'] == int(r['summary']['written']) for r in ranks)
        c[f'{label} A rows = face_rows'] = all(
            r['summary'] and r['a_rows'] == int(r['summary']['face_rows']) for r in ranks)
        c[f'{label} Q rows from every rank'] = all(r['q_rows'] for r in ranks)
        c[f'{label} hand-over H = reference'] = all(r['H'] == r['H_reference'] for r in ranks)
    return c


def fmt_site(name, t):
    return (f"{t['seconds']:9.2f} {t['calls']:8d} {t['mean_ms']:8.3f} {t['p90_ms']:8.3f} {t['max_ms']:9.2f} "
            f"{t['hit']:7d} {t['miss']:7d} {t['bypass']:5d} {t['direct']:7d} {t['miss_seconds']:8.2f} "
            f"{t['repeat_pass']:7d} {t['repeat_pass_seconds']:7.2f} {t['repeat_across']:7d} "
            f"{t['repeat_across_seconds']:7.2f} {t['same_face_moved']:7d} {t['same_face_moved_seconds']:7.2f}  {name}")


SITE_HEAD = ('  seconds    calls  mean_ms   p90_ms    max_ms    hits  misses bypas  direct miss_s  rep_in  rep_in_s '
             'rep_acr rep_acr_s moved moved_s  site (path:entry)')


def avoidable(sites):
    """(site, repeated seconds, details) of the largest repeated work."""
    best = None
    for name, t in sites.items():
        value = t['repeat_pass_seconds'] + t['repeat_across_seconds']
        if best is None or value > best[1]:
            best = (name, value, t)
    return best


def report(runs, checks):
    lines = ['GB1 results (analyse_gb1.py; plan GB1_PLAN.txt).', '']
    for label, run in runs.items():
        if not run['present']:
            lines.append(f'{label}: absent')
            continue
        res = run['result'] or {}
        lines.append(f"{label}: accepted={res.get('accepted')} seconds={res.get('seconds')} "
                     f"final_cells={res.get('final_cells')} mesh={(run['mesh'] or '-')[:12]} env={run['extra_env']}")
        if label not in PROBE:
            continue
        lines += ['', f'==== {label} 1. per rank (hand-over timer rows; coverage = probe seconds / timer exclusive)', '',
                  'rank  probe_s   calls   timer_gb_s  incl_s(nonadd) timer_calls coverage  comm_s  handover_s  H  H_ref']
        for rank, r in run['ranks'].items():
            lines.append(f"{rank:>4} {r.get('probe_seconds', math.nan):8.2f} {r.get('probe_calls', 0):7d} "
                         f"{r['timer_geometry_bound']:11.2f} {r['timer_geometry_bound_inclusive']:15.2f} "
                         f"{r['timer_geometry_bound_calls']:11d} "
                         f"{r.get('coverage', math.nan):8.3f} {r['timer_communication']:7.2f} "
                         f"{(r['handover_seconds'] or math.nan):10.2f} {r['H']} {r['H_reference']}")
        slow = run['slowest_rank']
        if slow is None or 'sites' not in run['ranks'][slow]:
            continue
        rs = run['ranks'][slow]
        lines += ['', f'==== {label} 2. sites on the slowest rank {slow} (largest timer geometry_bound), by seconds', '',
                  SITE_HEAD]
        for name, t in sorted(rs['sites'].items(), key=lambda kv: -kv[1]['seconds']):
            lines.append(fmt_site(name, t))
        lines += ['', f'{label} sites per pass, rank {slow} (top 6 per pass by seconds):']
        for p, sites in rs['passes'].items():
            total = sum(t['seconds'] for t in sites.values())
            lines.append(f'  pass {p if p != POST else "post"}: {total:.2f} s, {sum(t["calls"] for t in sites.values())} '
                         f'calls')
            for name, t in sorted(sites.items(), key=lambda kv: -kv[1]['seconds'])[:6]:
                lines.append('    ' + fmt_site(name, t))
        lines += ['', f'{label} the same sites on every rank (seconds):', '  site' + ''.join(f'{r:>9}' for r in run['ranks'])]
        names = sorted({n for r in run['ranks'].values() for n in r.get('sites', {})},
                       key=lambda n: -rs['sites'].get(n, {'seconds': 0})['seconds'])
        for n in names[:20]:
            lines.append(f'  {n:<44}' + ''.join(f"{r.get('sites', {}).get(n, {'seconds': 0})['seconds']:9.2f}"
                                                 for r in run['ranks'].values()))
        lines += ['', f'==== {label} 3. regions and face sizes of the queries (calls / seconds)', '',
                  'rank ' + ''.join(f'{n:>18}' for n in REGIONS)]
        for rank, r in run['ranks'].items():
            reg = r.get('regions', {})
            lines.append(f'{rank:>4} ' + ''.join(f"{reg.get(n, [0, 0])[0]:>8d}/{reg.get(n, [0, 0.0])[1]:<9.2f}"
                                                 for n in REGIONS))
        bins = [name for _, name in SIZE_BINS] + ['unknown']
        lines += ['', 'rank ' + ''.join(f'{n:>18}' for n in bins) + '   (longest edge / tolerance)']
        for rank, r in run['ranks'].items():
            sz = r.get('sizes', {})
            lines.append(f'{rank:>4} ' + ''.join(f"{sz.get(n, [0, 0])[0]:>8d}/{sz.get(n, [0, 0.0])[1]:<9.2f}"
                                                 for n in bins))
        lines += ['', f'==== {label} 4. imbalance: pass-mesh physical faces (A rows) and queries per face', '',
                  'rank  LE_faces(p1) LE_share  tip  TE  other  all_faces(p1) border(p1)  calls/face(all passes) '
                  's/call_ms  LE_calls/LE_face  LE_s']
        for rank, r in run['ranks'].items():
            faces = r.get('faces', {})
            all_p1 = sum(v['pass1'] for v in faces.values())
            all_faces = sum(v['all'] for v in faces.values())
            calls = r.get('probe_calls', 0)
            le_calls, le_s = r.get('regions', {}).get('LE', [0, 0.0])
            le_faces = faces.get('LE', {}).get('all', 0)
            lines.append(
                f"{rank:>4} {faces.get('LE', {}).get('pass1', 0):>12d} {r.get('le_share_pass1', math.nan):8.3f} "
                f"{faces.get('tip', {}).get('pass1', 0):>4d} {faces.get('TE', {}).get('pass1', 0):>3d} "
                f"{faces.get('other', {}).get('pass1', 0):>6d} {all_p1:>14d} "
                f"{sum(v['border_pass1'] for v in faces.values()):>10d} "
                f"{(calls / all_faces if all_faces else math.nan):>23.2f} "
                f"{(1e3 * r.get('probe_seconds', 0) / calls if calls else math.nan):>10.3f} "
                f"{(le_calls / le_faces if le_faces else math.nan):>17.2f} {le_s:7.2f}")
        lines += ['', f'==== {label} 5. repeated or avoidable work', '']
        best = avoidable(rs['sites'])
        if best:
            name, value, t = best
            lines.append(f'  slowest rank {slow}: largest repeated work at {name}: {value:.2f} s '
                         f"({t['repeat_pass']} repeats inside a pass, {t['repeat_pass_seconds']:.2f} s; "
                         f"{t['repeat_across']} from an earlier pass, {t['repeat_across_seconds']:.2f} s) of "
                         f"{t['seconds']:.2f} s at that site")
        total = defaultdict(lambda: [0.0, 0.0, 0.0])
        for r in run['ranks'].values():
            for n, t in r.get('sites', {}).items():
                total[n][0] += t['repeat_pass_seconds']
                total[n][1] += t['repeat_across_seconds']
                total[n][2] += t['seconds']
        lines.append('  all ranks, repeated seconds by site (inside pass / across passes / site total):')
        for n, (a, b, s) in sorted(total.items(), key=lambda kv: -(kv[1][0] + kv[1][1]))[:10]:
            lines.append(f'    {a:8.2f} {b:8.2f} {s:9.2f}  {n}')
        misses = sum(t['miss_seconds'] for t in rs['sites'].values())
        probe = rs.get('probe_seconds', math.nan)
        lines.append(f'  rank {slow}: computed memo misses {misses:.2f} s of {probe:.2f} s probe seconds; '
                     f"Samples (no memo) {sum(t['seconds'] for n, t in rs['sites'].items() if n.endswith(':S')):.2f} s")
    lines += ['', 'Checks:'] + [f"  {'ok  ' if v else 'FAIL'} {k}" for k, v in checks.items()]
    return '\n'.join(lines) + '\n'


def main(argv=None):
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--require', action='append', default=[])
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--root', default=str(HERE), help='folder of the run_<label> folders')
    args = parser.parse_args(argv)
    if args.self_check:
        return self_check()
    root = Path(args.root)
    runs, checks = {}, {}
    for label in LABELS:
        run = analyse_run(label, root / f'run_{label}', REFERENCE[label])
        runs[label] = run
        checks.update(checks_for(label, run))
        if label in args.require and not run['present']:
            checks[f'{label} present'] = False
    passed = all(checks.values()) and bool(checks)
    text = report(runs, checks)
    (root / 'results.txt').write_text(text)
    (root / 'results.json').write_text(json.dumps({'passed': passed, 'checks': checks, 'runs': runs}, indent=1,
                                                  sort_keys=True, default=str) + '\n')
    print(text)
    return 0 if passed else 1


def self_check():
    """Synthetic run: six ranks with stamped streams (a TIMER row and the GB1 summary split by an mpirun prefix in the
    middle of a row), Q and A files with known values; the aggregates, p90, repeats, regions, sizes, coverage, the
    slowest rank, the LE share and the checks must come out as written below."""
    stamp = 'Mon Dec  7 01:25:39 2026<stdout>:'
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        case, ref = root / 'run_GT1', root / 'run_ST1'
        for c in (case, ref):
            for rank in range(RANKS):
                (c / 'rank_output' / '1' / f'rank.{rank}').mkdir(parents=True)
        (case / 'frozen_geometry_accepted.su2').write_text('mesh\n')
        (case / 'construction_result.json').write_text('{"accepted": true, "seconds": 1.0, "final_cells": 10}\n')
        (case / 'launch.json').write_text('{"extra_env": {"SU2_NATIVE_GB1": "1"}}\n')
        # rank 0: x = 0.01 at y = 0.5 is LE (x_LE = 0.2887 * 0.5 = 0.144 > x); x = 0.5, y = 0.5 is other.
        q0 = ['Q 1 S surface/D/distance_samples 0.010 100 0 0 0 0 0 0 aaaa000000000001 bbbb000000000001 0.15 0.5 0 '
              '0.01 1e-4',
              'Q 1 S surface/D/distance_samples 0.020 100 0 0 0 0 0 0 aaaa000000000001 bbbb000000000001 0.15 0.5 0 '
              '0.01 1e-4',  # the same exact key in pass 1: a repeat inside the pass
              'Q 2 S surface/D/distance_samples 0.030 100 0 0 0 0 0 0 aaaa000000000001 bbbb000000000001 0.15 0.5 0 '
              '0.01 1e-4',  # from an earlier pass
              'Q 2 S surface/D/distance_samples 0.040 100 0 0 0 0 0 0 aaaa000000000001 bbbb000000000002 0.15 0.5 0 '
              '0.01 1e-4',  # the same face moved
              'Q 2 W length/collapse_bound 0.100 900 1 1 0 1 0.08 800 aaaa000000000003 bbbb000000000003 0.5 0.5 0 '
              '0.2 1e-4']
        a0 = ['A 1 1 2 3 0.15 0.5 0 0.005 1', 'A 1 4 5 6 0.5 0.5 0 0.02 0', 'A 2 1 2 3 0.15 0.5 0 0.005 1']
        for rank in range(RANKS):
            q = q0 if rank == 0 else [f'Q 1 W - 0.001 1 0 0 0 0 0 0 cccc00000000000{rank} dddd00000000000{rank} '
                                      f'0.5 0.5 0 0.002 1e-4']
            a = a0 if rank == 0 else [f'A 1 7 8 {9 + rank} 0.15 0.5 0 0.005 0']
            (case / f'gb1_calls_r{rank}.txt').write_text('\n'.join(q) + '\n')
            (case / f'gb1_faces_r{rank}.txt').write_text('\n'.join(a) + '\n')
            gb = 0.25 if rank == 0 else 0.002
            timer = (f'NATIVE3D_TIMER root=remesh boundary=length_collapse_exit rank={rank} phase=construction '
                     f'operation=geometry_bound calls=7 inclusive_call_seconds={gb} exclusive_seconds={gb}')
            summary = (f'NATIVE3D_GB1_SUM rank={rank} calls={len(q)} written={len(q)} dropped=0 seconds=1 '
                       f'face_rows={len(a)} last_pass=99 paths=2')
            lines = [f'{stamp}NATIVE3D_TIMER root=metric boundary=final rank={rank} phase=metric operation=hessian '
                     f'calls=1 inclusive_call_seconds=5 exclusive_seconds=5',
                     f'{stamp}{timer[:60]}', f'{stamp}{timer[60:]}',  # a timer row split over two chunks
                     f'{stamp}NATIVE3D_TIMER_SUMMARY root=remesh boundary=length_collapse_exit rank={rank} ranks=6 '
                     f'root_seconds=9 x=1',
                     f'{stamp}NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 x=1',
                     f'{stamp}{summary[:40]}{stamp}{summary[40:]}',  # a prefix in the middle of the summary row
                     f'{stamp}NATIVE3D_TIMER root=remesh boundary=exit rank={rank} phase=construction '
                     f'operation=geometry_bound calls=99 inclusive_call_seconds=99 exclusive_seconds=99']
            (case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text('\n'.join(lines) + '\n')
            (ref / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text(
                f'NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 x=1\n')
        run = analyse_run('GT1', case, ref)
        r0 = run['ranks'][0]
        assert run['slowest_rank'] == 0, run['slowest_rank']
        assert r0['timer_geometry_bound'] == 0.25 and r0['timer_geometry_bound_calls'] == 7, r0
        assert abs(r0['probe_seconds'] - 0.2) < 1e-12 and abs(r0['coverage'] - 0.8) < 1e-12, r0['coverage']
        s = r0['sites']['surface/D/distance_samples:S']
        assert s['calls'] == 4 and abs(s['seconds'] - 0.1) < 1e-12, s
        assert (s['repeat_pass'], s['repeat_across'], s['same_face_moved']) == (1, 1, 1), s
        assert abs(s['repeat_pass_seconds'] - 0.02) < 1e-12 and abs(s['repeat_across_seconds'] - 0.03) < 1e-12, s
        assert abs(s['p90_ms'] - 40.0) < 1e-9 and abs(s['max_ms'] - 40.0) < 1e-9 and abs(s['mean_ms'] - 25) < 1e-9, s
        w = r0['sites']['length/collapse_bound:W']
        assert (w['hit'], w['miss'], w['direct'], w['work']) == (1, 1, 1, 900) and abs(w['miss_seconds'] - 0.08) < 1e-12
        assert r0['regions']['LE'][0] == 4 and r0['regions']['other'][0] == 1, r0['regions']
        assert r0['sizes']['100-1e3'][0] == 4 and r0['sizes']['1e3-1e4'][0] == 1, r0['sizes']
        assert r0['faces']['LE'] == {'pass1': 1, 'all': 2, 'border_pass1': 1}, r0['faces']
        assert r0['face_sizes_pass1'] == {'10-100': 1, '100-1e3': 1}, r0['face_sizes_pass1']
        assert abs(r0['le_share_pass1'] - 1 / 6) < 1e-12, r0['le_share_pass1']
        assert sorted(r0['passes']) == [1, 2], r0['passes'].keys()
        assert avoidable(r0['sites'])[0] == 'surface/D/distance_samples:S'
        checks = checks_for('GT1', run, expected={'GT1': sha(case / 'frozen_geometry_accepted.su2')})
        assert all(checks.values()), checks
        (case / f'gb1_calls_r3.txt').write_text('')  # a missing row must fail the row-count check
        bad = checks_for('GT1', analyse_run('GT1', case, ref), expected={'GT1': run['mesh']})
        assert not bad['GT1 Q rows = written'] and not bad['GT1 Q rows from every rank'], bad
        report({'GT1': run}, checks)
    print('analyse_gb1 self-check passed: split rows, timer join, sites, p90, repeats, regions, sizes, coverage, '
          'imbalance and checks as expected')
    return 0


if __name__ == '__main__':
    sys.exit(main())
