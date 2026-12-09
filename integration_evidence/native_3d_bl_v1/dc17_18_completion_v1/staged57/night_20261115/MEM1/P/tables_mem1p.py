#!/usr/bin/env python3
"""MEM1-P tables from rows.json (written by analyse_mem1p.py): per-site sums over the ranks, per-rank values at the
key sites, the probe-2 interval peaks (which pair of sites holds each rank's peak) and the per-cell slopes between the
two sensors (final cells 371,184 today and 545,708 cyl, as in MEM1/STUDY.txt). Writes tables.json and prints the text
tables used in results.txt. Read-only for the runs."""
import json
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
MiB = 1 << 20
runs = json.loads((HERE / 'rows.json').read_text())


def site_key(row):
    return row['site']


def by_rank(rows):
    out = defaultdict(list)
    for row in rows:
        out[row['rank']].append(row)
    for rank in out:
        out[rank].sort(key=lambda r: r['seq'])
    return dict(sorted(out.items()))


def first(rows_of_rank, site, after_seq=0):
    for row in rows_of_rank:
        if row['seq'] > after_seq and row['site'] == site:
            return row
    return None


def site_table(label):
    """Ordered list of distinct site keys (first occurrence order on rank 0) with sums over ranks of each field at the
    k-th occurrence of that site on every rank."""
    ranks = by_rank(runs[label]['rows'])
    counts = defaultdict(int)
    order = []
    occurrence = {}
    for row in ranks[0]:
        counts[row['site']] += 1
        order.append((row['site'], counts[row['site']]))
    table = []
    for site, k in order:
        rows = []
        for rank, rr in ranks.items():
            hits = [r for r in rr if r['site'] == site]
            if len(hits) >= k:
                rows.append(hits[k - 1])
        if len(rows) != len(ranks):
            continue
        total = defaultdict(int)
        for r in rows:
            for f, v in r.items():
                if isinstance(v, int) and f not in ('rank', 'seq', 'level'):
                    total[f] += v
        table.append({'site': site, 'k': k, 'sum': dict(total), 'ranks': {r['rank']: r for r in rows}})
    return table


def interval_peaks(label):
    """Probe 2: each row's peak_rss is the peak since the previous row of its rank (VmHWM reset after every row)."""
    out = {}
    for rank, rows in by_rank(runs[label]['rows']).items():
        best = max(range(len(rows)), key=lambda i: rows[i]['peak_rss'])
        prev = rows[best - 1]['site'] if best else 'process_start'
        out[rank] = {'from': prev, 'to': rows[best]['site'], 'peak': rows[best]['peak_rss'],
                     'cur_before': rows[best - 1]['cur_rss'] if best else 0, 'cur_after': rows[best]['cur_rss'],
                     'heap_before': rows[best - 1]['heap_inuse'] if best else 0, 'heap_after': rows[best]['heap_inuse']}
    return out


def mib(x):
    return f'{x / MiB:9.1f}'


def main():
    tables = {label: site_table(label) for label in runs}
    peaks = {label: interval_peaks(label) for label in runs if label.endswith('2')}
    (HERE / 'tables.json').write_text(json.dumps({'sites': {l: [{k: v for k, v in t.items() if k != 'ranks'}
                                                                 for t in tab] for l, tab in tables.items()},
                                                  'interval_peaks': peaks}, default=str) + '\n')
    for label, table in tables.items():
        print(f'== {label} per-site sums over 6 ranks (MiB): cur_rss peak_rss heap_inuse  [site]')
        for t in table:
            s = t['sum']
            print(f"{mib(s['cur_rss'])} {mib(s['peak_rss'])} {mib(s['heap_inuse'])}  {t['site']}#{t['k']}")
    for label, p in peaks.items():
        print(f'== {label} interval holding each rank peak (probe 2)')
        for rank, v in p.items():
            print(f"rank {rank}: {mib(v['peak'])} MiB between {v['from']} and {v['to']}; cur {mib(v['cur_before'])} ->"
                  f" {mib(v['cur_after'])}; heap {mib(v['heap_before'])} -> {mib(v['heap_after'])}")
        print('sum of rank interval maxima', mib(sum(v['peak'] for v in p.values())))


if __name__ == '__main__':
    main()


def site_table_text():
    """site_table_<run>.txt: per run, site and rank the cur_rss / peak_rss / heap_inuse (MiB) and every structure field (MiB)."""
    for label in runs:
        out = []
        out.append(f'##### {label} (probe {"2: peak_rss = peak since the previous site" if label.endswith("2") else "1: peak_rss = lifetime VmHWM"})')
        for t in site_table(label):
            out.append(f"--- {t['site']}#{t['k']}  sum: cur {t['sum']['cur_rss'] / MiB:.1f} peak {t['sum']['peak_rss'] / MiB:.1f}"
                       f" heap {t['sum']['heap_inuse'] / MiB:.1f}")
            for rank, r in sorted(t['ranks'].items()):
                extra = ' '.join(f'{k}={v / MiB:.1f}' if (k.endswith(('_real', '_bytes', '_model', '_live', '_limit')))
                                 else f'{k}={v}' for k, v in r.items()
                                 if isinstance(v, int) and k not in ('rank', 'seq', 'level', 'cur_rss', 'peak_rss',
                                                                     'heap_inuse', 'heap_arena', 'heap_mmap', 'heap_free'))
                out.append(f"  r{rank} cur {r['cur_rss'] / MiB:7.1f} peak {r['peak_rss'] / MiB:7.1f} heap {r['heap_inuse'] / MiB:7.1f}"
                           f" free {r['heap_free'] / MiB:6.1f} | {extra}")
        (HERE / f'site_table_{label}.txt').write_text('\n'.join(out) + '\n')


site_table_text()
