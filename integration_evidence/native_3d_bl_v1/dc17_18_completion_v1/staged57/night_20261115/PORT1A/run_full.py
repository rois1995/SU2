"""PORT1A G5 (the QC1 gate 4 relabelled): the standing S workflow with the default (ADAP_NATIVE_LOCAL_PATCH absent) on
build 697, with the FULL standing G5 checks and the isolated restart. QC1/run_full.py with every QC1 check kept:
- S2: the six files equal those of S1 (two-run rule, the gate); after a passed S2 the six files are written to
  accepted_reference_candidate.json, which adopt_reference.py makes the new ordinary S reference;
- every rank of both events shows the QC1 schedule per core run: NATIVE3D_LOCAL_PATCH rows for passes 1-6,
  NATIVE3D_LOCAL_SHIFT lower, higher, lower, higher, then NATIVE3D_LOCAL_FOCUS rounds 0 and 1 (PORT1A adds no
  schedule row: its NATIVE3D_LOCAL_PORT1 row and the focus field long_marked are not schedule tokens);
- the G2 / GQ strict prefix identity (now against QC1 build 696) stays a required scoped receipt.
Report only (no gate): the six files beside the QC1 S reference (QC1/accepted_reference.json, build 696) and the ZR2 one;
the far-face counts of the closure patch rows (as QC1); the PORT1A counters per event (the pass-6 NATIVE3D_LOCAL_PORT1
counters and the focus long_marked, summed over ranks). No coverage gate is added (the G5 coverage of PORT1A is not
measured before the run).
Kept: no patch key in the derived configurations, 5400 s per event, the FP4 / PC1 standing rows, the runtime manifest.
Times are a report (QC1 696 added).
"""

from argparse import ArgumentParser
import hashlib
import json
import os
from contextlib import contextmanager
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

import build_fp3 as tol2_build  # the PORT1A build module; the inherited name keeps the ZR1 text comparable

HERE, DEF1, NIGHT = tol2_build.HERE, tol2_build.DEF1, tol2_build.NIGHT
ZR1, PC1 = tol2_build.ZR1, tol2_build.PC1
SELF = Path(__file__).resolve()
PARTS = ('S1', 'S2')
SCALAR = b'ADAP_HAUSD= 1E-4'
PATCH_KEY = rb'ADAP_NATIVE_LOCAL_PATCH'
SURFACE_LINE = re.compile(rb'(?m)^ADAP_NATIVE_LOCAL_SURFACE= YES\r?$')
EVENT_LIMIT_SECONDS = 5400.0
# One core run in stream order (Codex QC1 pass 3, blocker 4): its first NATIVE3D_LOCAL_CORE row (pass 1, marker C),
# the patch row of pass k (P<k>), the standard shift after passes 1-4 (L / H), the focus rounds after pass 5
# (F<round>), the closure pass 6.
SCHEDULE = ['C', 'P1', 'L', 'P2', 'H', 'P3', 'L', 'P4', 'H', 'P5', 'F0', 'F1', 'P6']
FIXED_STORAGE = '4120'
CANDIDATE = HERE / 'accepted_reference_candidate.json'  # adopt_reference.py makes it accepted_reference.json
RANKS = tuple(range(6))
ZR2 = tol2_build.ZR2
ZR2_REFERENCE = ZR2 / 'accepted_reference.json'
QC1 = tol2_build.QC1
QC1_REFERENCE = QC1 / 'accepted_reference.json'  # the S reference before PORT1A (build 696): a report here
QC1_G5 = QC1 / 'G5' / 'build696'
# The PORT1A print-only rows (R11): the pass-6 split counters and the focus field long_marked (report only).
PORT1_FIELDS = ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked', 'left_refused', 'spoke',
                'positivity', 'split_other')
ZR2_G5 = ZR2 / 'G5' / 'build693'
CL9_CHECKS = NIGHT / 'CL9' / 'cap_checks.py'
TIME_REPORTS = {
    'PC1 (build 691, S reference before ZR2)': {part: PC1 / 'G5/build691' / part / 'trial1/collection.json'
                                                for part in PARTS},
    'ZR1 (build 692, default NO)': {part: ZR1 / 'G5/build692' / part / 'trial1/collection.json' for part in PARTS},
    'ZR2 (build 693, S reference before QC1)': {part: ZR2 / 'G5/build693' / part / 'trial1/collection.json'
                                                for part in PARTS},
    'CO2 (build 695, same files as ZR2)': {part: NIGHT / 'CO2/G5/build695' / part / 'trial1/collection.json'
                                           for part in PARTS},
    'QC1 (build 696, S reference before PORT1A)': {part: QC1_G5 / part / 'trial1/collection.json' for part in PARTS},
}
CL8_REPORT = NIGHT / 'CL8/reports/CL8_691.json'


def load_by_path(name, path):
    spec = spec_from_file_location(name, path)
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


# The runtime-library manifest in force since 2026-12-02 (ZR1, libudev1 update) and the CL9 row parser (with the R3
# stamp fix), both committed and authenticated at the ZR2 base.
runtime_pins = load_by_path('runtime_pins', HERE / 'runtime_pins.py')  # CO1 cumulative manifest (runtime_20261202b)
rows_parser = load_by_path('zr2_cl9_cap_checks', tol2_build.from_base(CL9_CHECKS))


def load_def1():
    path = tol2_build.from_base(DEF1 / 'run_full.py')
    spec = spec_from_file_location('zr2_inherited_def1_full', path)
    module = module_from_spec(spec)
    sys.path.insert(0, str(DEF1))
    try:
        sys.modules.pop('build_fp3')
        spec.loader.exec_module(module)
    finally:
        sys.path.remove(str(DEF1))
        sys.modules['build_fp3'] = tol2_build
        sys.path.insert(0, str(HERE))
    return module


prior = load_def1()
E, p3, cut, workflow = prior.E, prior.p3, prior.cut, prior.workflow
sha, path_pin = E.sha, E.path_pin


def timer_report_padded_day(case, require_wall):
    """(QC1 G5 S1, R5 correction) The FP1 timer report with the N8 stamp pattern accepting the padded day of month
    (`Thu Dec  3`, two spaces for days 1-9). The inherited pattern allows one space only, so a stamp written inside
    a summary row on days 1-9 was not removed (`fixedstorage=41<stamp>20`). Otherwise the FP1 text unchanged."""
    source = workflow.replace_once(workflow.TIMER_REPORT.read_text(), 'if marker not in raw:',
                                   'if marker + " " not in raw:')
    source = workflow.replace_once(source, r'[A-Z][a-z]{2} \d{1,2} ', r'[A-Z][a-z]{2} +\d{1,2} ')
    env = {'__name__': 'qc1_timer_report', '__file__': str(workflow.TIMER_REPORT)}
    exec(compile(source, str(workflow.TIMER_REPORT), 'exec'), env)
    return env['full_wall_timer_report'](case, require_wall=require_wall)


