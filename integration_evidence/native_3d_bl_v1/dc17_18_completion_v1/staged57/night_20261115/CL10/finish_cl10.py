"""Validate and report a terminal CL10 run (ZR2 gate 4.6: build 693, ADAP_NATIVE_LOCAL_PATCH absent) beside CL9 and CL8.

finish_cl9.py pattern. All CL8 gates per event (gates 1-6 of the CL validator: certification and 5400 s, physical
validator, transfer, continued CFD, timers / 95 % coverage / JoinWait / owned proof faces, memory with job peak = sum
of process peaks) and the whole-job memory sum, gate 7: every NATIVE3D_TIMER_SUMMARY row of every rank prints
fixedstorage=4120, and gate 8 (ZR2): the adapted payload files of each event (mesh, native_ref, restart) equal those of
CL9 (twelve files; omission reproduces the explicit YES on the same code path).
Report only, side by side with CL9 (the matching opt-in run) and CL8 (the performance baseline): native seconds per
stage, H, q_bad at quality entry, the last quality round and the patch schedule.
Exit: 0 when the label is DONE and gates 7 and 8 passed, 75 when OPEN, 1 otherwise.
"""

from argparse import ArgumentParser
import importlib.util
import json
import os
from pathlib import Path

from run_cl10 import (BUILD_STATUS, EVENTS, HERE, LABEL, MODE, PAYLOADS, cl8, cl8_run, cl9_reference, committed,
                      derive, inherited)

# run_cl10 puts CL8 first on the import path (for the CL8 diagnostics); this folder's cap_checks is loaded by file.
_spec = importlib.util.spec_from_file_location('cl10_cap_checks', HERE / 'cap_checks.py')
cap_checks = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cap_checks)

from diagnostics import cap_coordinates, describe  # noqa: E402  (CL8, committed; checked by run_cl10)
import finish_cl8 as base  # noqa: E402
from finish_cl2 import rank_peaks  # noqa: E402
import report_cl2 as report  # noqa: E402
from runtime_checks import annotate_native  # noqa: E402
from validate import validate  # noqa: E402

STORAGE_GATE = '7'
PAYLOAD_GATE = '8'
CL9_CASE = HERE.parent / 'CL9' / 'run'


def add_storage_gate(result, storage):
    """Gate 7 joins each event's gates; a failure joins the validator's failure list (finish_cl9.py)."""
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
    refresh_status(result)
    result['fixedstorage'] = storage


def refresh_status(result):
    if result['failures']:
        result['status'] = 'FAILED'
    elif any(event['status'] != 'passed' for event in result['events']):
        result['status'] = 'OPEN'


def payload_identity(case, expected):
    """Gate 8 per event: the event's three adapted payload files equal CL9's (a missing file fails)."""
    events = {}
    for event in range(1, EVENTS + 1):
        rows = {}
        for name in PAYLOADS:
            if f'_{event:05d}.' not in name:
                continue
            path = case / name
            actual = inherited.sha(path) if path.is_file() else None
            rows[name] = {'expected': expected[name], 'actual': actual, 'equal': actual == expected[name]}
        first = next((name for name, row in rows.items() if not row['equal']), None)
        reason = None if first is None else (f'{first} differs from CL9' if rows[first]['actual'] else f'{first} missing')
        events[event] = cap_checks.gate('passed' if first is None else 'FAILED', reason, {'files': rows})
    return {'events': events, 'equal': all(row['status'] == 'passed' for row in events.values())}


def add_payload_gate(result, identity):
    for event in result['events']:
        number = event['event']
        check = identity['events'][number]
        event['gates'][PAYLOAD_GATE] = check
        if check['status'] == 'FAILED':
            event['status'] = 'FAILED'
            result['failures'].append({'event': number, 'gate': 8, 'reason': check['reason']})
    present = {event['event'] for event in result['events']}
    for number, check in identity['events'].items():  # an event the validator did not reach still has files to match
        if number not in present and check['status'] == 'FAILED':
            result['failures'].append({'event': number, 'gate': 8, 'reason': check['reason']})
    refresh_status(result)
    result['payload_identity_cl9'] = identity


