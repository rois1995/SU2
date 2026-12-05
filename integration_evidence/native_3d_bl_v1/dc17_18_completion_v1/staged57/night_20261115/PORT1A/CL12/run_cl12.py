"""Launch CL12 (PORT1A, the QC1 gate 5): the CL11 four-event workflow with PORT1A build 697, patch key ABSENT.

N/CL11/run_cl11.py relabelled. Same sealed CL3/CL4 inputs, configuration (unchanged; ADAP_NATIVE_LOCAL_PATCH absent,
surface option on, no ADAP_NORM / ADAP_HGRAD), environment, controller, watchdog and rank receipts as CL8 / CL10 /
CL11 (run_cl10.py pattern). Differences to CL11:
- the binary is PORT1A build 697 (N/PORT1A/build697), authenticated by `PORT1A/build_fp3.py verify_build` (committed
  at HEAD); the order is PORT1A/inputs/PORT1A_PLAN.md and its digest is read from that module (ORDER_SHA) at run time;
- the binary must differ from the CL8, CL9, CL10 and CL11 binaries (builds 691, 692, 693, 696);
- PORT1A changes the mesh: CL11 (QC1 build 696, the run before PORT1A) is the payload comparison (report), CL10 and
  CL8 stay comparison runs; nothing requires their files to be equal;
- the run folder is PORT1A/CL12/run (never the CL11 run); the launch is also refused while a su2-zr1-*, su2-zr2-*,
  su2-co1-*, su2-co2-*, su2-qc0-*, su2-qc1-* or su2-p1a-* unit (other than the one running this script) is active.
Without a passed build-697 receipt, a released order and a filled PORT1A BASE the launch is refused.
"""

from argparse import ArgumentParser
import difflib
import gzip
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
PORT1A = HERE.parent
NIGHT = PORT1A.parent
REPO = HERE.parents[6]
CL8 = NIGHT / 'CL8'
CL10 = NIGHT / 'CL10'
CL11 = NIGHT / 'CL11'
QC1 = NIGHT / 'QC1'
ZR2 = NIGHT / 'ZR2'
MODE = 'CL12'
BUILD = 697
BUILD_DIR = PORT1A / f'build{BUILD}'
BUILD_STATUS = BUILD_DIR / 'build_status.json'
ORDER = PORT1A / 'inputs/PORT1A_PLAN.md'
UNRELEASED_ORDER = 'FILL_ORDER_SHA'  # PORT1A/build_fp3.py ORDER_SHA before the release
CL8_BINARY_SHA = '542ef09f2911be5f0be04cbc7e1814014803926cb23800b33d3ba0c9423efa13'  # PC1 build 691
CL9_BINARY_SHA = 'b2ed0ec246ddc54fa76ad6e7730c6103fdc0681c659086ce0f25323c0c62aeda'  # ZR1 build 692
CL10_BINARY_SHA = '8780035d960b8334e4befe2b399cbb84839e3cf5f515d50aa9a7c7aa717f93fd'  # ZR2 build 693
CL10_BUILD_STATUS = ZR2 / 'build693/build_status.json'
CL11_BINARY_SHA = 'e542615cdf2cc230ff2039c1bcf739d2d423e807068e891ea3c28bc463f253fa'  # QC1 build 696
CL11_BUILD_STATUS = QC1 / 'build696/build_status.json'
OLD_BINARIES = (CL8_BINARY_SHA, CL9_BINARY_SHA, CL10_BINARY_SHA, CL11_BINARY_SHA)
KEY = 'ADAP_NATIVE_LOCAL_PATCH'
SURFACE = 'ADAP_NATIVE_LOCAL_SURFACE= YES\n'
LABEL = ('PORT1A default: ADAP_NATIVE_LOCAL_PATCH omitted, follows ADAP_NATIVE_LOCAL_SURFACE= YES '
         '(patch closure, focus shift with long-edge pull, pass-6 splits)')