assert workflow.timer_report.__code__.co_filename.endswith('FP1/run_workflow.py'), workflow.timer_report
workflow.timer_report = timer_report_padded_day  # seal_run looks the name up in the FP1 module at call time
legacy = sys.modules['legacy_config']
inherited_core = E.bound_core
ORIGINAL_DERIVED = prior.derived


def bound_core(part, retry=False):
    """The generated full controller pins the runtime manifest in force (runtime_pins.py) instead of the sealed one."""
    return runtime_pins.bind_controller(inherited_core(part, retry))


def derive(original, part):
    """DEF1 applied; the patch key stays absent, so the new default (follow the surface option) applies."""
    assert legacy.derived is ORIGINAL_DERIVED and getattr(legacy.derived, 'zr2_legacy', None) is None, \
        'the ZR2 2.3 hook must not reach the new-default G5 runs'
    data, inserted = prior.derived(original)
    assert len(re.findall(rb'(?m)^' + SCALAR + rb'(?=\r?$)', data)) == 1
    assert PATCH_KEY not in data, 'the new-default S runs must not name ADAP_NATIVE_LOCAL_PATCH'
    return data, inserted


def authenticate_cfg(settings, part, target, launch=None):
    source, receipts, original = settings
    assert sha(source) == original, source
    data, inserted = derive(source.read_bytes(), part)
    if launch is None:
        if not target.exists():
            with target.open('xb') as output:
                output.write(data)
    assert target.read_bytes() == data, target
    if launch:
        case = target.parent
        cfg, metadata, recorded = legacy.metadata_config(case)
        assert cfg == target and recorded == legacy.digest(data), metadata
        command = case / 'command.json'
        if command.is_file():
            env = cut.read(command)['environment']
            if 'SU2_NATIVE_FROZEN_CONFIG' in env:
                assert Path(env['SU2_NATIVE_FROZEN_CONFIG']).resolve() == cfg.resolve(), command
    record = {'sealed_config': path_pin(source), 'sealed_receipts': [path_pin(path) for path in receipts],
              'inserted_lines': inserted, 'replacement': None, 'patch_key': 'absent (ZR2 default)',
              'derived_config': path_pin(target)}
    if launch:
        record['launch_metadata'] = path_pin(metadata)
    legacy.write_json(target.with_suffix('.derivation.json'), record)
    return record


def full_config(label, part):
    return HERE / f'build{label}' / f'{part}_S.cfg'


def bound_restart(part, name, label, build_dir):
    template, source = prior.bound_restart(part, name, label, build_dir)
    return template, runtime_pins.bind_restart(name, source)


@contextmanager
def bound(label, part, config=None):
    target = config or full_config(label, part)
    with patch.dict(E.__dict__, {'HERE': HERE, 'SELF': SELF, 'bound_restart': bound_restart, 'bound_core': bound_core,
                                  'PARTS': {name: ('S', 0) for name in PARTS}}):
        with E.bound(), patch.object(p3, 'config_for', lambda mode: target):
            yield


def root(label, part):
    return HERE / 'G5' / f'build{label}' / part


def reference():
    tol2_build.verify_order()
    prior.check_order()
    payloads = runpy.run_path(str(workflow.PAYLOADS))
    references, historical = prior.inherited_reference(payloads)
    full, restart = prior.reference_configuration()
    assert prior.p3_original_config('S').read_bytes() == full[0].read_bytes()
    assert SURFACE_LINE.search(full[0].read_bytes()), 'the standing S configuration enables the surface option'
    return payloads, references[0]['payload_hashes'], historical, full, restart


def scoped_receipts(label, build):
    """The passed scoped set of this build and its ZR2 2.3 census (no violation)."""
    folder = HERE / 'controls' / f'build{label}'
    scoped = folder / 'step1_scoped.json'
    E.require(scoped, build)
    census = folder / 'zr2_patch_key_census.json'
    record = cut.read(census)
    assert record['build'] == int(label) and record['passed'] and not record['scan']['violations'], census
    prefix = folder / 'prefix_identity.json'  # CO1 gate 1b (G2 / GQ strict identity, PORT1A: against QC1 build 696)
    identity = cut.read(prefix)
    assert identity['build'] == int(label) and identity['passed'], prefix
    return [scoped, census, prefix, HERE / 'check_prefix_identity.py']


def schedule_rows(records, rank):
    """One rank's schedule tokens of one event in stream order: (token, stage) with the normalization stage of the row
    for a core start, shift or focus row ('missing' when that row prints none; Codex QC1 pass 5, blocker 3) and None for
    a patch row (which prints no stage)."""
    own, tokens = str(rank), []
    for kind, row in records:
        if row.get('rank') != own:
            continue
        stage = row.get('stage', 'missing')
        if kind == 'NATIVE3D_LOCAL_CORE' and row.get('pass') == '1':
            tokens.append(('C', stage))
        elif kind == 'NATIVE3D_LOCAL_PATCH':
            tokens.append((f"P{row.get('pass')}", None))
        elif kind == 'NATIVE3D_LOCAL_SHIFT':
            tokens.append(({'lower': 'L', 'higher': 'H'}.get(row.get('direction'), f"?{row.get('direction')}"), stage))
        elif kind == 'NATIVE3D_LOCAL_FOCUS':
            tokens.append((f"F{row.get('round')}", stage))
    return tokens


def schedule_good(tokens):
    """The QC1 sequence once per core run, in order, r = the number of core-start markers >= 1; (Codex QC1 pass 4,
    blocker 5) run k starts at normalization stage k (0-based) and every staged row of the run has that stage."""
    names = [name for name, _ in tokens]
    repeats = names.count('C')
    if repeats < 1 or names != SCHEDULE * repeats:
        return repeats, False
    for run in range(repeats):
        chunk = tokens[run * len(SCHEDULE):(run + 1) * len(SCHEDULE)]
        if chunk[0][1] != str(run) or any(stage is not None and stage != str(run) for _, stage in chunk):
            return repeats, False
    return repeats, True


