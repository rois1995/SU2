#!/usr/bin/env python3
"""MEM3 scratch analysis: MEM2/S/analyse_mem2.py with the MEM3 runs (MEM3/S/run_<label>) compared with the MEM2 runs
(MEM2/S/run_<label>, the MEM1 + MEM2 staged code with the same probe overlay and the same SU2_NATIVE_MEM1_NOTRIM=1).
MEM2 text: MEM2 scratch analysis: MEM1/S/analyse_mem1.py with the MEM2 runs (MEM2/S/run_<label>) compared with the MEM1 runs
(MEM1/S/run_<label>, the MEM1 staged code with the MEM1 probe; every MEM2 probe run uses SU2_NATIVE_MEM1_NOTRIM=1,
so its references are the MEM1 no-trim runs TN1 / CN1 for probe level 1). The MEM1-P helpers stay in MEM1/P.
MEM1 text: MEM1 scratch analysis. Reads the replays S/run_<label> and compares them with the MEM1-P replays (P/run_<label>,
the build-701 code with the same probe):
  1. timer calls (exact and communication rows, analyse_mem1p.identity) and fixedstorage;
  2. every integer field of every NATIVE3D_* stdout row (timer rows and probe rows excluded; clock and RSS fields
     excluded as in analyse_mem1p.integer_signature), rank by rank in print order: the list of (row, field) pairs that
     differ, with their count and first example. The fields that MEM1 changes on purpose (modelled exchange peak,
     collective counters) are the R4 readings; every other field must be equal;
  3. the memory decomposition of MEM1-P (decompose_mem1p.probe1 / probe2) for the new runs, and the job-peak slopes
     per final cell (T1 -> C1, TN1 -> CN1) beside the MEM1-P values.
Writes S/identity.json, S/rows.json, S/decomposition.json; prints a summary. Read-only for the runs."""
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
P = HERE.parents[1] / 'MEM1/P'
REF = HERE.parents[1] / 'MEM2/S'
sys.path.insert(0, str(P))
import analyse_mem1p as A  # noqa: E402  (MEM1-P helpers: row parsing, timer identity)

MiB = float(1 << 20)
# New run -> MEM1-P reference run with the same sensor and probe level (the controls TN1 / CN1 and the production
# driver run TP have no probe-2 rows, so their references are the probe-1 runs).
REFERENCE = {'T1': 'T1', 'C1': 'C1', 'T2': 'T2', 'C2': 'C2', 'TP': 'TP'}
SKIP = ('NATIVE3D_TIMER', 'NATIVE3D_MEM1')
RSS = re.compile(r'rss')


def row_fields(run):
    """{(rank, row name): [ {field: int}, ... ]} for every NATIVE3D row except timers and probe rows."""
    out = defaultdict(list)
    for rank_dir in sorted((run / 'rank_output/1').glob('rank.*')):
        rank = rank_dir.name
        for line in A.lines(rank_dir / 'stdout'):
            i = line.find('NATIVE3D')
            if i < 0:
                continue
            text = line[i:]
            head = text.split()[0]
            if head.startswith(SKIP):
                continue
            sig = A.integer_signature(text).split()
            fields = {}
            for item in sig[1:]:
                k, v = item.split('=', 1)
                if not RSS.search(k):
                    fields[k] = int(v)
            out[(rank, head)].append(fields)
    return out


def field_differences(run, ref):
    a, b = row_fields(run), row_fields(ref)
    diffs = defaultdict(lambda: {'rows': 0, 'first': None})
    structure = []
    for key in sorted(set(a) | set(b)):
        x, y = a.get(key, []), b.get(key, [])
        if len(x) != len(y):
            structure.append({'key': key, 'rows': len(x), 'ref_rows': len(y)})
        for i, (p, q) in enumerate(zip(x, y)):
            for field in sorted(set(p) | set(q)):
                if p.get(field) != q.get(field):
                    d = diffs[(key[1], field)]
                    d['rows'] += 1
                    if d['first'] is None:
                        d['first'] = {'rank': key[0], 'index': i, 'new': p.get(field), 'ref': q.get(field)}
    return {'row_count_differences': structure,
            'fields': {f'{row} {field}': v for (row, field), v in sorted(diffs.items())},
            'rows_compared': sum(len(v) for v in a.values())}


