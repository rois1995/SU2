"""Build the SURF1A binaries (build 698: SU2_CFD and test_driver) and authenticate them against the PORT1A build697 pins.

Copied from PORT1A/build_fp3.py (itself QC1's relabelled). Changed: labels; base = the parent commit of the SURF1A
production commit (constant BASE below; `--check` and the build refuse while it is FILL_ME), baseline build =
PORT1A/build697, order = inputs/SURF1A_PLAN.md with its repository-relative sha file, source check = the Codex release
of that revision (reviews/codex_review_surf1a_passN.md with its order record reviews/order_passN.sha256, or the user
release record reviews/user_release_passN.txt), the reviewed staged files (the section 2.6 table of the order; eleven since rev 6) of which ONE is new (NEW_FILE below: it must
be absent at BASE and present in the production commit; it is an include, so the build graph stays build 697's).
At most 3 build workers, nice 19.

The build tree is shared by every build (BUILD below): building 698 replaces the build-697 binaries (an archived copy
of the build-697 test driver is zr_drv/test_driver_port1a_697). The build is therefore refused while any process still
runs one of these binaries.

Modes:
  python3 -B build_fp3.py 698 --self-check  dry, works while BASE is FILL_ME (evidence read at DECLARED_PARENT); it
                                            needs the released order (inputs/SURF1A_PLAN.md and the release records)
  python3 -B build_fp3.py 698 --check       dry authentication of order, production diff, baseline and pins
  python3 -B build_fp3.py 698               the build (one owned heavy job, nice 19, -j 3)
"""

from argparse import ArgumentParser
from pathlib import Path
import re
import runpy
import subprocess

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
DEF1 = NIGHT / 'DEF1'
ZR1 = NIGHT / 'ZR1'

# ---------------------------------------------------------------------------------------------------------------
# FILL ME: the parent commit of the SURF1A production commit (the commit whose diff is production.diff).
# Every non-dry path refuses while this is FILL_ME.
FILL_ME = 'FILL_ME'
BASE = '7bb877d086'
# ---------------------------------------------------------------------------------------------------------------
# (Codex QC1 pass 11, blocker 1) The fixed release, filled by release_steps.sh: the production commit (parent BASE, the
# reviewed files), the digest of the reviewed staged-file manifest and the digest of the release verdict.
PRODUCTION_COMMIT = '3c73ce84352c0ccd1938650e273d0726c639f4f6'
MANIFEST_SHA = 'e56be5b472d77af4e514acd8d7687d8b167919770f393ea8a0f291089fff614f'
VERDICT_SHA = '7e708c67181fc93ba7a984185f688cff2c66459946a23fe1fbb2ef0d9e516d8c'
# Dry self-checks only: committed evidence is read here while BASE is FILL_ME. The PORT1A build-697 receipts
# (PORT1A/build697/build_status.json and source_pins.json) are committed; they are read at the current HEAD (baseline()
# also requires that no production file and not AGENTS.md changed between the build-697 source commit 9f080d5b94 and
# HEAD). After the release BASE is used.
DECLARED_PARENT = 'HEAD'

ROOTS = ('Common', 'SU2_CFD', 'UnitTests', 'TestCases', 'config_template.cfg')
ORDER = HERE / 'inputs/SURF1A_PLAN.md'
ORDER_SHA = '78c05c20fd9a053cacdb7cba2cade1d35268c63a6b8c78f5b09e3c9d6ba267fe'  # SURF1A_PLAN.md, the released revision (filled by release_steps.sh)
SOURCE_CHECK = HERE / 'reviews/codex_review_surf1a_pass10.md'  # "No blocker: release" (or the user release record)
PATCH = HERE / 'production.diff'
PC1 = NIGHT / 'PC1'
ZR2 = NIGHT / 'ZR2'
QC1 = NIGHT / 'QC1'
PORT1A = NIGHT / 'PORT1A'
BASE_BUILD = PORT1A / 'build697'
BASE_LABEL = 697
LABEL = 698
# The one new production file of SURF1A (an include of CNativeLocalCore3DSurface.cpp): absent at BASE, added by the
# production commit. Every other changed file is tracked at BASE.
NEW_FILE = 'Common/src/adaptation/native_local/CNativeLocalCore3DSurfaceFlips.inc'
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
                         'the SURF1A production commit first.')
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
    """The order file and its sha file, and (Codex CO1 pass 2, blocker 5) the source check: a Codex review whose final
    line is exactly 'No blocker: release' and which names the released order digest in its prompt record, bound by its
    own lines to the order and staged-manifest digests (verdict_binding; for a user release, the user record carries
    those lines). Every path (self-check, --check, the build, verify_build) passes here."""
    assert cut.sha(ORDER) == ORDER_SHA, ORDER
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == ORDER_SHA and (cut.REPO / name).resolve() == ORDER, name
    assert SOURCE_CHECK.is_file() and SOURCE_CHECK.name != 'FILL_RELEASE.md', SOURCE_CHECK
    lines = SOURCE_CHECK.read_text().rstrip().splitlines()
    record = SOURCE_CHECK  # the release record that carries the verdict binding (below)
    if not (lines and lines[-1].strip() == 'No blocker: release'):
        # (user decision 2026-12-03, stop rule) a user release record names this review's digest
        decision = user_release_record()
        text = decision.read_text() if decision.is_file() else ''
        assert text.rstrip().splitlines()[-1:] == ['Release by user decision'] and \
            f'codex_review: {SOURCE_CHECK.name} sha256 {cut.sha(SOURCE_CHECK)}' in text.splitlines(), \
            f'{SOURCE_CHECK} does not end with the release verdict and has no user release record'
        if base_filled():
            assert decision.read_bytes() == git('show', f'HEAD:{decision.relative_to(cut.REPO)}'), decision
        record = decision
    released = release_record()
    assert released.read_text().split()[0] == ORDER_SHA, f'{released} must name the reviewed order digest {ORDER_SHA}'
    staged_manifest()  # the reviewed staged files are sealed with the release pass (Codex QC1 pass 2, blocker 7)
    verdict_binding(record)
    # (Codex QC1 pass 9, blocker 5) The verdict file itself is bound by its committed digest.
    verdict = verdict_record()
    assert verdict.read_text().split()[0] == cut.sha(SOURCE_CHECK), f'{SOURCE_CHECK} differs from {verdict}'
    if base_filled():  # after the release: the digest is the committed one (Codex QC1 pass 10, blocker 7)
        assert verdict.read_bytes() == git('show', f'HEAD:{verdict.relative_to(cut.REPO)}'), verdict


