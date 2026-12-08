"""Validate and report a terminal CL15 run (F1, the CL loop step of its gate chain: build 700,
ADAP_NATIVE_LOCAL_PATCH absent) beside CL14, CL11, CL10 and CL8. Copied from N/PREP1/CL14/finish_cl14.py with every
name shifted by one item (CL14 -> CL15, CL13 -> CL14, PREP1 -> F1, SURF1A -> PREP1, 699 -> 700, 698 -> 699); CL13
(SURF1A build 698) leaves the comparison set. Differences to CL14: the payload comparison (report, not a gate; F1 is an
identity item, so equality is expected) is with CL14 (PREP1 build 699, the run before F1); CL14 joins CL11, CL10 and
CL8 as a comparison run in every table; the PORT1A and SURF1A counters per event stay a report (F1 adds no row);
cap_checks is SURF1A/CL13/cap_checks.py, read by path (unchanged). Every CL14 gate is kept. The older texts follow.

CL13 (SURF1A): finish_cl12.py relabelled: the payload comparison with CL12 (PORT1A build 697), CL12 joined CL11, CL10
and CL8 as a comparison, and the SURF1A counters per event (closure-pass NATIVE3D_LOCAL_SURF1 rows) beside the PORT1A
ones (pass-6 NATIVE3D_LOCAL_PORT1 counters, focus long_marked). The CL11 text follows.

CL11: validate and report a terminal CL11 run (QC1 gate 5: build 696, ADAP_NATIVE_LOCAL_PATCH absent) beside CL10 and CL8.

finish_cl10.py pattern. All CL8 gates per event (gates 1-6 of the CL validator: certification and 5400 s, physical
validator, transfer, continued CFD, timers / 95 % coverage / JoinWait / owned proof faces, memory with job peak = sum
of process peaks) and the whole-job memory sum, and gate 7: every NATIVE3D_TIMER_SUMMARY row of every rank prints
fixedstorage=4120.
Differences to CL10: QC1 changes the mesh, so CL10's gate 8 (payload identity with CL9) is gone. In its place, a REPORT
(not a gate): the twelve adapted payload hashes beside CL10's, per event equal or not and the first difference (file,
then byte offset and line when both files are on disk). The comparison runs are CL10 (ZR2 build 693, the run before
QC1) and CL8 (performance baseline). Also reported: the QC1 schedule per rank and event (cap_checks.schedule), the
engine quality phase seconds and the memory per event.
Report only, side by side with CL10 and CL8: native seconds per stage, H, q_bad at quality entry, the last quality
round, the patch schedule, the engine quality phase and memory.
Exit: 0 when the label is DONE and gate 7 passed, 75 when OPEN, 1 otherwise.
"""

from argparse import ArgumentParser
import gzip
import math
import hashlib
import importlib.util
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory

from run_cl15 import (BUILD_STATUS, CL10_CASE, CL10_REPORT, CL11_CASE, CL11_REPORT, CL14_CASE, CL14_REPORT, EVENTS,
                      HERE, LABEL, MODE, PAYLOADS, cl8, cl8_run, cl10_reference, cl11_reference, cl14_reference,
                      committed, derive, inherited)

# run_cl15 puts CL8 first on the import path (for the CL8 diagnostics); SURF1A's cap_checks is loaded by file (reused by
# path, unchanged: same folder depth, its REPO and CL8 paths hold).
CAP_CHECKS = HERE.parents[1] / 'SURF1A/CL13/cap_checks.py'
_spec = importlib.util.spec_from_file_location('cl15_cap_checks', CAP_CHECKS)
cap_checks = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cap_checks)

from diagnostics import cap_coordinates, describe  # noqa: E402  (CL8, committed; checked by run_cl15)
import finish_cl8 as base  # noqa: E402
from finish_cl2 import rank_peaks  # noqa: E402
import report_cl2 as report  # noqa: E402
from runtime_checks import annotate_native  # noqa: E402
from validate import validate  # noqa: E402

STORAGE_GATE = '7'
GIB = 1024 ** 3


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


