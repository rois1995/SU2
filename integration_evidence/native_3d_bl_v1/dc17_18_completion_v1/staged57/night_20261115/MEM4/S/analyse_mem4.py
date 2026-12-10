#!/usr/bin/env python3
"""MEM4 scratch analysis (heap release at phase exits). Reads the replays S/run_<label> and writes S/analysis_<name>.json:
  1. memory per run (probe level 1 rows): per rank the lifetime peak (maximum VmHWM over its rows, as
     MEM1/P/decompose_mem1p.probe1 'd_job_peak') and the binding site (the first row that shows that peak, with the row
     before it: the peak lies between the two); the job peak = the sum over the ranks;
  2. every release row (NATIVE3D_MEM1 site=mem4_trim:<site>): count, total and largest time, resident bytes released;
  3. job-peak slope per final cell and intercept for each today / cyl pair, and the cells that fit under 19,073 MiB;
  4. identity against the MEM3 runs (same sensor, probe level 1 or production): timer calls (exact and communication
     rows, fixedstorage) and every integer field of every NATIVE3D stdout row except timer and probe rows, clock and
     RSS fields (MEM3/S/analyse_mem3.py, unchanged helpers).
Usage: analyse_mem4.py <name> <today label>:<cyl label>[:<MEM3 today ref>:<MEM3 cyl ref>] ...  [--single <label>:<ref>]
Read-only for the runs."""
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
MEM3 = HERE.parents[1] / 'MEM3/S'
sys.path.insert(0, str(MEM3))
import analyse_mem3 as M3  # noqa: E402  (row_fields / field_differences; it imports the MEM1-P helpers as A)

A = M3.A
MiB = float(1 << 20)
LIMIT_MIB = 19073


def memory(run):
    rows = A.probe_rows(run)
    per_rank = {}
    for rank in sorted({r['rank'] for r in rows}):
        mine = [r for r in rows if r['rank'] == rank and 'peak_rss' in r]
        if not mine:
            continue
        peak = max(r['peak_rss'] for r in mine)
        i = next(k for k, r in enumerate(mine) if r['peak_rss'] == peak)
        per_rank[rank] = {'peak_MiB': round(peak / MiB, 1), 'site': mine[i]['site'],
                          'after': mine[i - 1]['site'] if i else None}
    trims = {}
    for r in rows:
        if not r.get('site', '').startswith('mem4_trim:'):
            continue
        t = trims.setdefault(r['site'].split(':', 1)[1], {'calls': 0, 'seconds_total': 0.0, 'seconds_max': 0.0,
                                                          'released_MiB': 0.0, 'per_rank_seconds': {}})
        s = r['trim_us'] * 1e-6
        t['calls'] += 1
        t['seconds_total'] += s
        t['seconds_max'] = max(t['seconds_max'], s)
        t['released_MiB'] += (r['rss_before'] - r['cur_rss']) / MiB
        t['per_rank_seconds'].setdefault(str(r['rank']), []).append(round(s, 4))
    job = sum(v['peak_MiB'] for v in per_rank.values())
    cells = json.loads((run / 'construction_result.json').read_text())['final_cells']
    return {'job_peak_MiB': round(job, 1), 'final_cells': cells, 'per_rank': per_rank, 'trims': trims}


def identity(run, ref):
    timers = A.identity(run, ref)
    rows = M3.field_differences(run, ref)
    return {'reference': str(ref.relative_to(HERE.parents[1])), 'timer_rows': timers['timer_rows'],
            'timer_calls_differ_exact': len(timers['timer_calls_differ_exact']),
            'timer_calls_differ_communication': len(timers['timer_calls_differ_communication']),
            'fixedstorage': timers['fixedstorage'], 'fixedstorage_ref': timers['fixedstorage_ref'],
            'integer_rows_compared': rows['rows_compared'],
            'row_count_differences': rows['row_count_differences'], 'differing_fields': rows['fields']}


def main():
    name, specs = sys.argv[1], sys.argv[2:]
    out = {'runs': {}, 'pairs': {}}
    for spec in specs:
        if spec.startswith('single='):  # single=<label>:<MEM3 ref>  (production run, no probe rows)
            label, ref = spec[len('single='):].split(':')
            out['runs'][label] = {'identity': identity(HERE / f'run_{label}', MEM3 / f'run_{ref}')}
            continue
        parts = spec.split(':')  # <today>:<cyl> or <today>:<cyl>:<MEM3 today ref>:<MEM3 cyl ref>
        assert len(parts) in (2, 4), spec
        labels, refs = parts[:2], parts[2:]
        mem = {}
        for k, label in enumerate(labels):
            run = HERE / f'run_{label}'
            mem[label] = memory(run)
            out['runs'][label] = {'memory': mem[label]}
            if refs:
                out['runs'][label]['identity'] = identity(run, MEM3 / f'run_{refs[k]}')
        t, c = mem[labels[0]], mem[labels[1]]
        slope = (c['job_peak_MiB'] - t['job_peak_MiB']) * MiB / (c['final_cells'] - t['final_cells'])
        intercept = t['job_peak_MiB'] - slope * t['final_cells'] / MiB
        out['pairs'][f'{labels[0]}:{labels[1]}'] = {
            'job_peak_MiB': [t['job_peak_MiB'], c['job_peak_MiB']], 'slope_B_per_cell': round(slope),
            'intercept_MiB': round(intercept, 1), 'cells_under_limit': int((LIMIT_MIB - intercept) * MiB / slope)}
    (HERE / f'analysis_{name}.json').write_text(json.dumps(out, indent=1) + '\n')
    for label, run in out['runs'].items():
        if 'memory' in run:
            m = run['memory']
            ranks = ' '.join(f"r{r} {v['peak_MiB']:.0f} {v['after']}->{v['site']}" for r, v in m['per_rank'].items())
            print(f"{label}: job peak {m['job_peak_MiB']:.0f} MiB, cells {m['final_cells']}; {ranks}")
            for site, t in m['trims'].items():
                print(f"   trim {site}: calls {t['calls']}, seconds total {t['seconds_total']:.3f} max "
                      f"{t['seconds_max']:.3f}, released {t['released_MiB']:.0f} MiB")
        if 'identity' in run:
            i = run['identity']
            print(f"   vs {i['reference']}: timer rows {i['timer_rows']}, calls differ {i['timer_calls_differ_exact']}"
                  f" / {i['timer_calls_differ_communication']}, {i['fixedstorage']}; integer rows "
                  f"{i['integer_rows_compared']}, row-count differences {len(i['row_count_differences'])}, differing "
                  f"fields {len(i['differing_fields'])}")
            for f, d in i['differing_fields'].items():
                print(f"      {f}: {d['rows']} rows, first {d['first']}")
    for pair, p in out['pairs'].items():
        print(f"{pair}: job peaks {p['job_peak_MiB']} MiB, slope {p['slope_B_per_cell']} B/cell, intercept "
              f"{p['intercept_MiB']} MiB, cells under {LIMIT_MIB} MiB: {p['cells_under_limit']}")


if __name__ == '__main__':
    main()
