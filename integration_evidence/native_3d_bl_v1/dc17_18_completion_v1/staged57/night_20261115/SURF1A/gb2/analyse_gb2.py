"""GB2 lab analysis (plan GB2_PLAN.txt). Reads SURF1A/gb2/run_GT1 (the S1 event-1 sensor), the optional control
run_GT0 and the reference SURF1A/run_ST1; writes results.txt and results.json here.

Per rank: the Q rows (one per collapse-bound WithinTolerance call), the F rows (one per collapse candidate with a bound
call), the NATIVE3D_GB2_SUM row, the NATIVE3D_LOCAL_SURFACE rows and the hand-over NATIVE3D_STAGE row.
Tables:
  1. the split of the call seconds, on rank 0 and over all ranks:
       support search | union query = facet build (of it rebuild) + piece selection + witness (scope) build (of it
       rebuild) + traversal (= Distance + the rest) + union other | the rest of the call (direct SurfaceError, setup);
  2. outcome: calls that pass / fail the bound; fans by final Reason, their bound calls and seconds;
  3. C1 (lazy lower bounds): the Distance seconds in the calls that end accepted (the saving), the union seconds of the
     calls that end refused (the cost of the exact fallback, which reruns the present traversal), the net;
  4. shared witness per fan: in each fan, the calls that built a witness grouped by the support key (identical facet
     list); a shared build removes all but one build of a group (seconds removed: all but the costliest); also builds of
     a scope key already built in the same fan;
  5. eviction cost per rank: rebuild counts and seconds in the bound calls and over the whole recorded window (SUM row),
     and cache_evictions / cache_evicted_bytes of the hand-over row (cumulative);
  6. regions (HP1 rule) and face size (longest / tolerance) with the same parts.
Checks (exit 0 only when all hold): run valid; mesh = 3ef2a8ae6d40 (ST1); run with SU2_NATIVE_GB2=1; on every rank one
GB2 summary with dropped = 0 and written = calls, Q rows = written, F rows = fans_written, Q rows = the sum of
c_bound_queries before the hand-over, failed calls = the sum of c_refused_bound before the hand-over, every call has a
bound, every Q fan has an F row; hand-over H per rank = ST1's.
Usage: analyse_gb2.py [--require GT1] | --self-check"""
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
LABELS = ('GT1', 'GT0')
ENV = {'GT1': {'SU2_NATIVE_GB2': '1'}, 'GT0': {}}
PROBE = ('GT1',)
PARTS = ('union', 'facet_build', 'facet_rebuild', 'selection', 'scope_build', 'scope_rebuild', 'traversal', 'distance',
         'support_search')
COUNTS = ('unions', 'facet_builds', 'facet_rebuilds', 'scope_builds', 'scope_rebuilds', 'scope_hits', 'distances',
          'refinements', 'memo_hits', 'direct_paths', 'support_facets')
REASONS = ('None', 'Protected', 'Border', 'Ineligible', 'BorderKeeper', 'FeatureChord', 'Link', 'Near', 'Outward',
           'Reverse', 'Topology', 'Size', 'Shape', 'Validity', 'Distance', 'Entity', 'Bound', 'ContactRemote',
           'Contact')  # SurfaceCollapseRefusal (CNativeLocalCore3D.hpp:194)
# Region rule (HP1_PLAN.txt section 3): ONERA M6 planform.
SEMISPAN, ROOT_CHORD = 1.1963, 0.8059
TAN_LE, TAN_TE = math.tan(math.radians(30.0)), math.tan(math.radians(15.8))
REGIONS = ('LE', 'tip', 'TE', 'other', 'unknown')
SIZE_BINS = ((10.0, '<10'), (100.0, '10-100'), (1e3, '100-1e3'), (1e4, '1e3-1e4'), (math.inf, '>=1e4'))
NO_KEY = '0000000000000000'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def region(x, y):
    if not (math.isfinite(x) and math.isfinite(y)):
        return 'unknown'
    yc = min(max(y, 0.0), SEMISPAN)
    x_le, x_te = TAN_LE * yc, ROOT_CHORD + TAN_TE * yc
    xi = (x - x_le) / (x_te - x_le)
    if y > SEMISPAN - 0.01:
        return 'tip'
    return 'LE' if xi < 0.05 else 'TE' if xi > 0.95 else 'other'


