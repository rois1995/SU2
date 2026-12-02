"""Build the ZR2 binaries (build 693: SU2_CFD and test_driver) and authenticate them against the ZR1 build692 pins.

ZR1/build_fp3.py pattern. Differences: base = the parent commit of the ZR2 production commit (constant BASE below,
filled in by hand; `--check` and the build refuse while it is FILL_ME), baseline build = ZR1/build692, order =
inputs/ZR2_PLAN.md (rev 3) with its repository-relative sha file, source check = the Codex release of rev 3
(reviews/codex_review_zr2_pass3.md), at most 3 build workers, nice 19.

The build tree is shared by every build (BUILD below): building 693 replaces the build-692 binaries. The build is
therefore refused while any process still runs one of these binaries (for example a ZR1 control).

Modes:
  python3 -B build_fp3.py 693 --self-check  dry, works while BASE is FILL_ME (evidence read at DECLARED_PARENT)
  python3 -B build_fp3.py 693 --check       dry authentication of order, production diff, baseline and pins
  python3 -B build_fp3.py 693               the build (one owned heavy job, nice 19, -j 3)
"""

from argparse import ArgumentParser
from pathlib import Path
import runpy
import subprocess

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
DEF1 = NIGHT / 'DEF1'
ZR1 = NIGHT / 'ZR1'

# ---------------------------------------------------------------------------------------------------------------
# FILL ME: the parent commit of the ZR2 production commit (the commit whose diff is production.diff).
# Expected: c2523ceecb (HEAD when these scripts were prepared). Every non-dry path refuses while this is FILL_ME.
FILL_ME = 'FILL_ME'
BASE = 'c0ec2501e7'
# ---------------------------------------------------------------------------------------------------------------
DECLARED_PARENT = 'c2523ceecb'  # dry self-checks only: committed evidence is read here while BASE is FILL_ME

ROOTS = ('Common', 'SU2_CFD', 'UnitTests', 'TestCases', 'config_template.cfg')
ORDER = HERE / 'inputs/ZR2_PLAN.md'
ORDER_SHA = '147d457148d4d45be4ec2c01de7c6c138c3998b1eb05c5379cc8241f2b28ad3b'  # ZR2_PLAN.md rev 3
SOURCE_CHECK = HERE / 'reviews/codex_review_zr2_pass3.md'  # "No blocker: release"
PATCH = HERE / 'production.diff'
PC1 = NIGHT / 'PC1'
BASE_BUILD = ZR1 / 'build692'
BASE_LABEL = 692
LABEL = 693
WORKERS = 3

inherited = runpy.run_path(str(DEF1 / 'build_fp3.py'))
BUILD, TMP, TOOLS, cut, verify = (inherited[name] for name in ('BUILD', 'TMP', 'TOOLS', 'cut', 'verify'))
TARGETS = ('SU2_CFD/src/SU2_CFD', 'UnitTests/test_driver')


def git(*args):
    return subprocess.check_output(['git', *args], cwd=cut.REPO)


def base_filled():
    return BASE != FILL_ME


def require_base():
    """Every path that builds or authenticates a build needs the real base commit."""
    if not base_filled():
        raise SystemExit(f'Refused: BASE in {Path(__file__).resolve()} is FILL_ME; set it to the parent commit of '
                         'the ZR2 production commit first.')
    resolved = git('rev-parse', '--verify', f'{BASE}^{{commit}}').decode().strip()
    # The production commit sits on top of BASE (its parent); later evidence commits may follow.
    subprocess.run(['git', 'merge-base', '--is-ancestor', resolved, 'HEAD'], cwd=cut.REPO, check=True)
    return resolved


def evidence_base():
    """The commit that committed evidence is authenticated at (DECLARED_PARENT only while BASE is FILL_ME)."""
    return BASE if base_filled() else DECLARED_PARENT


def require_no_reviewer():
    command = ['systemctl', '--user', 'list-units', '--state=active,activating', '--plain',
               '--no-legend', '--no-pager', 'reviewer-*']
    active = subprocess.check_output(command, text=True).strip()
    if active:
        raise RuntimeError(f'Active reviewer unit blocks another launch: {active}')


