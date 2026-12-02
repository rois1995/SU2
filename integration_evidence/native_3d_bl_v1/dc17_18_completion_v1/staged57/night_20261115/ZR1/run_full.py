"""ZR1 gate 4: run and authenticate the two same-binary standing S workflows with the default
ADAP_NATIVE_LOCAL_PATCH= NO (PC1/run_full.py pattern; S2 must equal S1).

Added to PC1's checks (ZR1_PLAN.md section 4, item 4): the six payload files of each run must equal the S reference
in force (PC1/accepted_reference.json workflows.S.payload_hashes), and (ZR1-27) every rank's printed integer rows,
modelled-byte rows, timer calls of every operation (communication included) and collective/election counters of
both events must equal those of the PC1 run of the same part (compare_rows.py; the isolated restart rows are a
report). Elapsed seconds and RSS stay under the standing gates only.
"""

from argparse import ArgumentParser
import ast
from contextlib import contextmanager
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

import build_fp3 as tol2_build  # the ZR1 build module; the inherited name keeps the PC1 text comparable
import compare_rows
import runtime_pins  # the runtime-library manifest in force since 2026-12-02 (libudev1 update)

HERE, DEF1 = tol2_build.HERE, tol2_build.DEF1
PC1 = tol2_build.PC1
PC1_REFERENCE = PC1 / 'accepted_reference.json'
PC1_G5 = PC1 / 'G5' / 'build691'
PATCH_KEY = rb'ADAP_NATIVE_LOCAL_PATCH'
# The row comparator and the inherited N22 / N11 / N8 / N4 parsers it executes.
ROW_TOOLS = tuple(Path(name).resolve() for name in (
    compare_rows.__file__, compare_rows.NIGHT / 'N22/compare_prefix.py',
    compare_rows.NIGHT / 'N11/section6_8_preparation/drafts/compare_timer_census_delta_69.py',
    compare_rows.PARSER.__file__, compare_rows.PARSER.N4.__file__))

SELF = Path(__file__).resolve()
PARTS = ('S1', 'S2')
SCALAR = b'ADAP_HAUSD= 1E-4'
EQUAL = b'ADAP_HAUSD= (WING3D, 1E-4, SYMMETRY, 1E-4, FARFIELD, 1E-4)'


def load_def1():
    path = tol2_build.from_base(DEF1 / 'run_full.py')
    spec = spec_from_file_location('zr1_inherited_def1_full', path)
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


def bound_core(part, retry=False):
    """The generated full controller pins the runtime manifest in force (runtime_pins.py) instead of the sealed one."""
    return runtime_pins.bind_controller(inherited_core(part, retry))


def derive(original, part):
    # Both ZR1 runs use the scalar standing configuration of PC1 and the default ADAP_NATIVE_LOCAL_PATCH= NO
    # (the key is absent, so the shipped default applies).
    data, inserted = prior.derived(original)
    assert len(re.findall(rb'(?m)^' + SCALAR + rb'(?=\r?$)', data)) == 1
    assert PATCH_KEY not in data
    if False:
        data = re.sub(rb'(?m)^' + SCALAR + rb'(?=\r?$)', EQUAL, data, count=1)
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
              'inserted_lines': inserted, 'replacement': None,
              'derived_config': path_pin(target)}
    if launch:
        record['launch_metadata'] = path_pin(metadata)
    legacy.write_json(target.with_suffix('.derivation.json'), record)
    return record


def full_config(label, part):
    return HERE / f'build{label}' / f'{part}_S.cfg'


def bound_restart(part, name, label, build_dir):
    template, source = prior.bound_restart(part, name, label, build_dir)
    if True:
        return template, runtime_pins.bind_restart(name, source)
    reference = prior.reference_configuration()[1][0]
    data, _ = derive(reference.read_bytes(), part)
    scalar, _ = derive(reference.read_bytes(), 'scalar')
    # The worker derives its restart from the full run, which already carries the equal list.
    prefix = '            legacy_guard = '
    assignment, = [line for line in source.splitlines() if line.startswith(prefix)]
    guard = ast.literal_eval(assignment.removeprefix(prefix))
    guard = workflow.replace_once(guard, f'assert config.encode() == {scalar!r}\n',
                                  f'assert config.encode() == {data!r}\n')
    return template, workflow.replace_once(source, assignment, prefix + repr(guard))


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
    return payloads, references[0]['payload_hashes'], historical, full, restart


