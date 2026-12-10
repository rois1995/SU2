"""Launch CL17 (MEM, the CL loop step of its gate chain, a REPORT for the identity item MEM): the CL16 four-event
workflow with MEM build 702, patch key ABSENT.

Copied from N/GB3/CL16/run_cl16.py with every name shifted by one item (CL16 -> CL17, CL15 -> CL16, GB3 -> MEM,
F1 -> GB3, 701 -> 702, 700 -> 701); CL15 (F1 build 700) leaves the comparison set and stays an old binary (MEM; the
GB3 text read: CL14 (PREP1 build 699) leaves the comparison set and stays an old binary);
the CL11 comparison (QC1 build 696, sealed by PORT1A in PORT1A/CL12/cl11_report_sealed.json) is GB3's text
unchanged. The lock file of the shared launch guard (SURF1A/launch_guard.sh, su2-surf1a-launch-guard.lock) is kept on
purpose: MEM, GB3, PREP1 and SURF1A chains exclude each other.
Same folder depth (night/MEM/CL17). Same
sealed CL3/CL4 inputs, configuration (unchanged; ADAP_NATIVE_LOCAL_PATCH absent, surface option on, no ADAP_NORM /
ADAP_HGRAD), environment, controller, watchdog and rank receipts as CL8 / CL10 / CL11 / CL16 (run_cl10.py pattern).
Differences to CL16:
- the binary is MEM build 702 (N/MEM/build702), authenticated by `MEM/build_fp3.py verify_build` (committed
  at HEAD); the order is MEM/inputs/MEM_ORDER.txt and its digest is read from that module (ORDER_SHA) at run time;
- the binary must differ from the CL8, CL9, CL10, CL11, CL12, CL13, CL14, CL15 and CL16 binaries (builds 691, 692, 693,
  696, 697, 698, 699, 700, 701);
- MEM is an identity item (no payload change expected): CL16 (GB3 build 701, the run before MEM) is the payload
  comparison (a report; equality is expected, the G5 S identity is the gate); CL11, CL10 and CL8 stay comparison runs;
  the CL16 report is sealed in cl16_report_sealed.json (this folder), as GB3 sealed the CL15 report; its run.cfg and
  the gzip copies of its report and rank-0 log are committed by the MEM release;
- the run folder is MEM/CL17/run (never the CL16 run); the launch is also refused while any other su2-* user unit
  (every unit of this project; not the one running this script) is active.
Rev 4 (Codex SURF1A pass 3, blocker 3): `launch` and `relaunch` pass the launch_guard.sh admission (launch_admission:
the shared exclusive lock, the strict unit query, exit 4 inside a gated unit except the gate chain's CL17 step, which
the chain admits through SU2_MEM_GUARD_HOLDER=<chain PID> while it holds the lock).
Without a passed build-702 receipt, a released order and a filled MEM BASE the launch is refused.
"""

