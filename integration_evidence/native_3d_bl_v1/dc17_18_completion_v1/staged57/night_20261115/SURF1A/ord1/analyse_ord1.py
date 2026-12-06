"""ORD1 lab analysis (coordinator order 2026-12-06). Reads the ORD1 runs SURF1A/ord1/run_OC1 (cyl, SU2_NATIVE_ORD1=1)
and SURF1A/ord1/run_OT1 (today, SU2_NATIVE_ORD1=1, if present) and the comparison runs SURF1A/run_SC1 (rev 8b cyl,
640 s, HEAD order), SURF1A/run_ST1 (rev 8b today) and SURF1/d1/run_0_cyl_1 (HEAD control cyl, 425 s), and writes
results.txt and results.json in this folder:
  - per run: valid, mesh, H / U / S (GQA/analyse_gqa.py), final cells, native time;
  - the optional metric cleanup: per rank the NATIVE3D_QUALITY rows stage=metric_cleanup_entry / _exit (round, engine
    elapsed seconds) and the cleanup seconds (exit minus entry; the maximum over the ranks);
  - the fine repair: NATIVE3D_ORD1 rows (round, reopened_any, finished), NATIVE3D_FINE_REQUEST rows (rank, round,
    stuck, reopened), NATIVE3D_FINE_MOVE rows (count, accepted, the accepted rows, summed debt reduction);
  - the NATIVE3D_M28_STUCK rows (count per stage) and the final debt (NATIVE3D_STAGE stage=exit, summed over ranks:
    q_bad j_bad size_bad geometry_bad; the largest `rounds`);
  - checks (exit 0 only when all hold; a missing ORD1 run is reported, not failed, unless --require <label>):
      OC1 valid and run with the switch; OT1 (when present) valid, run with the switch and mesh = EXPECTED_TODAY
      (rev-8b today mesh 3ef2a8ae6d40...);
    reports, not checks: the cleanup order of OC1 (none / after a fine-first round that reopened nothing / without a
    fine-first row: some rank had J debt, or a RequestFineRepair guard such as repairing=false held), the time and
    H / U / S of OC1 against SC1 (640 s) and the control (425 s).
Usage: analyse_ord1.py [--require OC1] [--require OT1]"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
import hashlib
import importlib.util
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
SURF1A = HERE.parent
NIGHT = HERE.parents[1]
SPEC = importlib.util.spec_from_file_location('gqa_analyse', NIGHT / 'GQA' / 'analyse_gqa.py')
GQA = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(GQA)
PORT1 = GQA.PORT1

EXPECTED_TODAY = '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9'
RUNS = {'OC1': (HERE / 'run_OC1', 'ORD1=1 cyl (rev 8b + ORD1)'),
        'OT1': (HERE / 'run_OT1', 'ORD1=1 today (rev 8b + ORD1)'),
        'SC1_8b': (SURF1A / 'run_SC1', 'rev 8b cyl, HEAD order'),
        'ST1_8b': (SURF1A / 'run_ST1', 'rev 8b today, HEAD order'),
        'control_cyl': (NIGHT / 'SURF1/d1/run_0_cyl_1', 'HEAD control cyl (SURF1 D1 variant 0)')}
EXIT_KEYS = ('q_bad', 'j_bad', 'size_bad', 'geometry_bad')


def engine_rows(case):
    """Cleanup, fine-repair, stuck and exit rows of all ranks."""
    out = {'cleanup': {}, 'ord1': [], 'fine_request': [], 'fine_move': [], 'stuck': Counter(),
           'exit': dict.fromkeys(EXIT_KEYS, 0), 'exit_rounds': 0, 'exit_ranks': 0}
    for rank in range(PORT1.RANKS):
        marks = {}
        for line in PORT1.rank_lines(case, rank):
            f = PORT1.fields(line)
            if 'NATIVE3D_QUALITY ' in line and f.get('stage') in ('metric_cleanup_entry', 'metric_cleanup_exit'):
                marks[f['stage']] = (int(f['round']), float(f['elapsed']))
            elif 'NATIVE3D_ORD1 ' in line:
                out['ord1'].append({'rank': rank, 'round': int(f['round']), 'reopened_any': int(f['reopened_any']),
                                    'finished': int(f['finished'])})
            elif 'NATIVE3D_FINE_REQUEST ' in line:
                out['fine_request'].append({'rank': rank, 'round': int(f['round']), 'stuck': int(f['stuck']),
                                            'reopened': int(f['reopened'])})
            elif 'NATIVE3D_FINE_MOVE ' in line:
                out['fine_move'].append({'rank': rank, 'round': int(f['round']), 'vertex': int(f['vertex']),
                                         'accepted': int(f['accepted']), 'debt_reduction': float(f['debt_reduction'])})
            elif 'NATIVE3D_M28_STUCK ' in line:
                out['stuck'][f.get('stage', '?')] += 1
            elif 'NATIVE3D_STAGE ' in line and f.get('stage') == 'exit':
                for key in EXIT_KEYS:
                    out['exit'][key] += int(f.get(key, 0))
                out['exit_rounds'] = max(out['exit_rounds'], int(f.get('rounds', 0)))
                out['exit_ranks'] += 1
        if marks:
            entry, exit_ = marks.get('metric_cleanup_entry'), marks.get('metric_cleanup_exit')
            out['cleanup'][rank] = {'entry_round': entry and entry[0], 'entry_elapsed': entry and entry[1],
                                    'exit_round': exit_ and exit_[0], 'exit_elapsed': exit_ and exit_[1],
                                    'seconds': (exit_[1] - entry[1]) if entry and exit_ else None}
    seconds = [row['seconds'] for row in out['cleanup'].values() if row['seconds'] is not None]
    out['cleanup_started'] = bool(out['cleanup'])
    out['cleanup_seconds_max'] = max(seconds) if seconds else 0.0
    accepted = [row for row in out['fine_move'] if row['accepted']]
    out['fine_move_summary'] = {'moves': len(out['fine_move']), 'accepted': len(accepted),
                                'debt_reduction': sum(row['debt_reduction'] for row in accepted),
                                'accepted_rows': accepted}
    out['stuck'] = dict(out['stuck'])
    return out


def analyse(label, case, what):
    r = {'label': label, 'case': str(case), 'what': what, 'present': (case / 'launch.json').exists()}
    if not r['present']:
        return r
    g = GQA.analyse(case)
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    mesh = case / 'frozen_geometry_accepted.su2'
    launch = json.loads((case / 'launch.json').read_text())
    r.update(valid=g['valid'], mesh=g['mesh'], H=g['H'], U=g['U'], S=g['S'], native_seconds=g['native_seconds'],
             final_cells=result.get('final_cells'), extra_env=launch.get('extra_env'),
             driver_sha256=launch.get('driver_sha256'),
             mesh_sha256=hashlib.sha256(mesh.read_bytes()).hexdigest() if mesh.exists() else None)
    r.update(engine_rows(case))
    return r


def cleanup_order(r):
    """How the cleanup of an ORD1 run started (report)."""
    if not r['cleanup_started']:
        return 'no cleanup'
    entries = [row['entry_round'] for row in r['cleanup'].values() if row['entry_round'] is not None]
    if not entries:
        return 'cleanup exit row without an entry row'
    if any(row['round'] == min(entries) and row['reopened_any'] == 0 for row in r['ord1']):
        return f'cleanup at round {min(entries)} after a fine-first round that reopened nothing'
    return (f'cleanup at round {min(entries)} without a fine-first row (some rank had J debt, or a RequestFineRepair '
            'guard held)')


def describe(r):
    if not r['present']:
        return [f"  {r['label']}: not present ({r['case']})"]
    lines = [f"  {r['label']} ({r['what']}): valid={r['valid']} mesh={r['mesh']} H={r['H']} U={r['U']} S={r['S']} "
             f"final_cells={r['final_cells']} native_s={r['native_seconds']} extra_env={r['extra_env']}",
             f"    cleanup started={r['cleanup_started']} seconds_max={r['cleanup_seconds_max']:.1f} "
             f"per rank={ {k: (v['entry_round'], v['exit_round'], v['seconds'] and round(v['seconds'], 1)) for k, v in r['cleanup'].items()} }",
             f"    ORD1 rows={r['ord1']}",
             f"    FINE_REQUEST rows={r['fine_request']}",
             f"    FINE_MOVE {r['fine_move_summary']}",
             f"    M28_STUCK per stage={r['stuck']}  exit debt={r['exit']} exit rounds={r['exit_rounds']} "
             f"(exit rows {r['exit_ranks']})"]
    return lines


def main():
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--require', action='append', default=[], choices=('OC1', 'OT1'))
    args = parser.parse_args()
    table = {label: analyse(label, case, what) for label, (case, what) in RUNS.items()}
    checks = []
    oc1, ot1, sc1, ctrl = table['OC1'], table['OT1'], table['SC1_8b'], table['control_cyl']
    for label in args.require:
        checks.append((f'{label} present', table[label]['present']))
    if oc1['present']:
        checks.append(('OC1 valid', bool(oc1['valid'])))
        checks.append(('OC1 ran with SU2_NATIVE_ORD1=1', oc1['extra_env'] == {'SU2_NATIVE_ORD1': '1'}))
    if ot1['present']:
        checks.append(('OT1 valid', bool(ot1['valid'])))
        checks.append(('OT1 ran with SU2_NATIVE_ORD1=1', ot1['extra_env'] == {'SU2_NATIVE_ORD1': '1'}))
        checks.append((f'OT1 mesh = rev-8b today {EXPECTED_TODAY[:12]}', ot1['mesh_sha256'] == EXPECTED_TODAY))
    lines = ['ORD1 lab check: SU2_NATIVE_ORD1=1 (fine repair before the optional metric cleanup) on rev 8b', '']
    for r in table.values():
        lines += describe(r)
    lines += ['', 'Comparison (report, not a gate):']
    if oc1['present'] and oc1['native_seconds'] is not None:
        for name, ref in (('rev 8b SC1', sc1), ('HEAD control cyl', ctrl)):
            if ref['present'] and ref['native_seconds']:
                lines.append(f"  OC1 vs {name}: native {oc1['native_seconds']:.1f} s vs {ref['native_seconds']:.1f} s "
                             f"(ratio {oc1['native_seconds'] / ref['native_seconds']:.3f}); H {oc1['H']} vs {ref['H']}, "
                             f"U {oc1['U']} vs {ref['U']}, S {oc1['S']} vs {ref['S']}; cells {oc1['final_cells']} vs "
                             f"{ref['final_cells']}; mesh {oc1['mesh']} vs {ref['mesh']}")
        lines.append(f"  OC1 cleanup seconds {oc1['cleanup_seconds_max']:.1f} (rev 8b SC1: {sc1.get('cleanup_seconds_max', 0):.1f}); "
                     f"order: {cleanup_order(oc1)}")
    lines += ['', 'Checks:'] + [f"  {'pass' if ok else 'FAIL'}  {name}" for name, ok in checks]
    passed = all(ok for _, ok in checks)
    lines.append(f"ORD1 ANALYSIS {'PASSED' if passed else 'FAILED'} ({len(checks)} checks)")
    (HERE / 'results.txt').write_text('\n'.join(lines) + '\n')
    (HERE / 'results.json').write_text(json.dumps({'runs': table, 'checks': checks, 'passed': passed}, indent=1,
                                                  default=str) + '\n')
    print('\n'.join(lines))
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
