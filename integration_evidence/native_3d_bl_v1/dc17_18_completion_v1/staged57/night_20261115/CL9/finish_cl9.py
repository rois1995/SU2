"""Validate and report a terminal CL9 run (ZR1 opt-in, build 692) beside the committed CL8 run.

All CL8 gates per event (gates 1-6 of the CL validator: certification and 5400 s, physical validator, transfer,
continued CFD, timers / 95 % coverage / JoinWait / owned proof faces, memory with job peak = sum of process peaks)
and the whole-job memory sum, plus gate 7: every NATIVE3D_TIMER_SUMMARY row of every rank prints fixedstorage=4120.
Report only, side by side with CL8: native seconds per stage, H, q_bad at quality entry, the last quality round and
the patch schedule.
"""

from argparse import ArgumentParser
import importlib.util
import json
import os
from pathlib import Path

from run_cl9 import BUILD_STATUS, HERE, LABEL, MODE, PATCH_LINE, cl8, cl8_run, committed, derive, inherited

# run_cl9 puts CL8 first on the import path (for the CL8 diagnostics); this folder's cap_checks is loaded by file.
_spec = importlib.util.spec_from_file_location('cl9_cap_checks', HERE / 'cap_checks.py')
cap_checks = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cap_checks)

from diagnostics import cap_coordinates, describe  # noqa: E402  (CL8, committed; checked by run_cl9)
import finish_cl8 as base  # noqa: E402
from finish_cl2 import rank_peaks  # noqa: E402
import report_cl2 as report  # noqa: E402
from runtime_checks import annotate_native  # noqa: E402
from validate import validate  # noqa: E402

STORAGE_GATE = '7'


def add_storage_gate(result, storage):
    """Gate 7 joins each event's gates; a failure joins the validator's failure list."""
    for event in result['events']:
        number = event['event']
        check = storage['events'][number]
        event['gates'][STORAGE_GATE] = check
        if check['status'] == 'FAILED':
            event['status'] = 'FAILED'
            result['failures'].append({'event': number, 'gate': 7, 'reason': check['reason']})
        elif check['status'] != 'passed' and event['status'] == 'passed':
            event['status'] = 'OPEN'
    if storage['trailing']['status'] == 'FAILED':
        result['failures'].append({'event': None, 'gate': 7, 'reason': storage['trailing']['reason']})
    if result['failures']:
        result['status'] = 'FAILED'
    elif any(event['status'] != 'passed' for event in result['events']):
        result['status'] = 'OPEN'
    result['fixedstorage'] = storage


def storage_label(result):
    """The first gate-7 finding (failure before incompleteness), or None when gate 7 passed everywhere."""
    for wanted in ('FAILED', 'OPEN'):
        for event in result['events']:
            check = event['gates'][STORAGE_GATE]
            if check['status'] == wanted:
                return wanted, event['event'], check['reason']
    if result['fixedstorage']['trailing']['status'] == 'FAILED':
        return 'FAILED', 'after the last event', result['fixedstorage']['trailing']['reason']
    return None


def make_report(case, launch, result, terminal, measured, comparisons, q, zr1):
    cycles = result['cycles']
    # Gates 1-6 decide the CL label exactly as in CL8; gate 7 is applied after it.
    without_storage = {**result, 'failures': [row for row in result['failures'] if row.get('gate') != 7]}
    label, finding = report.label_cl1(cycles, without_storage, terminal)
    label = MODE + label[3:]
    if defect := next(iter(result['tolerance_wiring']['defects']), None):
        label = f'{MODE}: converged loop run FAILED at event {defect["cycle"]}, gate 1'
        finding = defect['reason']
    storage = storage_label(result)
    if storage and storage[0] == 'FAILED' and 'FAILED' not in label:
        label = f'{MODE}: converged loop run FAILED at event {storage[1]}, gate 7 (fixedstorage)'
        finding = storage[2]
    if label.startswith(f'{MODE}: loop run DONE') or label.startswith(f'{MODE}: converged loop run DONE'):
        if storage:
            label, finding = f'{MODE}: converged loop run OPEN', f'gate 7 at event {storage[1]}: {storage[2]}'
        elif any(event['size_census']['status'] != 'complete'
                 or result['tolerance_wiring']['events'].get(event['event'], {}).get('tolerance_table') != 'passed'
                 or result['tolerance_wiring']['events'].get(event['event'], {}).get('seam_counts') != 'reported'
                 for event in result['events']):
            label = f'{MODE}: converged loop run OPEN'
            finding = 'Terminal size, tolerance or seam observations are incomplete'
    outputs, findings = report.file_outputs(case, cycles, native_reference=True)
    return {
        'label': label, 'finding': finding, 'item_label': LABEL, 'launch': launch, 'terminal': terminal,
        'cycles': cycles, 'events': report.annotate_events(case, cycles, result['events']),
        'whole_job_memory': result['whole_job_memory'], 'validation': result, 'not_evaluated': report.NOT_EVALUATED,
        'outputs': outputs, 'output_findings': findings, 'shock': report.load_measure(measured, 4),
        'comparisons': comparisons, 'runtime_defaults': result['runtime_defaults'],
        'tolerance_wiring': result['tolerance_wiring'], 'runtime_repeat': result.get('runtime_repeat'),
        'cl2_cap': q, 'zr1': zr1,
    }


