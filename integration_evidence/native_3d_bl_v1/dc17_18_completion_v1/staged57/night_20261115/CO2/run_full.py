"""CO2 gate 2 (CO2_PLAN.md section 4) = CO1/run_full.py with the labels changed (build 695). ZR2 build 693 stays the
S reference in force (CO1 build 694 reproduced its files and rows). CO1 text follows.

CO1 gate 2 (CO1_PLAN.md section 4): the standing S workflow with the ZR2 default (ADAP_NATIVE_LOCAL_PATCH absent),
with the FULL standing G5 checks and its isolated restart (ZR2/run_full.py, unchanged except as listed).

CO1 is an identical-results item. Gates added to ZR2's checks:
- the six files equal the ordinary S reference in force (ZR2/accepted_reference.json, build 693);
- every printed row of both events and of the isolated restart equals the ZR2 build-693 run of the same part, in
  stream order per rank and event (compare_rows_strict.py: every field exact except measurement names and the frozen
  clock columns); the ZR2 receipt and the six rank streams of each case it reads must match their sealed pins.
Kept from ZR2: no patch key in the derived configurations, the ZR1 schedule on every rank of both events, 5400 s per
event, the FP4 / PC1 standing rows. Removed: the S2 = S1 rule and the writing of a new reference (CO1 changes no
file). One part (S1) is the gate; S2 is allowed and gated the same way. Times are a report (ZR2 build 693 added).
"""

from argparse import ArgumentParser
import hashlib
import json
from contextlib import contextmanager
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

import build_fp3 as tol2_build  # the CO2 build module; the inherited name keeps the ZR1 text comparable

