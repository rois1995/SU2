"""Launch CL10 (ZR2 gate 4.6): the CL8 four-event workflow with ZR2 build 693 and the patch key ABSENT.

Same sealed CL3/CL4 inputs, configuration, environment, controller, watchdog and rank receipts as CL8 and CL9 (through
the committed CL8 and CL2 controllers; run_cl9.py pattern). Differences to CL9: the binary is ZR2 build 693,
authenticated as the ZR2 scripts authenticate it (`ZR2/build_fp3.py verify_build`), and the run configuration is the
sealed CL file UNCHANGED: it enables ADAP_NATIVE_LOCAL_SURFACE, does not name ADAP_NATIVE_LOCAL_PATCH (asserted), and
names neither ADAP_NORM nor ADAP_HGRAD (effective norm 2, HGRAD 1.6). With ZR2 the omitted key follows the surface
option, so CL10 must reproduce CL9 (explicit YES, build 692): finish_cl10.py requires the twelve adapted payload files
of CL9. Without a passed build-693 receipt the launch is refused.
"""

from argparse import ArgumentParser
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
REPO = HERE.parents[5]
CL8 = NIGHT / 'CL8'
CL9 = NIGHT / 'CL9'
ZR2 = NIGHT / 'ZR2'
MODE = 'CL10'
BUILD = 693
BUILD_DIR = ZR2 / f'build{BUILD}'
BUILD_STATUS = BUILD_DIR / 'build_status.json'
ORDER = ZR2 / 'inputs/ZR2_PLAN.md'
ORDER_SHA = '147d457148d4d45be4ec2c01de7c6c138c3998b1eb05c5379cc8241f2b28ad3b'  # ZR2_PLAN.md rev 3
CL8_BINARY_SHA = '542ef09f2911be5f0be04cbc7e1814014803926cb23800b33d3ba0c9423efa13'  # PC1 build 691
CL9_BINARY_SHA = 'b2ed0ec246ddc54fa76ad6e7730c6103fdc0681c659086ce0f25323c0c62aeda'  # ZR1 build 692
KEY = 'ADAP_NATIVE_LOCAL_PATCH'
SURFACE = 'ADAP_NATIVE_LOCAL_SURFACE= YES\n'
CL9_LINE = f'{KEY}= YES\n'
LABEL = 'ZR2 default: ADAP_NATIVE_LOCAL_PATCH omitted, follows ADAP_NATIVE_LOCAL_SURFACE= YES (core patch repair on)'
EVENTS = 4
PAYLOADS = tuple(name for event in range(1, EVENTS + 1) for name in (
    f'adapted_mesh_adap_{event:05d}.su2', f'adapted_mesh_adap_{event:05d}.su2.native_ref',
    f'restart_flow_adap_{event:05d}.dat'))
CL9_REPORT = CL9 / 'reports/CL9_692.json'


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