def first_difference(path, reference, chunk=1 << 20):
    """The first differing byte of two files (offset and 1-based line), or None when they are equal."""
    offset, lines = 0, 1
    with open(path, 'rb') as mine, open(reference, 'rb') as theirs:
        while True:
            left, right = mine.read(chunk), theirs.read(chunk)
            if left == right:
                if not left:
                    return None
                offset += len(left)
                lines += left.count(b'\n')
                continue
            index = next((k for k, (a, b) in enumerate(zip(left, right)) if a != b), min(len(left), len(right)))
            return {'byte': offset + index, 'line': lines + left[:index].count(b'\n'),
                    'sizes': [Path(path).stat().st_size, Path(reference).stat().st_size]}


def payload_comparison(case, expected, reference_case):
    """REPORT (not a gate): per event, the three adapted payload files beside CL14's hashes; the first file that
    differs (or is missing) and, when both files are on disk, its first differing byte and line."""
    events = {}
    for event in range(1, EVENTS + 1):
        rows = {}
        for name in PAYLOADS:
            if f'_{event:05d}.' not in name:
                continue
            path = case / name
            actual = inherited.sha(path) if path.is_file() else None
            rows[name] = {'cl14': expected[name], 'actual': actual, 'equal': actual == expected[name]}
        first = next((name for name, row in rows.items() if not row['equal']), None)
        difference = None
        if first and rows[first]['actual'] and (reference_case / first).is_file():
            if inherited.sha(reference_case / first) == expected[first]:
                difference = first_difference(case / first, reference_case / first)
        events[event] = {'equal': first is None, 'first_file': first,
                         'first_reason': None if first is None else ('differs' if rows[first]['actual'] else 'missing'),
                         'first_difference': difference, 'files': rows}
    return {'kind': 'report only (F1 is an identity item: equality expected; not a gate here)',
            'events': events, 'equal': all(row['equal'] for row in events.values())}


def gate_label(result, gate):
    """The first finding of gate 7 (failure before incompleteness), or None when it passed everywhere."""
    for wanted in ('FAILED', 'OPEN'):
        for event in result['events']:
            check = event['gates'][gate]
            if check['status'] == wanted:
                return wanted, event['event'], check['reason']
    if gate == STORAGE_GATE and result['fixedstorage']['trailing']['status'] == 'FAILED':
        return 'FAILED', 'after the last event', result['fixedstorage']['trailing']['reason']
    return None


def make_report(case, launch, result, terminal, measured, comparisons, q, zr1, payloads):
    cycles = result['cycles']
    # Gates 1-6 decide the CL label exactly as in CL8; gate 7 is applied after it.
    without_added = {**result, 'failures': [row for row in result['failures'] if row.get('gate') != 7]}
    label, finding = report.label_cl1(cycles, without_added, terminal)
    label = MODE + label[3:]
    if defect := next(iter(result['tolerance_wiring']['defects']), None):
        label = f'{MODE}: converged loop run FAILED at event {defect["cycle"]}, gate 1'
        finding = defect['reason']
    found = gate_label(result, STORAGE_GATE)
    if found and found[0] == 'FAILED' and 'FAILED' not in label:
        label = f'{MODE}: converged loop run FAILED at event {found[1]}, gate {STORAGE_GATE} (fixedstorage)'
        finding = found[2]
    if label.startswith(f'{MODE}: loop run DONE') or label.startswith(f'{MODE}: converged loop run DONE'):
        if found:
            label, finding = f'{MODE}: converged loop run OPEN', f'gate 7 at event {found[1]}: {found[2]}'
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
        'cl2_cap': q, 'zr1': zr1, 'payload_comparison_cl14': payloads,
    }


EVENT_LIMIT_SECONDS = 5400.0


def present(path):
    """A file of this checkout, or its committed gzip copy (CL10 / CL11 / CL14 reports and logs exceed the commit size
    rule)."""
    path = Path(path)
    return path if path.is_file() else path.with_name(path.name + '.gz')


def read_json(path):
    path = present(path)
    return json.loads(gzip.decompress(path.read_bytes()) if path.suffix == '.gz' else path.read_bytes())