def frozen_stage_counts(text):
    """(Codex QC1 pass 11, blocker 3) Per event of a rank-0 stream (the text up to and including that event's final
    remesh summary of rank 0): the `Native3D frozen stages: count=` values inside it. An event must hold exactly one."""
    clean = rows_parser.PREFIX.sub('', text)
    ends = [match.end() for match in re.finditer(r'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=0 ', clean)]
    counts, start = [], 0
    for end in ends:
        counts.append([int(n) for n in re.findall(r'Native3D frozen stages: count=(\d+)', clean[start:end])])
        start = end
    return counts


def schedule(case):
    """Per rank and event: the ordered NATIVE3D_LOCAL_PATCH / NATIVE3D_LOCAL_SHIFT / NATIVE3D_LOCAL_FOCUS rows of the
    full run. A rank's event ends at its `NATIVE3D_TIMER_SUMMARY root=remesh boundary=final` row (CL9 parser). An event
    passes when its sequence is SCHEDULE repeated r >= 1 times."""
    texts, streams = rows_parser.read_ranks(case)
    stage_counts = frozen_stage_counts(texts[0])
    rows, failures = {}, []
    for rank in RANKS:
        complete, trailing = streams[rank]
        # (Codex QC1 pass 13, blocker 1; pass 14, blocker 1) a terminal rank log ends on a complete line; an
        # unterminated last line (a cut row of any kind) fails
        if not texts[rank].endswith('\n'):
            failures.append({'rank': rank, 'event': 'after 2', 'sequence': [texts[rank].rsplit('\n', 1)[-1][:80]],
                             'reason': 'the rank log does not end on a complete line'})
        # (Codex QC1 pass 12, blocker 3) no schedule row after the last event's final summary
        late = schedule_rows(trailing['records'], rank) + [token for extra in complete[2:]
                                                           for token in schedule_rows(extra['records'], rank)]
        if late:
            failures.append({'rank': rank, 'event': 'after 2', 'sequence': [name for name, _ in late],
                             'reason': 'schedule rows after the last event'})
        for event in (1, 2):
            if len(complete) < event:
                failures.append({'rank': rank, 'event': event, 'reason': 'event missing in the rank log'})
                continue
            tokens = schedule_rows(complete[event - 1]['records'], rank)
            repeats, good = schedule_good(tokens)
            sequence = [f'{name}@{stage}' if stage is not None else name for name, stage in tokens]
            rows.setdefault(str(rank), {})[str(event)] = {'sequence': sequence, 'core_runs': repeats, 'schedule': good}
            if not good:
                failures.append({'rank': rank, 'event': event, 'sequence': sequence,
                                 'reason': 'not the QC1 sequence ' + ' '.join(SCHEDULE)})
    for event in (1, 2):  # the core is collective: every rank runs it the same number of times in an event
        runs = {str(rank): rows.get(str(rank), {}).get(str(event), {}).get('core_runs') for rank in RANKS}
        if len(set(runs.values())) != 1:
            failures.append({'event': event, 'core_runs': runs, 'reason': 'ranks ran the core a different number of times'})
        inside = stage_counts[event - 1] if len(stage_counts) >= event else []
        reported = inside[0] if len(inside) == 1 else None  # exactly one count inside the event
        if reported is None or any(count != reported for count in runs.values()):
            failures.append({'event': event, 'core_runs': runs, 'frozen_stages': reported,
                             'reason': 'core runs differ from the reported normalization-stage count'})
    logs = {str(rank): path_pin(rows_parser.rank_log(case, rank)) for rank in RANKS
            if rows_parser.rank_log(case, rank).is_file()}
    return {'rows': rows, 'failures': failures, 'logs': logs, 'frozen_stage_counts': stage_counts}


def restart_schedule(restart_folder):
    """Report only: the schedule rows of the isolated restart (when it printed rank logs)."""
    logs = sorted(restart_folder.glob('**/rank_output/*/rank.*/stdout'))
    found = {}
    for path in logs:
        text = rows_parser.PREFIX.sub('', path.read_text(errors='replace'))
        found[str(path)] = {'patch_passes': re.findall(r'NATIVE3D_LOCAL_PATCH rank=\d+ pass=(\d+)', text),
                            'shifts': re.findall(r'NATIVE3D_LOCAL_SHIFT rank=\d+ stage=\d+ direction=(\w+)', text),
                            'focus': re.findall(r'NATIVE3D_LOCAL_FOCUS rank=\d+ stage=\d+ round=(\d+)', text)}
    return found


def rank_stdout(folder):
    """Exactly one stdout stream per rank 0-5 under `folder` (rank_output/<n>/rank.<r>/stdout), or a FailedCheck."""
    found = {}
    for path in sorted(folder.glob('**/rank_output/*/rank.*/stdout')):
        rank = int(path.parent.name.split('.')[1])
        if rank in found or rank not in RANKS:
            raise E.FailedCheck('result', {'field': 'rank streams', 'folder': str(folder), 'duplicate': str(path)})
        found[rank] = path
    if sorted(found) != list(RANKS):
        raise E.FailedCheck('result', {'field': 'rank streams', 'folder': str(folder), 'ranks': sorted(found)})
    return found


SUMMARY = re.compile(r'NATIVE3D_TIMER_SUMMARY\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')


def fixedstorage_rows(folder):
    """R10: every NATIVE3D_TIMER_SUMMARY record of each of the six rank streams under `folder` carries exactly one
    fixedstorage field, equal to 4120. The text is stamp-free (an mpirun stamp cannot hide a record) and each record is
    cut at the next NATIVE3D_ tag, so two records on one line are checked separately."""
    counted, bad = {}, []
    for rank, path in rank_stdout(folder).items():
        raw = path.read_text(errors='replace')
        if not raw.endswith('\n'):  # (Codex QC1 pass 15, blocker 2) a cut last line fails, in both runs
            bad.append({'rank': rank, 'reason': 'the rank log does not end on a complete line'})
        text = rows_parser.PREFIX.sub('', raw)
        records = [match.group(1) for line in text.splitlines() for match in SUMMARY.finditer(line)]
        counted[str(path)] = len(records)
        for record in records:
            values = re.findall(r'(?:^|\s)fixedstorage=(\S+)', record)
            if values != [FIXED_STORAGE]:
                bad.append({'rank': rank, 'stream': str(path), 'record': record[:160], 'values': values})
    return counted, bad


PATCH_RECORD = re.compile(r'NATIVE3D_LOCAL_PATCH\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')