def size_bin(longest, tolerance):
    if not (math.isfinite(longest) and math.isfinite(tolerance) and tolerance > 0):
        return 'unknown'
    for upper, name in SIZE_BINS:
        if longest / tolerance < upper:
            return name
    return SIZE_BINS[-1][1]


def fields(row):
    return dict(re.findall(r'(\w+)=(\S+)', row))


PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def rank_rows(case, rank):
    """The NATIVE rows of one rank stream (analyse_gb1.py): every mpirun timestamp prefix is removed wherever it
    stands, a row start inside a line begins a new row, a line that does not start a row continues the previous one."""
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
    """Hand-over H and cache rows, the GB2 summary, and the sums of c_bound_queries / c_refused_bound of the
    NATIVE3D_LOCAL_SURFACE rows before the hand-over row."""
    out = {'H': None, 'summary': None, 'bound_queries': 0, 'refused_bound': 0, 'evictions': None,
           'evicted_bytes': None}
    handed = False
    for row in rank_rows(case, rank):
        if row.startswith('NATIVE3D_LOCAL_SURFACE ') and not handed:
            f = fields(row)
            out['bound_queries'] += int(f.get('c_bound_queries', 0))
            out['refused_bound'] += int(f.get('c_refused_bound', 0))
        elif row.startswith('NATIVE3D_STAGE ') and ' stage=length_collapse_exit ' in row and not handed:
            f = fields(row)
            out['H'] = int(f.get('geometry_bad', 0))
            out['evictions'] = int(f['cache_evictions']) if 'cache_evictions' in f else None
            out['evicted_bytes'] = int(f['cache_evicted_bytes']) if 'cache_evicted_bytes' in f else None
            handed = True
        elif row.startswith('NATIVE3D_GB2_SUM '):
            out['summary'] = fields(row)
    return out


def open_text(path):
    gz = path.with_name(path.name + '.gz')
    if path.is_file():
        return path.open()
    if gz.is_file():
        return gzip.open(gz, 'rt')
    return None


def read_calls(case, rank):
    """Q pass fan dir child seconds bound allowed passed cx cy cz longest <9 parts> <11 counts> support_key scope_key."""
    handle = open_text(case / f'gb2_calls_r{rank}.txt')
    if handle is None:
        return None
    calls = []
    with handle:
        for line in handle:
            w = line.split()
            if not w or w[0] != 'Q':
                continue
            assert len(w) == 13 + len(PARTS) + len(COUNTS) + 2, f'Q row with {len(w)} words: {line[:80]}'
            c = {'pass': int(w[1]), 'fan': int(w[2]), 'dir': int(w[3]), 'child': int(w[4]), 'seconds': float(w[5]),
                 'bound': float(w[6]), 'allowed': float(w[7]), 'passed': int(w[8]), 'x': float(w[9]),
                 'y': float(w[10]), 'z': float(w[11]), 'longest': float(w[12])}
            c.update({p: float(v) for p, v in zip(PARTS, w[13:13 + len(PARTS)])})
            c.update({k: int(v) for k, v in zip(COUNTS, w[13 + len(PARTS):13 + len(PARTS) + len(COUNTS)])})
            c['support_key'], c['scope_key'] = w[-2], w[-1]
            calls.append(c)
    return calls


def read_fans(case, rank):
    """F pass fan reason first tested0 tested1 calls."""
    handle = open_text(case / f'gb2_fans_r{rank}.txt')
    if handle is None:
        return None
    fans = []
    with handle:
        for line in handle:
            w = line.split()
            if w and w[0] == 'F':
                fans.append({'pass': int(w[1]), 'fan': int(w[2]), 'reason': int(w[3]), 'first': int(w[4]),
                             'tested': (int(w[5]), int(w[6])), 'calls': int(w[7])})
    return fans


def reason_name(code):
    return REASONS[code] if 0 <= code < len(REASONS) else f'code{code}'