def gate_label(result, gate):
    """The first finding of gate 7 or 8 (failure before incompleteness), or None when it passed everywhere."""
    for wanted in ('FAILED', 'OPEN'):
        for event in result['events']:
            check = event['gates'][gate]
            if check['status'] == wanted:
                return wanted, event['event'], check['reason']
    if gate == STORAGE_GATE and result['fixedstorage']['trailing']['status'] == 'FAILED':
        return 'FAILED', 'after the last event', result['fixedstorage']['trailing']['reason']
    if gate == PAYLOAD_GATE:
        missed = next((row for row in result['failures'] if row.get('gate') == 8), None)
        if missed:
            return 'FAILED', missed['event'], missed['reason']
    return None


def make_report(case, launch, result, terminal, measured, comparisons, q, zr1):
    cycles = result['cycles']
    # Gates 1-6 decide the CL label exactly as in CL8; gates 7 and 8 are applied after it.
    without_added = {**result, 'failures': [row for row in result['failures'] if row.get('gate') not in (7, 8)]}
    label, finding = report.label_cl1(cycles, without_added, terminal)
    label = MODE + label[3:]
    if defect := next(iter(result['tolerance_wiring']['defects']), None):
        label = f'{MODE}: converged loop run FAILED at event {defect["cycle"]}, gate 1'
        finding = defect['reason']
    for gate, name in ((STORAGE_GATE, 'fixedstorage'), (PAYLOAD_GATE, 'payload identity with CL9')):
        found = gate_label(result, gate)
        if found and found[0] == 'FAILED' and 'FAILED' not in label:
            label = f'{MODE}: converged loop run FAILED at event {found[1]}, gate {gate} ({name})'
            finding = found[2]
    if label.startswith(f'{MODE}: loop run DONE') or label.startswith(f'{MODE}: converged loop run DONE'):
        storage = gate_label(result, STORAGE_GATE)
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
        'cl2_cap': q, 'zr1': zr1, 'payload_identity_cl9': result['payload_identity_cl9'],
    }


def read_run(case, report_path, published=True):
    """A comparison run: its report (published files re-hashed) and its ZR1 rows read from its rank logs (pinned)."""
    data = inherited.load(report_path)
    if published:
        for cycle in data['outputs']:
            for row in cycle['files']:
                file = Path(row['path'])
                if row['status'] == 'present' and (file.suffix == '.su2' or file.name.startswith('flow_adap_')):
                    inherited.checked(file, row['sha256'])
    data['receipt'] = inherited.pin(report_path)
    rows = cap_checks.zr1_rows(case)
    rows['log_pins'] = {str(rank): inherited.pin(cap_checks.rank_log(case, rank)) for rank in cap_checks.RANKS}
    return data, rows


def read_cl8():
    case, paths, _ = cl8_run()
    return read_run(case, paths['report'])


def read_cl9():
    reference = cl9_reference()
    return (*read_run(CL9_CASE, Path(reference['report']['path'])), reference)


def render_evidence(data):
    """The CL8 evidence tables with CL10 as the run and CL9 and CL8 as the comparisons (finish_cl9.py, unchanged)."""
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