def read_run(case, report_path, published=True):
    """A comparison run: its report (published files re-hashed where present) and its ZR1 rows read from its rank logs
    (pinned). A report or log absent from the checkout is read from its committed gzip copy (report only)."""
    data = read_json(report_path)
    if published:
        for cycle in data['outputs']:
            for row in cycle['files']:
                file = Path(row['path'])
                if row['status'] == 'present' and (file.suffix == '.su2' or file.name.startswith('flow_adap_')) \
                        and file.is_file():
                    inherited.checked(file, row['sha256'])
    data['receipt'] = inherited.pin(present(report_path))
    rows = cap_checks.zr1_rows(case)
    rows['log_pins'] = {str(rank): inherited.pin(present(cap_checks.rank_log(case, rank))) for rank in cap_checks.RANKS}
    return data, rows


def read_cl8():
    case, paths, _ = cl8_run()
    return read_run(case, paths['report'])


def read_cl10():
    reference = cl10_reference()
    assert Path(reference['report']['path']) == CL10_REPORT
    return (*read_run(CL10_CASE, CL10_REPORT), reference)


def read_cl11():
    reference = cl11_reference()
    assert Path(reference['report']['path']) == CL11_REPORT
    return (*read_run(CL11_CASE, CL11_REPORT), reference)


def read_cl14():
    reference = cl14_reference()
    assert Path(reference['report']['path']) == CL14_REPORT
    return (*read_run(CL14_CASE, CL14_REPORT), reference)


def render_evidence(data):
    """The CL8 evidence tables with CL15 as the run and CL14, CL11, CL10 and CL8 as the comparisons (finish_cl10.py,
    unchanged)."""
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


def gib(value):
    return None if value is None else round(value / GIB, 3)


def schedule_summary(rows, event):
    """Ranks whose event shows the QC1 sequence, the core runs seen and the distinct sequences of the event."""
    found = [ranks[str(event)] for ranks in rows['schedule']['rows'].values() if str(event) in ranks]
    sequences = sorted({' '.join(row['sequence']) or 'none' for row in found})
    return (f'{sum(row["schedule"] for row in found)} / {len(cap_checks.RANKS)}',
            ', '.join(sorted({str(row['core_runs']) for row in found})) or 'none', ' / '.join(sequences))