def read_cl8():
    """The committed CL8 report as the comparison record; its published files must still match their hashes.
    The CL8 rank logs are not committed: their hashes are recorded with the ZR1 rows read from them."""
    case, paths, _ = cl8_run()
    data = inherited.load(paths['report'])
    for cycle in data['outputs']:
        for row in cycle['files']:
            file = Path(row['path'])
            if row['status'] == 'present' and (file.suffix == '.su2' or file.name.startswith('flow_adap_')):
                inherited.checked(file, row['sha256'])
    data['receipt'] = inherited.pin(paths['report'])
    rows = cap_checks.zr1_rows(case)
    rows['log_pins'] = {str(rank): inherited.pin(cap_checks.rank_log(case, rank)) for rank in cap_checks.RANKS}
    return data, rows


def render_evidence(data):
    """The CL8 evidence tables with CL9 as the run and CL8 as the comparison."""
    lines = ['## Marker, seam and flat-cell observations', '']
    table = report.table
    named = [(MODE, data), *data['comparisons'].items()]
    surface_rows = []
    for name, run in named:
        for event in run['events']:
            surface = event.get('surface_mesh', {})
            rows = event['marker_tolerances']['tolerance']
            tolerance = rows[0] if rows else {}
            surface_rows.append((
                name, event['event'], event['outcome'], surface.get('cycle'),
                surface.get('input_farfield_points_retained'), surface.get('circle_points'),
                *(tolerance.get(key) for key in ('seam_corners', 'seam_edges', 'seam_points',
                                                 'seam_splits', 'refused_seam_edits'))))
    table(lines, ('Run', 'Event', 'Mesh outcome', 'Mesh cycle shown', 'Input farfield points kept', 'Circle vertices',
                  'Seam corners', 'Seam edges', 'Seam points', 'Accepted seam splits', 'Seam refusals'), surface_rows)
    table(lines, ('Run', 'Event', 'Published reference seam audit', 'Published seam points', 'Published seam edges'),
          [(name, event['event'], audit.get('status', 'not evaluated'), audit.get('seam_points'),
            audit.get('seam_edges'))
           for name, run in named for event in run['events'] if (audit := event.get('published_seam_audit', {}))])
    table(lines, ('Run', 'Event', 'Edges above 1.8', 'Edge rows found', 'Census status'),
          [(name, event['event'], census['above'], census['reported_edge_count'], census['status'])
           for name, run in named for event in run['events'] if (census := event.get('size_census'))])
    table(lines, ('Run', 'Event', 'Edge ids', 'Metric length', 'Incident markers', 'Mixed-class seam', 'Ranks'),
          [(name, event['event'], '–'.join(map(str, row['edge'])), row['length'],
            ', '.join(row['markers']) or 'interior' if row['markers'] is not None else None,
            row['seam'], ', '.join(map(str, row['ranks'])))
           for name, run in named for event in run['events'] for row in event['size_census']['edges']])
    for name, run in named:
        for event in run['events']:
            for issue in event['size_census']['issues']:
                lines.extend([f'{name} event {event["event"]} census observation — {issue}', ''])
    gates = tuple(str(number) for number in range(1, 7))
    table(lines, ('Run', 'Event', *(f'Gate {gate}' for gate in gates)),
          [(name, event['event'], *(event['gates'][gate]['status'] for gate in gates))
           for name, run in named for event in run['events']])
    table(lines, ('Run', 'Event', 'Marker', 'Faces', 'Flat tetrahedra', 'Estimated q below 0.2', 'Estimated minimum q',
                  'Cells without a sampled donor metric'),
          [(name, event['event'], marker, surface['marker_faces'][marker], counts['cells'], counts['q_below_0_2'],
            counts['minimum_q'], counts['unmeasured'])
           for name, run in named for event in run['events'] if (surface := event.get('surface_mesh'))
           for marker, counts in surface['flat'].items()])
    table(lines, ('Run', 'Event', 'Cap on live mesh', 'Cap vertices kept', 'Estimated live cap q',
                  'Rejected cap q from M29'),
          [(name, event['event'], surface['cap']['present'], surface['cap']['vertices_kept'], surface['cap']['q'],
            surface.get('rejected_cap', {}).get('q'))
           for name, run in named for event in run['events'] if (surface := event.get('surface_mesh'))])
    table(lines, ('Run', 'Event', 'Entity', 'Marker', 'Faces', 'Mesh to model', 'Model to mesh', 'Tolerance', 'Within'),
          [(name, event['event'], *(row.get(key) for key in
                                    ('entity', 'marker', 'faces', 'mesh_to_model', 'model_to_mesh', 'tolerance',
                                     'within')))
           for name, run in named for event in run['events'] for row in event['marker_tolerances']['final_cert']])
    for row in data['tolerance_wiring']['defects']:
        lines.extend([f'Event {row["cycle"]} tolerance wiring failed. {row["reason"]}', ''])
    return '\n'.join(lines).rstrip() + '\n'