def closure_counters(folder):
    """(Codex QC1 pass 5, blocker 4) The far-face rule summed over the closure-pass patch rows (pass 6) of the six rank
    streams under `folder`: far faces in accepted patches and patches refused by the excess bound."""
    totals = {'far_faces': 0, 'far_refused': 0, 'rows': 0}
    for path in rank_stdout(folder).values():
        text = rows_parser.PREFIX.sub('', path.read_text(errors='replace'))
        for line in text.splitlines():  # each tagged record separately (two records may share a line)
          for match in PATCH_RECORD.finditer(line):
            fields = dict(re.findall(r'(\w+)=(\S+)', match.group(1)))
            if fields.get('pass') != '6':
                continue
            totals['rows'] += 1
            totals['far_faces'] += int(fields.get('far_faces', 0))
            totals['far_refused'] += int(fields.get('far_refused', 0))
    return totals


def port1_counters(case):
    """Report only (PORT1A, no gate): per event, summed over the six ranks, the NATIVE3D_LOCAL_PORT1 counters (one row
    per rank and core run, pass 6) and the long_marked field of the NATIVE3D_LOCAL_FOCUS rows. Each rank's event ends
    at its final remesh summary (the CL9 parser, as `schedule`); a row counts only on the stream of its own rank."""
    _, streams = rows_parser.read_ranks(case)
    events = {}
    for event in (1, 2):
        totals = {'port1_rows': 0, **{key: 0 for key in PORT1_FIELDS}, 'focus_rows': 0, 'focus_long_marked': 0,
                  'port1_passes': [], 'missing_fields': 0}
        for rank in RANKS:
            complete, _ = streams[rank]
            if len(complete) < event:
                continue
            for kind, row in complete[event - 1]['records']:
                if row.get('rank') != str(rank):
                    continue
                if kind == 'NATIVE3D_LOCAL_PORT1':
                    totals['port1_rows'] += 1
                    if row.get('pass') is None:
                        totals['missing_fields'] += 1
                    else:
                        totals['port1_passes'].append(row.get('pass'))
                    for key in PORT1_FIELDS:
                        value = row.get(key)
                        if value is None or not value.isdigit():
                            totals['missing_fields'] += 1
                        else:
                            totals[key] += int(value)
                elif kind == 'NATIVE3D_LOCAL_FOCUS':
                    totals['focus_rows'] += 1
                    value = row.get('long_marked')
                    if value is None or not value.isdigit():
                        totals['missing_fields'] += 1
                    else:
                        totals['focus_long_marked'] += int(value)
        totals['port1_passes'] = sorted(set(totals['port1_passes']))
        events[str(event)] = totals
    return {'kind': 'report only (PORT1A; no coverage gate)', 'events': events}


def event_seconds(collection):
    return [event.get('native_seconds') for event in cut.read(collection)['events']]


def time_report(collection):
    """Report only: native seconds per event beside PC1, ZR1 (default NO), ZR2, CO2, QC1 and CL8 events 1-2 (not back
    to back)."""
    report = {'this_run': event_seconds(collection), 'limit_seconds': EVENT_LIMIT_SECONDS, 'references': {}}
    for name, parts in TIME_REPORTS.items():
        report['references'][name] = {part: {'seconds': event_seconds(tol2_build.from_base(path)),
                                             'collection': path_pin(path)} for part, path in parts.items()}
    cl8 = cut.read(tol2_build.from_base(CL8_REPORT))
    report['references']['CL8 (build 691, 4-event CL loop; events 1-2)'] = {
        'seconds': [event.get('native_seconds') for event in cl8['events'][:2]], 'report': path_pin(CL8_REPORT)}
    return report


def require_same(field, actual, expected):
    if actual != expected:
        raise E.FailedCheck('result', {'field': field, 'actual': actual, 'expected': expected})


def write_reference(label, build, first, second, paths):
    """The candidate ordinary S reference (two-run rule): written once, only from two passed runs with equal files.
    It becomes the reference only through adopt_reference.py, after every other PORT1A gate receipt has passed."""
    assert first['status'] == second['status'] == 'passed' and first['hashes'] == second['hashes']
    assert not CANDIDATE.exists(), CANDIDATE
    record = {
        'item': 'PORT1A', 'status': 'CANDIDATE', 'mode': 'S', 'build': int(label), 'binary_sha256': build['binary_sha256'],
        'test_binary_sha256': build['test_binary_sha256'], 'source_commit': build['source_commit'],
        'base': build['base'], 'order': path_pin(tol2_build.ORDER),
        'rule': 'ADAP_NATIVE_LOCAL_PATCH omitted (follows ADAP_NATIVE_LOCAL_SURFACE= YES); DEF1 legacy settings',
        'workflows': {'S': {'payload_hashes': second['hashes'], 'runs': [str(path) for path in paths],
                            'run_receipts': {str(path): sha(path) for path in paths}}},
        'previous_reference': 'QC1/accepted_reference.json',
        'previous_reference_scope': 'history for ordinary S (build 696); PC1 stays the reference of S with an explicit '
                                    'ADAP_NATIVE_LOCAL_PATCH= NO (QC1_PLAN.md section 4, unchanged by PORT1A)',
    }
    # (Codex QC1 pass 7, blocker 5) Published atomically: a temporary file in the same folder, then a rename.
    temporary = CANDIDATE.with_name(CANDIDATE.name + '.tmp')
    temporary.unlink(missing_ok=True)  # a partial temporary file of an interrupted write is replaced (Codex pass 9)
    legacy.write_json(temporary, record)
    os.replace(temporary, CANDIDATE)
    return record


def payloads_hold(summary):
    """(Codex QC1 pass 7, blocker 2) The six payload files of a G5 run still have their recorded digests (rehashed in
    the run's case folder, named by its authenticated run receipt)."""
    receipt = Path(summary['run']['path'])
    assert sha(receipt) == summary['run']['sha256'], receipt
    case = Path(json.loads(receipt.read_bytes())['case'])
    return len(summary['hashes']) == 6 and all(sha(case / name) == digest for name, digest in summary['hashes'].items())