def render_qc1(data, runs):
    """Gate 7, the payload comparison with CL14 (report) and the QC1 / PREP1 / F1 rows of CL15 beside CL14 (PREP1
    build 699), CL11 (QC1 build 696), CL10 (ZR2 build 693) and CL8 (build 691)."""
    lines = ['## QC1, PREP1 and F1 rows beside CL14, CL11, CL10 and CL8', '',
             f'CL15 runs the sealed CL configuration unchanged (the patch key absent) with build '
             f'{data["launch"]["build"]}. F1 is an identity item: the payload comparison with CL14 is a report (equality expected), not a '
             'gate. H is the sum over the six ranks of `geometry_bad_cells` on each rank\'s first '
             '`NATIVE3D_LENGTH ... pass=collapse` row. Stage seconds are the phases of the remesh ledger (maximum over '
             'ranks); the engine quality phase is its `quality` phase.', '']
    table = report.table
    comparison = data['payload_comparison_cl14']
    table(lines, ('Event', 'Equal to CL14 (report)', 'First differing file', 'First byte', 'First line'),
          [(event, row['equal'], row['first_file'] or '–',
            (row['first_difference'] or {}).get('byte'), (row['first_difference'] or {}).get('line'))
           for event, row in comparison['events'].items()])
    table(lines, ('Event', 'File', 'CL14 sha256', 'CL15 sha256', 'Equal'),
          [(event, name, row['cl14'][:16], (row['actual'] or 'missing')[:16], row['equal'])
           for event, check in comparison['events'].items() for name, row in check['files'].items()])
    table(lines, ('Run', 'Event', 'Gate 7 fixedstorage=4120', 'Summary rows per rank', 'Values', 'Finding'),
          [(name, event, check['status'], ', '.join(f'{rank}:{count}' for rank, count in
                                                  check['values'].get('rows_by_rank', {}).items()),
            ', '.join(check['values'].get('values', [])), check['reason'])
           for name, rows in runs for event, check in rows['fixedstorage']['events'].items()])
    records = {MODE: data, **data['comparisons']}
    native = {(name, event['event']): event.get('native_seconds') for name, record in records.items()
              for event in record['events']}
    phases = cap_checks.REMESH_PHASES
    table(lines, ('Event', 'Run', 'Native s', 'Remesh root s', *(f'{phase} s' for phase in phases),
                  *(f'{root} root s' for root in cap_checks.OTHER_ROOTS)),
          [(event, name, native.get((name, event)), row['remesh_root_seconds_max'],
            *(row['remesh_phase_seconds_max'][phase] for phase in phases),
            *(row['other_root_seconds_max'][root] for root in cap_checks.OTHER_ROOTS))
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'H', 'q_bad at quality entry (sum)', 'Last NATIVE3D_QUALITY round (max)',
                  'Engine quality phase s (max)'),
          [(event, name, row['H'], row['q_bad_quality_entry_sum'], row['last_quality_round_max'],
            row['remesh_phase_seconds_max']['quality'])
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'Patch passes (all ranks)', 'Shift directions (all ranks)',
                  'Focus rounds (all ranks)'),
          [(event, name,
            ' / '.join(sorted({','.join(s['passes']) or 'none' for s in row['patch_schedule_by_rank'].values()})),
            ' / '.join(sorted({','.join(s['shifts']) or 'none' for s in row['patch_schedule_by_rank'].values()})),
            ' / '.join(sorted({','.join(s.get('focus', [])) or 'none'
                               for s in row['patch_schedule_by_rank'].values()})))
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['handover'].get(event))])
    table(lines, ('Event', 'Run', 'Ranks with the QC1 sequence (report)', 'Core runs', 'Sequences'),
          [(event, name, *schedule_summary(rows, event)) for event in range(1, EVENTS + 1) for name, rows in runs])
    table(lines, ('Event', 'Run', 'PORT1 rows', 'split_tried', 'split_done', 'left_physical', 'left_border',
                  'left_blocked', 'left_refused', 'spoke', 'positivity', 'split_other', 'Focus long_marked',
                  'Missing fields'),
          [(event, name, *(row[key] for key in ('port1_rows', *cap_checks.PORT1_FIELDS, 'focus_long_marked',
                                                 'missing_fields')))
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['port1']['events'].get(event))])
    table(lines, ('Event', 'Run', 'SURF1 rows', *cap_checks.SURF1_FIELDS, 'Seconds (max)', 'Refusals', 'Missing fields'),
          [(event, name, row['surf1_rows'], *(row[key] for key in cap_checks.SURF1_FIELDS), row['seconds_max'],
            ', '.join(f'{key}:{value}' for key, value in sorted(row['refusals'].items())) or '-', row['missing_fields'])
           for event in range(1, EVENTS + 1) for name, rows in runs if (row := rows['surf1']['events'].get(event))])
    table(lines, ('Event', 'Run', 'Job peak GiB', 'Points', 'Cells'),
          [(event['event'], name, gib(event.get('job_peak_bytes')), event.get('points'), event.get('cells'))
           for name, record in records.items() for event in record['events']])
    table(lines, ('Run', 'Whole-job memory status', 'Sum of rank peaks GiB', 'Limit GiB'),
          [(name, memory.get('status'), gib(memory.get('values', {}).get('sum_bytes')),
            gib(memory.get('values', {}).get('limit_bytes')))
           for name, record in records.items() if (memory := record.get('whole_job_memory'))])
    return '\n'.join(lines).rstrip() + '\n'