EVENTS = 4
PAYLOADS = tuple(name for event in range(1, EVENTS + 1) for name in (
    f'adapted_mesh_adap_{event:05d}.su2', f'adapted_mesh_adap_{event:05d}.su2.native_ref',
    f'restart_flow_adap_{event:05d}.dat'))
CL10_CASE = CL10 / 'run'
CL10_REPORT = CL10 / 'reports/CL10_693.json'
CL10_SEALED = CL11 / 'cl10_report_sealed.json'  # QC1's sealed record of the CL10 report (committed)
CL11_CASE = CL11 / 'run'
CL11_REPORT = CL11 / 'reports/CL11_696.json'
CL11_SEALED = HERE / 'cl11_report_sealed.json'  # PORT1A's sealed record of the CL11 report
GATED_UNITS = ('su2-zr1-*', 'su2-zr2-*', 'su2-co1-*', 'su2-co2-*', 'su2-qc0-*', 'su2-qc1-*', 'su2-p1a-*')


def committed(path, rev='HEAD'):
    output = subprocess.check_output(['git', 'show', f'{rev}:{path.relative_to(REPO)}'], cwd=REPO,
                                     stderr=subprocess.DEVNULL)
    assert output == path.read_bytes(), path


# The CL8 controller (and through it the CL2 controller) must be the committed text.
for name in ('run_cl8.py', 'finish_cl8.py', 'diagnostics.py', 'cap_checks.py'):
    committed(CL8 / name)
sys.path.insert(0, str(CL8))
import run_cl8 as cl8  # noqa: E402

inherited = cl8.inherited


