"""Build the ZR1 binaries and authenticate them against the frozen PC1 build691 source pins (PC1 pattern).

Differences to PC1/build_fp3.py: base 19d42df7ba (PC1 code d69a892710 + scratch-only items; Common, SU2_CFD,
UnitTests, TestCases, config_template.cfg and AGENTS.md unchanged since), baseline build PC1/build691, order
ZR1_PLAN.md (rev 18) with its repository-relative sha file, source check = the Codex release of rev 18 (no
reports/source_check.md exists for ZR1), and at most 3 build workers (user order for ZR1). `--check` authenticates
the order, the production diff and the inherited pins without building.
"""

from argparse import ArgumentParser
from pathlib import Path
import runpy
import subprocess

HERE = Path(__file__).resolve().parent
DEF1 = HERE.parent / 'DEF1'
BASE = '19d42df7ba'
ROOTS = ('Common', 'SU2_CFD', 'UnitTests', 'TestCases', 'config_template.cfg')
ORDER = HERE / 'inputs/ZR1_PLAN.md'
ORDER_SHA = '7f9a085c2561d0aeb049e0253c51ca7ef09dbfee62692434d8bf1f654ac085a9'
SOURCE_CHECK = HERE / 'reviews/codex_review_zr1_pass20.md'
PATCH = HERE / 'production.diff'
PC1 = HERE.parent / 'PC1'
BASE_BUILD = PC1 / 'build691'
BASE_LABEL = 691
WORKERS = 3

inherited = runpy.run_path(str(DEF1 / 'build_fp3.py'))
BUILD, TMP, TOOLS, cut, verify = (inherited[name] for name in ('BUILD', 'TMP', 'TOOLS', 'cut', 'verify'))
TARGETS = ('SU2_CFD/src/SU2_CFD', 'UnitTests/test_driver')


def git(*args):
    return subprocess.check_output(['git', *args], cwd=cut.REPO)


def require_no_reviewer():
    command = ['systemctl', '--user', 'list-units', '--state=active,activating', '--plain',
               '--no-legend', '--no-pager', 'reviewer-*']
    active = subprocess.check_output(command, text=True).strip()
    if active:
        raise RuntimeError(f'Active reviewer unit blocks another launch: {active}')


def from_base(path):
    """Authenticate committed baseline evidence without needing the old binaries."""
    assert path.read_bytes() == git('show', f'{BASE}:{path.relative_to(cut.REPO)}'), path
    return path


def verify_order():
    assert cut.sha(ORDER) == ORDER_SHA
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == ORDER_SHA and (cut.REPO / name).resolve() == ORDER, name


def verify_production():
    assert not git('status', '--porcelain', '-uno', '--', *ROOTS)
    assert git('diff', '--no-ext-diff', BASE, '--', *ROOTS) == PATCH.read_bytes()
    assert (cut.REPO / 'AGENTS.md').read_bytes() == git('show', f'{BASE}:AGENTS.md')
    changed = git('diff', '--name-only', BASE, '--', *ROOTS).decode().splitlines()
    assert changed and all((cut.REPO / name).is_file() for name in changed), changed
    return sorted(changed)


def baseline():
    receipt = cut.read(from_base(BASE_BUILD / 'build_status.json'))
    manifest = from_base(BASE_BUILD / 'source_pins.json')
    assert receipt['passed'] and receipt['build'] == BASE_LABEL
    assert cut.sha(manifest) == receipt['source_pins_sha256']
    # PC1's code commit and the ZR1 base carry the same production tree (all items after PC1 were reverted).
    assert not git('diff', '--name-only', receipt['source_commit'], BASE, '--', *ROOTS, 'AGENTS.md')
    return receipt, cut.read(manifest)


def source_pins(changed):
    verify_order()
    _, pins = baseline()
    order = cut.REPO / 'AGENTS.md'
    changed = {str(cut.REPO / name) for name in changed} | {str(order)}
    verify({name: digest for name, digest in pins.items() if name not in changed})
    evidence = [ORDER, ORDER.with_suffix('.sha256'), SOURCE_CHECK, PATCH, HERE / 'build_fp3.py',
                *(from_base(DEF1 / name) for name in ('build_fp3.py', 'run_controls.py', 'legacy_config.py'))]
    pins.update({str(path): cut.sha(path) for path in [*map(Path, changed), *evidence]})
    return pins


