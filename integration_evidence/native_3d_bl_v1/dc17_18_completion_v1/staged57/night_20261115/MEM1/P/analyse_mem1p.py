#!/usr/bin/env python3
"""MEM1-P analysis: parse the NATIVE3D_MEM1 rows of the four probe replays (T1/C1 probe 1, T2/C2 probe 2), check the
identity of the probe-1 replays against the build-701 GB3 references (GAB2B today, GCB2B cyl: NATIVE3D_TIMER calls,
the fixedstorage of the timer summaries, the integer fields of NATIVE3D_STAGE / STORAGE / PHASE_OWNERSHIP rows), and
write rows.json (every probe row) and tables.json (per-site sums and per-rank values) for results.txt.
Usage: analyse_mem1p.py  (reads run_T1 run_C1 run_T2 run_C2 next to this script). Read-only for the runs."""
import json, re, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
GB3 = HERE.parents[1] / 'GB3'
RUNS = {'T1': 'GAB2B', 'C1': 'GCB2B', 'T2': 'GAB2B', 'C2': 'GCB2B'}
ROW = re.compile(r'NATIVE3D_MEM1 (.*)$')
# mpirun --timestamp-output inserts this prefix at every forwarded chunk, also inside a long line; removing every
# occurrence restores the lines as the rank wrote them.
PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} [ \d]\d \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')


def lines(path):
    return PREFIX.sub('', path.read_text(errors='replace')).splitlines()


def fields(text):
    out = {}
    for item in text.split():
        if '=' in item:
            k, v = item.split('=', 1)
            out[k] = v
    return out


def probe_rows(run):
    rows = []
    for rank_dir in sorted((run / 'rank_output/1').glob('rank.*')):
        for line in lines(rank_dir / 'stderr'):
            m = ROW.search(line)
            if m:
                f = fields(m.group(1))
                for k, v in list(f.items()):
                    if k not in ('site', 't') and re.fullmatch(r'-?\d+', v):
                        f[k] = int(v)
                rows.append(f)
    return rows


def stdout_rows(run, prefix):
    out = []
    for rank_dir in sorted((run / 'rank_output/1').glob('rank.*')):
        for line in lines(rank_dir / 'stdout'):
            i = line.find(prefix + ' ')
            if i >= 0:
                out.append(line[i:])
    return out


CLOCK = re.compile(r'seconds|_cpu|^total$|^other$|^cpu|^t$|elapsed|wall|time')


def integer_signature(line):
    """Row name plus its integer-valued fields, clock fields excluded."""
    head, *rest = line.split()
    keep = []
    for item in rest:
        if '=' not in item:
            continue
        k, v = item.split('=', 1)
        if CLOCK.search(k) or not re.fullmatch(r'-?\d+', v):
            continue
        keep.append(f'{k}={v}')
    return head + ' ' + ' '.join(keep)


def identity(run, ref):
    report = {}
    # Timer calls per (root, boundary, rank, phase, operation); communication rows are a report (2a).
    def timers(r):
        out = {}
        for line in stdout_rows(r, 'NATIVE3D_TIMER'):
            f = fields(line)
            key = (f.get('root'), f.get('boundary'), f.get('rank'), f.get('phase'), f.get('operation'))
            out[key] = f.get('calls')
        return out
    a, b = timers(run), timers(ref)
    diff = [(k, a.get(k), b.get(k)) for k in sorted(set(a) | set(b), key=str) if a.get(k) != b.get(k)]
    report['timer_rows'] = len(a)
    report['timer_calls_differ_exact'] = [d for d in diff if d[0][4] != 'communication']
    report['timer_calls_differ_communication'] = [d for d in diff if d[0][4] == 'communication']
    fx = lambda r: sorted(set(re.findall(r'fixedstorage=\d+', '\n'.join(stdout_rows(r, 'NATIVE3D_TIMER_SUMMARY')))))
    report['fixedstorage'] = fx(run)
    report['fixedstorage_ref'] = fx(ref)
    # Integer fields of the stage / storage / ownership rows (process peaks and RSS are memory readings, excluded).
    rss = re.compile(r'rss|peak_rss')
    for name in ('NATIVE3D_STAGE', 'NATIVE3D_STORAGE', 'NATIVE3D_PHASE_OWNERSHIP', 'NATIVE3D_PARTITION',
                 'NATIVE3D_LOCAL_CORE', 'NATIVE3D_OWNERSHIP_MEMORY'):
        def sig(r):
            out = []
            for line in stdout_rows(r, name):
                s = integer_signature(line)
                out.append(' '.join(x for x in s.split() if not rss.search(x.split('=')[0])))
            return out
        x, y = sig(run), sig(ref)
        report[name] = {'rows': len(x), 'ref_rows': len(y), 'equal': x == y,
                        'first_difference': next(((i, p, q) for i, (p, q) in enumerate(zip(x, y)) if p != q), None)}
    return report


def main():
    out = {'runs': {}, 'identity': {}}
    for label, ref in RUNS.items():
        run = HERE / f'run_{label}'
        if not (run / 'construction_result.json').exists():
            print(f'{label}: missing', file=sys.stderr)
            continue
        rows = probe_rows(run)
        out['runs'][label] = {'construction': json.loads((run / 'construction_result.json').read_text()),
                              'rows': rows}
        if label in ('T1', 'C1', 'T2', 'C2'):
            out['identity'][label] = identity(run, GB3 / f'run_{ref}')
    (HERE / 'rows.json').write_text(json.dumps(out['runs']) + '\n')
    (HERE / 'identity.json').write_text(json.dumps(out['identity'], indent=1, default=str) + '\n')
    for label, rep in out['identity'].items():
        print(label, 'timer rows', rep['timer_rows'], 'exact differ', len(rep['timer_calls_differ_exact']),
              'communication differ', len(rep['timer_calls_differ_communication']), rep['fixedstorage'],
              {k: (v['equal'], v['rows']) for k, v in rep.items() if isinstance(v, dict)})


if __name__ == '__main__':
    main()