def port1a_build(require_committed=True):
    """The PORT1A build module, loaded by path under its own name (several night folders have a build_fp3.py). For a
    launch it must be the committed text (the CL9 / CL10 / CL11 rule); the dry self-check may read the working copy."""
    path = PORT1A / 'build_fp3.py'
    if require_committed:
        committed(path)
    spec = importlib.util.spec_from_file_location('port1a_build_fp3', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert module.ORDER == ORDER and module.LABEL == BUILD, (module.ORDER, module.LABEL)
    return module


def released_order_sha(tools):
    """The order digest named by the PORT1A build module; refused while it is still the placeholder."""
    if tools.ORDER_SHA == UNRELEASED_ORDER:
        raise SystemExit(f'Refused: PORT1A/build_fp3.py ORDER_SHA is {UNRELEASED_ORDER}; PORT1A_PLAN.md is not released.')
    return tools.ORDER_SHA


def authenticate():
    """Build 697 as the PORT1A gates authenticate it: order and release verdict, production diff against BASE, source
    pins, binaries, graph, terminal build. A missing or failed receipt refuses; nothing is guessed."""
    if not BUILD_STATUS.is_file():
        raise SystemExit(f'Refused: no build {BUILD} receipt ({BUILD_STATUS}); the build is not terminal.')
    receipt = inherited.load(BUILD_STATUS)
    if receipt.get('state') != 'terminal' or receipt.get('passed') is not True or receipt.get('build') != BUILD:
        raise SystemExit(f'Refused: build {BUILD} receipt is not a passed terminal build: '
                         f'state={receipt.get("state")} passed={receipt.get("passed")}')
    tools = port1a_build()
    released_order_sha(tools)
    tools.verify_order()
    receipt = tools.verify_build(BUILD)
    assert receipt['binary_sha256'] not in OLD_BINARIES, 'build 697 must be a new solver binary (not CL8-CL11)'
    return receipt


def port1a_state():
    """Report only: the PORT1A gate chain before CL12 (receipts of the gates before CL12 and the S reference)."""
    log = PORT1A / 'gate_chain.log'
    text = log.read_text(errors='replace') if log.is_file() else ''
    controls = PORT1A / 'controls' / f'build{BUILD}'
    receipts = {name: controls / f'{name}.json'
                for name in ('fixtures', 'serial_fixtures', 'no_identity', 'step1_scoped', 'prefix_identity')}
    receipts.update({'S1': PORT1A / f'G5/build{BUILD}/S1/case_summary.json',
                     'S2': PORT1A / f'G5/build{BUILD}/S2/case_summary.json',
                     'reference': PORT1A / 'accepted_reference.json',
                     'reference_candidate': PORT1A / 'accepted_reference_candidate.json'})
    results = {}
    for name, path in receipts.items():
        row = inherited.load(path) if path.is_file() else None
        if row is None:
            status = 'missing'
        elif 'status' in row:
            status = row['status']
        else:
            status = {True: 'passed', False: 'failed'}.get(row.get('passed'), 'written')
        results[name] = {'path': str(path), 'status': status, 'sha256': inherited.sha(path) if row else None}
    return {'log': inherited.pin(log) if log.is_file() else None, 'chain_done': 'CHAIN DONE' in text,
            'results': results}


def own_unit():
    """The systemd unit this process runs in (from its cgroup), or None."""
    for line in Path('/proc/self/cgroup').read_text().splitlines():
        last = line.rsplit('/', 1)[-1]
        if last.endswith('.service'):
            return last
    return None


def active_units():
    """Active ZR1 / ZR2 / CO1 / CO2 / QC0 / QC1 / PORT1A units other than this script's own unit (one owned heavy job
    at a time)."""
    listed = subprocess.check_output(['systemctl', '--user', 'list-units', '--state=active,activating', '--no-legend',
                                      '--plain', '--no-pager', *GATED_UNITS], text=True)
    mine = own_unit()
    return '\n'.join(line for line in listed.splitlines() if line.strip() and line.split()[0] != mine).strip()


def cl8_run():
    """The committed CL8 run (performance baseline): terminal, accepted, same template."""
    case = CL8 / 'run'
    paths = {'launch': case / 'launch.json', 'terminal': case / 'terminal.json',
             'validation': case / 'validation.json', 'config': case / 'run.cfg',
             'report': CL8 / 'reports/CL8_691.json'}
    for path in paths.values():
        committed(path)
    launch, terminal = (inherited.load(paths[name]) for name in ('launch', 'terminal'))
    assert launch['mode'] == 'CL8' and launch['binary_sha256'] == CL8_BINARY_SHA
    assert terminal['cause'] == 'natural' and terminal['returncode'] == 0
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    assert inherited.load(paths['report'])['label'].startswith('CL8: loop run DONE')
    return case, paths, launch


def cl10_reference():
    """The CL10 run (comparison only): committed launch / terminal / validation / shock receipt; its run.cfg and report
    are git-ignored, so they are pinned and the configuration is authenticated through the committed launch receipt.
    The twelve adapted payload hashes come from its report, eight are cross-checked with the committed shock receipt,
    and files still on disk must still match."""
    case = CL10_CASE
    committed_paths = {'launch': case / 'launch.json', 'terminal': case / 'terminal.json',
                       'validation': case / 'validation.json', 'shock': case / 'shock_measure_receipt.json'}
    for path in committed_paths.values():
        committed(path)
    launch, terminal = (inherited.load(committed_paths[name]) for name in ('launch', 'terminal'))
    assert launch['mode'] == 'CL10' and launch['build'] == 693 and launch['binary_sha256'] == CL10_BINARY_SHA
    assert launch['patch_key'] == 'absent'
    assert terminal['cause'] == 'natural' and terminal['returncode'] == 0
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    config = case / 'run.cfg'
    inherited.checked(config, launch['config_sha256'])
    assert terminal['inputs_verified_after'][str(config)]
    if CL10_BUILD_STATUS.is_file():
        assert inherited.load(CL10_BUILD_STATUS)['binary_sha256'] == CL10_BINARY_SHA
    # The CL10 report is git-ignored and too large to commit: its digest, label and payload hashes are sealed in the
    # committed cl10_report_sealed.json (Codex QC1 pass 9, blocker 4); the report, when present, must match it.
    committed(CL10_SEALED)
    sealed = inherited.load(CL10_SEALED)
    assert sealed['label'].startswith('CL10: loop run DONE'), sealed['label']
    hashes = {name: digest for name, digest in sealed['payload_hashes'].items() if name in PAYLOADS}
    packed = CL10_REPORT.with_name(CL10_REPORT.name + '.gz')  # the committed gzip copy of the report
    if CL10_REPORT.is_file() or packed.is_file():
        raw = CL10_REPORT.read_bytes() if CL10_REPORT.is_file() else gzip.decompress(packed.read_bytes())
        assert hashlib.sha256(raw).hexdigest() == sealed['report_sha256'], CL10_REPORT
        report = json.loads(raw)
        assert report['label'].startswith('CL10: loop run DONE'), report['label']
        from_report = {}
        for cycle in report['outputs']:
            for row in cycle['files']:
                name = Path(row['path']).name
                if name in PAYLOADS:
                    assert row['status'] == 'present' and Path(row['path']).parent == case, row
                    from_report[name] = row['sha256']
        assert from_report == hashes, 'the CL10 report differs from its sealed record'
    assert sorted(hashes) == sorted(PAYLOADS), sorted(set(PAYLOADS) - set(hashes))
    shock = inherited.load(committed_paths['shock'])
    seen = {Path(item['path']).name: item['sha256'] for pair in shock['input_pairs'] for item in pair}
    crossed = [name for name in PAYLOADS if name in seen]
    assert len(crossed) == 8 and all(seen[name] == hashes[name] for name in crossed), crossed
    on_disk = {name: inherited.sha(case / name) for name in PAYLOADS if (case / name).is_file()}
    assert all(on_disk[name] == hashes[name] for name in on_disk), on_disk
    paths = {**committed_paths, 'config': config}
    report_pin = {'path': str(CL10_REPORT), 'sha256': sealed['report_sha256']}
    return {'paths': paths, 'report': report_pin, 'hashes': hashes,
            'cross_checked_with_shock_receipt': crossed, 'verified_on_disk': sorted(on_disk), 'launch': launch}


def cl11_reference():
    """The CL11 run (QC1 build 696, the run before PORT1A; comparison only): committed launch / terminal / validation /
    shock receipt and run.cfg; its report is git-ignored, so its digest, label and payload hashes are sealed in
    cl11_report_sealed.json (this folder, committed) and the report (or its committed gzip copy) must match it. Files
    still on disk must match too (cl10_reference pattern)."""
    case = CL11_CASE
    committed_paths = {'launch': case / 'launch.json', 'terminal': case / 'terminal.json',
                       'validation': case / 'validation.json', 'shock': case / 'shock_measure_receipt.json'}
    for path in committed_paths.values():
        committed(path)
    launch, terminal = (inherited.load(committed_paths[name]) for name in ('launch', 'terminal'))
    assert launch['mode'] == 'CL11' and launch['build'] == 696 and launch['binary_sha256'] == CL11_BINARY_SHA
    assert launch['patch_key'] == 'absent'
    assert terminal['cause'] == 'natural' and terminal['returncode'] == 0
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    config = case / 'run.cfg'
    committed(config)
    inherited.checked(config, launch['config_sha256'])
    assert terminal['inputs_verified_after'][str(config)]
    if CL11_BUILD_STATUS.is_file():
        assert inherited.load(CL11_BUILD_STATUS)['binary_sha256'] == CL11_BINARY_SHA
    sealed = inherited.load(CL11_SEALED)
    assert sealed['label'].startswith('CL11: loop run DONE'), sealed['label']
    hashes = {name: digest for name, digest in sealed['payload_hashes'].items() if name in PAYLOADS}
    packed = CL11_REPORT.with_name(CL11_REPORT.name + '.gz')  # the gzip copy committed by the PORT1A release
    if CL11_REPORT.is_file() or packed.is_file():
        raw = CL11_REPORT.read_bytes() if CL11_REPORT.is_file() else gzip.decompress(packed.read_bytes())
        assert hashlib.sha256(raw).hexdigest() == sealed['report_sha256'], CL11_REPORT
        report = json.loads(raw)
        assert report['label'].startswith('CL11: loop run DONE'), report['label']
        from_report = {}
        for cycle in report['outputs']:
            for row in cycle['files']:
                name = Path(row['path']).name
                if name in PAYLOADS:
                    assert row['status'] == 'present' and Path(row['path']).parent == case, row
                    from_report[name] = row['sha256']
        assert from_report == hashes, 'the CL11 report differs from its sealed record'
    assert sorted(hashes) == sorted(PAYLOADS), sorted(set(PAYLOADS) - set(hashes))
    shock = inherited.load(committed_paths['shock'])
    seen = {Path(item['path']).name: item['sha256'] for pair in shock['input_pairs'] for item in pair}
    crossed = [name for name in PAYLOADS if name in seen]
    assert len(crossed) == 8 and all(seen[name] == hashes[name] for name in crossed), crossed
    on_disk = {name: inherited.sha(case / name) for name in PAYLOADS if (case / name).is_file()}
    assert all(on_disk[name] == hashes[name] for name in on_disk), on_disk
    paths = {**committed_paths, 'config': config}
    report_pin = {'path': str(CL11_REPORT), 'sha256': sealed['report_sha256']}
    return {'paths': paths, 'report': report_pin, 'hashes': hashes,
            'cross_checked_with_shock_receipt': crossed, 'verified_on_disk': sorted(on_disk), 'launch': launch}


def derive(template_text):
    """The sealed CL configuration UNCHANGED: the surface option on, the patch key absent, no norm or gradation key."""
    lines = template_text.splitlines(keepends=True)
    assert lines.count(cl8.LOOSE) == 1
    assert KEY not in template_text, f'{KEY} must be absent from the CL12 configuration'
    assert lines.count(SURFACE) == 1, 'the sealed configuration enables the surface option once'
    names = [match[1] for line in template_text.splitlines() if (match := inherited.OPTION.fullmatch(line))]
    assert 'ADAP_NORM' not in names and 'ADAP_HGRAD' not in names, 'effective ADAP_NORM 2 and ADAP_HGRAD 1.6'
    assert len(names) == len(set(names)) and template_text.endswith('\n')
    return template_text


def first_attempt(case, binary_digest):
    """Same-binary repeat (CL8 pattern): only after a terminal, committed first CL12."""
    if case.parent.name != 'repeat_same':
        return None
    original = HERE / 'run'
    launch = inherited.load(original / 'launch.json')
    assert launch['mode'] == MODE and launch['original_attempt'] is None
    original_paths = {'launch': original / 'launch.json', 'terminal': original / 'terminal.json',
                      'validation': original / 'validation.json', 'config': original / 'run.cfg',
                      'report': HERE / 'reports' / f'{MODE}_{launch["build"]}.json'}
    for path in original_paths.values():
        committed(path)
    terminal = inherited.load(original_paths['terminal'])
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    assert launch['binary_sha256'] == binary_digest
    return {name: inherited.pin(path) for name, path in original_paths.items()}


def plan(case, mode, status_path, _):
    assert mode == MODE and status_path == BUILD_STATUS
    order_sha = released_order_sha(port1a_build())
    inherited.checked(ORDER, order_sha)
    build = authenticate()
    paths, old = cl8.reference()
    _, cl8_paths, cl8_launch = cl8_run()
    cl10 = cl10_reference()
    cl11 = cl11_reference()
    template = paths['CL3']['config']
    template_text = template.read_bytes().decode('utf-8')
    assert inherited.sha(template) == old['config_sha256'] == cl8_launch['config_sha256']
    assert cl8_paths['config'].read_bytes() == template.read_bytes()
    assert cl10['paths']['config'].read_bytes() == template.read_bytes(), 'CL10 ran the sealed template unchanged'
    assert cl11['paths']['config'].read_bytes() == template.read_bytes(), 'CL11 ran the sealed template unchanged'
    config = derive(template_text)
    env = dict(old['environment'])
    env['OMPI_MCA_orte_tmpdir_base'] = str(case / 'mpi_tmp')
    assert all(env[key] == '1' for key in inherited.THREADS)
    assert {key: val for key, val in env.items() if key.startswith('SU2_NATIVE_')} == inherited.NATIVE
    for reference_env in (cl8_launch['environment'], cl10['launch']['environment'], cl11['launch']['environment']):
        expected = {key: val for key, val in reference_env.items() if key != 'OMPI_MCA_orte_tmpdir_base'}
        assert {key: val for key, val in env.items() if key != 'OMPI_MCA_orte_tmpdir_base'} == expected
    argv = ['mpirun', '--bind-to', 'none', '-n', str(inherited.RANKS), '--timestamp-output',
            '--output-filename', str(case / 'rank_output')]
    for key in inherited.NATIVE:
        argv.extend(('-x', key))
    argv.extend([sys.executable, '-B', str(Path(__file__).resolve()), 'rank', str(case), build['binary'], 'run.cfg'])
    digest = hashlib.sha256(config.encode()).hexdigest()
    assert digest == cl10['launch']['config_sha256'] == cl11['launch']['config_sha256']
    original = first_attempt(case, build['binary_sha256'])
    if original:
        assert original['config']['sha256'] == digest
    diff = ''.join(difflib.unified_diff(template_text.splitlines(keepends=True), config.splitlines(keepends=True),
                                        fromfile=str(template), tofile=f'{MODE}/run/run.cfg'))
    assert diff == '', 'CL12 runs the sealed configuration unchanged'
    return config, {
        'mode': mode, 'label': LABEL, 'build': build['build'],
        'checkout_commit': inherited.git('rev-parse', 'HEAD').decode().strip(),
        'binary_source_commit': build['source_commit'], 'binary': build['binary'],
        'binary_sha256': build['binary_sha256'], 'test_binary_sha256': build['test_binary_sha256'],
        'config_diff': diff, 'config_sha256': digest, 'patch_key': 'absent', 'argv': argv, 'environment': env,
        'ranks': inherited.RANKS, 'nice': 19, 'watchdog_seconds': inherited.WATCHDOG,
        'original_inputs': old['original_inputs'],
        'standing': inherited.pin(status_path), 'build_status': inherited.pin(status_path),
        'source_pins': inherited.pin(BUILD_DIR / 'source_pins.json'), 'order': inherited.pin(ORDER),
        'order_sha256': order_sha, 'port1a': port1a_state(), 'template': inherited.pin(template),
        'comparisons': {name: {key: inherited.pin(path) for key, path in rows.items()}
                        for name, rows in paths.items()},
        'cl8': {key: inherited.pin(path) for key, path in cl8_paths.items()},
        'cl10': {**{key: inherited.pin(path) for key, path in cl10['paths'].items()}, 'report': cl10['report']},
        'cl10_payload_hashes': cl10['hashes'],  # comparison only
        'cl11': {**{key: inherited.pin(path) for key, path in cl11['paths'].items()}, 'report': cl11['report']},
        'cl11_payload_hashes': cl11['hashes'],  # comparison only (PORT1A changes the mesh)
        'controller': inherited.pin(Path(__file__).resolve()), 'original_attempt': original,
    }


def rank(case, binary, args):
    # The CL2 rank wrapper checks the native rank environment by mode; CL12 has the CL2 environment.
    read = inherited.load

    def native_receipt(path):
        row = read(path)
        if path == case / 'launch.json':
            assert row['mode'] == MODE
            row['mode'] = 'CL2'
        return row

    with patch.object(inherited, 'load', native_receipt):
        return inherited.rank(case, binary, args)


def check_order(tools):
    """Self-check part: the order digest and sha file when released; a note otherwise."""
    if tools.ORDER_SHA == UNRELEASED_ORDER:
        print(f'Note: PORT1A/build_fp3.py ORDER_SHA is {UNRELEASED_ORDER}; the launch refuses until the PORT1A release.')
        return
    inherited.checked(ORDER, tools.ORDER_SHA)
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == tools.ORDER_SHA and (REPO / name).resolve() == ORDER
    print(f'Order {ORDER.name} {tools.ORDER_SHA[:12]} and its sha file verified.')


def self_check():
    """Dry: sealed references, CL8, CL10 and CL11 runs, the CL10 and CL11 payload hashes (comparison), the unchanged
    configuration, the order state and the build-697 refusal rule. No solver, no mpirun."""
    paths, manifest = cl8.reference()
    assert manifest['watchdog_seconds'] == inherited.WATCHDOG == 21600
    assert manifest['ranks'] == inherited.RANKS == 6
    try:
        committed(PORT1A / 'build_fp3.py')
        print('PORT1A/build_fp3.py is committed at HEAD.')
    except (subprocess.CalledProcessError, AssertionError):
        print('Note: PORT1A/build_fp3.py is not committed at HEAD; the launch refuses until it is (CL9 / CL10 rule).')
    tools = port1a_build(require_committed=False)
    check_order(tools)
    try:
        released_order_sha(tools)
    except SystemExit:
        pass
    else:
        assert tools.ORDER_SHA != UNRELEASED_ORDER
    _, cl8_paths, _ = cl8_run()
    cl10 = cl10_reference()
    cl11 = cl11_reference()
    template = paths['CL3']['config']
    config = derive(template.read_text())
    assert cl8_paths['config'].read_bytes() == template.read_bytes() == config.encode()
    assert cl10['paths']['config'].read_bytes() == config.encode() == cl11['paths']['config'].read_bytes()
    assert cl11['launch']['config_sha256'] == hashlib.sha256(config.encode()).hexdigest()
    for bad in (config + f'{KEY}= YES\n', config + f'{KEY}= NO\n', config.replace(SURFACE, '')):
        try:
            derive(bad)
        except AssertionError:
            continue
        raise AssertionError('a configuration that names the key or lacks the surface option must be refused')
    print(f'Sealed CL2/CL3 references, terminal CL8 run and CL12 configuration verified (sha256 '
          f'{hashlib.sha256(config.encode()).hexdigest()}, unchanged template = CL10 and CL11 run.cfg, {KEY} absent, '
          'surface option on).')
    print(f'CL10 comparison: {len(cl10["hashes"])} payload hashes from {CL10_REPORT.name} '
          f'({cl10["report"]["sha256"][:12]}), {len(cl10["cross_checked_with_shock_receipt"])} cross-checked with the '
          f'committed shock receipt, {len(cl10["verified_on_disk"])} re-hashed on disk (report only, not a gate).')
    print(f'CL11 comparison: {len(cl11["hashes"])} payload hashes from {CL11_REPORT.name} '
          f'({cl11["report"]["sha256"][:12]}, sealed in {CL11_SEALED.name}), '
          f'{len(cl11["cross_checked_with_shock_receipt"])} cross-checked with the committed shock receipt, '
          f'{len(cl11["verified_on_disk"])} re-hashed on disk (report only, not a gate).')
    if not BUILD_STATUS.is_file():
        try:
            authenticate()
        except SystemExit as refusal:
            print(f'Build {BUILD}: {refusal}')
        else:
            raise AssertionError('authentication without a receipt must refuse')
    else:
        try:
            build = authenticate()
        except SystemExit as refusal:
            print(f'Build {BUILD}: {refusal}')
        else:
            print(f'Build {BUILD} authenticated: binary {build["binary_sha256"]}, '
                  f'source {build["source_commit"][:10]}.')
    state = port1a_state()
    units = active_units()
    print(f'PORT1A chain (report only): done={state["chain_done"]}, '
          + ', '.join(f'{key}={row["status"]}' for key, row in state['results'].items())
          + f'; own unit: {own_unit() or "none"}; active gated units: '
          + (', '.join(line.split()[0] for line in units.splitlines()) if units else 'none') + '.')
    for case in (HERE / 'run', HERE / 'repeat_same/run'):
        if (case / 'launch.json').exists():
            print(f'Note: {case} already has a launch receipt; a second launch there is refused.')



def preserve_interrupted(case):
    """(Codex QC1 pass 9, blocker 1) The repeat path of an interrupted CL12 launch: allowed only when the attempt has a
    terminal record but no final receipt (binding.json) and every owned process handle is terminal; the attempt is kept
    under its own name and the run is launched afresh in `case`."""
    from datetime import datetime, timezone
    assert (case / 'terminal.json').is_file() and not (case / 'binding.json').exists(), 'not an interrupted attempt'
    terminal = json.loads((case / 'terminal.json').read_text())
    assert terminal.get('all_owned_handles_terminal') and not terminal.get('live_handles'), 'live handles remain'
    kept = case.parent / f"run_interrupted_{datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ')}"
    assert not kept.exists(), kept
    case.rename(kept)
    print(f'CL12 interrupted attempt kept as {kept}; launching afresh.', flush=True)
    return kept


def write_binding(case):
    """(Codex QC1 passes 5, 7, 8) The final CL12 receipt, published atomically by the launch process once the run it
    awaited has ended: the digests of this launch record and of the final terminal record, and the post-run checks the
    terminal record holds (natural end, return code 0, every pinned input verified after the run). Finish and adoption
    require it; a run without it (an interrupted launch) is OPEN and is not recovered automatically."""
    binding = case / 'binding.json'
    assert not binding.exists(), binding
    terminal = json.loads((case / 'terminal.json').read_text())
    verified = terminal.get('inputs_verified_after') or {}
    record = {'launch_sha256': inherited.sha(case / 'launch.json'), 'terminal_sha256': inherited.sha(case / 'terminal.json'),
              'mode': MODE, 'build': BUILD, 'natural_end': terminal.get('cause') == 'natural',
              'returncode': terminal.get('returncode'),
              'inputs_verified_after': bool(verified) and all(value is True for value in verified.values())}
    temporary = case / 'binding.json.tmp'
    temporary.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    os.replace(temporary, binding)
    return record


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'self-check', 'launch', 'relaunch', 'rank'))
    parser.add_argument('rank_args', nargs='*')
    parser.add_argument('--repeat', action='store_true', help='same-binary repeat into repeat_same/run')
    cli = parser.parse_args()
    if cli.action == 'rank':
        case, binary, *args = cli.rank_args
        raise SystemExit(rank(Path(case), Path(binary), args))
    if cli.action == 'self-check':
        self_check()
    else:
        if cli.action in ('launch', 'relaunch') and (units := active_units()):
            raise SystemExit(f'Refused: a gated unit is active ({units}); '
                             'one owned heavy job at a time.')
        case = HERE / ('repeat_same/run' if cli.repeat else 'run')
        if cli.action == 'relaunch':
            preserve_interrupted(case)
        with patch.object(inherited, 'plan', plan):
            getattr(inherited, 'launch' if cli.action == 'relaunch' else cli.action)(case, MODE, BUILD_STATUS, None)
        if cli.action in ('launch', 'relaunch') and (case / 'terminal.json').is_file():
            write_binding(case)