def graph():
    return {name: cut.sha(BUILD / name) for name in ('build.ninja', 'compile_commands.json')}


def terminal_build(out, folder, targets, kind):
    """DEF1's terminal build with the ZR1 worker limit (nice 19, single-threaded libraries, TMPDIR on 4TB)."""
    assert Path('/proc/1/comm').read_text().strip() == 'systemd'
    compiler = ['env', 'OMP_NUM_THREADS=1', 'OPENBLAS_NUM_THREADS=1', 'MKL_NUM_THREADS=1',
                f'NINJA={TOOLS / "ninja"}', f'TMPDIR={TMP}', 'nice', '-n', '19', '/usr/bin/time',
                '-v', '-o', str(out / f'{kind}.time'), str(TOOLS / 'ninja'), '-C', str(folder),
                '-j', str(WORKERS), *targets]
    cut.save(out / f'{kind}_plan.json', {'argv': compiler, 'base': BASE,
                                        'source_commit': git('rev-parse', 'HEAD').decode().strip(),
                                        'source_pins_sha256': cut.sha(out / 'source_pins.json')})
    try:
        wait = cut.run_gate(out, kind, compiler)
    except RuntimeError:
        wait = cut.read(out / f'{kind}_wait.json')
    assert wait['terminal'] and cut.terminal(wait['controller'])
    return wait


def build(label):
    require_no_reviewer()
    changed = verify_production()
    pins = source_pins(changed)
    previous, _ = baseline()
    before = graph()
    out = HERE / f'build{label}'
    out.mkdir()
    manifest = out / 'source_pins.json'
    cut.save(manifest, pins)
    wait = terminal_build(out, BUILD, TARGETS, 'build')
    verify(pins)
    assert verify_production() == changed
    plan = cut.read(out / 'build_plan.json')
    solver, driver = (BUILD / target for target in TARGETS)
    binary_sha = cut.sha(solver) if solver.is_file() else None
    test_sha = cut.sha(driver) if driver.is_file() else None
    warnings = inherited['warnings'](out / 'build_outer.log')
    passed = (wait['returncode'] == 0 and binary_sha and test_sha
              and binary_sha != previous['binary_sha256'] and test_sha != previous['test_binary_sha256'])
    receipt = {
        'state': 'terminal', 'passed': bool(passed), 'build': label, 'exit_code': wait['returncode'],
        'base': BASE, 'baseline_build': BASE_LABEL, 'source_commit': plan['source_commit'],
        'pins_verified': True, 'changed': changed, 'source_pins_sha256': cut.sha(manifest),
        'production_diff_sha256': cut.sha(PATCH), 'graph_before': before, 'graph_after': graph(),
        'binary': str(solver), 'binary_sha256': binary_sha, 'test_binary': str(driver),
        'test_binary_sha256': test_sha, 'warnings': warnings, 'wait': wait,
    }
    cut.save(out / 'build_status.json', receipt)
    return receipt['passed']


def verify_build(label):
    out = HERE / f'build{label}'
    receipt = cut.read(out / 'build_status.json')
    manifest = out / 'source_pins.json'
    assert receipt['passed'] and receipt['build'] == label and receipt['base'] == BASE
    assert cut.sha(manifest) == receipt['source_pins_sha256']
    assert verify_production() == receipt['changed']
    assert not git('diff', '--name-only', receipt['source_commit'], '--', *ROOTS)
    verify(cut.read(manifest))
    for key in ('binary', 'test_binary'):
        assert cut.sha(Path(receipt[key])) == receipt[key + '_sha256']
    assert graph() == receipt['graph_after']
    assert cut.terminal(receipt['wait']['controller'])
    return receipt


def check(label):
    """Dry authentication: order, production diff, baseline and inherited pins; no build, no solver."""
    require_no_reviewer()
    changed = verify_production()
    pins = source_pins(changed)
    receipt, _ = baseline()
    assert not (HERE / f'build{label}').exists(), f'build{label} already exists'
    print(f'ZR1 build{label} inputs authenticated: base {BASE}, baseline build{BASE_LABEL} '
          f'({receipt["source_commit"][:10]}), {len(changed)} changed files, {len(pins)} pins, '
          f'{WORKERS} workers in {BUILD}.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    parser.add_argument('--check', action='store_true', help='authenticate the inputs only; no build')
    args = parser.parse_args()
    raise SystemExit(not (check if args.check else build)(args.label))