def run(label, part):
    tol2_build.verify_order()
    build = tol2_build.verify_build(label)
    work = root(label, part)
    result = work / 'case_summary.json'
    if result.is_file():
        saved = cut.read(result)
        assert all(saved[key] == build[key] for key in E.FINGERPRINTS)
        assert saved['part'] == part
        E.check_pins(saved['pins'])
        # (Codex QC1 pass 6, blocker 4) An S2 interrupted after its summary and before the candidate: the candidate is
        # rebuilt from the authenticated S1 and S2 receipts.
        if part == 'S2' and saved['status'] == 'passed' and not CANDIDATE.exists():
            first_path = root(label, 'S1') / 'case_summary.json'
            first = E.require(first_path, build)
            E.check_pins(first['pins'])
            assert first['status'] == 'passed', first_path
            assert payloads_hold(first) and payloads_hold(saved), 'a G5 payload file changed or is missing'
            write_reference(label, build, first, saved, (first_path, result))
            print(f'PORT1A candidate S reference rebuilt on resume: {CANDIDATE}', flush=True)
        return saved['status']
    required = scoped_receipts(label, build)
    first = None
    if part == 'S2':
        first_path = root(label, 'S1') / 'case_summary.json'
        first = E.require(first_path, build)
        E.check_pins(first['pins'])
        assert first['status'] == 'passed', first_path
        required.append(first_path)

    payloads, expected, historical, full, restart_settings = reference()
    runtime_pins.verify()
    target = full_config(label, part)
    authenticate_cfg(full, part, target)
    time_sources = [tol2_build.from_base(path) for parts in TIME_REPORTS.values() for path in parts.values()]
    inputs = [SELF, tol2_build.ORDER, tol2_build.ORDER.with_suffix('.sha256'), tol2_build.SOURCE_CHECK,
              *runtime_pins.PINNED, CL9_CHECKS, *time_sources, tol2_build.from_base(CL8_REPORT),
              target, target.with_suffix('.derivation.json'), *required,
              *(path for path in prior.sources(DEF1 / 'build681', DEF1 / 'controls/build681/step1_scoped.json', historical)
                if DEF1 / 'build681' not in path.parents),
              *(target.parent / name for name in ('build_status.json', 'source_pins.json'))]
    work.mkdir(parents=True, exist_ok=True)
    summary = {key: build[key] for key in E.FINGERPRINTS}
    summary.update(status='passed', passed=True, part=part, mode='S', probe=0, patch_key='absent',
                   failure_kind=None, first_difference=None)
    evidence = {}
    try:
        with bound(label, part):
            launch = cut.run_gate

            def launch_when_idle(*args):
                tol2_build.require_no_reviewer()
                return launch(*args)

            with patch.object(cut, 'run_gate', launch_when_idle):
                path = E.run_trial(label, part, build, inputs, payloads)
            receipt = E.authenticate(path.parent, label, part, build, payloads)
        summary['run'] = path_pin(path)
        summary['collection'] = receipt['collection']
        evidence = E.full_pins(path, receipt)
        restart = Path(receipt['restart'])
        case = Path(receipt['case'])
        full_proof = authenticate_cfg(full, part, case / 'run.cfg', launch=True)
        restart_proof = authenticate_cfg(restart_settings, part, restart.parent / 'run.cfg', launch=True)
        for cfg in (case / 'run.cfg', restart.parent / 'run.cfg'):
            proof = cfg.with_suffix('.derivation.json')
            evidence[str(proof)] = sha(proof)
        assert cut.read(restart)['artifact_sha256']['run.cfg'] == restart_proof['derived_config']['sha256'], restart
        summary['legacy_configs'] = {'full': full_proof, 'isolated_restart': restart_proof}
        summary['hashes'] = receipt['hashes']
        # Report only: the FP3-E S meshes (already different since PC1).
        summary['historical_comparison'] = p3.compare_hashes(expected, receipt['hashes'])
        collection = Path(receipt['collection']['path'])
        summary['times'] = time_report(collection)
        for event, seconds in enumerate(summary['times']['this_run'], 1):
            if seconds is None or seconds > EVENT_LIMIT_SECONDS:
                raise E.FailedCheck('result', {'field': f'event {event} native seconds', 'actual': seconds,
                                               'limit': EVENT_LIMIT_SECONDS})
        # Report only: the ZR2 S reference (QC1 changed the mesh) and the QC1 S reference (PORT1A changes the mesh).
        summary['zr2_comparison'] = p3.compare_hashes(cut.read(tol2_build.from_base(ZR2_REFERENCE))['workflows']['S']
                                                      ['payload_hashes'], receipt['hashes'])
        summary['qc1_comparison'] = p3.compare_hashes(cut.read(tol2_build.from_base(QC1_REFERENCE))['workflows']['S']
                                                      ['payload_hashes'], receipt['hashes'])
        if first is not None:  # the QC1 gate 4: the two-run rule
            summary['comparison'] = p3.compare_hashes(first['hashes'], receipt['hashes'])
            if not summary['comparison']['equal']:
                raise E.FailedCheck('result', {'against': 'S1 (two-run rule)',
                                               **summary['comparison']['first_difference']})
        for name, folder in (('full', case), ('isolated_restart', restart.parent)):
            counted, bad = fixedstorage_rows(folder)
            summary.setdefault('fixedstorage', {})[name] = {'rows': counted, 'failures': bad[:5]}
            if not all(counted.values()) or bad:
                raise E.FailedCheck('result', {'field': f'fixedstorage={FIXED_STORAGE} ({name})',
                                               'streams': len(counted), 'failures': bad[:3]})
        far = closure_counters(case)
        summary['closure_counters'] = far
        # User decision 2026-12-04 (answer "2"): the far-face counts of G5 are a REPORT. The G5 event-1 input reaches
        # no far face (two QC1 S1 runs: 0 / 0); the rule is exercised by the QC1 code in the QC1 scratch replays,
        # sealed in QC1/scratch_counters.json (QS1/QS2: far_faces 5, far_refused 1). PORT1A keeps that decision.
        far['kind'] = 'report only (user decision 2026-12-04); coverage evidence: QC1/scratch_counters.json'
        # PORT1A report (no gate): the pass-6 split counters and the focus long_marked per event.
        summary['port1_counters'] = port1_counters(case)
        plan = schedule(case)
        summary['schedule'] = plan
        evidence.update({row['path']: row['sha256'] for row in plan['logs'].values()})
        summary['isolated_restart_schedule_report'] = restart_schedule(restart.parent)
        if plan['failures']:
            raise E.FailedCheck('result', {'field': 'QC1 schedule (ordered LOCAL_PATCH / LOCAL_SHIFT / LOCAL_FOCUS)',
                                           **plan['failures'][0], 'failures': len(plan['failures'])})
        reuse = proof_reuse(case)
        summary['proof_reuse'] = reuse
        if not any(row.get(2, 0) > 0 for row in reuse.values()):
            raise E.FailedCheck('result', {'field': 'event 2 proof_reused', 'rows': reuse})
        defer = phase_defer(case)
        summary['phase_defer'] = defer
        for event in (1, 2):
            if sum(sum(max(value, 0) for value in rows.get(event, [])) for rows in defer.values()) <= 0:
                raise E.FailedCheck('result', {'field': f'event {event} deferred rows', 'rows': defer})
        mobility, tolerance = mobility_and_tolerance(case)
        summary['mobility'] = mobility
        summary['tolerance_rows'] = tolerance
    except E.c3.WatchdogOpen as error:
        summary.update(status='OPEN', passed=False, failure_kind='helper_watchdog', first_difference=str(error))
    except E.FailedCheck as error:
        summary.update(status='FAILED', passed=False, failure_kind=error.kind, first_difference=error.first)

    for name in ('failed_attempt.json', 'full_watchdog.json', 'partial_collection.json', 'collection.json',
                 'contact_failure.json', 'restart_watchdog.json', 'fp3_restart_result_failure.json'):
        evidence.update({str(path): sha(path) for path in work.glob(f'**/{name}')})
    for path in work.glob('**/failed_attempt.json'):
        evidence.update({str(path.parent / name): digest for name, digest in cut.read(path)['artifacts'].items()})
    summary['pins'] = {str(path): sha(path) for path in inputs} | evidence
    workflow.sealed_write(result, summary)
    print(f'PORT1A {part} {summary["status"]}: {result}', flush=True)
    if part == 'S2' and summary['status'] == 'passed':
        record = write_reference(label, build, first, summary, (first_path, result))
        print(f'PORT1A candidate S reference written: {CANDIDATE} '
              f'({len(record["workflows"]["S"]["payload_hashes"])} files; adopt_reference.py adopts it).', flush=True)
    return summary['status']