def split(calls):
    """Seconds of the parts (see table 1)."""
    s = {p: sum(c[p] for c in calls) for p in PARTS}
    s['seconds'] = sum(c['seconds'] for c in calls)
    s['calls'] = len(calls)
    s['traversal_rest'] = s['traversal'] - s['distance']
    s['union_other'] = s['union'] - s['facet_build'] - s['selection'] - s['scope_build'] - s['traversal']
    s['call_rest'] = s['seconds'] - s['union'] - s['support_search']
    for k in COUNTS:
        s[k] = sum(c[k] for c in calls)
    return s


def c1(calls):
    """Saving: Distance seconds of the calls that end accepted; fallback cost: union seconds of the refused calls."""
    saving = sum(c['distance'] for c in calls if c['passed'] == 1)
    fallback = sum(c['union'] for c in calls if c['passed'] == 0)
    return {'saving': saving, 'fallback': fallback, 'net': saving - fallback,
            'accepted_calls': sum(c['passed'] == 1 for c in calls), 'refused_calls': sum(c['passed'] == 0 for c in calls)}


def shared(calls):
    """Per fan: builds grouped by support key; removable = all but one build per group (seconds: all but the
    costliest); repeated scope keys built twice in one fan."""
    fans = defaultdict(list)
    for c in calls:
        if c['scope_builds'] > 0:
            fans[(c['pass'], c['fan'])].append(c)
    out = {'fans_with_builds': len(fans), 'builds': 0, 'build_seconds': 0.0, 'removable_builds': 0,
           'removable_seconds': 0.0, 'fans_with_shared_key': 0, 'builds_in_shared_groups': 0, 'same_scope_repeats': 0,
           'calls_without_support_key': 0, 'group_sizes': defaultdict(int)}
    for group in fans.values():
        by_key = defaultdict(list)
        scopes = defaultdict(int)
        for c in group:
            out['builds'] += c['scope_builds']
            out['build_seconds'] += c['scope_build']
            if c['support_key'] == NO_KEY:
                out['calls_without_support_key'] += 1
                continue
            by_key[c['support_key']].append(c)
            scopes[c['scope_key']] += 1
        shared_fan = False
        for members in by_key.values():
            out['group_sizes'][len(members)] += 1
            if len(members) > 1:
                shared_fan = True
                out['builds_in_shared_groups'] += len(members)
                out['removable_builds'] += len(members) - 1
                costs = sorted(c['scope_build'] for c in members)
                out['removable_seconds'] += sum(costs[:-1])
        out['fans_with_shared_key'] += shared_fan
        out['same_scope_repeats'] += sum(n - 1 for n in scopes.values() if n > 1)
    out['group_sizes'] = dict(sorted(out['group_sizes'].items()))
    return out


def analyse_run(label, case, reference):
    run = {'present': case.is_dir(), 'label': label}
    if not run['present']:
        return run
    result, launch, mesh = case / 'construction_result.json', case / 'launch.json', case / 'frozen_geometry_accepted.su2'
    run['result'] = json.loads(result.read_text()) if result.is_file() else None
    run['extra_env'] = json.loads(launch.read_text()).get('extra_env') if launch.is_file() else None
    run['mesh'] = sha(mesh) if mesh.is_file() else None
    run['ranks'] = {}
    every = []
    for rank in range(RANKS):
        s = stream(case, rank)
        ref = stream(reference, rank) if reference.is_dir() else {'H': None}
        calls, fans = read_calls(case, rank), read_fans(case, rank)
        r = {'H': s['H'], 'H_reference': ref['H'], 'summary': s['summary'], 'bound_queries': s['bound_queries'],
             'refused_bound': s['refused_bound'], 'evictions': s['evictions'], 'evicted_bytes': s['evicted_bytes'],
             'q_rows': None if calls is None else len(calls), 'f_rows': None if fans is None else len(fans)}
        if calls is not None:
            every += calls
            r['split'] = split(calls)
            r['c1'] = c1(calls)
            r['shared'] = shared(calls)
            r['passed'] = sum(c['passed'] == 1 for c in calls)
            r['failed'] = sum(c['passed'] == 0 for c in calls)
            r['no_bound'] = sum(c['passed'] == -1 for c in calls)
            r['regions'] = {name: split([c for c in calls if region(c['x'], c['y']) == name]) for name in REGIONS}
            r['sizes'] = {name: split([c for c in calls if size_bin(c['longest'], c['allowed']) == name])
                          for name in [n for _, n in SIZE_BINS] + ['unknown']}
            fan_ids = {(f['pass'], f['fan']) for f in fans or []}
            r['fans_missing'] = len({(c['pass'], c['fan']) for c in calls} - fan_ids)
            reason = {(f['pass'], f['fan']): f['reason'] for f in fans or []}
            by_reason = defaultdict(lambda: [0, 0, 0.0])
            for f in fans or []:
                by_reason[reason_name(f['reason'])][0] += 1
            for c in calls:
                name = reason_name(reason.get((c['pass'], c['fan']), -99))
                by_reason[name][1] += 1
                by_reason[name][2] += c['seconds']
            r['by_reason'] = {k: tuple(v) for k, v in by_reason.items()}
        run['ranks'][rank] = r
    if every:
        run['all'] = {'split': split(every), 'c1': c1(every)}
    return run


