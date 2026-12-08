"""F1 scratch analysis (read-only). Runs FT1 / FC1 (switch off, timed) and FT2 / FC2 (SU2_NATIVE_F1_VERIFY=1) of the
scratch driver (staged F1 + the scratch-only verify hook) against the build-699 replays of the same inputs:
PREP1/run_ST1 and run_SC1 (the PREP1 rev-6b scratch = build-699 code, no probe) and NP1/run_GT1 and run_GC1 (build 699 +
the print-only NP1 probe; a second time control).

Checks (exit 1 when one fails):
  - every run accepted, mesh = the expected digest (today 3ef2a8ae6d40, cyl a667a6c1e267);
  - the rank-0 NATIVE3D_FINAL_CERT rows (entity bounds, both directions, as printed with %.17g) equal to the control;
  - per rank, NATIVE3D_GEOMETRY_CERTIFICATES records= and bytes= (the gathered proof records = the event-2 FP4
    snapshot of this event) equal to the control, and proof_reused + proof_computed equal to the control's;
  - the verify runs: one NATIVE3D_F1_VERIFY row per rank with switch=1 shared=1, differ=0, step_c = proof_reused
    (event 1 has no FP4 snapshot: every reuse is a held step-C value), and step_c > 0 in total.
Report (no gate): NATIVE3D_FINAL_PROOF reverse_seconds per rank (F1 vs PREP1 and NP1 controls), final_proof timer rows
(geometry_bound, communication calls and seconds, certification), construction_result seconds, and the strict row
comparison (SURF1A/compare_rows_strict.py, compare_rank) of each run against its PREP1 control, summarised by
tag / phase / operation / field: the rows F1 changes (F1_PLAN.md section 6).
Writes results.json and prints the tables. Usage: analyse_f1.py
"""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import runpy
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
STRICT = runpy.run_path(str(NIGHT / 'SURF1A' / 'compare_rows_strict.py'), run_name='f1_strict')
EXPECTED = {'today': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9',
            'cyl': 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'}
RUNS = {'FT1': ('today', False), 'FC1': ('cyl', False), 'FT2': ('today', True), 'FC2': ('cyl', True)}
CONTROL = {'today': NIGHT / 'PREP1/run_ST1', 'cyl': NIGHT / 'PREP1/run_SC1'}
NP1 = {'today': NIGHT / 'NP1/run_GT1', 'cyl': NIGHT / 'NP1/run_GC1'}
RANKS = range(6)
FIELDS = re.compile(r'(\w+)=(\S+)')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def stream(run, rank, name):
    """The NATIVE3D rows of one rank stream (the strict comparator's MPI-prefix stripping and split at each tag: one
    physical line can carry several rows)."""
    paths = sorted(Path(run).glob(f'rank_output/*/rank.{rank}/{name}'))
    assert len(paths) == 1, (run, rank, name, paths)
    return [part for line in paths[0].open(errors='replace') for part in STRICT['row_parts'](line.rstrip('\n'))]


def rows(parts, tag):
    return [part for part in parts if part.startswith(tag + ' ')]


def fields(row):
    return dict(FIELDS.findall(row))


def collect(run):
    """The rows this analysis reads, per rank."""
    data = {'ranks': {}}
    for rank in RANKS:
        out, err = stream(run, rank, 'stdout'), stream(run, rank, 'stderr')
        cert = rows(out, 'NATIVE3D_GEOMETRY_CERTIFICATES')
        proof = rows(err, 'NATIVE3D_FINAL_PROOF')
        timers = {}
        for row in rows(out, 'NATIVE3D_TIMER'):
            f = fields(row)
            if f.get('phase') == 'final_proof' and f.get('boundary') == 'final':
                timers[f['operation']] = (int(f['calls']), float(f['inclusive_call_seconds']))
        data['ranks'][rank] = {
            'certificates': fields(cert[-1]) if cert else None,
            'reverse_seconds': float(fields(proof[-1])['reverse_seconds']) if proof else None,
            'final_proof_timers': timers,
            'verify': [fields(row) for row in rows(err, 'NATIVE3D_F1_VERIFY')],
        }
        if rank == 0:
            data['final_cert'] = rows(err, 'NATIVE3D_FINAL_CERT')
    result = json.loads((Path(run) / 'construction_result.json').read_text())
    data['accepted'], data['seconds'] = result.get('accepted'), result.get('seconds')
    data['mesh'] = sha(Path(run) / 'frozen_geometry_accepted.su2')
    return data


def row_changes(reference, candidate):
    """The strict row differences of every rank, summarised as (tag, phase/operation, field) -> count."""
    summary, first = Counter(), None
    old_streams, new_streams = STRICT['rank_streams'](reference), STRICT['rank_streams'](candidate)
    for rank in RANKS:
        old = STRICT['parse_stream'](old_streams[rank], rank)
        new = STRICT['parse_stream'](new_streams[rank], rank)
        for failure in STRICT['compare_rank'](rank, old, new):
            first = first or failure
            if 'fields' not in failure:
                summary[('STREAM', json.dumps({k: v for k, v in failure.items() if k != 'rank'}), '')] += 1
                continue
            row = old[failure['row'] - 1]['fields']
            where = f"{row.get('phase', '')}/{row.get('operation', '')}".strip('/')
            for key in failure['fields']:
                summary[(failure['tag'], where, key)] += 1
    return summary, first


def main():
    checks, report = [], {}

    def check(ok, text):
        checks.append((bool(ok), text))

    controls = {case: collect(path) for case, path in CONTROL.items()}
    np1 = {case: collect(path) for case, path in NP1.items() if (path / 'construction_result.json').exists()}
    for label, (case, verify) in RUNS.items():
        run = HERE / f'run_{label}'
        if not (run / 'construction_result.json').exists():
            check(False, f'{label} ran')
            continue
        data, control = collect(run), controls[case]
        check(data['accepted'], f'{label} accepted')
        check(data['mesh'] == EXPECTED[case], f'{label} mesh = {EXPECTED[case][:12]}')
        check(data['final_cert'] == control['final_cert'] and data['final_cert'],
              f'{label} rank-0 FINAL_CERT rows equal to the control ({len(data["final_cert"])} rows)')
        step_c_total = 0
        for rank in RANKS:
            mine, theirs = data['ranks'][rank]['certificates'], control['ranks'][rank]['certificates']
            check(mine and theirs and mine['records'] == theirs['records'] and mine['bytes'] == theirs['bytes'],
                  f'{label} rank {rank} certificate records / bytes equal to the control')
            total = lambda f: int(f['proof_reused']) + int(f['proof_computed'])
            check(mine and theirs and total(mine) == total(theirs), f'{label} rank {rank} proof faces equal to the control')
            if verify:
                rows_ = data['ranks'][rank]['verify']
                ok = len(rows_) == 1 and rows_[0]['switch'] == '1' and rows_[0]['shared'] == '1' \
                    and rows_[0]['differ'] == '0' and rows_[0]['equal'] == rows_[0]['step_c'] \
                    and rows_[0]['step_c'] == mine['proof_reused']
                check(ok, f'{label} rank {rank} verify row: every held value bit-equal to the build-699 computation')
                step_c_total += int(rows_[0]['step_c']) if rows_ else 0
        if verify:
            check(step_c_total > 0, f'{label} held values used: {step_c_total}')
        changes, first = row_changes(CONTROL[case], run)
        report[label] = {
            'mesh': data['mesh'], 'seconds': data['seconds'], 'control_seconds': control['seconds'],
            'np1_seconds': np1.get(case, {}).get('seconds'),
            'reverse_seconds': {r: data['ranks'][r]['reverse_seconds'] for r in RANKS},
            'control_reverse_seconds': {r: control['ranks'][r]['reverse_seconds'] for r in RANKS},
            'np1_reverse_seconds': {r: np1[case]['ranks'][r]['reverse_seconds'] for r in RANKS} if case in np1 else None,
            'proof': {r: {k: data['ranks'][r]['certificates'][k] for k in ('proof_reused', 'proof_computed')}
                      for r in RANKS},
            'final_proof_timers': {r: data['ranks'][r]['final_proof_timers'] for r in RANKS},
            'control_final_proof_timers': {r: control['ranks'][r]['final_proof_timers'] for r in RANKS},
            'verify': {r: data['ranks'][r]['verify'] for r in RANKS} if verify else None,
            'row_changes': {' | '.join(key): count for key, count in sorted(changes.items())},
            'first_row_change': first,
        }

    for label, row in report.items():
        print(f'== {label}: seconds {row["seconds"]} (control {row["control_seconds"]}, NP1 {row["np1_seconds"]}) '
              f'mesh {row["mesh"][:12]}')
        print('  rank reverse_s F1 / PREP1 / NP1 | proof_reused proof_computed | final_proof geometry_bound calls '
              'F1/control, communication calls F1/control')
        for r in RANKS:
            gb = row['final_proof_timers'][r].get('geometry_bound', (0, 0))
            cgb = row['control_final_proof_timers'][r].get('geometry_bound', (0, 0))
            cm = row['final_proof_timers'][r].get('communication', (0, 0))
            ccm = row['control_final_proof_timers'][r].get('communication', (0, 0))
            np1s = row['np1_reverse_seconds'][r] if row['np1_reverse_seconds'] else float('nan')
            print(f'  {r:4d} {row["reverse_seconds"][r]:8.2f} / {row["control_reverse_seconds"][r]:8.2f} / {np1s:8.2f} | '
                  f'{row["proof"][r]["proof_reused"]:>6} {row["proof"][r]["proof_computed"]:>6} | '
                  f'{gb[0]}/{cgb[0]} ({gb[1]:.2f}/{cgb[1]:.2f} s), {cm[0]}/{ccm[0]}')
        mx = max(row['reverse_seconds'].values())
        cmx = max(row['control_reverse_seconds'].values())
        print(f'  max reverse_seconds over ranks: F1 {mx:.2f} s, PREP1 control {cmx:.2f} s')
        print('  strict row changes against the PREP1 control (tag | phase/operation | field: rank-rows):')
        for key, count in row['row_changes'].items():
            print(f'    {key}: {count}')
    print('Checks:')
    for ok, text in checks:
        print(f'  {"ok  " if ok else "FAIL"} {text}')
    passed = all(ok for ok, _ in checks) and len(report) == len(RUNS)
    (HERE / 'results.json').write_text(json.dumps({'passed': passed, 'checks': checks, 'report': report}, indent=1,
                                                  default=str) + '\n')
    print('F1 analysis ' + ('PASSED' if passed else 'FAILED'))
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