def finish(repeat):
    case = HERE / ('repeat_same/run' if repeat else 'run')
    assert os.nice(0) == 19
    launch, terminal = (inherited.load(case / name) for name in ('launch.json', 'terminal.json'))
    # The final CL15 receipt binds this terminal record to this launch (run_cl15.write_binding). Without it the launch
    # was interrupted after the run: OPEN, never recovered here (Codex QC1 pass 8, blocker 1).
    if not (case / 'binding.json').exists():
        print('CL15 OPEN: the run has no final receipt (binding.json); the launch was interrupted. Repeat it with '
              '`cd F1/CL15 && nice -n 19 python3 -B run_cl15.py relaunch` (keeps the interrupted attempt).', flush=True)
        return 75
    binding = inherited.load(case / 'binding.json')
    assert binding['launch_sha256'] == inherited.sha(case / 'launch.json'), binding
    assert binding['terminal_sha256'] == inherited.sha(case / 'terminal.json'), binding
    assert binding['mode'] == MODE and binding['build'] == launch['build'], binding
    assert binding['natural_end'] and binding['returncode'] == 0 and binding['inputs_verified_after'], binding
    assert launch['mode'] == MODE and terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    # Binary: the build-700 receipt pinned at launch and the post-run hash in the terminal receipt.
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
    for name, pin in (*launch['cl8'].items(), *launch['cl10'].items(), *launch['cl11'].items(),
                      *launch['cl14'].items()):
        report_path = Path(pin['path'])
        if report_path in (CL10_REPORT, CL11_REPORT, CL14_REPORT) and not report_path.is_file():  # committed gzip copy
            raw = gzip.decompress(present(report_path).read_bytes())
            assert hashlib.sha256(raw).hexdigest() == pin['sha256'], name
        else:
            assert inherited.pin(Path(pin['path'])) == pin, name
    source_config = paths['CL3']['config']
    assert inherited.pin(source_config) == launch['template']
    assert (case / 'run.cfg').read_text() == derive(source_config.read_text())
    complete = terminal['cause'] == 'natural' and terminal['returncode'] == 0
    result = annotate_native(validate(case, terminal_peaks=rank_peaks(case, terminal), complete=complete), case)
    # (Codex QC1 pass 10, blocker 5) The 5400 s gate needs evidence: every event must report a finite native time
    # within the limit; a missing or malformed time fails gate 1 of that event.
    for event in result['events']:
        seconds = event.get('native_seconds')
        if not (isinstance(seconds, (int, float)) and math.isfinite(seconds) and seconds <= EVENT_LIMIT_SECONDS):
            event['gates']['1'] = {'status': 'FAILED', 'reason': f'native seconds {seconds!r} missing or above '
                                   f'{EVENT_LIMIT_SECONDS} s', 'values': {'native_seconds': seconds}}
            result.setdefault('failures', []).append(
                {'event': event['event'], 'gate': 1, 'reason': f'native seconds {seconds!r} missing or above the limit'})
    # (Codex QC1 pass 15, blocker 1) A resumed finish never re-validates changed logs: every log digest of an earlier
    # report of this case must still hold before the report is regenerated.
    earlier = case.parent / 'reports' / f'{MODE}_{launch["build"]}.json'
    if earlier.is_file():
        for rank, row in json.loads(earlier.read_text()).get('zr1', {}).get('logs', {}).items():
            assert row.get('sha256') and cap_checks.file_sha(row['path']) == row['sha256'], \
                f'rank {rank} log changed since the earlier report {earlier}; keep both and relaunch'
    zr1 = cap_checks.zr1_rows(case)
    add_storage_gate(result, zr1['fixedstorage'])
    cl10_data, cl10_rows, cl10 = read_cl10()
    assert cl10['hashes'] == launch['cl10_payload_hashes']
    cl11_data, cl11_rows, cl11 = read_cl11()
    assert cl11['hashes'] == launch['cl11_payload_hashes']
    cl14_data, cl14_rows, cl14 = read_cl14()
    assert cl14['hashes'] == launch['cl14_payload_hashes']
    payloads = payload_comparison(case, cl14['hashes'], CL14_CASE)
    cap, exact_q = cap_coordinates()
    # mode='CL8' selects the exact size census and the published seam audit (the CL8 behaviour).
    result['tolerance_wiring'] = describe(case, result['events'], cap, mode='CL8')
    if checked := base.compare_repeat(launch, result['tolerance_wiring']):
        result['runtime_repeat'] = checked
    result['binary_replaced_after_run'] = replaced
    measured = base.measure_live(case, result)
    inherited.save(case / 'validation.json', result)

    cl8_data, cl8_rows = read_cl8()
    comparisons = {'CL14': report.comparison_record(cl14_data), 'CL11': report.comparison_record(cl11_data),
                   'CL10': report.comparison_record(cl10_data), 'CL8': report.comparison_record(cl8_data)}
    data = make_report(case, launch, result, terminal, measured, comparisons,
                       {'points': cap.tolist(), 'event2_q': exact_q}, zr1, payloads)
    data['cl14_zr1_rows'], data['cl11_zr1_rows'] = cl14_rows, cl11_rows
    data['cl10_zr1_rows'], data['cl8_zr1_rows'] = cl10_rows, cl8_rows
    # (Codex QC1 pass 4, blocker 4) The report binds the validation receipt it was made from (adopt_reference.py).
    data['validation_sha256'] = inherited.sha(case / 'validation.json')
    data['binding'] = binding
    stem = case.parent / 'reports' / f'{MODE}_{launch["build"]}'
    stem.parent.mkdir(exist_ok=True)
    path = stem.with_suffix('.md')
    text = report.render(data, path)
    text = text.replace('Native packets, timers, proof faces and native reference sidecars are not applicable to MMG2.',
                        f'{MODE} = the sealed CL8 configuration unchanged, with build {launch["build"]} ({LABEL}).')
    text = text.replace('on mesh 4', 'in cycle 4').replace('All four adapted solves', 'All four later solves')
    runs = ((MODE, zr1), ('CL14', cl14_rows), ('CL11', cl11_rows), ('CL10', cl10_rows), ('CL8', cl8_rows))
    path.write_text(text + '\n' + render_evidence(data) + '\n' + render_qc1(data, runs))
    stem.with_suffix('.json').write_text(json.dumps(data, indent=2, allow_nan=False) + '\n')
    print(data['label'], flush=True)
    print(f'Report only: payloads equal to CL14: {payloads["equal"]}; QC1 schedule on every rank and event: '
          f'{zr1["schedule"]["passed"]}.', flush=True)
    done = 'DONE' in data['label'] and 'FAILED' not in data['label'] and 'OPEN' not in data['label']
    storage_passed = gate_label(result, STORAGE_GATE) is None
    return 0 if done and storage_passed else 75 if 'OPEN' in data['label'] else 1