def render_zr2(data, runs):
    """Gates 7 and 8 and the ZR1 rows of CL10 beside CL9 (explicit YES, build 692) and CL8 (build 691)."""
    lines = ['## ZR2 default rows beside CL9 and CL8', '',
             f'CL10 runs the sealed CL configuration unchanged (the patch key absent) with build '
             f'{data["launch"]["build"]}. H is the sum over the six ranks of `geometry_bad_cells` on each rank\'s '
             'first `NATIVE3D_LENGTH ... pass=collapse` row. Stage seconds are the phases of the remesh ledger '
             '(maximum over ranks).', '']
    table = report.table
    table(lines, ('Event', 'Gate 8 status', 'File', 'CL9 sha256', 'CL10 sha256'),
          [(event, check['status'], name, row['expected'][:16], (row['actual'] or 'missing')[:16])
           for event, check in data['payload_identity_cl9']['events'].items()
           for name, row in check['values']['files'].items()])
    table(lines, ('Run', 'Event', 'Gate 7 fixedstorage=4120', 'Summary rows per rank', 'Values', 'Finding'),
          [(name, event, check['status'], ', '.join(f'{rank}:{count}' for rank, count in
                                                  check['values'].get('rows_by_rank', {}).items()),
            ', '.join(check['values'].get('values', [])), check['reason'])
           for name, rows in runs for event, check in rows['fixedstorage']['events'].items()])
    native = {(MODE, event['event']): event.get('native_seconds') for event in data['events']}
    for name, record in data['comparisons'].items():
        native.update({(name, event['event']): event.get('native_seconds') for event in record['events']})
    phases = cap_checks.REMESH_PHASES
    table(lines, ('Event', 'Run', 'Native s', 'Remesh root s', *(f'{phase} s' for phase in phases),
                  *(f'{root} root s' for root in cap_checks.OTHER_ROOTS)),
          [(event, name, native.get((name, event)), row['remesh_root_seconds_max'],
            *(row['remesh_phase_seconds_max'][phase] for phase in phases),
            *(row['other_root_seconds_max'][root] for root in cap_checks.OTHER_ROOTS))
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'H', 'q_bad at quality entry (sum)', 'Last NATIVE3D_QUALITY round (max)'),
          [(event, name, row['H'], row['q_bad_quality_entry_sum'], row['last_quality_round_max'])
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'Patch passes (all ranks)', 'Shift directions (all ranks)'),
          [(event, name,
            ' / '.join(sorted({','.join(s['passes']) or 'none' for s in row['patch_schedule_by_rank'].values()})),
            ' / '.join(sorted({','.join(s['shifts']) or 'none' for s in row['patch_schedule_by_rank'].values()})))
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    return '\n'.join(lines).rstrip() + '\n'


def finish(repeat):
    case = HERE / ('repeat_same/run' if repeat else 'run')
    assert os.nice(0) == 19
    launch, terminal = (inherited.load(case / name) for name in ('launch.json', 'terminal.json'))
    assert launch['mode'] == MODE and terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    # Binary: the build-693 receipt pinned at launch and the post-run hash in the terminal receipt.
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
    for name, pin in (*launch['cl8'].items(), *launch['cl9'].items()):
        assert inherited.pin(Path(pin['path'])) == pin, name
    source_config = paths['CL3']['config']
    assert inherited.pin(source_config) == launch['template']
    assert (case / 'run.cfg').read_text() == derive(source_config.read_text())
    complete = terminal['cause'] == 'natural' and terminal['returncode'] == 0
    result = annotate_native(validate(case, terminal_peaks=rank_peaks(case, terminal), complete=complete), case)
    zr1 = cap_checks.zr1_rows(case)
    add_storage_gate(result, zr1['fixedstorage'])
    cl9_data, cl9_rows, cl9 = read_cl9()
    assert cl9['hashes'] == launch['cl9_payload_hashes']
    add_payload_gate(result, payload_identity(case, cl9['hashes']))
    cap, exact_q = cap_coordinates()
    # mode='CL8' selects the exact size census and the published seam audit (the CL8 behaviour).
    result['tolerance_wiring'] = describe(case, result['events'], cap, mode='CL8')
    if checked := base.compare_repeat(launch, result['tolerance_wiring']):
        result['runtime_repeat'] = checked
    result['binary_replaced_after_run'] = replaced
    measured = base.measure_live(case, result)
    inherited.save(case / 'validation.json', result)

    cl8_data, cl8_rows = read_cl8()
    comparisons = {'CL9': report.comparison_record(cl9_data), 'CL8': report.comparison_record(cl8_data)}
    data = make_report(case, launch, result, terminal, measured, comparisons,
                       {'points': cap.tolist(), 'event2_q': exact_q}, zr1)
    data['cl9_zr1_rows'], data['cl8_zr1_rows'] = cl9_rows, cl8_rows
    stem = case.parent / 'reports' / f'{MODE}_{launch["build"]}'
    stem.parent.mkdir(exist_ok=True)
    path = stem.with_suffix('.md')
    text = report.render(data, path)
    text = text.replace('Native packets, timers, proof faces and native reference sidecars are not applicable to MMG2.',
                        f'{MODE} = the sealed CL8 configuration unchanged, with build {launch["build"]} ({LABEL}).')
    text = text.replace('on mesh 4', 'in cycle 4').replace('All four adapted solves', 'All four later solves')
    runs = ((MODE, zr1), ('CL9', cl9_rows), ('CL8', cl8_rows))
    path.write_text(text + '\n' + render_evidence(data) + '\n' + render_zr2(data, runs))
    stem.with_suffix('.json').write_text(json.dumps(data, indent=2, allow_nan=False) + '\n')
    print(data['label'], flush=True)
    done = 'DONE' in data['label'] and 'FAILED' not in data['label'] and 'OPEN' not in data['label']
    return 0 if done and data['payload_identity_cl9']['equal'] else 75 if 'OPEN' in data['label'] else 1


def self_check():
    """Dry: imports, committed CL2 inputs, the CL8 and CL9 comparison records, gates 7 and 8 bookkeeping, gate 8 on
    the CL9 run itself (twelve equal files) and the ZR2 tables. No solver."""
    for name in ('finish_cl2.py', 'report_cl2.py', 'runtime_checks.py', 'validate.py'):
        committed(cl8.CL2 / name, cl8.CL2_COMMIT)
    cl8_data, cl8_rows = read_cl8()
    cl9_data, cl9_rows, cl9 = read_cl9()
    records = {'CL9': report.comparison_record(cl9_data), 'CL8': report.comparison_record(cl8_data)}
    assert all(len(record['events']) == 4 for record in records.values())
    identity = payload_identity(CL9_CASE, cl9['hashes'])
    assert identity['equal'], identity
    changed = dict(cl9['hashes'], **{PAYLOADS[4]: '0' * 64})
    broken = payload_identity(CL9_CASE, changed)
    assert not broken['equal'] and broken['events'][2]['status'] == 'FAILED' and broken['events'][1]['status'] == 'passed'
    fake = {'events': [{'event': k, 'status': 'passed', 'gates': {}} for k in (1, 2)], 'failures': [],
            'status': 'passed'}
    storage = {'events': {1: cap_checks.gate('passed'), 2: cap_checks.gate('passed')},
               'trailing': cap_checks.gate('passed')}
    add_storage_gate(fake, storage)
    assert fake['status'] == 'passed'
    add_payload_gate(fake, broken)
    assert fake['status'] == 'FAILED' and fake['failures'][0]['gate'] == 8 and fake['failures'][0]['event'] == 2
    assert gate_label(fake, PAYLOAD_GATE)[:2] == ('FAILED', 2)
    data = {'launch': {'build': 693}, 'events': cl9_data['events'], 'comparisons': records,
            'payload_identity_cl9': identity}
    render_zr2(data, ((MODE, cl9_rows), ('CL9', cl9_rows), ('CL8', cl8_rows)))
    render_evidence({**cl9_data, 'comparisons': records})
    print(f'CL10 finish self-check passed: CL9 and CL8 comparison records, gates 7/8 bookkeeping, gate 8 on the CL9 '
          f'run ({sum(len(check["values"]["files"]) for check in identity["events"].values())} files equal) and the '
          'ZR2 tables render.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--repeat', action='store_true', help='read the same-binary repeat in repeat_same/run')
    parser.add_argument('--self-check', action='store_true')
    cli = parser.parse_args()
    if cli.self_check:
        self_check()
    else:
        raise SystemExit(finish(cli.repeat))
