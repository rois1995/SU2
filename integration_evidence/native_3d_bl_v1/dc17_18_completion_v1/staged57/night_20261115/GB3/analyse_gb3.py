"""GB3 scratch analysis (read-only). Runs BT1 (today's sensor) / BC1 (cyl sensor) of the scratch driver (build-700
code + the staged GB3 files) against the F1 scratch replays of the same inputs, F1/run_FT1 / run_FC1 (the build-700
code F1 released; their driver also carried the print-only F1 verify hook, switch off, which prints only on stderr).

Identity gate (GB3 is an identity item; exit 1 when one check fails):
  - every run accepted, mesh = the expected digest (today 3ef2a8ae6d40, cyl a667a6c1e267);
  - the strict row comparison of SURF1A/compare_rows_strict.py (compare_case) of every rank stdout against the F1 run:
    identical (every integer and every non-clock field exact: decisions, work, atlas_work, bytes, timer calls;
    `fixedstorage=4120`);
  - the rank-0 NATIVE3D_FINAL_CERT rows equal; per rank NATIVE3D_GEOMETRY_CERTIFICATES records= and bytes= equal.
Report (no gate): the stderr NATIVE3D rows (NATIVE3D_F1_VERIFY excluded) compared with the same comparator; and the
timing table: per rank, phase=construction operation=geometry_bound at boundary=final (calls, inclusive and exclusive
seconds) of GB3 against F1 FT1 / FC1, PREP1 ST1 / SC1 (build 699) and NP1 GT1 / GC1 (build 699 + a print-only probe),
the maximum over ranks, and construction_result seconds. A time comparison is only meaningful between runs that ran
one after the other (AGENTS.md 2a); the controls ran on other days.
Writes results.json and prints the tables. Usage: analyse_gb3.py
"""
import hashlib
import json
from pathlib import Path
import re
import runpy
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
STRICT = runpy.run_path(str(NIGHT / 'SURF1A' / 'compare_rows_strict.py'), run_name='gb3_strict')
EXPECTED = {'today': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9',
            'cyl': 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'}
RUNS = {'BT1': 'today', 'BC1': 'cyl'}
IDENTITY = {'today': NIGHT / 'F1/run_FT1', 'cyl': NIGHT / 'F1/run_FC1'}
TIMING = {'F1': {'today': NIGHT / 'F1/run_FT1', 'cyl': NIGHT / 'F1/run_FC1'},
          'PREP1': {'today': NIGHT / 'PREP1/run_ST1', 'cyl': NIGHT / 'PREP1/run_SC1'},
          'NP1': {'today': NIGHT / 'NP1/run_GT1', 'cyl': NIGHT / 'NP1/run_GC1'}}
RANKS = range(6)
FIELDS = re.compile(r'(\w+)=(\S+)')
IGNORED_STDERR = ('NATIVE3D_F1_VERIFY',)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def stream_path(run, rank, name):
    paths = sorted(Path(run).glob(f'rank_output/*/rank.{rank}/{name}'))
    assert len(paths) == 1, (run, rank, name, paths)
    return paths[0]


def rows(run, rank, name, tag):
    parts = [part for line in stream_path(run, rank, name).open(errors='replace')
             for part in STRICT['row_parts'](line.rstrip('\n'))]
    return [part for part in parts if part.startswith(tag + ' ')]


def fields(row):
    return dict(FIELDS.findall(row))


def construction_bound(run):
    """Per rank: (calls, inclusive seconds, exclusive seconds) of construction geometry_bound at boundary=final."""
    table = {}
    for rank in RANKS:
        found = None
        for row in rows(run, rank, 'stdout', 'NATIVE3D_TIMER'):
            f = fields(row)
            if f.get('phase') == 'construction' and f.get('operation') == 'geometry_bound' and f.get('boundary') == 'final':
                found = (int(f['calls']), float(f['inclusive_call_seconds']), float(f['exclusive_seconds']))
        table[rank] = found
    return table


def result_of(run):
    path = Path(run) / 'construction_result.json'
    return json.loads(path.read_text()) if path.exists() else None


def stderr_report(reference, candidate):
    """The stderr NATIVE3D rows (verify rows excluded) compared rank by rank: number of differing rows per tag."""
    summary = {}
    for rank in RANKS:
        old = [r for r in STRICT['parse_stream'](stream_path(reference, rank, 'stderr'), rank)
               if r['tag'] not in IGNORED_STDERR]
        new = [r for r in STRICT['parse_stream'](stream_path(candidate, rank, 'stderr'), rank)
               if r['tag'] not in IGNORED_STDERR]
        for failure in STRICT['compare_rank'](rank, old, new):
            key = failure.get('tag') if isinstance(failure.get('tag'), str) else json.dumps(
                {k: v for k, v in failure.items() if k != 'rank'})
            summary[key] = summary.get(key, 0) + 1
    return summary


def main():
    checks, report = [], {}

    def check(ok, text):
        checks.append((bool(ok), text))

    for label, case in RUNS.items():
        run, reference = HERE / f'run_{label}', IDENTITY[case]
        result = result_of(run)
        if result is None:
            check(False, f'{label} ran')
            continue
        check(result.get('accepted'), f'{label} accepted')
        mesh = sha(run / 'frozen_geometry_accepted.su2')
        check(mesh == EXPECTED[case], f'{label} mesh = {EXPECTED[case][:12]}')
        strict = STRICT['compare_case'](label, reference, run)
        check(strict['identical'], f'{label} stdout rows identical to {reference.name} on all ranks '
                                   f'(first difference: {strict["first_difference"]})')
        cert_old, cert_new = rows(reference, 0, 'stderr', 'NATIVE3D_FINAL_CERT'), rows(run, 0, 'stderr', 'NATIVE3D_FINAL_CERT')
        check(cert_old and cert_old == cert_new, f'{label} rank-0 FINAL_CERT rows equal ({len(cert_new)} rows)')
        for rank in RANKS:
            a = rows(reference, rank, 'stdout', 'NATIVE3D_GEOMETRY_CERTIFICATES')
            b = rows(run, rank, 'stdout', 'NATIVE3D_GEOMETRY_CERTIFICATES')
            fa, fb = (fields(x[-1]) if x else {} for x in (a, b))
            check(fa and fb and fa.get('records') == fb.get('records') and fa.get('bytes') == fb.get('bytes'),
                  f'{label} rank {rank} certificate records / bytes equal')
        timing = {'GB3': construction_bound(run)}
        seconds = {'GB3': result.get('seconds')}
        for name, cases in TIMING.items():
            control = cases[case]
            if (control / 'construction_result.json').exists():
                timing[name] = construction_bound(control)
                seconds[name] = result_of(control).get('seconds')
        report[label] = {'mesh': mesh, 'seconds': seconds, 'construction_geometry_bound': timing,
                         'stderr_row_differences': stderr_report(reference, run),
                         'strict_rows': {r: v['rows'] for r, v in strict['ranks'].items()}}

    for label, row in report.items():
        names = list(row['construction_geometry_bound'])
        print(f'== {label}: construction_result seconds ' +
              ', '.join(f'{n} {row["seconds"][n]:.1f}' for n in names if row['seconds'].get(n) is not None))
        print('  construction geometry_bound per rank: calls / inclusive s / exclusive s')
        print('  rank ' + ' | '.join(f'{n:>26}' for n in names) + ' | GB3/F1 incl.')
        for r in RANKS:
            cells, ratio = [], ''
            for n in names:
                v = row['construction_geometry_bound'][n].get(r)
                cells.append(f'{v[0]:>8} {v[1]:8.2f} {v[2]:8.2f}' if v else f'{"-":>26}')
            g, f = row['construction_geometry_bound']['GB3'].get(r), row['construction_geometry_bound'].get('F1', {}).get(r)
            if g and f and f[1] > 0:
                ratio = f'{g[1] / f[1]:.3f}'
            print(f'  {r:4d} ' + ' | '.join(cells) + f' | {ratio}')
        for n in names:
            values = [v[1] for v in row['construction_geometry_bound'][n].values() if v]
            if values:
                print(f'  {n}: max inclusive over ranks {max(values):.2f} s, sum {sum(values):.2f} s')
        print(f'  stderr rows differing from the F1 run (report; clock fields of stderr rows are not learned): '
              f'{row["stderr_row_differences"] or "none"}')
    print('Checks:')
    for ok, text in checks:
        print(f'  {"ok  " if ok else "FAIL"} {text}')
    passed = all(ok for ok, _ in checks) and len(report) == len(RUNS)
    (HERE / 'results.json').write_text(json.dumps({'passed': passed, 'checks': checks, 'report': report}, indent=1,
                                                  default=str) + '\n')
    print('GB3 analysis ' + ('PASSED' if passed else 'FAILED'))
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