def pc1_reference():
    """The S reference in force (PC1) and the PC1 run folders that made it, authenticated at the ZR1 base."""
    accepted = cut.read(tol2_build.from_base(PC1_REFERENCE))
    assert accepted['item'] == 'PC1' and accepted['build'] == 691, PC1_REFERENCE
    entry = accepted['workflows']['S']
    expected = entry['payload_hashes']
    runs = {}
    for part in PARTS:
        summary_path = PC1_G5 / part / 'case_summary.json'
        assert str(summary_path) in entry['runs'], summary_path
        summary = cut.read(tol2_build.from_base(summary_path))
        assert summary['status'] == 'passed' and summary['hashes'] == expected, summary_path
        runs[part] = summary_path
    return expected, runs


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


def require_same(field, actual, expected):
    if actual != expected:
        raise E.FailedCheck('result', {'field': field, 'actual': actual, 'expected': expected})


def tolerance_gate(mobility, rows, scalar_mobility):
    if len(rows) != 2 or not mobility or not scalar_mobility:
        raise E.FailedCheck('measurement', {'field': 'tolerance or mobility rows', 'rows': rows, 'mobility': mobility,
                                           'scalar_mobility': scalar_mobility})
    require_same('curved mobility', mobility, scalar_mobility)
    for event, row in enumerate(rows, 1):
        prefix = f'event {event}'
        if not {'seam_points', 'seam_splits'} <= row.keys():
            raise E.FailedCheck('measurement', {'field': f'{prefix} missing seam counters', 'row': row})
        for field in ('rank', 'seam_corners', 'seam_edges', 'seam_points', 'seam_splits'):
            require_same(f'{prefix} {field}', int(row[field]), 0)
        require_same(f'{prefix} strict', float(row['strict']), 1e-4)
        markers = {}
        for marker in row['markers'].split(','):
            name, index, value, group = marker.split(':')
            assert name not in markers, row
            markers[name] = (int(index), float(value), int(group))
        require_same(f'{prefix} marker names', sorted(markers), ['FARFIELD', 'SYMMETRY', 'WING3D'])
        require_same(f'{prefix} marker indices', sorted(entry[0] for entry in markers.values()), [0, 1, 2])
        for name, (_, value, group) in markers.items():
            require_same(f'{prefix} {name} tolerance', value, 1e-4)
            require_same(f'{prefix} {name} class', group, 0)