def zr2_build():
    """The ZR2 build module, loaded under its own name (several night folders have a build_fp3.py). It must be the
    committed text, as CL9 required for ZR1's (commit the ZR2 scripts before the launch)."""
    path = ZR2 / 'build_fp3.py'
    committed(path)
    spec = importlib.util.spec_from_file_location('zr2_build_fp3', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert module.ORDER == ORDER and module.ORDER_SHA == ORDER_SHA and module.LABEL == BUILD
    return module


def authenticate():
    """Build 693 as the ZR2 gates authenticate it: order, production diff, source pins, binaries, graph, terminal
    build. A missing or failed receipt refuses; nothing is guessed."""
    if not BUILD_STATUS.is_file():
        raise SystemExit(f'Refused: no build {BUILD} receipt ({BUILD_STATUS}); the build is not terminal.')
    receipt = inherited.load(BUILD_STATUS)
    if receipt.get('state') != 'terminal' or receipt.get('passed') is not True or receipt.get('build') != BUILD:
        raise SystemExit(f'Refused: build {BUILD} receipt is not a passed terminal build: '
                         f'state={receipt.get("state")} passed={receipt.get("passed")}')
    tools = zr2_build()
    tools.verify_order()
    receipt = tools.verify_build(BUILD)
    assert receipt['binary_sha256'] not in (CL8_BINARY_SHA, CL9_BINARY_SHA), 'build 693 must be a new solver binary'
    return receipt


def zr2_state():
    """Report only: the ZR2 gate chain before CL10 (gate 4.2, scoped set, G5 S1, S2, the new S reference)."""
    log = ZR2 / 'gate_chain.log'
    text = log.read_text(errors='replace') if log.is_file() else ''
    results = {}
    for name, path in (('config', ZR2 / f'config_reject/build{BUILD}/receipt.json'),
                       ('scoped', ZR2 / f'controls/build{BUILD}/step1_scoped.json'),
                       ('S1', ZR2 / f'G5/build{BUILD}/S1/case_summary.json'),
                       ('S2', ZR2 / f'G5/build{BUILD}/S2/case_summary.json'),
                       ('reference', ZR2 / 'accepted_reference.json')):
        row = inherited.load(path) if path.is_file() else None
        results[name] = {'path': str(path), 'status': (row.get('status', 'written') if row else 'missing'),
                         'sha256': inherited.sha(path) if row else None}
    return {'log': inherited.pin(log) if log.is_file() else None, 'chain_done': 'CHAIN DONE' in text,
            'results': results}


def active_units():
    """Active ZR1 / ZR2 gate units (one owned heavy job: CL10 waits until they are terminal)."""
    return subprocess.check_output(['systemctl', '--user', 'list-units', '--state=active,activating', '--no-legend',
                                    '--plain', '--no-pager', 'su2-zr1-*', 'su2-zr2-*'], text=True).strip()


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


def cl9_reference():
    """The CL9 run that CL10 must reproduce: committed launch / terminal / validation / config, its report (not
    committed; pinned) and the twelve adapted payload hashes it recorded. The eight mesh and restart hashes are
    cross-checked with the committed shock-measure receipt; files still on disk must still match."""
    case = CL9 / 'run'
    paths = {'launch': case / 'launch.json', 'terminal': case / 'terminal.json',
             'validation': case / 'validation.json', 'config': case / 'run.cfg',
             'shock': case / 'shock_measure_receipt.json'}
    for path in paths.values():
        committed(path)
    launch, terminal = (inherited.load(paths[name]) for name in ('launch', 'terminal'))
    assert launch['mode'] == 'CL9' and launch['build'] == 692 and launch['binary_sha256'] == CL9_BINARY_SHA
    assert terminal['cause'] == 'natural' and terminal['returncode'] == 0
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    report = inherited.load(CL9_REPORT)
    assert report['label'].startswith('CL9: loop run DONE'), report['label']
    hashes = {}
    for cycle in report['outputs']:
        for row in cycle['files']:
            name = Path(row['path']).name
            if name in PAYLOADS:
                assert row['status'] == 'present' and Path(row['path']).parent == case, row
                hashes[name] = row['sha256']
    assert sorted(hashes) == sorted(PAYLOADS), sorted(set(PAYLOADS) - set(hashes))
    shock = inherited.load(paths['shock'])
    seen = {Path(item['path']).name: item['sha256'] for pair in shock['input_pairs'] for item in pair}
    crossed = [name for name in PAYLOADS if name in seen]
    assert len(crossed) == 8 and all(seen[name] == hashes[name] for name in crossed), crossed
    on_disk = {name: inherited.sha(case / name) for name in PAYLOADS if (case / name).is_file()}
    assert all(on_disk[name] == hashes[name] for name in on_disk), on_disk
    return {'paths': paths, 'report': inherited.pin(CL9_REPORT), 'hashes': hashes,
            'cross_checked_with_shock_receipt': crossed, 'verified_on_disk': sorted(on_disk), 'launch': launch}


def derive(template_text):
    """The sealed CL configuration UNCHANGED: the surface option on, the patch key absent, no norm or gradation key."""
    lines = template_text.splitlines(keepends=True)
    assert lines.count(cl8.LOOSE) == 1
    assert KEY not in template_text, f'{KEY} must be absent from the CL10 configuration'
    assert lines.count(SURFACE) == 1, 'the sealed configuration enables the surface option once'
    names = [match[1] for line in template_text.splitlines() if (match := inherited.OPTION.fullmatch(line))]
    assert 'ADAP_NORM' not in names and 'ADAP_HGRAD' not in names, 'effective ADAP_NORM 2 and ADAP_HGRAD 1.6'
    assert len(names) == len(set(names)) and template_text.endswith('\n')
    return template_text


def first_attempt(case, binary_digest):
    """Same-binary repeat (CL8 pattern): only after a terminal, committed first CL10."""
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
    inherited.checked(ORDER, ORDER_SHA)
    build = authenticate()
    paths, old = cl8.reference()
    _, cl8_paths, cl8_launch = cl8_run()
    cl9 = cl9_reference()
    template = paths['CL3']['config']
    template_text = template.read_bytes().decode('utf-8')
    assert inherited.sha(template) == old['config_sha256'] == cl8_launch['config_sha256']
    assert cl8_paths['config'].read_bytes() == template.read_bytes()
    assert cl9['paths']['config'].read_text() == template_text + CL9_LINE, 'CL9 = the template plus the explicit YES'
    config = derive(template_text)
    env = dict(old['environment'])
    env['OMPI_MCA_orte_tmpdir_base'] = str(case / 'mpi_tmp')
    assert all(env[key] == '1' for key in inherited.THREADS)
    assert {key: val for key, val in env.items() if key.startswith('SU2_NATIVE_')} == inherited.NATIVE
    cl8_env = dict(cl8_launch['environment'])
    cl8_env.pop('OMPI_MCA_orte_tmpdir_base')
    assert {key: val for key, val in env.items() if key != 'OMPI_MCA_orte_tmpdir_base'} == cl8_env
    argv = ['mpirun', '--bind-to', 'none', '-n', str(inherited.RANKS), '--timestamp-output',
            '--output-filename', str(case / 'rank_output')]
    for key in inherited.NATIVE:
        argv.extend(('-x', key))
    argv.extend([sys.executable, '-B', str(Path(__file__).resolve()), 'rank', str(case), build['binary'], 'run.cfg'])
    digest = hashlib.sha256(config.encode()).hexdigest()
    original = first_attempt(case, build['binary_sha256'])
    if original:
        assert original['config']['sha256'] == digest
    diff = ''.join(difflib.unified_diff(template_text.splitlines(keepends=True), config.splitlines(keepends=True),
                                        fromfile=str(template), tofile=f'{MODE}/run/run.cfg'))
    assert diff == '', 'CL10 runs the sealed configuration unchanged'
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
        'zr2': zr2_state(), 'template': inherited.pin(template),
        'comparisons': {name: {key: inherited.pin(path) for key, path in rows.items()}
                        for name, rows in paths.items()},
        'cl8': {key: inherited.pin(path) for key, path in cl8_paths.items()},
        'cl9': {**{key: inherited.pin(path) for key, path in cl9['paths'].items()}, 'report': cl9['report']},
        'cl9_payload_hashes': cl9['hashes'],
        'controller': inherited.pin(Path(__file__).resolve()), 'original_attempt': original,
    }