from argparse import ArgumentParser
from datetime import datetime
import difflib
import fcntl
import gzip
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
MEM = HERE.parent
NIGHT = MEM.parent
REPO = HERE.parents[6]
CL8 = NIGHT / 'CL8'
CL10 = NIGHT / 'CL10'
CL11 = NIGHT / 'CL11'
GB3 = NIGHT / 'GB3'
CL16 = GB3 / 'CL16'
QC1 = NIGHT / 'QC1'
ZR2 = NIGHT / 'ZR2'
MODE = 'CL17'
BUILD = 702
BUILD_DIR = MEM / f'build{BUILD}'
BUILD_STATUS = BUILD_DIR / 'build_status.json'
ORDER = MEM / 'inputs/MEM_ORDER.txt'
UNRELEASED_ORDER = 'FILL_ORDER_SHA'  # MEM/build_fp3.py ORDER_SHA before the release
CL8_BINARY_SHA = '542ef09f2911be5f0be04cbc7e1814014803926cb23800b33d3ba0c9423efa13'  # PC1 build 691
CL9_BINARY_SHA = 'b2ed0ec246ddc54fa76ad6e7730c6103fdc0681c659086ce0f25323c0c62aeda'  # ZR1 build 692
CL10_BINARY_SHA = '8780035d960b8334e4befe2b399cbb84839e3cf5f515d50aa9a7c7aa717f93fd'  # ZR2 build 693
CL10_BUILD_STATUS = ZR2 / 'build693/build_status.json'
CL11_BINARY_SHA = 'e542615cdf2cc230ff2039c1bcf739d2d423e807068e891ea3c28bc463f253fa'  # QC1 build 696
CL11_BUILD_STATUS = QC1 / 'build696/build_status.json'
CL12_BINARY_SHA = '68871c6206f2da2200e5239b30aa54cfda3362013df92d42201a5632cc11bb40'  # PORT1A build 697
CL13_BINARY_SHA = '780089bc558d43d8e14ee5853ebfd7bab6f3dc9b11b50654f3f035205f75b669'  # SURF1A build 698
CL14_BINARY_SHA = '7c23785eca918ae400857aef7853fcea892a0cdbf42cc3dad4ec4d9db8696e85'  # PREP1 build 699
CL15_BINARY_SHA = '79ee1a8989667aa209a2ad7bc41f0a87a4d1cfb7b2846ff5225bb8734e2ec1d1'  # F1 build 700 (old binary)
CL16_BINARY_SHA = 'a5fa0af37d63d3be2eb851b5989ca04b878945aa81d2c03d9a1cbec6ef9207e4'  # GB3 build 701
CL16_BUILD_STATUS = GB3 / 'build701/build_status.json'
OLD_BINARIES = (CL8_BINARY_SHA, CL9_BINARY_SHA, CL10_BINARY_SHA, CL11_BINARY_SHA, CL12_BINARY_SHA, CL13_BINARY_SHA,
                CL14_BINARY_SHA, CL15_BINARY_SHA, CL16_BINARY_SHA)
KEY = 'ADAP_NATIVE_LOCAL_PATCH'
SURFACE = 'ADAP_NATIVE_LOCAL_SURFACE= YES\n'
LABEL = ('MEM (identity) default: ADAP_NATIVE_LOCAL_PATCH omitted, follows ADAP_NATIVE_LOCAL_SURFACE= YES '
         '(patch closure, focus shift with long-edge pull, closure-pass surface flips, pass-6 splits)')
EVENTS = 4
PAYLOADS = tuple(name for event in range(1, EVENTS + 1) for name in (
    f'adapted_mesh_adap_{event:05d}.su2', f'adapted_mesh_adap_{event:05d}.su2.native_ref',
    f'restart_flow_adap_{event:05d}.dat'))
CL10_CASE = CL10 / 'run'
CL10_REPORT = CL10 / 'reports/CL10_693.json'
CL10_SEALED = CL11 / 'cl10_report_sealed.json'  # QC1's sealed record of the CL10 report (committed)
CL11_CASE = CL11 / 'run'
CL11_REPORT = CL11 / 'reports/CL11_696.json'
CL11_SEALED = NIGHT / 'PORT1A/CL12/cl11_report_sealed.json'  # PORT1A's sealed record of the CL11 report (committed)
CL16_CASE = CL16 / 'run'
CL16_REPORT = CL16 / 'reports/CL16_701.json'
CL16_SEALED = HERE / 'cl16_report_sealed.json'  # MEM's sealed record of the CL16 report
GATED_UNITS = ('su2-*.service',)  # services only (2026-12-07): a waiting timer is not a job;  # every unit of this project (the gate chain's rule)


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