def checks_for(label, run, expected=TODAY):
    c = {}
    if not run['present']:
        return c
    c[f'{label} valid'] = bool(run['result'] and run['result'].get('accepted'))
    c[f'{label} mesh = ST1 (3ef2a8ae6d40)'] = run['mesh'] == expected
    c[f'{label} run with {ENV[label] or "no switch"}'] = run['extra_env'] == ENV[label]
    if label in PROBE:
        ranks = list(run['ranks'].values())
        has = [r['summary'] is not None for r in ranks]
        c[f'{label} GB2 summary on every rank'] = all(has)
        c[f'{label} no dropped record'] = all(h and int(r['summary']['dropped']) == 0 for h, r in zip(has, ranks))
        c[f'{label} written = calls'] = all(
            h and int(r['summary']['written']) == int(r['summary']['calls']) for h, r in zip(has, ranks))
        c[f'{label} Q rows = written'] = all(
            h and r['q_rows'] == int(r['summary']['written']) for h, r in zip(has, ranks))
        c[f'{label} F rows = fans_written'] = all(
            h and (r['f_rows'] or 0) == int(r['summary']['fans_written']) for h, r in zip(has, ranks))
        c[f'{label} Q rows = sum c_bound_queries before the hand-over'] = all(
            r['q_rows'] == r['bound_queries'] for r in ranks)
        c[f'{label} failed calls = sum c_refused_bound before the hand-over'] = all(
            r.get('failed') == r['refused_bound'] for r in ranks)
        c[f'{label} every call has a bound'] = all(r.get('no_bound') == 0 for r in ranks)
        c[f'{label} every Q fan has an F row'] = all(r.get('fans_missing') == 0 for r in ranks)
        c[f'{label} hand-over H = ST1'] = all(r['H'] == r['H_reference'] for r in ranks)
    return c


def fmt_split(name, s):
    if not s['calls']:
        return f'  {name:<10} no calls'
    return (f"  {name:<10} {s['calls']:7d} {s['seconds']:8.2f} | {s['support_search']:7.2f} | {s['union']:8.2f} = "
            f"{s['facet_build']:6.2f} ({s['facet_rebuild']:6.2f}) + {s['selection']:6.2f} + {s['scope_build']:7.2f} "
            f"({s['scope_rebuild']:6.2f}) + {s['traversal']:7.2f} [dist {s['distance']:7.2f} / {s['distances']:8d}] + "
            f"{s['union_other']:6.2f} | {s['call_rest']:6.2f} | unions {s['unions']} memo_hits {s['memo_hits']} "
            f"direct {s['direct_paths']} refinements {s['refinements']} scope_builds {s['scope_builds']} "
            f"scope_hits {s['scope_hits']} facet_builds {s['facet_builds']}")