HERE, DEF1, NIGHT = tol2_build.HERE, tol2_build.DEF1, tol2_build.NIGHT
ZR1, PC1 = tol2_build.ZR1, tol2_build.PC1
SELF = Path(__file__).resolve()
PARTS = ('S1', 'S2')
SCALAR = b'ADAP_HAUSD= 1E-4'
PATCH_KEY = rb'ADAP_NATIVE_LOCAL_PATCH'
SURFACE_LINE = re.compile(rb'(?m)^ADAP_NATIVE_LOCAL_SURFACE= YES\r?$')
EVENT_LIMIT_SECONDS = 5400.0
SCHEDULE_PASSES = ['1', '2', '3', '4', '5']
SCHEDULE_SHIFTS = ['lower', 'higher', 'lower', 'higher']
RANKS = tuple(range(6))
ZR2 = tol2_build.ZR2
ZR2_REFERENCE = ZR2 / 'accepted_reference.json'
ZR2_G5 = ZR2 / 'G5' / 'build693'
CL9_CHECKS = NIGHT / 'CL9' / 'cap_checks.py'
TIME_REPORTS = {
    'PC1 (build 691, S reference before ZR2)': {part: PC1 / 'G5/build691' / part / 'trial1/collection.json'
                                                for part in PARTS},
    'ZR1 (build 692, default NO)': {part: ZR1 / 'G5/build692' / part / 'trial1/collection.json' for part in PARTS},
    'ZR2 (build 693, S reference in force)': {part: ZR2 / 'G5/build693' / part / 'trial1/collection.json'
                                              for part in PARTS},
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
tol2_build.from_base(ZR1 / 'compare_rows.py')  # the parser the strict comparator reuses, authenticated at the base
compare_rows = load_by_path('co1_compare_rows_strict', HERE / 'compare_rows_strict.py')
PARSER = compare_rows.ROWS['PARSER']
# The strict comparator, its frozen clock-field evidence and the inherited ZR1 / N22 / N11 / N8 / N4 parsers it runs.
ROW_TOOLS = tuple(Path(name).resolve() for name in (
    compare_rows.__file__, HERE / 'clock_fields_learned.json', ZR1 / 'compare_rows.py', NIGHT / 'N22/compare_prefix.py',
    NIGHT / 'N11/section6_8_preparation/drafts/compare_timer_census_delta_69.py', PARSER.__file__, PARSER.N4.__file__))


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
    prefix = folder / 'prefix_identity.json'  # CO1 gate 1b (G2 / GQ strict identity against ZR2 build 693)
    identity = cut.read(prefix)
    assert identity['build'] == int(label) and identity['passed'], prefix
    return [scoped, census, prefix, HERE / 'check_prefix_identity.py']


def schedule(case):
    """Per rank and event: the NATIVE3D_LOCAL_PATCH passes and NATIVE3D_LOCAL_SHIFT directions of the full run.
    A rank's event ends at its `NATIVE3D_TIMER_SUMMARY root=remesh boundary=final` row (CL9 parser). An event passes
    when both lists are the ZR1 schedule repeated r >= 1 times with the same r (r = core runs in that event)."""
    _, streams = rows_parser.read_ranks(case)
    rows, failures = {}, []
    for rank in RANKS:
        complete, _ = streams[rank]
        for event in (1, 2):
            if len(complete) < event:
                failures.append({'rank': rank, 'event': event, 'reason': 'event missing in the rank log'})
                continue
            summary = rows_parser.rank_summary(complete[event - 1], rank)
            passes, shifts = summary['patch_passes'], summary['shift_directions']
            repeats = len(passes) // len(SCHEDULE_PASSES)
            good = (repeats >= 1 and passes == SCHEDULE_PASSES * repeats and shifts == SCHEDULE_SHIFTS * repeats)
            rows.setdefault(str(rank), {})[str(event)] = {'passes': passes, 'shifts': shifts, 'core_runs': repeats,
                                                         'schedule': good}
            if not good:
                failures.append({'rank': rank, 'event': event, 'passes': passes, 'shifts': shifts,
                                 'reason': 'not the ZR1 schedule (passes 1-5; shifts lower, higher, lower, higher)'})
    logs = {str(rank): path_pin(rows_parser.rank_log(case, rank)) for rank in RANKS
            if rows_parser.rank_log(case, rank).is_file()}
    return {'rows': rows, 'failures': failures, 'logs': logs}


def restart_schedule(restart_folder):
    """Report only: the schedule rows of the isolated restart (when it printed rank logs)."""
    logs = sorted(restart_folder.glob('**/rank_output/*/rank.*/stdout'))
    found = {}
    for path in logs:
        text = rows_parser.PREFIX.sub('', path.read_text(errors='replace'))
        found[str(path)] = {'patch_passes': re.findall(r'NATIVE3D_LOCAL_PATCH rank=\d+ pass=(\d+)', text),
                            'shifts': re.findall(r'NATIVE3D_LOCAL_SHIFT rank=\d+ stage=\d+ direction=(\w+)', text)}
    return found


def event_seconds(collection):
    return [event.get('native_seconds') for event in cut.read(collection)['events']]


def time_report(collection):
    """Report only: native seconds per event beside PC1, ZR1 (default NO) and CL8 events 1-2 (not back to back)."""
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


def zr2_reference():
    """The S reference in force (ZR2, build 693) and the ZR2 run folders that made it, authenticated at the CO1 base."""
    accepted = cut.read(tol2_build.from_base(ZR2_REFERENCE))
    assert accepted['item'] == 'ZR2' and accepted['build'] == 693 and accepted['status'] == 'ACCEPTED', ZR2_REFERENCE
    entry = accepted['workflows']['S']
    expected = entry['payload_hashes']
    runs, read_pins, streams = {}, {}, {}
    for part in PARTS:
        summary_path = ZR2_G5 / part / 'case_summary.json'
        assert str(summary_path) in entry['runs'], summary_path
        summary = cut.read(tol2_build.from_base(summary_path))
        assert summary['status'] == 'passed' and summary['hashes'] == expected, summary_path
        runs[part] = summary_path
        pins, streams[part] = reference_read_pins(summary)
        read_pins.update(pins)
    return expected, runs, read_pins, streams


def reference_read_pins(summary):
    """(Codex CO1-03) Every file the row comparator reads from a ZR2 run (its run receipt and the rank stdout streams
    of the full case and the isolated restart) must be pinned in that run's sealed summary and unchanged now."""
    pins = summary['pins']
    receipt = Path(summary['run']['path'])
    # (Codex CO1 pass 4, blocker 1) The case folders come from the exact receipt bytes that pass the hash check; no
    # other receipt or summary in a folder is consulted.
    data = receipt.read_bytes()
    assert pins.get(str(receipt)) == summary['run']['sha256'] == hashlib.sha256(data).hexdigest(), receipt
    streams = case_streams(json.loads(data))
    checked = {}
    for path in [receipt, *streams['full'].values(), *streams['restart'].values()]:
        assert str(path) in pins and sha(path) == pins[str(path)], path
        checked[str(path)] = pins[str(path)]
    # These exact maps are what the comparator reads (no second lookup; Codex CO1 pass 3, blocker 1).
    return checked, streams


def case_streams(run_receipt):
    """The six rank streams of the full case and of the isolated restart named by one run receipt (its `case` and
    `restart` keys), resolved by the comparator's own resolver."""
    full, restart = Path(run_receipt['case']), Path(run_receipt['restart']).parent
    assert full.is_dir() and restart.is_dir() and full != restart, (full, restart)
    return {'full': compare_rows.rank_streams(full), 'restart': compare_rows.rank_streams(restart)}


def row_identity(part, candidate, reference_streams, evidence):
    """The rows of the full run AND of the isolated restart equal those of the ZR2 run of the same part, in order per
    rank and event, under the strict comparator (compare_rows_strict.py; Codex CO1 pass 2, blocker 2).
    `candidate` and `reference_streams` are the authenticated stream maps of the two runs."""
    # The candidate streams come from the receipt returned by E.authenticate (`candidate`); each is pinned in the CO1
    # evidence (an existing pin must hold) before the comparison reads it.
    for stream in [*candidate['full'].values(), *candidate['restart'].values()]:
        digest = sha(stream)
        assert evidence.setdefault(str(stream), digest) == digest, stream
    results = [compare_rows.compare_streams(label, reference_streams[key], candidate[key])
               for key, label in (('full', 'full run'), ('restart', 'isolated restart'))]
    record = {'reference': str(ZR2_G5 / part), 'comparator': 'compare_rows_strict.py'}
    for name, row in zip(('full', 'isolated_restart'), results):
        record[name] = {key: row.get(key) for key in ('identical', 'first_difference', 'ranks', 'differences')}
    for row in results:
        if not row['identical']:
            raise E.FailedCheck('result', {'field': f"CO2 rows against ZR2 {part} ({row['label']})",
                                           **row['first_difference']})
    return record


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
        return saved['status']
    required = scoped_receipts(label, build)
    zr2_expected, zr2_runs, zr2_read_pins, zr2_streams = zr2_reference()

    payloads, expected, historical, full, restart_settings = reference()
    runtime_pins.verify()
    target = full_config(label, part)
    authenticate_cfg(full, part, target)
    time_sources = [tol2_build.from_base(path) for parts in TIME_REPORTS.values() for path in parts.values()]
    inputs = [SELF, tol2_build.ORDER, tol2_build.ORDER.with_suffix('.sha256'), tol2_build.SOURCE_CHECK,
              *runtime_pins.PINNED, CL9_CHECKS, *time_sources, tol2_build.from_base(CL8_REPORT),
              *ROW_TOOLS, ZR2_REFERENCE, *zr2_runs.values(),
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
        # CO1 gate 2: the six files equal the S reference in force (ZR2), and every row equals the ZR2 run.
        summary['zr2_comparison'] = p3.compare_hashes(zr2_expected, receipt['hashes'])
        if not summary['zr2_comparison']['equal']:
            raise E.FailedCheck('result', {'against': 'ZR2 S reference',
                                           **summary['zr2_comparison']['first_difference']})
        summary['row_identity'] = row_identity(part, case_streams(receipt), zr2_streams[part], evidence)
        plan = schedule(case)
        summary['schedule'] = plan
        evidence.update({row['path']: row['sha256'] for row in plan['logs'].values()})
        summary['isolated_restart_schedule_report'] = restart_schedule(restart.parent)
        if plan['failures']:
            raise E.FailedCheck('result', {'field': 'ZR1 schedule (NATIVE3D_LOCAL_PATCH / NATIVE3D_LOCAL_SHIFT)',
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
    summary['pins'] = {str(path): sha(path) for path in inputs} | evidence | zr2_read_pins
    workflow.sealed_write(result, summary)
    print(f'CO2 {part} {summary["status"]}: {result}', flush=True)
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
    print('CO2 S1/S2 full/restart derivations authenticated offline (patch key absent, surface option on).')
    # The schedule gate on committed-run logs: CL9 (YES) passes events 1-2, ZR1 S1 (default NO) fails.
    cl9 = schedule(NIGHT / 'CL9' / 'run')
    assert not cl9['failures'], cl9['failures'][:2]
    zr1_case = ZR1 / 'G5/build692/S1/trial1/full692_run1'
    if zr1_case.is_dir():
        no = schedule(zr1_case)
        assert len(no['failures']) == 12 and all(row['passes'] == [] for row in no['failures']), no['failures'][:2]
        print(f'Schedule gate: CL9 run passes on 6 ranks x 2 events; ZR1 S1 (NO) fails on all '
              f'{len(no["failures"])} rank-events (passes [], shifts {no["failures"][0]["shifts"]}).')
    times = time_report(ZR1 / 'G5/build692/S1/trial1/collection.json')
    print('Time report sources authenticated: ' + '; '.join(
        f'{name}: ' + (', '.join(f'{part} {[round(s, 1) for s in row["seconds"]]}' for part, row in entry.items())
                       if 'seconds' not in entry else str([round(s, 1) for s in entry['seconds']]))
        for name, entry in times['references'].items()) + '.')
    expected, runs, read_pins, streams = zr2_reference()
    print(f'S reference in force: {ZR2_REFERENCE} ({len(expected)} files; runs {sorted(runs)}; '
          f'{len(read_pins)} comparator inputs pinned and unchanged).')
    compare_rows.self_check()
    # The row gate on committed runs: ZR2 S1 against ZR2 S2 (same binary, same files) is identical (strict).
    for key in ('full', 'restart'):
        row = compare_rows.compare_streams(key, streams['S1'][key], streams['S2'][key])
        assert row['identical'], row.get('first_difference')
    print('Row gate self-test: ZR2 S2 rows equal ZR2 S1 rows under the strict comparator (full run and restart).')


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
        assert args.label == tol2_build.LABEL, f'CO2 runs G5 on build{tol2_build.LABEL}'
        raise SystemExit({'passed': 0, 'FAILED': 1, 'OPEN': 75}[run(args.label, args.part)])