# The standing FP4 / PC1 checks, copied unchanged from ZR1/run_full.py (proof reuse, phase deferral) and its
# report rows (curved mobility, tolerance rows).
def mobility_and_tolerance(case):
    from collect_fp3_full import PREFIX

    paths = sorted(case.glob('rank_output/*/rank.0/stdout'))
    assert len(paths) == 1, (case, paths)
    mobility, tolerance = [], []
    for line in paths[0].open(errors='replace'):
        line = PREFIX.sub('', line)
        if 'Native3D curved mobility:' in line:
            match = re.search(r'Native3D curved mobility: protected_edges=(\d+) corners=(\d+)', line)
            assert match, line
            mobility.append({'protected_edges': int(match[1]), 'corners': int(match[2])})
        if line.startswith('NATIVE3D_TOLERANCE '):
            tolerance.append(dict(re.findall(r'(\w+)=([^\s]+)', line)))
    return mobility, tolerance


def proof_reuse(case):
    """Per rank, the published-stage proof_reused of each event (design FP4 gate 4)."""
    result = {}
    for path in sorted(case.glob('rank_output/*/rank.*/stdout')):
        rank, event = path.parent.name, 0
        rows = {}
        for line in path.open(errors='replace'):
            for part in line.split('<stdout>:')[1:] or [line]:
                if part.startswith('NATIVE3D_GEOMETRY_CERTIFICATES '):
                    event += 1
                    found = re.search(r' proof_reused=(\d+)', part)
                    rows[event] = int(found.group(1)) if found else -1
        result[rank] = rows
    return result


def phase_defer(case):
    """Per rank and event, the deferred rows of each NATIVE3D_PHASE_DEFER row (design PC1 rev 5, §4 step 6).

    A rank's event ends with its NATIVE3D_GEOMETRY_CERTIFICATES row, so rows before the k-th one belong to event k."""
    result = {}
    for path in sorted(case.glob('rank_output/*/rank.*/stdout')):
        rank, event = path.parent.name, 1
        rows = {}
        for line in path.open(errors='replace'):
            for part in line.split('<stdout>:')[1:] or [line]:
                if part.startswith('NATIVE3D_GEOMETRY_CERTIFICATES '):
                    event += 1
                if part.startswith('NATIVE3D_PHASE_DEFER '):
                    found = re.search(r' deferred=(\d+)', part)
                    rows.setdefault(event, []).append(int(found.group(1)) if found else -1)
        result[rank] = rows
    return result


def port1_counters_replay(case):
    """Report only: the PORT1A counters of a frozen event-1 replay (one event per rank), summed over the six ranks."""
    _, streams = rows_parser.read_ranks(case)
    totals = {'port1_rows': 0, **{key: 0 for key in PORT1_FIELDS}, 'focus_long_marked': 0}
    for rank in RANKS:
        for event in streams[rank][0]:
            for kind, row in event['records']:
                if row.get('rank') != str(rank):
                    continue
                if kind == 'NATIVE3D_LOCAL_PORT1':
                    totals['port1_rows'] += 1
                    for key in PORT1_FIELDS:
                        totals[key] += int(row.get(key, 0))
                elif kind == 'NATIVE3D_LOCAL_FOCUS':
                    totals['focus_long_marked'] += int(row.get('long_marked', 0))
    return totals


def port1_synthetic_check():
    """Synthetic six-rank, two-event streams with the PORT1A rows (stamped as mpirun writes them): the QC1 schedule
    passes on every rank-event and the PORT1A counters are summed per event; a PORT1 row of another rank and the
    rows after the last event are not counted. Returns a short text for the self-check line."""
    stamp = 'Sat Dec  5 23:00:00 2026<stdout>:'
    with TemporaryDirectory(prefix='port1a-rows-') as temp:
        case = Path(temp)
        for rank in RANKS:
            lines = []
            for event in (1, 2):
                for token in SCHEDULE:
                    if token == 'C':
                        lines.append(f'NATIVE3D_LOCAL_CORE rank={rank} stage=0 pass=1 applicable=1')
                    elif token == 'P6':
                        patch = f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=0 far_refused=0'
                        port1 = (f'NATIVE3D_LOCAL_PORT1 rank={rank} stage=0 pass=6 split_tried=7 split_done=3 '
                                 'left_physical=1 left_border=1 left_blocked=1 left_refused=4 spoke=2 positivity=1 '
                                 'split_other=1')
                        # event 1: two rows on two lines; event 2: both records on one line
                        lines.extend([patch, port1] if event == 1 else [f'{patch} {port1}'])
                    elif token[0] == 'P':
                        lines.append(f'NATIVE3D_LOCAL_PATCH rank={rank} pass={token[1:]} far_faces=0 far_refused=0')
                    elif token in ('L', 'H'):
                        direction = 'lower' if token == 'L' else 'higher'
                        lines.append(f'NATIVE3D_LOCAL_SHIFT rank={rank} stage=0 direction={direction} sent=1')
                    else:
                        lines.append(f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round={token[1:]} bad=2 pull=3 '
                                     f'long_marked=5 border_points=1 sent=1 received=1 cells_after=9 seconds=0.1')
                if rank == 0:
                    lines.append('Native3D frozen stages: count=1')
                lines.append(f'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank={rank} root_seconds=1 '
                             'fixedstorage=4120')
            # a PORT1 row printed on this stream for another rank is not counted
            lines.insert(1, f'NATIVE3D_LOCAL_PORT1 rank={(rank + 1) % 6} stage=0 pass=6 split_tried=100 split_done=100')
            stream = rows_parser.rank_log(case, rank)
            stream.parent.mkdir(parents=True)
            stream.write_text(''.join(f'{stamp}{line}\n' for line in lines))
        found = schedule(case)
        assert not found['failures'], found['failures'][:2]
        assert all(row['core_runs'] == 1 and row['schedule'] for ranks in found['rows'].values()
                   for row in ranks.values())
        counters = port1_counters(case)['events']
        for event in ('1', '2'):
            row = counters[event]
            assert row['port1_rows'] == 6 and row['port1_passes'] == ['6'] and row['missing_fields'] == 0, row
            assert (row['split_tried'], row['split_done'], row['left_refused'], row['split_other']) == (42, 18, 24, 6)
            assert row['focus_rows'] == 12 and row['focus_long_marked'] == 60, row
        assert closure_counters(case) == {'far_faces': 0, 'far_refused': 0, 'rows': 12}
        # a focus row without long_marked is counted as a missing field (report), never as zero silently
        stream = rows_parser.rank_log(case, 0)
        stream.write_text(stream.read_text().replace(' long_marked=5', '', 1))
        assert port1_counters(case)['events']['1']['missing_fields'] == 1
        assert not schedule(case)['failures']
    return 'event 1/2: PORT1 rows 6, split_tried 42, split_done 18, focus long_marked 60'


