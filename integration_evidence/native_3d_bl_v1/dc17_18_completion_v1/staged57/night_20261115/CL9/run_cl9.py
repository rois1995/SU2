"""Launch CL9: the CL8 four-event workflow with ZR1 build 692 and ADAP_NATIVE_LOCAL_PATCH= YES.

Same sealed CL3 inputs, configuration, environment, controller, watchdog and rank receipts as CL8 (through the
committed CL8 and CL2 controllers). Two differences: the binary is ZR1 build 692, authenticated as the ZR1 gate-4
scripts authenticate it (`ZR1/build_fp3.py verify_build`), and the run configuration is the sealed CL3 file plus
the one line `ADAP_NATIVE_LOCAL_PATCH= YES`. Without a passed build-692 receipt the launch is refused.
"""

from argparse import ArgumentParser
import difflib
import hashlib
import importlib.util
from pathlib import Path
import subprocess
import sys
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
REPO = HERE.parents[5]
CL8 = NIGHT / 'CL8'
ZR1 = NIGHT / 'ZR1'
MODE = 'CL9'
BUILD = 692
BUILD_DIR = ZR1 / f'build{BUILD}'
BUILD_STATUS = BUILD_DIR / 'build_status.json'
ORDER = ZR1 / 'inputs/ZR1_PLAN.md'
ORDER_SHA = '7f9a085c2561d0aeb049e0253c51ca7ef09dbfee62692434d8bf1f654ac085a9'  # ZR1_PLAN.md rev 20
CL8_BINARY_SHA = '542ef09f2911be5f0be04cbc7e1814014803926cb23800b33d3ba0c9423efa13'  # PC1 build 691
KEY = 'ADAP_NATIVE_LOCAL_PATCH'
PATCH_LINE = f'{KEY}= YES\n'
LABEL = 'ZR1 opt-in: five-pass core patch optimizer (ADAP_NATIVE_LOCAL_PATCH= YES)'


def committed(path, rev='HEAD'):
    output = subprocess.check_output(['git', 'show', f'{rev}:{path.relative_to(REPO)}'], cwd=REPO)
    assert output == path.read_bytes(), path


# The CL8 controller (and through it the CL2 controller) must be the committed text.
for name in ('run_cl8.py', 'finish_cl8.py', 'diagnostics.py', 'cap_checks.py'):
    committed(CL8 / name)
sys.path.insert(0, str(CL8))
import run_cl8 as cl8  # noqa: E402

inherited = cl8.inherited