def row_identity(part, trial):
    """ZR1-27: the full run's rows equal those of the PC1 run of the same part; the restart rows are a report.
    `trial` is the folder of this run's run_receipt.json (it names the full case and the isolated restart)."""
    results = compare_rows.compare(PC1_G5 / part, trial)
    full, restart = results[0], (results[1] if len(results) > 1 else None)
    record = {'reference': str(PC1_G5 / part), 'full': {key: full.get(key) for key in (
        'identical', 'first_difference', 'ranks', 'report_only_differences', 'float_differences', 'float_fields')}}
    if restart is not None:
        record['isolated_restart_report'] = {key: restart.get(key) for key in ('identical', 'first_difference')}
    if not full['identical']:
        raise E.FailedCheck('result', {'field': 'ZR1-27 rows against PC1 ' + part, **full['first_difference']})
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
    # ZR1: the scoped set could not run past G1 because a pinned system library changed (environment, not ZR1);
    # its explicit OPEN record replaces the passed receipt, and the G5 file and row identity is the compensating gate.
    scoped = HERE / 'controls' / f'build{label}' / 'step1_scoped.json'
    if scoped.is_file():
        E.require(scoped, build)
    else:
        scoped = HERE / 'controls' / f'build{label}' / 'step1_scoped_open.json'
        record = cut.read(scoped)
        assert record['build'] == int(label) and record['status'] == 'open_environment', scoped
        assert all(row['status'] == 'passed' for row in record['g1'].values()), scoped
    required = [scoped]
    first = None
    if part == 'S2':
        first_path = root(label, 'S1') / 'case_summary.json'
        first = E.require(first_path, build)
        E.check_pins(first['pins'])
        assert first['status'] == 'passed', first_path
        required.append(first_path)

    payloads, expected, historical, full, restart_settings = reference()
    pc1_expected, pc1_runs = pc1_reference()
    runtime_pins.verify()
    target = full_config(label, part)
    authenticate_cfg(full, part, target)
    inputs = [SELF, tol2_build.ORDER, tol2_build.ORDER.with_suffix('.sha256'), tol2_build.SOURCE_CHECK,
              *runtime_pins.PINNED,
              *ROW_TOOLS, PC1_REFERENCE, *pc1_runs.values(),
              target, target.with_suffix('.derivation.json'), *required,
              *(path for path in prior.sources(DEF1 / 'build681', DEF1 / 'controls/build681/step1_scoped.json', historical)
                if DEF1 / 'build681' not in path.parents),
              *(target.parent / name for name in ('build_status.json', 'source_pins.json'))]
    work.mkdir(parents=True, exist_ok=True)
    summary = {key: build[key] for key in E.FINGERPRINTS}
    summary.update(status='passed', passed=True, part=part, mode='S', probe=0,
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
        # Report only: the PC1 S meshes already differ from the FP3-E S reference.
        summary['historical_comparison'] = p3.compare_hashes(expected, receipt['hashes'])
        # Gate 4: the six files equal the S reference in force (PC1).
        summary['pc1_comparison'] = p3.compare_hashes(pc1_expected, receipt['hashes'])
        if not summary['pc1_comparison']['equal']:
            raise E.FailedCheck('result', {'against': 'PC1 S reference',
                                           **summary['pc1_comparison']['first_difference']})
        if first is not None:
            summary['comparison'] = p3.compare_hashes(first['hashes'], receipt['hashes'])
            if not summary['comparison']['equal']:
                raise E.FailedCheck('result', summary['comparison']['first_difference'])
        reuse = proof_reuse(case)
        summary['proof_reuse'] = reuse
        if not any(row.get(2, 0) > 0 for row in reuse.values()):
            raise E.FailedCheck('result', {'field': 'event 2 proof_reused', 'rows': reuse})
        defer = phase_defer(case)
        summary['phase_defer'] = defer
        for event in (1, 2):
            if sum(sum(max(value, 0) for value in rows.get(event, [])) for rows in defer.values()) <= 0:
                raise E.FailedCheck('result', {'field': f'event {event} deferred rows', 'rows': defer})
        mobility, rows = mobility_and_tolerance(case)
        summary['mobility'] = mobility
        summary['tolerance_rows'] = rows
        summary['pc1_rows'] = row_identity(part, path.parent)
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
    print(f'ZR1 {part} {summary["status"]}: {result}', flush=True)
    return summary['status']


def self_check(label):
    tol2_build.verify_order()
    runtime_pins.self_check()
    _, _, _, full, restart_settings = reference()
    pc1_expected, _ = pc1_reference()
    print(f'PC1 S reference authenticated: {len(pc1_expected)} payload hashes.')
    with TemporaryDirectory(prefix='zr1-full-') as temp:
        base = Path(temp)
        for part in PARTS:
            config = base / f'{part}.cfg'
            record = authenticate_cfg(full, part, config)
            assert record['replacement'] is None
            restart, _ = derive(restart_settings[0].read_bytes(), part)
            assert SCALAR in restart
            for retry in (False, True):
                work = base / f'{part}-{retry}'
                work.mkdir()
                with bound(label, part, config):
                    p3.campaign(part, [SELF], retry)['prepare'](work, label, tol2_build.BASE_BUILD, config)
                    p3.verify_generated(work, part, label, retry)
                module = runpy.run_path(str(work / f'run_restart{label}.py'))
                source = module['runner_context']().load_base().retargeted_source()
                compile(source, '<TOL2 restart worker>', 'exec')
                # The runtime manifest in force reaches the full controller, the restart runner and its validator.
                full_source = (work / 'full_controller.py').read_text()
                validator = runpy.run_path(str(work / f'validate_restart{label}.py'))['context']()[2]
                for text in (full_source, source, validator):
                    assert runtime_pins.OLD not in text and text.count(runtime_pins.NEW) == 1
                assert full_source.count(str(runtime_pins.RECORD)) == 2 and runtime_pins.RECORD_NAME in source
                # Execute the actual full-to-restart derivation and generated auth guard without starting SU2.
                marker = 'config = (SOURCE / "run.cfg").read_text()'
                start = source.index(marker)
                derive_restart = source[start:source.index('FOLDER.mkdir()', start)]
                guard_start = source.index('from pathlib import Path\nexpected_restart', start)
                guard = source[guard_start:source.index('(FOLDER / "run.cfg").write_text(config)', guard_start)]
                scope = {'SOURCE': config.parent}
                target_config = config.parent / 'run.cfg'
                target_config.write_bytes(config.read_bytes())
                exec(compile(derive_restart + guard, '<TOL2 restart derivation>', 'exec'), scope)
                assert scope['config'].encode() == restart
    print('ZR1 S1/S2 full/restart derivations authenticated offline.')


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
        raise SystemExit({'passed': 0, 'FAILED': 1, 'OPEN': 75}[run(args.label, args.part)])