def mem_build(require_committed=True):
    """The MEM build module, loaded by path under its own name (several night folders have a build_fp3.py). For a
    launch it must be the committed text (the CL9 / CL10 / CL11 / CL16 rule); the dry self-check may read the working
    copy."""
    path = MEM / 'build_fp3.py'
    if require_committed:
        committed(path)
    spec = importlib.util.spec_from_file_location('mem_build_fp3', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert module.ORDER == ORDER and module.LABEL == BUILD, (module.ORDER, module.LABEL)
    return module


def released_order_sha(tools):
    """The order digest named by the MEM build module; refused while it is still the placeholder."""
    if tools.ORDER_SHA == UNRELEASED_ORDER:
        raise SystemExit(f'Refused: MEM/build_fp3.py ORDER_SHA is {UNRELEASED_ORDER}; MEM_ORDER.txt is not released.')
    return tools.ORDER_SHA


def authenticate():
    """Build 702 as the MEM gates authenticate it: order and release verdict, production diff against BASE, source
    pins, binaries, graph, terminal build. A missing or failed receipt refuses; nothing is guessed."""
    if not BUILD_STATUS.is_file():
        raise SystemExit(f'Refused: no build {BUILD} receipt ({BUILD_STATUS}); the build is not terminal.')
    receipt = inherited.load(BUILD_STATUS)
    if receipt.get('state') != 'terminal' or receipt.get('passed') is not True or receipt.get('build') != BUILD:
        raise SystemExit(f'Refused: build {BUILD} receipt is not a passed terminal build: '
                         f'state={receipt.get("state")} passed={receipt.get("passed")}')
    tools = mem_build()
    released_order_sha(tools)
    tools.verify_order()
    receipt = tools.verify_build(BUILD)
    assert receipt['binary_sha256'] not in OLD_BINARIES, 'build 702 must be a new solver binary (not CL8-CL16)'
    return receipt


def mem_state():
    """Report only: the MEM gate chain before CL17 (receipts of the gates before CL17 and the S reference)."""
    log = MEM / 'gate_chain.log'
    text = log.read_text(errors='replace') if log.is_file() else ''
    controls = MEM / 'controls' / f'build{BUILD}'
    receipts = {name: controls / f'{name}.json'
                for name in ('fixtures', 'serial_fixtures', 'no_identity', 'step1_scoped', 'prefix_identity')}
    receipts.update({'OFF': MEM / f'G5/build{BUILD}/OFF/case_summary.json',
                     'CORE': MEM / f'G5/build{BUILD}/CORE/case_summary.json',
                     'S1': MEM / f'G5/build{BUILD}/S1/case_summary.json',
                     'S2': MEM / f'G5/build{BUILD}/S2/case_summary.json',
                     'reference': MEM / 'accepted_reference.json',
                     'reference_candidate': MEM / 'accepted_reference_candidate.json'})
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
    """Active su2-* units (every unit of this project) other than this script's own unit (one owned heavy job at a
    time)."""
    listed = subprocess.check_output(['systemctl', '--user', 'list-units', '--state=active,activating', '--no-legend',
                                      '--plain', '--no-pager', *GATED_UNITS], text=True)
    mine = own_unit()
    return '\n'.join(line for line in listed.splitlines() if line.strip() and line.split()[0] != mine).strip()


# (Codex SURF1A pass 3, blocker 3; pass 4, blocker 6) The launch admission of SURF1A/launch_guard.sh, in Python (same
# lock file, same strict unit query, exit 4 inside a gated unit), and the unit that carries every CL17 run:
# - the controller and its ranks always run inside the systemd user unit su2-mem-cl17-<build>[-repeat]; mpirun is a
#   child of the controller, so the ranks live and die with the unit, and every later guarded launch (gate chain, A/B,
#   scratch chain, CL17) and the release see that unit live through the strict query, even when nothing holds the lock;
# - lock and unit lifetimes: the HOLDER (the gate chain, or a standalone `run_cl17.py launch|relaunch` started outside
#   any unit) takes the lock, waits until no gated unit is live, starts the unit with SU2_MEM_GUARD_HOLDER=<holder
#   PID> and waits for it. The unit admits the launch only when that PID is a running holder (gate_chain.sh, or
#   run_cl17.py launch|relaunch) with an open descriptor on the lock file and the lock is held. If the holder dies
#   after the unit started, the lock is released but the ranks stay inside the live unit; if it dies before, the unit
#   refuses to start the run. A unit never takes the lock itself (the holder has it: no deadlock).
GUARD_RUNTIME = Path(f'/run/user/{os.getuid()}')
GUARD_LOCK = (GUARD_RUNTIME / 'su2-surf1a-launch-guard.lock' if GUARD_RUNTIME.is_dir()
              else Path(f'/tmp/su2-surf1a-launch-guard-{os.getuid()}.lock'))
GUARD_HOLDER = 'SU2_MEM_GUARD_HOLDER'
UNIT_ENV_PREFIXES = ('OMP', 'OPENBLAS', 'MKL', 'TMPDIR')  # the replays' setenv pattern (run_replay.py), no SU2_NATIVE_
_guard_fd = None  # the lock descriptor of a standalone holder, held until the process ends


def guard_log(text):
    print(f"{datetime.now().strftime('%F %T')} {text}", flush=True)


def guard_refuse(code, text):
    """launch_guard.sh exit codes: 4 inside a gated unit, 2 for every other refusal."""
    guard_log(text)
    raise SystemExit(code)


def live_gated_units(exclude=None):
    """launch_guard.sh guard_query: every su2-* user unit whose ACTIVE state is not terminal (inactive or failed) is
    live; a failed query refuses (exit 2), it never means idle."""
    query = subprocess.run(['systemctl', '--user', 'list-units', '--all', '--no-legend', '--plain', '--no-pager',
                            *GATED_UNITS], capture_output=True, text=True)
    if query.returncode != 0:
        guard_refuse(2, f'REFUSED: the unit query failed: {(query.stdout + query.stderr).strip() or "no output"}')
    return [f'{fields[0]}({fields[2]}/{fields[3] if len(fields) > 3 else "?"})'
            for fields in (line.split() for line in query.stdout.splitlines())
            if len(fields) >= 3 and fields[2] not in ('inactive', 'failed') and fields[0] != exclude]


def is_holder(argv):
    """A guard holder: the gate chain, or a standalone CL17 launch / relaunch."""
    words = [word.decode(errors='replace') for word in argv]
    return (any(word.endswith('gate_chain.sh') for word in words) or
            (any(word.endswith('run_cl17.py') for word in words) and any(word in ('launch', 'relaunch') for word in words)))


def holder_holds_lock(holder):
    """True when PID `holder` is a running holder (is_holder) with an open descriptor on GUARD_LOCK and the lock is
    held."""
    if not holder.isdigit():
        return False
    try:
        argv = Path(f'/proc/{holder}/cmdline').read_bytes().split(b'\0')
        descriptors = [os.readlink(path) for path in Path(f'/proc/{holder}/fd').iterdir()]
    except OSError:
        return False
    if not is_holder(argv) or str(GUARD_LOCK) not in descriptors:
        return False
    probe = os.open(GUARD_LOCK, os.O_RDONLY)
    try:
        fcntl.flock(probe, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        return True  # held (by the holder, which has the file open)
    else:
        fcntl.flock(probe, fcntl.LOCK_UN)
        return False
    finally:
        os.close(probe)


def take_lock():
    """Standalone holder: the exclusive lock (waiting, logged, while another holder has it), kept until exit; then
    wait until no gated unit is live (60 s polls)."""
    global _guard_fd
    try:
        _guard_fd = os.open(GUARD_LOCK, os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o644)
    except OSError as error:
        guard_refuse(2, f'REFUSED: cannot open {GUARD_LOCK}: {error}')
    try:
        fcntl.flock(_guard_fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        guard_log(f'WAIT for the launch lock {GUARD_LOCK} (another gate chain, A/B, scratch chain or release runs)')
        try:
            fcntl.flock(_guard_fd, fcntl.LOCK_EX)
        except OSError as error:
            guard_refuse(2, f'REFUSED: waiting for the launch lock failed: {error}')
        guard_log('launch lock taken')
    except OSError as error:
        guard_refuse(2, f'REFUSED: the launch lock call failed: {error}')
    first = True
    while units := live_gated_units():
        if first:
            guard_log(f'WAIT for live units: {" ".join(units)}')
            first = False
        time.sleep(60)
    if not first:
        guard_log('WAIT over')


def unit_name(repeat):
    return f'su2-mem-cl17-{BUILD}' + ('-repeat' if repeat else '')


def unit_argv(action, repeat, holder):
    """The guarded unit of a standalone launch: nice 19, the replays' setenv pattern (thread and TMPDIR variables of
    this environment, threads forced to 1), the holder marker; the controller runs this script's action inside it."""
    env = {key: value for key, value in os.environ.items() if key.startswith(UNIT_ENV_PREFIXES)}
    env.update(OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1')
    argv = ['systemd-run', '--user', '--wait', '--collect', f'--unit={unit_name(repeat)}', f'--working-directory={HERE}']
    argv += ['-p', 'MemoryMax=19G', '-p', 'MemorySwapMax=0']  # memory incident 2026-12-07: every heavy unit capped
    argv += [f'--setenv={key}={value}' for key, value in sorted(env.items())]
    argv += [f'--setenv={GUARD_HOLDER}={holder}', '/usr/bin/nice', '-n', '19', sys.executable, '-B',
             str(Path(__file__).resolve()), action, *(['--repeat'] if repeat else [])]
    return argv


def launch_admission(action, repeat):
    """Admission of `launch` / `relaunch`. Returns None when this process is the admitted controller inside its unit;
    otherwise (a standalone start outside any unit) takes the guard and returns the argv of the unit to start."""
    unit, holder = own_unit(), os.environ.pop(GUARD_HOLDER, None)
    if unit and unit.startswith('su2-'):
        if holder is None or unit != f'{unit_name(repeat)}.service':  # the chain step unit is su2-mem-cl17-702
            guard_refuse(4, f'REFUSED: started inside the gated unit {unit} without the holder marker')
        if not holder_holds_lock(holder):
            guard_refuse(2, f'REFUSED: {GUARD_HOLDER}={holder} is not a holder of {GUARD_LOCK}')
        if units := live_gated_units(exclude=unit):
            guard_refuse(2, f'REFUSED: other gated units are live ({" ".join(units)}); one owned heavy job at a time')
        guard_log(f'launch admitted in {unit} (the holder {holder} holds {GUARD_LOCK})')
        return None
    if holder is not None:
        guard_refuse(2, f'REFUSED: {GUARD_HOLDER} is set outside a CL17 unit')
    take_lock()
    return unit_argv(action, repeat, os.getpid())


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


def cl16_reference():
    """The CL16 run (GB3 build 701, the run before MEM; comparison only): committed launch / terminal / validation
    / shock receipt and run.cfg; its report is git-ignored, so its digest, label and payload hashes are sealed in
    cl16_report_sealed.json (this folder, committed) and the report (or its committed gzip copy) must match it. Files
    still on disk must match too (cl11_reference pattern)."""
    case = CL16_CASE
    committed_paths = {'launch': case / 'launch.json', 'terminal': case / 'terminal.json',
                       'validation': case / 'validation.json', 'shock': case / 'shock_measure_receipt.json'}
    for path in committed_paths.values():
        committed(path)
    launch, terminal = (inherited.load(committed_paths[name]) for name in ('launch', 'terminal'))
    assert launch['mode'] == 'CL16' and launch['build'] == 701 and launch['binary_sha256'] == CL16_BINARY_SHA
    assert launch['patch_key'] == 'absent'
    assert terminal['cause'] == 'natural' and terminal['returncode'] == 0
    assert terminal['all_owned_handles_terminal'] and not terminal['live_handles']
    config = case / 'run.cfg'
    committed(config)
    inherited.checked(config, launch['config_sha256'])
    assert terminal['inputs_verified_after'][str(config)]
    if CL16_BUILD_STATUS.is_file():
        assert inherited.load(CL16_BUILD_STATUS)['binary_sha256'] == CL16_BINARY_SHA
    sealed = inherited.load(CL16_SEALED)
    assert sealed['label'].startswith('CL16: loop run DONE'), sealed['label']
    hashes = {name: digest for name, digest in sealed['payload_hashes'].items() if name in PAYLOADS}
    packed = CL16_REPORT.with_name(CL16_REPORT.name + '.gz')  # the gzip copy committed by the MEM release (CL16_701.json.gz)
    if CL16_REPORT.is_file() or packed.is_file():
        raw = CL16_REPORT.read_bytes() if CL16_REPORT.is_file() else gzip.decompress(packed.read_bytes())
        assert hashlib.sha256(raw).hexdigest() == sealed['report_sha256'], CL16_REPORT
        report = json.loads(raw)
        assert report['label'].startswith('CL16: loop run DONE'), report['label']
        from_report = {}
        for cycle in report['outputs']:
            for row in cycle['files']:
                name = Path(row['path']).name
                if name in PAYLOADS:
                    assert row['status'] == 'present' and Path(row['path']).parent == case, row
                    from_report[name] = row['sha256']
        assert from_report == hashes, 'the CL16 report differs from its sealed record'
    assert sorted(hashes) == sorted(PAYLOADS), sorted(set(PAYLOADS) - set(hashes))
    shock = inherited.load(committed_paths['shock'])
    seen = {Path(item['path']).name: item['sha256'] for pair in shock['input_pairs'] for item in pair}
    crossed = [name for name in PAYLOADS if name in seen]
    assert len(crossed) == 8 and all(seen[name] == hashes[name] for name in crossed), crossed
    on_disk = {name: inherited.sha(case / name) for name in PAYLOADS if (case / name).is_file()}
    assert all(on_disk[name] == hashes[name] for name in on_disk), on_disk
    paths = {**committed_paths, 'config': config}
    report_pin = {'path': str(CL16_REPORT), 'sha256': sealed['report_sha256']}
    return {'paths': paths, 'report': report_pin, 'hashes': hashes,
            'cross_checked_with_shock_receipt': crossed, 'verified_on_disk': sorted(on_disk), 'launch': launch}


def derive(template_text):
    """The sealed CL configuration UNCHANGED: the surface option on, the patch key absent, no norm or gradation key."""
    lines = template_text.splitlines(keepends=True)
    assert lines.count(cl8.LOOSE) == 1
    assert KEY not in template_text, f'{KEY} must be absent from the CL17 configuration'
    assert lines.count(SURFACE) == 1, 'the sealed configuration enables the surface option once'
    names = [match[1] for line in template_text.splitlines() if (match := inherited.OPTION.fullmatch(line))]
    assert 'ADAP_NORM' not in names and 'ADAP_HGRAD' not in names, 'effective ADAP_NORM 2 and ADAP_HGRAD 1.6'
    assert len(names) == len(set(names)) and template_text.endswith('\n')
    return template_text


def first_attempt(case, binary_digest):
    """Same-binary repeat (CL8 pattern): only after a terminal, committed first CL17."""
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
    order_sha = released_order_sha(mem_build())
    inherited.checked(ORDER, order_sha)
    build = authenticate()
    paths, old = cl8.reference()
    _, cl8_paths, cl8_launch = cl8_run()
    cl10 = cl10_reference()
    cl11 = cl11_reference()
    cl16 = cl16_reference()
    template = paths['CL3']['config']
    template_text = template.read_bytes().decode('utf-8')
    assert inherited.sha(template) == old['config_sha256'] == cl8_launch['config_sha256']
    assert cl8_paths['config'].read_bytes() == template.read_bytes()
    assert cl10['paths']['config'].read_bytes() == template.read_bytes(), 'CL10 ran the sealed template unchanged'
    assert cl11['paths']['config'].read_bytes() == template.read_bytes(), 'CL11 ran the sealed template unchanged'
    assert cl16['paths']['config'].read_bytes() == template.read_bytes(), 'CL16 ran the sealed template unchanged'
    config = derive(template_text)
    env = dict(old['environment'])
    env['OMPI_MCA_orte_tmpdir_base'] = str(case / 'mpi_tmp')
    assert all(env[key] == '1' for key in inherited.THREADS)
    assert {key: val for key, val in env.items() if key.startswith('SU2_NATIVE_')} == inherited.NATIVE
    for reference_env in (cl8_launch['environment'], cl10['launch']['environment'], cl11['launch']['environment'],
                          cl16['launch']['environment']):
        expected = {key: val for key, val in reference_env.items() if key != 'OMPI_MCA_orte_tmpdir_base'}
        assert {key: val for key, val in env.items() if key != 'OMPI_MCA_orte_tmpdir_base'} == expected
    argv = ['mpirun', '--bind-to', 'none', '-n', str(inherited.RANKS), '--timestamp-output',
            '--output-filename', str(case / 'rank_output')]
    for key in inherited.NATIVE:
        argv.extend(('-x', key))
    argv.extend([sys.executable, '-B', str(Path(__file__).resolve()), 'rank', str(case), build['binary'], 'run.cfg'])
    digest = hashlib.sha256(config.encode()).hexdigest()
    assert digest == cl10['launch']['config_sha256'] == cl11['launch']['config_sha256'] == cl16['launch']['config_sha256']
    original = first_attempt(case, build['binary_sha256'])
    if original:
        assert original['config']['sha256'] == digest
    diff = ''.join(difflib.unified_diff(template_text.splitlines(keepends=True), config.splitlines(keepends=True),
                                        fromfile=str(template), tofile=f'{MODE}/run/run.cfg'))
    assert diff == '', 'CL17 runs the sealed configuration unchanged'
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
        'order_sha256': order_sha, 'mem': mem_state(), 'template': inherited.pin(template),
        'comparisons': {name: {key: inherited.pin(path) for key, path in rows.items()}
                        for name, rows in paths.items()},
        'cl8': {key: inherited.pin(path) for key, path in cl8_paths.items()},
        'cl10': {**{key: inherited.pin(path) for key, path in cl10['paths'].items()}, 'report': cl10['report']},
        'cl10_payload_hashes': cl10['hashes'],  # comparison only
        'cl11': {**{key: inherited.pin(path) for key, path in cl11['paths'].items()}, 'report': cl11['report']},
        'cl11_payload_hashes': cl11['hashes'],  # comparison only
        'cl16': {**{key: inherited.pin(path) for key, path in cl16['paths'].items()}, 'report': cl16['report']},
        'cl16_payload_hashes': cl16['hashes'],  # comparison only (MEM: equality expected; report)
        'controller': inherited.pin(Path(__file__).resolve()), 'original_attempt': original,
    }


def rank(case, binary, args):
    # The CL2 rank wrapper checks the native rank environment by mode; CL17 has the CL2 environment.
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
        print(f'Note: MEM/build_fp3.py ORDER_SHA is {UNRELEASED_ORDER}; the launch refuses until the MEM release.')
        return
    inherited.checked(ORDER, tools.ORDER_SHA)
    digest, name = ORDER.with_suffix('.sha256').read_text().split()
    assert digest == tools.ORDER_SHA and (REPO / name).resolve() == ORDER
    print(f'Order {ORDER.name} {tools.ORDER_SHA[:12]} and its sha file verified.')


def self_check():
    """Dry: sealed references, CL8, CL10, CL11 and CL16 runs, the CL10, CL11 and CL16 payload hashes (comparison), the
    unchanged configuration, the order state and the build-702 refusal rule. No solver, no mpirun."""
    paths, manifest = cl8.reference()
    assert manifest['watchdog_seconds'] == inherited.WATCHDOG == 21600
    assert manifest['ranks'] == inherited.RANKS == 6
    try:
        committed(MEM / 'build_fp3.py')
        print('MEM/build_fp3.py is committed at HEAD.')
    except (subprocess.CalledProcessError, AssertionError):
        print('Note: MEM/build_fp3.py is not committed at HEAD; the launch refuses until it is (CL9 / CL10 rule).')
    tools = mem_build(require_committed=False)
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
    cl16 = cl16_reference()
    template = paths['CL3']['config']
    config = derive(template.read_text())
    assert cl8_paths['config'].read_bytes() == template.read_bytes() == config.encode()
    assert cl10['paths']['config'].read_bytes() == config.encode() == cl11['paths']['config'].read_bytes()
    assert cl16['paths']['config'].read_bytes() == config.encode()
    assert cl11['launch']['config_sha256'] == cl16['launch']['config_sha256'] == hashlib.sha256(config.encode()).hexdigest()
    for bad in (config + f'{KEY}= YES\n', config + f'{KEY}= NO\n', config.replace(SURFACE, '')):
        try:
            derive(bad)
        except AssertionError:
            continue
        raise AssertionError('a configuration that names the key or lacks the surface option must be refused')
    print(f'Sealed CL2/CL3 references, terminal CL8 run and CL17 configuration verified (sha256 '
          f'{hashlib.sha256(config.encode()).hexdigest()}, unchanged template = CL10, CL11 and CL16 run.cfg, {KEY} absent, '
          'surface option on).')
    print(f'CL10 comparison: {len(cl10["hashes"])} payload hashes from {CL10_REPORT.name} '
          f'({cl10["report"]["sha256"][:12]}), {len(cl10["cross_checked_with_shock_receipt"])} cross-checked with the '
          f'committed shock receipt, {len(cl10["verified_on_disk"])} re-hashed on disk (report only, not a gate).')
    print(f'CL11 comparison: {len(cl11["hashes"])} payload hashes from {CL11_REPORT.name} '
          f'({cl11["report"]["sha256"][:12]}, sealed in {CL11_SEALED.name}), '
          f'{len(cl11["cross_checked_with_shock_receipt"])} cross-checked with the committed shock receipt, '
          f'{len(cl11["verified_on_disk"])} re-hashed on disk (report only, not a gate).')
    print(f'CL16 comparison: {len(cl16["hashes"])} payload hashes from {CL16_REPORT.name} '
          f'({cl16["report"]["sha256"][:12]}, sealed in {CL16_SEALED.name}), '
          f'{len(cl16["cross_checked_with_shock_receipt"])} cross-checked with the committed shock receipt, '
          f'{len(cl16["verified_on_disk"])} re-hashed on disk (report only, not a gate).')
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
    state = mem_state()
    units = active_units()
    print(f'MEM chain (report only): done={state["chain_done"]}, '
          + ', '.join(f'{key}={row["status"]}' for key, row in state['results'].items())
          + f'; own unit: {own_unit() or "none"}; active gated units: '
          + (', '.join(line.split()[0] for line in units.splitlines()) if units else 'none') + '.')
    for case in (HERE / 'run', HERE / 'repeat_same/run'):
        if (case / 'launch.json').exists():
            print(f'Note: {case} already has a launch receipt; a second launch there is refused.')



def preserve_interrupted(case):
    """(Codex QC1 pass 9, blocker 1) The repeat path of an interrupted CL17 launch: allowed only when the attempt has a
    terminal record but no final receipt (binding.json) and every owned process handle is terminal; the attempt is kept
    under its own name and the run is launched afresh in `case`."""
    from datetime import datetime, timezone
    assert (case / 'terminal.json').is_file() and not (case / 'binding.json').exists(), 'not an interrupted attempt'
    terminal = json.loads((case / 'terminal.json').read_text())
    assert terminal.get('all_owned_handles_terminal') and not terminal.get('live_handles'), 'live handles remain'
    kept = case.parent / f"run_interrupted_{datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ')}"
    assert not kept.exists(), kept
    case.rename(kept)
    print(f'CL17 interrupted attempt kept as {kept}; launching afresh.', flush=True)
    return kept


def write_binding(case):
    """(Codex QC1 passes 5, 7, 8) The final CL17 receipt, published atomically by the launch process once the run it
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
        if cli.action in ('launch', 'relaunch'):
            # launch_guard.sh rules (Codex SURF1A pass 3, blocker 3); outside a unit this process becomes the holder
            # and runs the controller in its guarded unit (pass 4, blocker 6), waiting for it with the lock held.
            argv = launch_admission(cli.action, cli.repeat)
            if argv is not None:
                guard_log(f'START {unit_name(cli.repeat)}: {" ".join(argv[-3:])}')
                code = subprocess.run(argv).returncode
                guard_log(f'END {unit_name(cli.repeat)} rc={code}')
                raise SystemExit(code)
        case = HERE / ('repeat_same/run' if cli.repeat else 'run')
        if cli.action == 'relaunch':
            preserve_interrupted(case)
        with patch.object(inherited, 'plan', plan):
            getattr(inherited, 'launch' if cli.action == 'relaunch' else cli.action)(case, MODE, BUILD_STATUS, None)
        if cli.action in ('launch', 'relaunch') and (case / 'terminal.json').is_file():
            write_binding(case)