def verdict_binding(record):
    """(Codex SURF1A pass 1, blocker 4) The release record (the Codex verdict, or the user release record) names the
    exact reviewed inputs in two lines of its own: `order_sha256: <ORDER_SHA>` and `staged_manifest_sha256: <sha256 of
    reviews/staged_code_passN.sha256>`; and staged_code/ holds exactly the manifest's files with its digests (the same
    checks as release_steps.sh before the copy)."""
    manifest, rows = staged_manifest()
    lines = {line.strip() for line in record.read_text().splitlines()}
    assert f'order_sha256: {ORDER_SHA}' in lines, f'{record} does not name the order digest {ORDER_SHA}'
    assert f'staged_manifest_sha256: {cut.sha(manifest)}' in lines, f'{record} does not name the digest of {manifest}'
    staged = HERE / 'staged_code'
    assert sorted(path.name for path in staged.iterdir() if path.is_file()) == sorted(rows), staged
    for name, digest in rows.items():
        assert cut.sha(staged / name) == digest, f'staged_code/{name} differs from {manifest}'


def user_release_record():
    return SOURCE_CHECK.with_name(SOURCE_CHECK.name.replace('codex_review_surf1a_', 'user_release_')).with_suffix('.txt')


def verdict_record():
    """The committed digest of the released verdict (reviews/verdict_passN.sha256, written by release_steps.sh)."""
    return SOURCE_CHECK.with_name(SOURCE_CHECK.name.replace('codex_review_surf1a_', 'verdict_')).with_suffix('.sha256')


def release_record():
    """The order-digest record written when the released review pass was started (reviews/order_passN.sha256)."""
    return SOURCE_CHECK.with_name(SOURCE_CHECK.name.replace('codex_review_surf1a_', 'order_')).with_suffix('.sha256')


def staged_manifest():
    """(Codex QC1 pass 2, blocker 7) The sha256 of each reviewed staged file, written when the released pass started
    (reviews/staged_code_passN.sha256): {file name: digest}."""
    path = SOURCE_CHECK.with_name(SOURCE_CHECK.name.replace('codex_review_surf1a_', 'staged_code_')).with_suffix('.sha256')
    rows = dict(reversed(line.split()) for line in path.read_text().splitlines() if line.strip())
    # The file set is the section 2.6 table of the released order (rev 6: ten production files, one of them the new
    # include, and the test file), never a count written here.
    table = dict(re.findall(r'^\| `([A-Za-z0-9_.]+)` \| `[^`]+` \| `([0-9a-f]{64})` \|$', ORDER.read_text(), re.M))
    assert table and rows == table, (path, sorted(rows), sorted(table))
    return path, rows


def verify_production():
    require_base()
    # The working tree is exactly the fixed production commit (whose parent is BASE), the manifest and the verdict are
    # the released ones; a later commit or a local edit of a production file, the manifest or the verdict is refused.
    assert FILL_ME not in (PRODUCTION_COMMIT, MANIFEST_SHA, VERDICT_SHA), 'release constants not filled'
    assert git('rev-parse', f'{PRODUCTION_COMMIT}^').decode().strip() == git('rev-parse', BASE).decode().strip()
    assert not git('diff', '--name-only', PRODUCTION_COMMIT, '--', *ROOTS), 'production tree differs from the release'
    assert cut.sha(staged_manifest()[0]) == MANIFEST_SHA and cut.sha(SOURCE_CHECK) == VERDICT_SHA
    assert not git('status', '--porcelain', '-uno', '--', *ROOTS)
    assert git('diff', '--no-ext-diff', BASE, '--', *ROOTS) == PATCH.read_bytes()
    assert (cut.REPO / 'AGENTS.md').read_bytes() == git('show', f'{BASE}:AGENTS.md')
    changed = git('diff', '--name-only', BASE, '--', *ROOTS).decode().splitlines()
    assert changed and all((cut.REPO / name).is_file() for name in changed), changed
    # SURF1A adds exactly one file: NEW_FILE is absent at BASE and in the changed set; every other changed file is
    # tracked at BASE.
    added = git('diff', '--name-only', '--diff-filter=A', BASE, '--', *ROOTS).decode().splitlines()
    assert added == [NEW_FILE] and NEW_FILE in changed, added
    # Every changed file is a reviewed staged file, byte for byte, and every reviewed staged file is installed.
    _, manifest = staged_manifest()
    assert sorted(Path(name).name for name in changed) == sorted(manifest), (changed, sorted(manifest))
    for name in changed:
        assert cut.sha(cut.REPO / name) == manifest[Path(name).name], name
    return sorted(changed)