def zr1_build():
    """The ZR1 build module, loaded under its own name (several night folders have a build_fp3.py)."""
    path = ZR1 / 'build_fp3.py'
    committed(path)
    spec = importlib.util.spec_from_file_location('zr1_build_fp3', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert module.ORDER == ORDER and module.ORDER_SHA == ORDER_SHA
    return module


def authenticate():
    """Build 692 as ZR1 gate 4 authenticates it: order, production diff, source pins, binaries, graph, terminal build.
    A missing or failed receipt refuses; nothing is guessed."""
    if not BUILD_STATUS.is_file():
        raise SystemExit(f'Refused: no build {BUILD} receipt ({BUILD_STATUS}); the build is not terminal.')
    receipt = inherited.load(BUILD_STATUS)
    if receipt.get('state') != 'terminal' or receipt.get('passed') is not True or receipt.get('build') != BUILD:
        raise SystemExit(f'Refused: build {BUILD} receipt is not a passed terminal build: '
                         f'state={receipt.get("state")} passed={receipt.get("passed")}')
    tools = zr1_build()
    tools.verify_order()
    receipt = tools.verify_build(BUILD)
    assert receipt['binary_sha256'] != CL8_BINARY_SHA, 'build 692 must be a new solver binary'
    return receipt


def gate4_state():
    """Report only: the ZR1 gate-4 chain that follows build 692 (scoped set, G5 S1, G5 S2)."""
    log = ZR1 / 'gate4_chain.log'
    text = log.read_text(errors='replace') if log.is_file() else ''
    results = {}
    for name, path in (('scoped', ZR1 / f'controls/build{BUILD}/step1_scoped.json'),
                       ('S1', ZR1 / f'G5/build{BUILD}/S1/case_summary.json'),
                       ('S2', ZR1 / f'G5/build{BUILD}/S2/case_summary.json')):
        row = inherited.load(path) if path.is_file() else None
        results[name] = {'path': str(path), 'status': row.get('status') if row else 'missing',
                         'sha256': inherited.sha(path) if row else None}
    return {'log': inherited.pin(log) if log.is_file() else None, 'chain_done': 'CHAIN DONE' in text,
            'results': results}


def zr1_units():
    """Active ZR1 gate-4 units (one owned heavy job: CL9 waits until the chain is terminal)."""
    return subprocess.check_output(['systemctl', '--user', 'list-units', '--state=active,activating', '--no-legend',
                                    '--plain', '--no-pager', 'su2-zr1-*'], text=True).strip()


def cl8_run():
    """The committed CL8 run that CL9 repeats with the opt-in: terminal, accepted, same template."""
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


def derive(template_text):
    """The sealed CL configuration plus the one opt-in line (key absent before, present exactly once after)."""
    lines = template_text.splitlines(keepends=True)
    assert lines.count(cl8.LOOSE) == 1
    assert KEY not in template_text, f'{KEY} already in the sealed configuration'
    assert template_text.endswith('\n')
    config = template_text + PATCH_LINE
    names = [match[1] for line in config.splitlines() if (match := inherited.OPTION.fullmatch(line))]
    assert names.count(KEY) == 1 and config.count(KEY) == 1
    assert config.splitlines(keepends=True) == [*lines, PATCH_LINE]
    assert len(names) == len(set(names))
    return config


def first_attempt(case, binary_digest):
    """Same-binary repeat (CL8 pattern): only after a terminal, committed first CL9."""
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
    template = paths['CL3']['config']
    template_text = template.read_bytes().decode('utf-8')
    assert inherited.sha(template) == old['config_sha256'] == cl8_launch['config_sha256']
    assert cl8_paths['config'].read_bytes() == template.read_bytes()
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
    return config, {
        'mode': mode, 'label': LABEL, 'build': build['build'],
        'checkout_commit': inherited.git('rev-parse', 'HEAD').decode().strip(),
        'binary_source_commit': build['source_commit'], 'binary': build['binary'],
        'binary_sha256': build['binary_sha256'], 'test_binary_sha256': build['test_binary_sha256'],
        'config_diff': diff, 'config_sha256': digest, 'argv': argv, 'environment': env, 'ranks': inherited.RANKS,
        'nice': 19, 'watchdog_seconds': inherited.WATCHDOG, 'original_inputs': old['original_inputs'],
        'standing': inherited.pin(status_path), 'build_status': inherited.pin(status_path),
        'source_pins': inherited.pin(BUILD_DIR / 'source_pins.json'), 'order': inherited.pin(ORDER),
        'gate4': gate4_state(), 'template': inherited.pin(template),
        'comparisons': {name: {key: inherited.pin(path) for key, path in rows.items()}
                        for name, rows in paths.items()},
        'cl8': {key: inherited.pin(path) for key, path in cl8_paths.items()},
        'controller': inherited.pin(Path(__file__).resolve()), 'original_attempt': original,
    }


def rank(case, binary, args):
    # The CL2 rank wrapper checks the native rank environment by mode; CL9 has the CL2 environment.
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
    """Dry: sealed references, CL8 run, derived configuration and the build-692 refusal rule. No solver, no mpirun."""
    paths, manifest = cl8.reference()
    assert manifest['watchdog_seconds'] == inherited.WATCHDOG == 21600
    assert manifest['ranks'] == inherited.RANKS == 6
    inherited.checked(ORDER, ORDER_SHA)
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == ORDER_SHA and (REPO / name).resolve() == ORDER
    _, cl8_paths, cl8_launch = cl8_run()
    template = paths['CL3']['config']
    config = derive(template.read_text())
    assert cl8_paths['config'].read_bytes() == template.read_bytes()
    try:
        derive(config)
    except AssertionError:
        pass
    else:
        raise AssertionError('a configuration that already names the key must be refused')
    print(f'Sealed CL2/CL3 references, terminal CL8 run and CL9 configuration verified '
          f'(sha256 {hashlib.sha256(config.encode()).hexdigest()}, one added line: {PATCH_LINE.strip()}).')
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
    state = gate4_state()
    units = zr1_units()
    print(f'ZR1 gate-4 chain (report only): done={state["chain_done"]}, '
          + ', '.join(f'{key}={row["status"]}' for key, row in state['results'].items())
          + f'; active ZR1 units: {units or "none"}.')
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
        if cli.action == 'launch' and (units := zr1_units()):
            raise SystemExit(f'Refused: a ZR1 gate-4 unit is active ({units}); one owned heavy job at a time.')
        case = HERE / ('repeat_same/run' if cli.repeat else 'run')
        with patch.object(inherited, 'plan', plan):
            getattr(inherited, cli.action)(case, MODE, BUILD_STATUS, None)