def rank(case, binary, args):
    # The CL2 rank wrapper checks the native rank environment by mode; CL10 has the CL2 environment.
    read = inherited.load

    def native_receipt(path):
        row = read(path)
        if path == case / 'launch.json':
            assert row['mode'] == MODE
            row['mode'] = 'CL2'
        return row

    with patch.object(inherited, 'load', native_receipt):
        return inherited.rank(case, binary, args)


def self_check():
    """Dry: sealed references, CL8 and CL9 runs, the twelve CL9 payload hashes, the unchanged configuration and the
    build-693 refusal rule. No solver, no mpirun."""
    paths, manifest = cl8.reference()
    assert manifest['watchdog_seconds'] == inherited.WATCHDOG == 21600
    assert manifest['ranks'] == inherited.RANKS == 6
    inherited.checked(ORDER, ORDER_SHA)
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == ORDER_SHA and (REPO / name).resolve() == ORDER
    _, cl8_paths, _ = cl8_run()
    cl9 = cl9_reference()
    template = paths['CL3']['config']
    config = derive(template.read_text())
    assert cl8_paths['config'].read_bytes() == template.read_bytes() == config.encode()
    assert cl9['paths']['config'].read_text() == config + CL9_LINE
    for bad in (config + CL9_LINE, config + f'{KEY}= NO\n', config.replace(SURFACE, '')):
        try:
            derive(bad)
        except AssertionError:
            continue
        raise AssertionError('a configuration that names the key or lacks the surface option must be refused')
    print(f'Sealed CL2/CL3 references, terminal CL8 run and CL10 configuration verified (sha256 '
          f'{hashlib.sha256(config.encode()).hexdigest()}, unchanged template, {KEY} absent, surface option on).')
    print(f'CL9 reference: {len(cl9["hashes"])} payload hashes from {CL9_REPORT.name} '
          f'({cl9["report"]["sha256"][:12]}), {len(cl9["cross_checked_with_shock_receipt"])} cross-checked with the '
          f'committed shock receipt, {len(cl9["verified_on_disk"])} re-hashed on disk.')
    try:
        committed(ZR2 / 'build_fp3.py')
        print('ZR2/build_fp3.py is committed at HEAD.')
    except (subprocess.CalledProcessError, AssertionError):
        print('Note: ZR2/build_fp3.py is not committed at HEAD; the launch refuses until it is (CL9 rule).')
    if not BUILD_STATUS.is_file():
        try:
            authenticate()
        except SystemExit as refusal:
            print(f'Build {BUILD}: {refusal}')
        else:
            raise AssertionError('authentication without a receipt must refuse')
    else:
        build = authenticate()
        print(f'Build {BUILD} authenticated: binary {build["binary_sha256"]}, source {build["source_commit"][:10]}.')
    state = zr2_state()
    units = active_units()
    print(f'ZR2 chain (report only): done={state["chain_done"]}, '
          + ', '.join(f'{key}={row["status"]}' for key, row in state['results'].items())
          + f'; active ZR1/ZR2 units: {units or "none"}.')
    for case in (HERE / 'run', HERE / 'repeat_same/run'):
        if (case / 'launch.json').exists():
            print(f'Note: {case} already has a launch receipt; a second launch there is refused.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'self-check', 'launch', 'rank'))
    parser.add_argument('rank_args', nargs='*')
    parser.add_argument('--repeat', action='store_true', help='same-binary repeat into repeat_same/run')
    cli = parser.parse_args()
    if cli.action == 'rank':
        case, binary, *args = cli.rank_args
        raise SystemExit(rank(Path(case), Path(binary), args))
    if cli.action == 'self-check':
        self_check()
    else:
        if cli.action == 'launch' and (units := active_units()):
            raise SystemExit(f'Refused: a ZR1/ZR2 gate unit is active ({units}); one owned heavy job at a time.')
        case = HERE / ('repeat_same/run' if cli.repeat else 'run')
        with patch.object(inherited, 'plan', plan):
            getattr(inherited, cli.action)(case, MODE, BUILD_STATUS, None)
