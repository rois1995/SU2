#!/usr/bin/env python3
"""MEM1-P decomposition from rows.json: the study rows a-d (sum over ranks), the resident structures at b, the
exchange spike and its pieces, the probe-2 interval peaks (sum over ranks of the peak of every interval between two
consecutive probe sites), and the per-final-cell slopes between the today (T) and cyl (C) sensors. Writes
decomposition.json and prints the numbers used in results.txt. Read-only for the runs."""
import json
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
runs = json.loads((HERE / 'rows.json').read_text())
MiB = float(1 << 20)
# Wire record of Selection::CachedRow (RecordStream: 8 bytes per scalar; CachedScalar = exponent + sign + 4 x (2
# fraction words + exponent) = 14 scalars): id 1, CellState 205, lengths 84, repair epochs 14, flags 2 = 306 scalars.
CACHED_ROW_WIRE = 306 * 8


def ranks(label):
    out = defaultdict(list)
    for row in runs[label]['rows']:
        out[row['rank']].append(row)
    for rows in out.values():
        rows.sort(key=lambda r: r['seq'])
    return dict(sorted(out.items()))


def at(rows, site, k=1):
    hits = [r for r in rows if r['site'] == site]
    return hits[k - 1] if len(hits) >= k else None


def total(label, site, field, k=1):
    return sum((at(rows, site, k) or {}).get(field, 0) for rows in ranks(label).values())


def probe1(label):
    rr = ranks(label)
    b_site = 'own_estimate_entry:construction'
    out = {
        'final_cells': runs[label]['construction']['final_cells'],
        'a_core_handover_cur': total(label, 'core_handover', 'cur_rss'),
        'b_resident_before_exchange_cur': total(label, b_site, 'cur_rss'),
        'c_peak_before_exchange': total(label, b_site, 'peak_rss'),
        'd_job_peak': sum(max(r['peak_rss'] for r in rows) for rows in rr.values()),
        'heap_inuse_at_b': total(label, b_site, 'heap_inuse'),
        'cur_at_own_outgoing': total(label, 'own_outgoing:construction', 'cur_rss'),
        'heap_at_own_outgoing': total(label, 'own_outgoing:construction', 'heap_inuse'),
        'peak_at_part_exit_call2': total(label, 'part_exit:call2', 'peak_rss'),
        'peak_at_own_records': total(label, 'own_records:construction', 'peak_rss'),
    }
    for field in ('accepted_real', 'working_real', 'original_bytes', 'metric_source_model', 'selection_model',
                  'census_cells_real', 'census_edges_real', 'vertex_real', 'directory_model', 'authority_model',
                  'prepared_live', 'scope_live', 'facet_live', 'memo_live', 'parameters_model'):
        out['b_' + field] = total(label, b_site, field)
    for field in ('pending_real', 'outgoing_bytes'):
        out['outgoing_' + field] = total(label, 'own_outgoing:construction', field)
    out['records_bytes'] = total(label, 'own_records:construction', 'records_bytes')
    out['cachedrow_wire_sent'] = total(label, 'own_outgoing:construction', 'outgoing_rows') * CACHED_ROW_WIRE
    out['cachedrow_wire_received'] = total(label, 'own_records:construction', 'records') * CACHED_ROW_WIRE
    out['per_rank'] = {
        rank: {'cells_before': (at(rows, b_site) or {}).get('working_cells'),
               'b_cur': (at(rows, b_site) or {}).get('cur_rss'),
               'c_peak': (at(rows, b_site) or {}).get('peak_rss'),
               'outgoing_cur': (at(rows, 'own_outgoing:construction') or {}).get('cur_rss'),
               'job_peak': max(r['peak_rss'] for r in rows),
               'peak_site': max(rows, key=lambda r: r['peak_rss'])['site'],
               'first_peak_site': next(r['site'] for r in rows if r['peak_rss'] == max(x['peak_rss'] for x in rows))}
        for rank, rows in rr.items()}
    return out


def probe2(label):
    """Sum over ranks of each interval peak (aligned by the k-th occurrence of the closing site on every rank)."""
    rr = ranks(label)
    intervals = defaultdict(lambda: {'peak': 0, 'rise': 0, 'ranks': 0})
    per_rank_max = {}
    for rank, rows in rr.items():
        seen = defaultdict(int)
        best = None
        for i, row in enumerate(rows):
            seen[row['site']] += 1
            prev = rows[i - 1] if i else None
            key = (prev['site'] if prev else 'start', row['site'], seen[row['site']])
            rise = row['peak_rss'] - max(prev['cur_rss'] if prev else 0, row['cur_rss'])
            intervals[key]['peak'] += row['peak_rss']
            intervals[key]['rise'] += max(0, rise)
            intervals[key]['ranks'] += 1
            if best is None or row['peak_rss'] > best[0]:
                best = (row['peak_rss'], key, prev['cur_rss'] if prev else 0)
        per_rank_max[rank] = {'peak': best[0], 'interval': list(best[1]), 'cur_before': best[2]}
    top = sorted(([list(k), v] for k, v in intervals.items() if v['ranks'] == len(rr)),
                 key=lambda kv: -kv[1]['peak'])[:15]
    return {'job_peak_sum_of_interval_maxima': sum(v['peak'] for v in per_rank_max.values()),
            'per_rank_max': per_rank_max, 'top_intervals': top, 'all_intervals': [[list(k), v] for k, v in intervals.items()]}


def main():
    result = {label: (probe1(label) if label.endswith('1') else probe2(label)) for label in runs}
    if 'T1' in result and 'C1' in result:
        t, c = result['T1'], result['C1']
        dn = c['final_cells'] - t['final_cells']
        slopes = {}
        for k, v in t.items():
            if isinstance(v, int) and k != 'final_cells':
                slope = (c[k] - v) / dn
                slopes[k] = {'T': v, 'C': c[k], 'bytes_per_cell': slope, 'intercept_MiB': (v - slope * t['final_cells']) / MiB}
        result['slopes'] = slopes
    (HERE / 'decomposition.json').write_text(json.dumps(result, indent=1, default=str) + '\n')
    for label in ('T1', 'C1'):
        if label in result:
            print(label, {k: (round(v / MiB, 1) if isinstance(v, int) and k != 'final_cells' else v)
                          for k, v in result[label].items() if k != 'per_rank'})
            for rank, v in result[label]['per_rank'].items():
                print('  rank', rank, v)
    if 'slopes' in result:
        for k, v in result['slopes'].items():
            print(f"{k:40s} T {v['T'] / MiB:9.1f} C {v['C'] / MiB:9.1f} MiB  slope {v['bytes_per_cell']:8.0f} B/cell  "
                  f"intercept {v['intercept_MiB']:8.1f} MiB")
    for label in ('T2', 'C2'):
        if label in result:
            r = result[label]
            print(label, 'job peak (sum of interval maxima) MiB', round(r['job_peak_sum_of_interval_maxima'] / MiB, 1))
            for rank, v in r['per_rank_max'].items():
                print('  rank', rank, round(v['peak'] / MiB, 1), v['interval'], 'cur before', round(v['cur_before'] / MiB, 1))
            for k, v in r['top_intervals']:
                print('  interval', k, 'sum peak', round(v['peak'] / MiB, 1), 'sum rise', round(v['rise'] / MiB, 1))


if __name__ == '__main__':
    main()