def baseline():
    receipt = cut.read(from_base(BASE_BUILD / 'build_status.json'))
    manifest = from_base(BASE_BUILD / 'source_pins.json')
    assert receipt['passed'] and receipt['build'] == BASE_LABEL
    assert cut.sha(manifest) == receipt['source_pins_sha256']
    # The PORT1A build-697 binary's source commit and the SURF1A base carry the same production tree (only evidence since).
    assert not git('diff', '--name-only', receipt['source_commit'], evidence_base(), '--', *ROOTS, 'AGENTS.md')
    return receipt, cut.read(manifest)


def source_pins(changed):
    verify_order()
    _, pins = baseline()
    order = cut.REPO / 'AGENTS.md'
    changed = {str(cut.REPO / name) for name in changed} | {str(order)}
    verify({name: digest for name, digest in pins.items() if name not in changed})
    evidence = [ORDER, ORDER.with_suffix('.sha256'), SOURCE_CHECK, release_record(), verdict_record(),
                staged_manifest()[0], PATCH,
                HERE / 'build_fp3.py',
                *(from_base(DEF1 / name) for name in ('build_fp3.py', 'run_controls.py', 'legacy_config.py'))]
    pins.update({str(path): cut.sha(path) for path in [*map(Path, changed), *evidence]})
    return pins


def graph():
    return {name: cut.sha(BUILD / name) for name in ('build.ninja', 'compile_commands.json')}


def terminal_build(out, folder, targets, kind):
    """DEF1's terminal build with the QC1 / PORT1A / SURF1A worker limit (nice 19, single-threaded libraries, TMPDIR on 4TB)."""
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
    assert label == LABEL, f'SURF1A builds only build{LABEL}'
    require_no_reviewer()
    require_binaries_idle()
    changed = verify_production()
    pins = source_pins(changed)
    previous, _ = baseline()
    before = graph()
    # (Codex QC1 pass 10, blocker 2) SURF1A adds one file, an include (no build-graph input, as QC1's rung include): the
    # graph must be build 697's, before and after the build.
    assert before == previous['graph_after'], f'build graph differs from build {BASE_LABEL}: {before}'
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
    passed = (wait['returncode'] == 0 and binary_sha and test_sha and graph() == previous['graph_after']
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
    print(f'SURF1A build{label}: passed={receipt["passed"]} exit={wait["returncode"]} '
          f'binary={binary_sha} test={test_sha}', flush=True)
    return receipt['passed']


def verify_build(label):
    verify_order()  # the release verdict and its order-digest record also hold on the resume path (Codex CO1 pass 3)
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
    assert label == LABEL, f'SURF1A builds only build{LABEL}'
    resolved = require_base()
    require_no_reviewer()
    changed = verify_production()
    pins = source_pins(changed)
    receipt, _ = baseline()
    assert not (HERE / f'build{label}').exists(), f'build{label} already exists'
    head_parent = git('rev-parse', 'HEAD^').decode().strip()
    users = binary_users()
    print(f'SURF1A build{label} inputs authenticated: base {BASE} ({resolved[:10]}; HEAD^ is {head_parent[:10]}), '
          f'baseline build{BASE_LABEL} ({receipt["source_commit"][:10]}), {len(changed)} changed files, '
          f'{len(pins)} pins, {WORKERS} workers in {BUILD}; binary users now: {len(users)}.')
    return True


def self_check(label):
    """Dry and BASE-independent: order and sha file, PORT1A build697 baseline and its pins on the current tree."""
    assert label == LABEL, f'SURF1A builds only build{LABEL}'
    verify_order()
    receipt, pins = baseline()
    order = str(cut.REPO / 'AGENTS.md')
    verify({name: digest for name, digest in pins.items() if name != order})
    for name in ('build_fp3.py', 'run_controls.py', 'legacy_config.py'):
        from_base(DEF1 / name)
    # the release verdict (Codex or the user release record) is checked in verify_order above
    state = f'BASE={BASE}' if base_filled() else f'BASE is FILL_ME (--check refuses; evidence read at {DECLARED_PARENT})'
    print(f'SURF1A build{label} self-check: order {ORDER_SHA[:12]} and sha file verified, baseline build{BASE_LABEL} '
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