def self_check():
    """Dry: imports, committed CL2 inputs, the CL14, CL11, CL10 and CL8 comparison records, gate 7 bookkeeping, the
    payload comparison (report) on the CL14 run itself and with one changed hash, the first-difference helper and the
    QC1 / PREP1 / F1 tables (CL14 and CL11 pass the QC1 sequence on every rank, CL10 on none; CL14 has PORT1 and
    SURF1 rows, the older runs neither). No solver."""
    for name in ('finish_cl2.py', 'report_cl2.py', 'runtime_checks.py', 'validate.py'):
        committed(cl8.CL2 / name, cl8.CL2_COMMIT)
    cl8_data, cl8_rows = read_cl8()
    cl10_data, cl10_rows, cl10 = read_cl10()
    cl11_data, cl11_rows, cl11 = read_cl11()
    cl14_data, cl14_rows, cl14 = read_cl14()
    records = {'CL14': report.comparison_record(cl14_data), 'CL11': report.comparison_record(cl11_data),
               'CL10': report.comparison_record(cl10_data), 'CL8': report.comparison_record(cl8_data)}
    assert all(len(record['events']) == 4 for record in records.values())
    same = payload_comparison(CL14_CASE, cl14['hashes'], CL14_CASE)
    assert same['equal'] and all(row['first_difference'] is None for row in same['events'].values()), same
    changed = dict(cl14['hashes'], **{PAYLOADS[4]: '0' * 64})
    differ = payload_comparison(CL14_CASE, changed, CL14_CASE)
    assert not differ['equal'] and not differ['events'][2]['equal'] and differ['events'][1]['equal']
    assert differ['events'][2]['first_file'] == PAYLOADS[4] and differ['events'][2]['first_difference'] is None
    # CL11 beside CL14 (report): PORT1A and SURF1A changed the mesh, so the files differ from event 1 on
    versus = payload_comparison(CL11_CASE, cl14['hashes'], CL14_CASE)
    assert not versus['events'][1]['equal'], versus['events'][1]
    with TemporaryDirectory() as folder:
        left, right, short = (Path(folder) / name for name in ('a', 'b', 'c'))
        left.write_bytes(b'line one\nline two\nline three\n')
        right.write_bytes(b'line one\nline twX\nline three\n')
        short.write_bytes(b'line one\n')
        assert first_difference(left, left) is None
        assert first_difference(left, right, chunk=4) == {'byte': 16, 'line': 2, 'sizes': [29, 29]}
        assert first_difference(left, short)['byte'] == 9 and first_difference(left, short)['line'] == 2
    fake = {'events': [{'event': k, 'status': 'passed', 'gates': {}} for k in (1, 2)], 'failures': [],
            'status': 'passed'}
    storage = {'events': {1: cap_checks.gate('passed'), 2: cap_checks.gate('passed')},
               'trailing': cap_checks.gate('passed')}
    add_storage_gate(fake, storage)
    assert fake['status'] == 'passed' and gate_label(fake, STORAGE_GATE) is None
    storage['events'][2] = cap_checks.gate('FAILED', 'rank 0 remesh/final prints fixedstorage=4128')
    add_storage_gate(fake, storage)
    assert fake['status'] == 'FAILED' and fake['failures'][0]['gate'] == 7 and fake['failures'][0]['event'] == 2
    assert gate_label(fake, STORAGE_GATE)[:2] == ('FAILED', 2)
    data = {'launch': {'build': 700}, 'events': cl14_data['events'], 'comparisons': records,
            'whole_job_memory': cl14_data['whole_job_memory'], 'payload_comparison_cl14': differ}
    text = render_qc1(data, ((MODE, cl14_rows), ('CL14', cl14_rows), ('CL11', cl11_rows), ('CL10', cl10_rows),
                             ('CL8', cl8_rows)))
    assert 'Engine quality phase s (max)' in text and 'Ranks with the QC1 sequence' in text
    assert 'Focus long_marked' in text and 'split_tried' in text
    assert 'SURF1 rows' in text and 'flipped' in text and 'Refusals' in text
    for rows in (cl14_rows, cl11_rows):  # the QC1 sequence
        assert all(schedule_summary(rows, event)[0] == '6 / 6' for event in range(1, EVENTS + 1))
    assert all(schedule_summary(cl10_rows, event)[0] == '0 / 6' for event in range(1, EVENTS + 1))  # no focus rows
    assert all(row['port1_rows'] > 0 for row in cl14_rows['port1']['events'].values())  # PORT1A rows in CL14
    assert all(row['surf1_rows'] > 0 for row in cl14_rows['surf1']['events'].values())  # SURF1A rows (NATIVE3D_LOCAL_SURF1) in CL14
    assert all(row['port1_rows'] == 0 for rows in (cl11_rows, cl10_rows, cl8_rows)
               for row in rows['port1']['events'].values())
    assert all(row['surf1_rows'] == 0 for rows in (cl11_rows, cl10_rows, cl8_rows)
               for row in rows['surf1']['events'].values())
    render_evidence({**cl14_data, 'comparisons': records})
    print(f'CL15 finish self-check passed: CL14, CL11, CL10 and CL8 comparison records, gate 7 bookkeeping, payload '
          f'comparison (report) on the CL14 run ({sum(len(row["files"]) for row in same["events"].values())} files '
          f'equal; a changed hash is reported at event 2, {PAYLOADS[4]}; CL11 differs from CL14 at event 1), '
          f'first-difference helper and the QC1 / PREP1 / F1 tables render; QC1 schedule: CL14 '
          f'{cl14_rows["schedule"]["passed"]} and CL11 {cl11_rows["schedule"]["passed"]} (expected True), CL10 '
          f'{cl10_rows["schedule"]["passed"]} (expected False); PORT1 and SURF1 rows in CL14 only, none in CL11 / '
          'CL10 / CL8.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--repeat', action='store_true', help='read the same-binary repeat in repeat_same/run')
    parser.add_argument('--self-check', action='store_true')
    cli = parser.parse_args()
    if cli.self_check:
        self_check()
    else:
        raise SystemExit(finish(cli.repeat))