def binary_users():
    """Processes (any owner visible in /proc) whose command line names a binary of the shared build tree."""
    targets = tuple(str(BUILD / target) for target in TARGETS)
    users = []
    for proc in Path('/proc').glob('[0-9]*'):
        try:
            words = (proc / 'cmdline').read_bytes().split(b'\0')
        except OSError:
            continue
        text = [word.decode(errors='replace') for word in words if word]
        if any(word in targets for word in text):
            users.append({'pid': int(proc.name), 'argv': text[:6]})
    return users


def require_binaries_idle():
    users = binary_users()
    if users:
        raise RuntimeError(f'Refused: the shared build binaries are in use (a build would replace them): {users[:3]}')


def from_base(path):
    """Authenticate committed baseline evidence without needing the old binaries."""
    assert path.read_bytes() == git('show', f'{evidence_base()}:{path.relative_to(cut.REPO)}'), path
    return path


def verify_order():
    assert cut.sha(ORDER) == ORDER_SHA, ORDER
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == ORDER_SHA and (cut.REPO / name).resolve() == ORDER, name


def verify_production():
    require_base()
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
    # The ZR1 binary's source commit and the ZR2 base carry the same production tree (only evidence since).
    assert not git('diff', '--name-only', receipt['source_commit'], evidence_base(), '--', *ROOTS, 'AGENTS.md')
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
    """DEF1's terminal build with the ZR2 worker limit (nice 19, single-threaded libraries, TMPDIR on 4TB)."""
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
    assert label == LABEL, f'ZR2 builds only build{LABEL}'
    require_no_reviewer()
    require_binaries_idle()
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
    print(f'ZR2 build{label}: passed={receipt["passed"]} exit={wait["returncode"]} '
          f'binary={binary_sha} test={test_sha}', flush=True)
    return receipt['passed']


def verify_build(label):
    require_base()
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
    assert label == LABEL, f'ZR2 builds only build{LABEL}'
    resolved = require_base()
    require_no_reviewer()
    changed = verify_production()
    pins = source_pins(changed)
    receipt, _ = baseline()
    assert not (HERE / f'build{label}').exists(), f'build{label} already exists'
    head_parent = git('rev-parse', 'HEAD^').decode().strip()
    users = binary_users()
    print(f'ZR2 build{label} inputs authenticated: base {BASE} ({resolved[:10]}; HEAD^ is {head_parent[:10]}), '
          f'baseline build{BASE_LABEL} ({receipt["source_commit"][:10]}), {len(changed)} changed files, '
          f'{len(pins)} pins, {WORKERS} workers in {BUILD}; binary users now: {len(users)}.')
    return True


def self_check(label):
    """Dry and BASE-independent: order and sha file, ZR1 build692 baseline and its pins on the current tree."""
    assert label == LABEL, f'ZR2 builds only build{LABEL}'
    verify_order()
    receipt, pins = baseline()
    order = str(cut.REPO / 'AGENTS.md')
    verify({name: digest for name, digest in pins.items() if name != order})
    for name in ('build_fp3.py', 'run_controls.py', 'legacy_config.py'):
        from_base(DEF1 / name)
    assert SOURCE_CHECK.read_text().rstrip().endswith('No blocker: release'), SOURCE_CHECK
    state = f'BASE={BASE}' if base_filled() else f'BASE is FILL_ME (--check refuses; evidence read at {DECLARED_PARENT})'
    print(f'ZR2 build{label} self-check: order {ORDER_SHA[:12]} and sha file verified, baseline build{BASE_LABEL} '
          f'({receipt["source_commit"][:10]}) and its {len(pins)} pins hold on the current tree; {state}; '
          f'production.diff present: {PATCH.is_file()}; build{label} exists: {(HERE / f"build{label}").exists()}; '
          f'binary users now: {len(binary_users())}.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='authenticate the inputs only; no build (needs BASE)')
    mode.add_argument('--self-check', action='store_true', help='dry, BASE-independent checks')
    args = parser.parse_args()
    action = check if args.check else self_check if args.self_check else build
    raise SystemExit(not action(args.label))