def render_zr1(data, cl8_rows):
    """Gate 7 and the ZR1 rows of CL9 beside CL8."""
    lines = ['## ZR1 opt-in rows beside CL8', '',
             f'CL9 adds `{PATCH_LINE.strip()}` to the sealed CL configuration and runs build {data["launch"]["build"]}. '
             'H is the sum over the six ranks of `geometry_bad_cells` on each rank\'s first '
             '`NATIVE3D_LENGTH ... pass=collapse` row (undefined when a rank lacks it). Stage seconds are the phases '
             'of the remesh ledger (maximum over ranks); metric, replace and mesh output are their own timer roots.', '']
    table = report.table
    runs = ((MODE, data['zr1']), ('CL8', cl8_rows))
    table(lines, ('Run', 'Event', 'Gate 7 fixedstorage=4120', 'Summary rows per rank', 'Values', 'Finding'),
          [(name, event, check['status'], ', '.join(f'{rank}:{count}' for rank, count in
                                                  check['values'].get('rows_by_rank', {}).items()),
            ', '.join(check['values'].get('values', [])), check['reason'])
           for name, rows in runs for event, check in rows['fixedstorage']['events'].items()])
    table(lines, ('Run', 'Rows after the last event', 'Status', 'Unread summary rows'),
          [(name, ', '.join(f'{rank}:{count}' for rank, count in
                            rows['fixedstorage']['trailing']['values']['rows_by_rank'].items()),
            rows['fixedstorage']['trailing']['status'], rows['fixedstorage']['unread_summary_rows'] or 'none')
           for name, rows in runs])
    native = {(MODE, event['event']): event.get('native_seconds') for event in data['events']}
    native.update({('CL8', event['event']): event.get('native_seconds') for event in data['comparisons']['CL8']['events']})
    phases = cap_checks.REMESH_PHASES
    table(lines, ('Event', 'Run', 'Native s', 'Remesh root s', *(f'{phase} s' for phase in phases),
                  *(f'{root} root s' for root in cap_checks.OTHER_ROOTS)),
          [(event, name, native.get((name, event)), row['remesh_root_seconds_max'],
            *(row['remesh_phase_seconds_max'][phase] for phase in phases),
            *(row['other_root_seconds_max'][root] for root in cap_checks.OTHER_ROOTS))
           for event in range(1, cap_checks.EVENTS + 1) for name, rows in runs
           if (row := rows['handover'].get(event))])
    ranks = [str(rank) for rank in cap_checks.RANKS]
    table(lines, ('Event', 'Run', 'H', *(f'Rank {rank}' for rank in ranks)),
          [(event, name, row['H'], *(row['H_by_rank'].get(rank) for rank in ranks))
           for event in range(1, cap_checks.EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'q_bad at quality entry (sum)', *(f'Rank {rank}' for rank in ranks)),
          [(event, name, row['q_bad_quality_entry_sum'],
            *(row['q_bad_quality_entry_by_rank'].get(rank) for rank in ranks))
           for event in range(1, cap_checks.EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'Last NATIVE3D_QUALITY round (max)', *(f'Rank {rank}' for rank in ranks)),
          [(event, name, row['last_quality_round_max'], *(row['last_quality_round_by_rank'].get(rank) for rank in ranks))
           for event in range(1, cap_checks.EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Rank', 'CL9 patch passes', 'CL9 shift directions'),
          [(event, rank, ','.join(map(str, schedule['passes'])) or 'none',
            ','.join(map(str, schedule['shifts'])) or 'none')
           for event, row in data['zr1']['handover'].items() if row
           for rank, schedule in row['patch_schedule_by_rank'].items()])
    return '\n'.join(lines).rstrip() + '\n'


def finish(repeat):
    case = HERE / ('repeat_same/run' if repeat else 'run')
    assert os.nice(0) == 19
    launch, terminal = (inherited.load(case / name) for name in ('launch.json', 'terminal.json'))
    assert launch['mode'] == MODE and terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    # Binary: the build-692 receipt pinned at launch and the post-run hash in the terminal receipt.
    inherited.checked(BUILD_STATUS, launch['build_status']['sha256'])
    build = inherited.load(BUILD_STATUS)
    assert build['passed'] and build['build'] == launch['build'] and build['binary_sha256'] == launch['binary_sha256']
    stable = terminal['inputs_verified_after']
    assert stable[launch['binary']], 'the solver binary changed during the run'
    replaced = inherited.sha(launch['binary']) != launch['binary_sha256']
    for path, digest in [(case / 'run.cfg', launch['config_sha256']),
                         *((case / name, launch['original_inputs'][name]['sha256']) for name in inherited.INPUT_FILES)]:
        assert stable[str(path)] and inherited.checked(path, digest)
    paths, _ = cl8.reference()
    for mode, rows in paths.items():
        for name, path in rows.items():
            assert inherited.pin(path) == launch['comparisons'][mode][name]
    for name, pin in launch['cl8'].items():
        assert inherited.pin(Path(pin['path'])) == pin, name
    source_config = paths['CL3']['config']
    assert inherited.pin(source_config) == launch['template']
    assert (case / 'run.cfg').read_text() == derive(source_config.read_text())
    complete = terminal['cause'] == 'natural' and terminal['returncode'] == 0
    result = annotate_native(validate(case, terminal_peaks=rank_peaks(case, terminal), complete=complete), case)
    zr1 = cap_checks.zr1_rows(case)
    add_storage_gate(result, zr1['fixedstorage'])
    cap, exact_q = cap_coordinates()
    # mode='CL8' selects the exact size census and the published seam audit (the CL8 behaviour).
    result['tolerance_wiring'] = describe(case, result['events'], cap, mode='CL8')
    if checked := base.compare_repeat(launch, result['tolerance_wiring']):
        result['runtime_repeat'] = checked
    result['binary_replaced_after_run'] = replaced
    measured = base.measure_live(case, result)
    inherited.save(case / 'validation.json', result)

    cl8_data, cl8_rows = read_cl8()
    comparisons = {'CL8': report.comparison_record(cl8_data)}
    data = make_report(case, launch, result, terminal, measured, comparisons,
                       {'points': cap.tolist(), 'event2_q': exact_q}, zr1)
    data['cl8_zr1_rows'] = cl8_rows
    stem = case.parent / 'reports' / f'{MODE}_{launch["build"]}'
    stem.parent.mkdir(exist_ok=True)
    path = stem.with_suffix('.md')
    text = report.render(data, path)
    text = text.replace('Native packets, timers, proof faces and native reference sidecars are not applicable to MMG2.',
                        f'{MODE} = the sealed CL8 configuration plus `{PATCH_LINE.strip()}` ({LABEL}).')
    text = text.replace('on mesh 4', 'in cycle 4').replace('All four adapted solves', 'All four later solves')
    path.write_text(text + '\n' + render_evidence(data) + '\n' + render_zr1(data, cl8_rows))
    stem.with_suffix('.json').write_text(json.dumps(data, indent=2, allow_nan=False) + '\n')
    print(data['label'], flush=True)


def self_check():
    """Dry: imports, committed CL8 inputs, CL8 comparison record and the gate-7 bookkeeping. No solver."""
    for name in ('finish_cl2.py', 'report_cl2.py', 'runtime_checks.py', 'validate.py'):
        committed(cl8.CL2 / name, cl8.CL2_COMMIT)
    cl8_data, cl8_rows = read_cl8()
    record = report.comparison_record(cl8_data)
    assert len(record['events']) == 4 and all('phase_seconds' in event for event in record['events'])
    fake = {'events': [{'event': k, 'status': 'passed', 'gates': {}} for k in (1, 2)], 'failures': [],
            'status': 'passed'}
    storage = {'events': {1: cap_checks.gate('passed'), 2: cap_checks.gate('FAILED', 'rank 0 prints 1')},
               'trailing': cap_checks.gate('passed')}
    add_storage_gate(fake, storage)
    assert fake['status'] == 'FAILED' and fake['failures'][0]['gate'] == 7
    assert storage_label(fake) == ('FAILED', 2, 'rank 0 prints 1')
    data = {'launch': {'build': 692}, 'zr1': cl8_rows, 'events': cl8_data['events'],
            'comparisons': {'CL8': record}}
    render_zr1(data, cl8_rows)
    print('CL9 finish self-check passed: CL8 comparison record, gate-7 bookkeeping and the ZR1 tables render.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--repeat', action='store_true', help='read the same-binary repeat in repeat_same/run')
    parser.add_argument('--self-check', action='store_true')
    cli = parser.parse_args()
    if cli.self_check:
        self_check()
    else:
        finish(cli.repeat)