SPLIT_HEAD = ('  part         calls  seconds | support | union = facet_build (rebuild) + selection + scope_build (rebuild) '
              '+ traversal [Distance s / n] + union_other | call_rest')


def report(runs, checks):
    lines = ['GB2 results (analyse_gb2.py; plan GB2_PLAN.txt). Scope: the collapse-bound WithinTolerance calls.', '']
    for label, run in runs.items():
        if not run['present']:
            lines.append(f'{label}: absent')
            continue
        res = run['result'] or {}
        lines.append(f"{label}: accepted={res.get('accepted')} seconds={res.get('seconds')} "
                     f"final_cells={res.get('final_cells')} mesh={(run['mesh'] or '-')[:12]} env={run['extra_env']}")
        if label not in PROBE or 'all' not in run:
            continue
        ranks = run['ranks']
        lines += ['', f'==== {label} 1. split of the call seconds', '', SPLIT_HEAD]
        for rank, r in ranks.items():
            if 'split' in r:
                lines.append(fmt_split(f'rank {rank}', r['split']))
        lines.append(fmt_split('all ranks', run['all']['split']))
        lines += ['', f'==== {label} 2. outcome', '',
                  '  rank  passed  failed  c_refused_bound  | fans by final Reason: fans / bound calls / seconds']
        for rank, r in ranks.items():
            if 'split' not in r:
                continue
            reasons = ', '.join(f'{k} {v[0]}/{v[1]}/{v[2]:.2f}' for k, v in
                                sorted(r['by_reason'].items(), key=lambda kv: -kv[1][2]))
            lines.append(f"  {rank:>4} {r['passed']:7d} {r['failed']:7d} {r['refused_bound']:16d}  | {reasons}")
        lines += ['', f'==== {label} 3. C1 (lazy lower bounds with exact fallback)', '',
                  '  rank  saving_s(Distance in accepted calls)  fallback_s(union of refused calls)  net_s  '
                  'accepted  refused']
        for rank, r in list(ranks.items()) + [('all', run['all'])]:
            if 'c1' not in r:
                continue
            x = r['c1']
            lines.append(f"  {rank:>4} {x['saving']:37.2f} {x['fallback']:35.2f} {x['net']:6.2f} "
                         f"{x['accepted_calls']:9d} {x['refused_calls']:8d}")
        lines += ['', f'==== {label} 4. shared witness per fan (identical support key)', '',
                  '  rank  fans_with_builds  builds  build_s  removable_builds  removable_s  share_builds  '
                  'fans_with_shared_key  same_scope_repeats  no_key  group sizes']
        for rank, r in ranks.items():
            if 'shared' not in r:
                continue
            x = r['shared']
            share = x['removable_builds'] / x['builds'] if x['builds'] else math.nan
            lines.append(f"  {rank:>4} {x['fans_with_builds']:17d} {x['builds']:7d} {x['build_seconds']:8.2f} "
                         f"{x['removable_builds']:17d} {x['removable_seconds']:12.2f} {share:13.3f} "
                         f"{x['fans_with_shared_key']:21d} {x['same_scope_repeats']:19d} "
                         f"{x['calls_without_support_key']:7d}  {x['group_sizes']}")
        lines += ['', f'==== {label} 5. eviction cost', '',
                  '  rank  bound calls: facet_rebuilds/s  scope_rebuilds/s | window (SUM): facet_builds rebuilds '
                  'rebuild_s  scope_builds rebuilds rebuild_s | hand-over cache_evictions evicted_GB']
        for rank, r in ranks.items():
            if 'split' not in r:
                continue
            s, m = r['split'], r['summary'] or {}
            lines.append(
                f"  {rank:>4} {s['facet_rebuilds']:>8d}/{s['facet_rebuild']:<7.2f} {s['scope_rebuilds']:>8d}/"
                f"{s['scope_rebuild']:<7.2f} | {m.get('all_facet_builds', '-'):>8} {m.get('all_facet_rebuilds', '-'):>8} "
                f"{float(m.get('all_facet_rebuild_s', 'nan')):8.2f} {m.get('all_scope_builds', '-'):>8} "
                f"{m.get('all_scope_rebuilds', '-'):>8} {float(m.get('all_scope_rebuild_s', 'nan')):8.2f} | "
                f"{r['evictions']} {(r['evicted_bytes'] or 0) / 1e9:.2f}")
        lines += ['', f'==== {label} 6. regions and face size (longest / tolerance), rank 0 and the other ranks', '',
                  SPLIT_HEAD]
        for rank, r in ranks.items():
            if 'regions' not in r:
                continue
            lines.append(f'  rank {rank}:')
            for name, s in r['regions'].items():
                if s['calls']:
                    lines.append('  ' + fmt_split(name, s))
            for name, s in r['sizes'].items():
                if s['calls']:
                    lines.append('  ' + fmt_split(name, s))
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
        run = analyse_run(label, root / f'run_{label}', SURF1A / 'run_ST1')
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