def self_check(label):
    tol2_build.verify_order()
    runtime_pins.self_check()
    assert legacy.derived is ORIGINAL_DERIVED
    _, _, _, full, restart_settings = reference()
    with TemporaryDirectory(prefix='zr2-full-') as temp:
        base_dir = Path(temp)
        for part in PARTS:
            config = base_dir / f'{part}.cfg'
            record = authenticate_cfg(full, part, config)
            assert record['replacement'] is None and record['inserted_lines'] == ['ADAP_NORM= 1.0']
            data = config.read_bytes()
            assert PATCH_KEY not in data and SURFACE_LINE.search(data)
            restart, _ = derive(restart_settings[0].read_bytes(), part)
            assert SCALAR in restart and PATCH_KEY not in restart
            for retry in (False, True):
                work = base_dir / f'{part}-{retry}'
                work.mkdir()
                with bound(label, part, config):
                    p3.campaign(part, [SELF], retry)['prepare'](work, label, tol2_build.BASE_BUILD, config)
                    p3.verify_generated(work, part, label, retry)
                module = runpy.run_path(str(work / f'run_restart{label}.py'))
                source = module['runner_context']().load_base().retargeted_source()
                compile(source, '<ZR2 restart worker>', 'exec')
                full_source = (work / 'full_controller.py').read_text()
                validator = runpy.run_path(str(work / f'validate_restart{label}.py'))['context']()[2]
                for text in (full_source, source, validator):
                    assert runtime_pins.OLD not in text and text.count(runtime_pins.NEW) == 1
                assert full_source.count(str(runtime_pins.RECORD)) == 2 and runtime_pins.RECORD_NAME in source
                marker = 'config = (SOURCE / "run.cfg").read_text()'
                start = source.index(marker)
                derive_restart = source[start:source.index('FOLDER.mkdir()', start)]
                guard_start = source.index('from pathlib import Path\nexpected_restart', start)
                guard = source[guard_start:source.index('(FOLDER / "run.cfg").write_text(config)', guard_start)]
                scope = {'SOURCE': config.parent}
                target_config = config.parent / 'run.cfg'
                target_config.write_bytes(config.read_bytes())
                exec(compile(derive_restart + guard, '<ZR2 restart derivation>', 'exec'), scope)
                assert scope['config'].encode() == restart
    print('PORT1A S1/S2 full/restart derivations authenticated offline (patch key absent, surface option on).')
    # The schedule gate on committed-run logs: the ZR2 S1 run (ZR1 sequence, no closure) fails on every rank-event; a
    # synthetic QC1 run passes; a misplaced focus round, a missing round, an extra pass and a wrong order fail.
    zr2_case = ZR2 / 'G5/build693/S1/trial1/full693_run1'
    old = schedule(zr2_case)
    assert len([row for row in old['failures'] if 'sequence' in row]) == 12, old['failures'][:2]
    assert all(not any(token.startswith('F') for token in row['sequence']) for row in old['failures'] if 'sequence' in row)
    assert old['frozen_stage_counts'] == [[1], [1]], old['frozen_stage_counts']
    final = 'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=0 root_seconds=1\n'
    count = 'Native3D frozen stages: count=1\n'
    assert frozen_stage_counts(count + final + count + final) == [[1], [1]]
    assert frozen_stage_counts(count + count + final + final) == [[1, 1], []]  # both counts in event 1
    staged = lambda names, stage='0': [(name, None if name[0] == 'P' else stage) for name in names]
    assert schedule_good(staged(SCHEDULE) + staged(SCHEDULE, '1')) == (2, True)
    assert not schedule_good(staged(SCHEDULE) * 2)[1]  # the second run must be stage 1
    mixed = staged(SCHEDULE)
    mixed[10] = ('F0', '1')  # a focus row of another stage inside a stage-0 run
    assert not schedule_good(mixed)[1]
    unstaged = staged(SCHEDULE)
    unstaged[10] = ('F0', 'missing')  # a focus row without its stage field
    assert not schedule_good(unstaged)[1]
    assert schedule_good(schedule_rows([('NATIVE3D_LOCAL_FOCUS', {'rank': '1', 'round': '0'})], 1)) == (0, False)
    assert schedule_rows([('NATIVE3D_LOCAL_FOCUS', {'rank': '1', 'round': '0'})], 1) == [('F0', 'missing')]
    broken = [SCHEDULE[:9] + ['F0'] + SCHEDULE[9:10] + ['F1'] + SCHEDULE[12:],  # a focus round before pass 5
              SCHEDULE[:11] + SCHEDULE[12:],                                 # one focus round missing
              SCHEDULE + ['P6'],                                             # an extra pass
              SCHEDULE[:10] + ['F1', 'F0'] + SCHEDULE[12:],                  # rounds out of order
              [token for token in SCHEDULE if token[0] != 'F'],              # the ZR1 sequence plus pass 6
              SCHEDULE + SCHEDULE[1:]]                                       # a second run without its start row
    for tokens in broken:
        assert not schedule_good(staged(tokens))[1], tokens
    records = [('NATIVE3D_LOCAL_CORE', {'rank': '3', 'stage': '0', 'pass': '1'}) if token == 'C' else
               ('NATIVE3D_LOCAL_PATCH', {'rank': '3', 'pass': token[1]}) if token[0] == 'P' else
               ('NATIVE3D_LOCAL_FOCUS', {'rank': '3', 'stage': '0', 'round': token[1]}) if token[0] == 'F' else
               ('NATIVE3D_LOCAL_SHIFT', {'rank': '3', 'stage': '0', 'direction': {'L': 'lower', 'H': 'higher'}[token]})
               for token in SCHEDULE] + [('NATIVE3D_LOCAL_FOCUS', {'rank': '2', 'round': '0'})]
    assert schedule_good(schedule_rows(records, 3)) == (1, True) and not schedule_good(schedule_rows(records, 2))[1]
    # PORT1A: the new rows do not disturb the schedule parser. A synthetic stream of every rank with the QC1 sequence,
    # each focus row carrying long_marked right after pull, and the NATIVE3D_LOCAL_PORT1 row right after the pass-6
    # patch row (alone on its line, and also sharing the line with the patch row): the schedule passes on every rank,
    # and the PORT1A counters are read per event.
    synthetic = port1_synthetic_check()
    # A real QC1 run (build 696, no PORT1 row, focus rows without long_marked): the schedule passes on every rank-event.
    qc1_case = QC1_G5 / 'S1/trial1/full696_run1'
    real = None
    if rows_parser.rank_log(qc1_case, 0).is_file():
        real = schedule(qc1_case)
        assert not real['failures'], real['failures'][:2]
        counters = port1_counters(qc1_case)['events']
        assert all(row['port1_rows'] == 0 and row['focus_rows'] > 0 and row['missing_fields'] == row['focus_rows']
                   for row in counters.values()), counters
    # The QC1 scratch replays of the QC1 staged code: their far-face counters are sealed in the committed
    # QC1/scratch_counters.json (Codex QC1 pass 8, blocker 4); read-only here (a parser self-check of the far-face
    # report, which PORT1A keeps as a report); when the QC1 replay folders are present they are re-derived.
    sealed = json.loads(tol2_build.from_base(QC1 / 'scratch_counters.json').read_text())['replays']
    for label, entry in sealed.items():
        far = entry['counters']
        assert far['rows'] >= 6 and far['far_faces'] >= 1 and far['far_refused'] >= 1, (label, far)
        if (QC1 / f'run_{label}').is_dir():
            assert closure_counters(QC1 / f'run_{label}') == far, label
    assert closure_counters(zr2_case) == {'far_faces': 0, 'far_refused': 0, 'rows': 0}
    # The PORT1A scratch replays (PS1, PS2 of the staged code), when present: report only, printed.
    scratch = {label: port1_counters_replay(HERE / f'run_{label}') for label in ('PS1', 'PS2')
               if (HERE / f'run_{label}').is_dir()}
    with TemporaryDirectory(prefix='port1a-far-') as temp:  # two pass-6 records on one line keep their own fields
        base_dir = Path(temp)
        for rank in RANKS:
            stream = base_dir / 'rank_output/1' / f'rank.{rank}' / 'stdout'
            stream.parent.mkdir(parents=True)
            stream.write_text(f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=5 far_refused=1 '
                              f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=0 far_refused=0\n')
        assert closure_counters(base_dir) == {'far_faces': 30, 'far_refused': 6, 'rows': 12}
    counted, bad = fixedstorage_rows(zr2_case)
    assert len(counted) == 6 and all(counted.values()) and not bad, (len(counted), bad[:2])
    with TemporaryDirectory(prefix='port1a-storage-') as temp:  # the two pass-2 false passes now fail
        base_dir = Path(temp)
        line = 'NATIVE3D_TIMER_SUMMARY rank=0 root=remesh fixedstorage=4120 NATIVE3D_TIMER_SUMMARY rank=0 fixedstorage=9000'
        for rank in RANKS:
            stream = base_dir / 'rank_output/1' / f'rank.{rank}' / 'stdout'
            stream.parent.mkdir(parents=True)
            stream.write_text(line + '\n')
        assert len(fixedstorage_rows(base_dir)[1]) == 6
        (base_dir / 'rank_output/1/rank.3/stdout').unlink()
        try:
            fixedstorage_rows(base_dir)
            raise AssertionError('five streams must fail')
        except E.FailedCheck:
            pass
    print(f'Schedule gate: ZR2 S1 (no closure) fails on all {len(old["failures"])} rank-events; the synthetic QC1 '
          f'sequence passes, {len(broken)} broken ones fail; with the PORT1A rows the synthetic stream still passes '
          f'({synthetic}); the QC1 build-696 S1 run passes on every rank-event: '
          f'{"not on disk" if real is None else "yes"}. fixedstorage gate: ZR2 S1 '
          f'{sum(counted.values())} summary rows in {len(counted)} streams, all {FIXED_STORAGE}.')
    for label, counters in scratch.items():
        print(f'PORT1A scratch replay {label} (report): ' + '; '.join(
            f'{key}={value}' for key, value in counters.items()))
    times = time_report(ZR1 / 'G5/build692/S1/trial1/collection.json')
    print('Time report sources authenticated: ' + '; '.join(
        f'{name}: ' + (', '.join(f'{part} {[round(s, 1) for s in row["seconds"]]}' for part, row in entry.items())
                       if 'seconds' not in entry else str([round(s, 1) for s in entry['seconds']]))
        for name, entry in times['references'].items()) + '.')
    assert not CANDIDATE.exists() or cut.read(CANDIDATE)['item'] == 'PORT1A', CANDIDATE
    print(f'Candidate record: {CANDIDATE} exists: {CANDIDATE.exists()} (written only after a passed S2 equal to S1).')

if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    parser.add_argument('part', choices=PARTS, nargs='?')
    parser.add_argument('--worker', action='store_true')
    parser.add_argument('--retry-full', action='store_true')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check(args.label)
    elif not args.part:
        parser.error('choose a workflow')
    elif args.worker:
        with bound(args.label, args.part):
            p3.launch_child(args.label, args.part, 1, args.retry_full)
    else:
        assert args.label == tol2_build.LABEL, f'PORT1A runs G5 on build{tol2_build.LABEL}'
        raise SystemExit({'passed': 0, 'FAILED': 1, 'OPEN': 75}[run(args.label, args.part)])