def main():
    identity, rows = {}, {}
    for label, ref in REFERENCE.items():
        run = HERE / f'run_{label}'
        if not (run / 'construction_result.json').exists():
            print(f'{label}: missing', file=sys.stderr)
            continue
        rows[label] = {'construction': json.loads((run / 'construction_result.json').read_text()),
                       'rows': A.probe_rows(run)}
        timers = A.identity(run, REF / f'run_{ref}')
        identity[label] = {'reference': f'MEM2/S/run_{ref}',
                           'timer_rows': timers['timer_rows'],
                           'timer_calls_differ_exact': timers['timer_calls_differ_exact'],
                           'timer_calls_differ_communication': timers['timer_calls_differ_communication'],
                           'fixedstorage': timers['fixedstorage'], 'fixedstorage_ref': timers['fixedstorage_ref'],
                           'integer_rows': field_differences(run, REF / f'run_{ref}')}
    (HERE / 'identity.json').write_text(json.dumps(identity, indent=1, default=str) + '\n')
    (HERE / 'rows.json').write_text(json.dumps(rows) + '\n')

    import decompose_mem1p as D  # its module-level read of P/rows.json is replaced by this run's rows below
    D.runs = rows
    decomposition = {}
    for label in rows:
        if any(r.get('site', '').startswith('own_estimate_entry') for r in rows[label]['rows']):
            decomposition[label] = D.probe1(label) if label in ('T1', 'C1') else D.probe2(label)
    for t, c in (('T1', 'C1'),):
        if t in decomposition and c in decomposition:
            dt, dc = decomposition[t], decomposition[c]
            dn = dc['final_cells'] - dt['final_cells']
            decomposition[f'slopes_{t}_{c}'] = {
                k: {'T': v, 'C': dc[k], 'bytes_per_cell': (dc[k] - v) / dn,
                    'intercept_MiB': (v - (dc[k] - v) / dn * dt['final_cells']) / MiB}
                for k, v in dt.items() if isinstance(v, int) and k != 'final_cells'}
    (HERE / 'decomposition.json').write_text(json.dumps(decomposition, indent=1, default=str) + '\n')

    for label, rep in identity.items():
        fields = rep['integer_rows']['fields']
        print(f"{label} vs {rep['reference']}: timer rows {rep['timer_rows']}, exact calls differ "
              f"{len(rep['timer_calls_differ_exact'])}, communication calls differ "
              f"{len(rep['timer_calls_differ_communication'])}, {rep['fixedstorage']}; integer rows "
              f"{rep['integer_rows']['rows_compared']}, row-count differences "
              f"{len(rep['integer_rows']['row_count_differences'])}, differing fields {len(fields)}")
        for name, d in fields.items():
            print(f"    {name}: {d['rows']} rows, first {d['first']}")
    for key in ('slopes_T1_C1',):
        if key in decomposition:
            print(key)
            for k, v in decomposition[key].items():
                if k.startswith(('a_', 'b_resident', 'c_', 'd_', 'cur_at', 'peak_at')):
                    print(f"  {k:34s} T {v['T'] / MiB:9.1f} C {v['C'] / MiB:9.1f} MiB  slope {v['bytes_per_cell']:7.0f}"
                          f" B/cell  intercept {v['intercept_MiB']:7.1f} MiB")
    for label in ('T2', 'C2'):
        if label in decomposition:
            r = decomposition[label]
            print(label, 'job peak (sum of interval maxima) MiB', round(r['job_peak_sum_of_interval_maxima'] / MiB, 1))
            for rank, v in r['per_rank_max'].items():
                print('  rank', rank, round(v['peak'] / MiB, 1), v['interval'], 'cur before',
                      round(v['cur_before'] / MiB, 1))
            for k, v in r['top_intervals'][:10]:
                print('  interval', k, 'sum peak', round(v['peak'] / MiB, 1), 'sum rise', round(v['rise'] / MiB, 1))


if __name__ == '__main__':
    main()