def q_row(pass_, fan, direction, child, seconds, bound, parts, counts, support, scope, x=0.15, y=0.5, longest=0.02):
    passed = int(bound <= 1e-4)
    return (f'Q {pass_} {fan} {direction} {child} {seconds} {bound} 0.0001 {passed} {x} {y} 0 {longest} '
            + ' '.join(str(parts.get(p, 0)) for p in PARTS) + ' ' + ' '.join(str(counts.get(k, 0)) for k in COUNTS)
            + f' {support} {scope}')


def self_check():
    """Synthetic run: six ranks with stamped streams (the GB2 summary and a LOCAL_SURFACE row split by an mpirun
    prefix in the middle of a row); Q and F rows with known parts; the split, C1, the shared-witness groups, the
    eviction columns, the outcome and the checks must come out as written below."""
    stamp = 'Mon Dec  7 03:10:11 2026<stdout>:'
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        case, ref = root / 'run_GT1', root / 'run_ST1'
        for c in (case, ref):
            for rank in range(RANKS):
                (c / 'rank_output' / '1' / f'rank.{rank}').mkdir(parents=True)
        (case / 'frozen_geometry_accepted.su2').write_text('mesh\n')
        (case / 'construction_result.json').write_text('{"accepted": true, "seconds": 1.0, "final_cells": 10}\n')
        (case / 'launch.json').write_text('{"extra_env": {"SU2_NATIVE_GB2": "1"}}\n')
        build = {'union': 0.008, 'scope_build': 0.003, 'traversal': 0.004, 'distance': 0.001, 'facet_build': 0.0005,
                 'selection': 0.0002, 'support_search': 0.0003}
        q0 = [  # fan 1 (committed): three child faces, two with the same support key; fan 2 (refused by Bound)
            q_row(1, 1, 0, 0, 0.01, 5e-5, build, {'unions': 1, 'scope_builds': 1, 'distances': 3}, 'aa', 's1'),
            q_row(1, 1, 0, 1, 0.01, 6e-5, dict(build, scope_build=0.002), {'unions': 1, 'scope_builds': 1}, 'aa',
                  's2'),
            q_row(1, 1, 0, 2, 0.01, 7e-5, build, {'unions': 1, 'scope_builds': 1, 'scope_rebuilds': 1},
                  'bb', 's3'),
            q_row(1, 2, 1, 0, 0.02, 3e-4, dict(build, union=0.015), {'unions': 1, 'scope_builds': 1}, 'cc', 's4'),
            q_row(2, 3, 0, 0, 0.0001, 1e-5, {}, {'direct_paths': 1}, NO_KEY, NO_KEY)]  # direct path, no union
        f0 = ['F 1 1 0 0 0 -9 3', 'F 1 2 16 1 -9 16 1', 'F 2 3 0 0 0 -9 1']
        for rank in range(RANKS):
            q = q0 if rank == 0 else [q_row(1, 7, 0, 0, 0.001, 1e-5, {}, {}, NO_KEY, NO_KEY)]
            f = f0 if rank == 0 else ['F 1 7 0 0 0 -9 1']
            (case / f'gb2_calls_r{rank}.txt').write_text('\n'.join(q) + '\n')
            (case / f'gb2_fans_r{rank}.txt').write_text('\n'.join(f) + '\n')
            refused = 1 if rank == 0 else 0
            surface = (f'NATIVE3D_LOCAL_SURFACE rank={rank} pass=1 c_refused_bound={refused} '
                       f'c_bound_queries={len(q) - (1 if rank == 0 else 0)} x=1')
            summary = (f'NATIVE3D_GB2_SUM rank={rank} calls={len(q)} written={len(q)} dropped=0 fans={len(f)} '
                       f'fans_written={len(f)} last_pass=99 all_facet_rebuild_s=0.5 all_scope_rebuild_s=1.5 '
                       f'all_facet_builds=10 all_facet_rebuilds=2 all_scope_builds=20 all_scope_rebuilds=3')
            lines = [f'{stamp}{surface[:30]}', f'{stamp}{surface[30:]}',  # a row split over two chunks
                     f'{stamp}NATIVE3D_LOCAL_SURFACE rank={rank} pass=2 c_refused_bound=0 '
                     f'c_bound_queries={1 if rank == 0 else 0} x=1',
                     f'{stamp}NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 '
                     f'cache_evictions=19057 cache_evicted_bytes=1979717224 x=1',
                     f'{stamp}{summary[:50]}{stamp}{summary[50:]}',  # a prefix in the middle of the summary row
                     f'{stamp}NATIVE3D_LOCAL_SURFACE rank={rank} pass=9 c_refused_bound=5 c_bound_queries=99 x=1']
            (case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text('\n'.join(lines) + '\n')
            (ref / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text(
                f'NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 x=1\n')
        run = analyse_run('GT1', case, ref)
        r0 = run['ranks'][0]
        s = r0['split']
        assert s['calls'] == 5 and abs(s['seconds'] - 0.0501) < 1e-12, s
        assert abs(s['union'] - 0.039) < 1e-12 and abs(s['scope_build'] - 0.011) < 1e-12, s
        assert abs(s['union_other'] - (0.039 - 4 * 0.0005 - 4 * 0.0002 - 0.011 - 4 * 0.004)) < 1e-12, s
        assert abs(s['call_rest'] - (0.0501 - 0.039 - 4 * 0.0003)) < 1e-12, s
        assert s['distances'] == 3 and s['direct_paths'] == 1, s
        x = r0['c1']
        assert abs(x['saving'] - 0.003) < 1e-12 and abs(x['fallback'] - 0.015) < 1e-12, x
        assert (x['accepted_calls'], x['refused_calls']) == (4, 1), x
        sh = r0['shared']
        assert (sh['fans_with_builds'], sh['builds'], sh['removable_builds'], sh['fans_with_shared_key']) == (2, 4, 1, 1)
        assert abs(sh['removable_seconds'] - 0.002) < 1e-12 and sh['group_sizes'] == {1: 2, 2: 1}, sh
        assert (r0['passed'], r0['failed'], r0['refused_bound'], r0['bound_queries']) == (4, 1, 1, 5), r0
        assert r0['by_reason']['Bound'][:2] == (1, 1) and r0['by_reason']['None'][:2] == (2, 4), r0['by_reason']
        assert r0['evictions'] == 19057 and r0['summary']['all_scope_rebuild_s'] == '1.5', r0['summary']
        assert r0['regions']['LE']['calls'] == 5 and r0['sizes']['100-1e3']['calls'] == 5, r0['sizes']
        checks = checks_for('GT1', run, expected=sha(case / 'frozen_geometry_accepted.su2'))
        assert all(checks.values()), checks
        (case / 'gb2_calls_r2.txt').write_text('')  # a missing row must fail the row-count checks
        bad = checks_for('GT1', analyse_run('GT1', case, ref), expected=run['mesh'])
        assert not bad['GT1 Q rows = written'] and not bad['GT1 Q rows = sum c_bound_queries before the hand-over']
        report({'GT1': run}, checks)
    print('analyse_gb2 self-check passed: split rows, sums before the hand-over, split of the seconds, C1, shared '
          'witness groups, outcome, eviction columns, regions, sizes and checks as expected')
    return 0


if __name__ == '__main__':
    sys.exit(main())
