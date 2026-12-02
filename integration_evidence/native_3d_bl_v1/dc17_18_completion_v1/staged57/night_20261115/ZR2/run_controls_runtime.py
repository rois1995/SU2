"""ZR2 scoped standing set (design gates 4.3 and 4.4) for build 693: G1 at 1 / 2 / 4 ranks, G2, GQ, first-collapse,
exact-c492, merit481, native2d, saved-current, G3 and G4, with the existing comparators and admission rules, bound to the
runtime-library manifest in force (ZR1/runtime_20261202) and to the ZR2 rule 2.3 for historical S controls.

Nothing inherited is edited. The committed ZR1 entry points are loaded unchanged (authenticated at the ZR2 base):
- ZR1/run_controls.py (the DEF1 adapter with its exact ZR1 text edits) and ZR1/run_controls_runtime.py (the runtime
  manifest rebinding) run with THIS folder's build_fp3 as `build_fp3`, so HERE, the order, the base, the baseline
  build and `verify_build` are those of ZR2 (output: controls/build<label>, build: build<label>).
- The DEF1 scope is rebound once more: SELF (workers are launched through this file), support (every new row also
  pins this file and zr2_config.py) and the G3 case name.
- Rule 2.3 hook: DEF1's `legacy_config.derived` (used by `prepared` before a launch and by `verify_case` afterwards,
  in this process and in every worker, because the workers run this file) is wrapped by zr2_config: a derived
  configuration with ADAP_NATIVE_LOCAL_SURFACE= YES and no ADAP_NATIVE_LOCAL_PATCH gets `ADAP_NATIVE_LOCAL_PATCH= NO`.
  Each insertion is sealed in its case's legacy_config.json and appended to controls/patch_key_insertions.jsonl.
  The scoped set contains no S control today (no sealed scoped configuration enables the surface option), so the
  expected insertion count is zero; the census before the launch and the scan of every launched run.cfg after it are
  written to controls/build<label>/zr2_patch_key_census.json, which run_full.py requires. A launched run.cfg that
  enables the surface option without the patch key fails the set.
"""

from argparse import ArgumentParser
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import runpy
import sys
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
SELF = Path(__file__).resolve()
ZR1 = HERE.parent / 'ZR1'
INHERITED = ('run_controls.py', 'run_controls_runtime.py', 'runtime_pins.py')
# ZR1's second runtime rebinding (G3: the N14 fixture pins accept exactly the recorded libudev change). Pinned by its
# digest; a launch also needs it committed at HEAD (a dry --self-check accepts the pinned working-tree file).
G3_REBINDING = ZR1 / 'run_controls_runtime_g3.py'
G3_REBINDING_SHA = '9e5866e03b402074d758b8536b93525f5ae1f1941bcf949895aa46b9eac6ac7b'
DRY = '--self-check' in sys.argv[1:]


def authenticate_g3_rebinding():
    """The pinned ZR1 G3 rebinding; committed at HEAD unless this is a dry self-check. Returns its commit state."""
    assert build_fp3.cut.sha(G3_REBINDING) == G3_REBINDING_SHA, G3_REBINDING
    try:
        committed = G3_REBINDING.read_bytes() == build_fp3.git('show', f'HEAD:{G3_REBINDING.relative_to(build_fp3.cut.REPO)}')
    except Exception:  # noqa: BLE001  (git show fails for an untracked file)
        committed = False
    if not committed and not DRY:
        raise SystemExit(f'Refused: {G3_REBINDING} is not committed at HEAD (pinned {G3_REBINDING_SHA[:12]}).')
    return committed


def load(name, path):
    """Load a module from an exact file under a fixed name (several night folders share file names)."""
    spec = spec_from_file_location(name, path)
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


# 1. This folder's build module is `build_fp3` for every inherited `from build_fp3 import ...`.
build_fp3 = load('build_fp3', HERE / 'build_fp3.py')
for _name in INHERITED:
    build_fp3.from_base(ZR1 / _name)
import zr2_config  # noqa: E402  (this folder)

zr2_config.LEDGER = HERE / 'controls' / 'patch_key_insertions.jsonl'
G3_COMMITTED = authenticate_g3_rebinding()
# 2. The ZR1 controls under their own names: ZR1/run_controls_runtime.py imports run_controls and runtime_pins by name,
#    and ZR1/run_controls_runtime_g3.py imports run_controls_runtime and runtime_pins by name, so each is registered
#    once (a second import would wrap the DEF1 scope twice).
runtime_pins = load('runtime_pins', ZR1 / 'runtime_pins.py')
base = load('run_controls', ZR1 / 'run_controls.py')
zr1_runtime = load('run_controls_runtime', ZR1 / 'run_controls_runtime.py')
_path = list(sys.path)
zr1_g3 = load('zr1_run_controls_runtime_g3', G3_REBINDING)
sys.path[:] = _path  # the G3 wrapper puts ZR1 first on sys.path; keep this folder's import order
assert zr1_g3.rt is zr1_runtime and zr1_g3.runtime_pins is runtime_pins
scope = base.scoped
legacy_config = sys.modules['legacy_config']
assert base.HERE == HERE and scope['HERE'] == HERE, (base.HERE, scope['HERE'])
assert Path(legacy_config.__file__).resolve() == base.DEF1 / 'legacy_config.py'

# 3. Rebind the DEF1 scope for ZR2.
zr1_support, zr1_inherit = scope['support'], scope['inherit']


def support(build):
    return (*zr1_support(build), SELF, Path(zr2_config.__file__).resolve())


def inherit(name, edits, **bindings):
    if name == 'run_g3_p3.py':
        bindings['CASE'] = 'ZR2_G3'
    return zr1_inherit(name, edits, **bindings)


scope.update(SELF=SELF, support=support, inherit=inherit)
# 4. Rule 2.3 (ZR2_PLAN.md section 2.3) at the DEF1 derivation, in this process and in every worker.
zr2_config.install(legacy_config, scope)
EXTERNAL = base.EXTERNAL_CONFIGS


def gate_configs():
    return {name: base.gate_reference(name)[0] for name in EXTERNAL}


def census_path(label):
    return HERE / 'controls' / f'build{label}' / 'zr2_patch_key_census.json'


def write_census(label, before, after=None):
    path = census_path(label)
    path.parent.mkdir(parents=True, exist_ok=True)
    ledger = zr2_config.LEDGER
    record = {'build': label, 'rule': 'ZR2_PLAN.md 2.3', 'line': zr2_config.LINE.decode(),
              'gate_configs': before, 'expected_insertions': sum(row['zr2_insertion'] for row in before.values()),
              'ledger': str(ledger), 'scan': after, 'passed': after is not None and not after['violations']}
    legacy_config.write_json(path, record)  # write once; a resumed run must reproduce the same record
    return record


def self_check():
    """Dry: the unchanged ZR1 run_controls self-check through the ZR2 scope, every runtime binding, the 2.3 hook and
    its census on the sealed scoped configurations. No launch."""
    count = zr2_config.self_check()
    runtime_pins.self_check()
    base.self_check()
    old, new = runtime_pins.OLD, runtime_pins.NEW

    def bound(text, count=1):
        assert old not in text and text.count(new) == count, (text.count(old), text.count(new))

    prefix = scope['prefix_adapter']()
    template = runpy.run_path(str(prefix['prefix'].CAPTURE))['load_runner']()['patched_controller']()
    for gate, reference in prefix['HISTORY'].items():
        text = scope['prefix_source'](template, gate, reference)
        bound(text)
        assert str(runtime_pins.RECORD) in text
        # The worker imports DEF1's legacy_config by name: the module this file has hooked.
        assert '    from legacy_config import prepared, gate_reference\n' in text
    build = HERE / f'build{build_fp3.LABEL}'
    shared, _ = scope['shared_adapter'](build)
    bound(scope['first_source'](shared['FIRST'].read_text()))
    assert 'ZR1_BIND_REMAINING' in shared['other'].__code__.co_names
    remaining = runtime_pins.bind_remaining(shared['other_source'](build))
    compile(remaining, 'remaining', 'exec')
    assert remaining.count(f'checks.main(R/{new!r})') == 2 and f'checks.main(R/{old!r})' not in remaining
    g3 = scope['g3_adapter']()
    assert g3['ZR1_RUNTIME'] == runtime_pins.NEW_PATH and g3['CASE'] == 'ZR2_G3'
    # ZR1's G3 rebinding is live: the inherited driver's old_input_pins accepts exactly the recorded runtime change.
    assert 'ZR1_G3_OLD_INPUT_PINS' in g3['owned'].__code__.co_names and scope['inherit'] is inherit
    g3_pins = zr1_g3.g3_old_input_pins(runpy.run_path(str(g3['G3']), run_name='zr2_g3_check'))()
    assert all(g3_pins[path] == new for path, (_, new) in zr1_g3.CHANGED.items() if path in g3_pins)
    assert scope['SELF'] == SELF and g3['SELF'] == SELF and prefix['SELF'] == SELF and shared['SELF'] == SELF
    pinned = support(build)
    assert SELF in pinned and Path(zr2_config.__file__).resolve() in pinned and runtime_pins.NEW_PATH in pinned
    assert build_fp3.ORDER in pinned and HERE / 'build_fp3.py' in pinned and G3_REBINDING in pinned
    # The hook is live where the launch and the authentication derive.
    assert zr2_config.installed(legacy_config, scope)
    before = zr2_config.census(gate_configs())
    for name, row in before.items():
        assert legacy_config.derived(Path(row['config']).read_bytes())[1] == \
            legacy_config.derived.zr2_legacy(Path(row['config']).read_bytes())[1], name
    expected = sum(row['zr2_insertion'] for row in before.values())
    # Drive the real `prepared` once on a surface-enabled copy (temporary folder, no ledger row).
    from tempfile import TemporaryDirectory
    with TemporaryDirectory(prefix='zr2-controls-') as temp, patch.object(zr2_config, 'LEDGER', None):
        sealed = Path(temp) / 'sealed.cfg'
        sealed.write_bytes(Path(before['G2']['config']).read_bytes() + b'ADAP_NATIVE_LOCAL_SURFACE= YES\n')
        receipt = legacy_config.prepared(sealed, [], zr2_config.digest(sealed.read_bytes()), Path(temp) / 'run.cfg')
        assert receipt['inserted_lines'] == ['ADAP_NORM= 1.0', zr2_config.LINE.decode()], receipt['inserted_lines']
        assert (Path(temp) / 'run.cfg').read_bytes().endswith(zr2_config.LINE + b'\n')
    print(f'zr2_config: {count} derivation examples passed; hook live in legacy_config and the DEF1 scope.')
    print(f'ZR1 G3 rebinding {G3_REBINDING.name} ({G3_REBINDING_SHA[:12]}) live: {len(g3_pins)} G3 fixture pins hold '
          f'now; committed at HEAD: {G3_COMMITTED} (a launch requires it).')
    print('ZR2 2.3 census of the sealed scoped configurations: '
          + ', '.join(f'{name}: surface={"YES" if row["surface_yes"] else "no"}, '
                      f'insert={"YES" if row["zr2_insertion"] else "no"}' for name, row in before.items())
          + f'; expected insertions: {expected}.')
    print(f'ZR2 scoped controls bound: runtime manifest {runtime_pins.NEW_PATH.name} in force, workers via {SELF.name}, '
          f'order {build_fp3.ORDER.name}, output {HERE / "controls" / build.name}, checks {", ".join(scope["CHECKS"])}.')


def run(label, names, finalize):
    runtime_pins.verify()
    before = zr2_config.census(gate_configs())
    for name in names:
        if name in EXTERNAL:
            base.gate_reference(name)
    launch = base.cut.run_gate

    def launch_when_idle(*args):
        base.require_no_reviewer()
        return launch(*args)

    with patch.object(base.cut, 'run_gate', launch_when_idle):
        status = scope['run'](label, names, finalize)
    root = HERE / 'controls' / f'build{label}'
    record = write_census(label, before, zr2_config.scan(root))
    if record['scan']['violations']:
        print(f'ZR2 2.3 FAILED: launched surface-enabled configurations without the patch key: '
              f'{[row["path"] for row in record["scan"]["violations"]]}', flush=True)
        return 'FAILED'
    ledger = Path(zr2_config.LEDGER)
    rows = sum(1 for _ in ledger.open()) if ledger.is_file() else 0
    print(f'ZR2 2.3: {record["scan"]["scanned"]} launched run.cfg scanned, {record["scan"]["surface_enabled"]} '
          f'surface-enabled, 0 violations; ledger rows {rows}; census {census_path(label)}.', flush=True)
    return status


if __name__ == '__main__':
    if sys.argv[1:2] == ['--worker']:
        raise SystemExit(scope['worker'](sys.argv[2], sys.argv[3:]))
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('build', type=int, nargs='?')
    parser.add_argument('control', choices=scope['CHECKS'], nargs='?')
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--collect-only', action='store_true')
    parser.add_argument('--finalize-measurement-failure', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check()
    else:
        assert args.build == build_fp3.LABEL, f'ZR2 runs its scoped set on build{build_fp3.LABEL}'
        assert not (args.collect_only and args.control)
        selected = () if args.collect_only else (args.control,) if args.control else scope['CHECKS']
        raise SystemExit(scope['EXIT'][run(args.build, selected, args.finalize_measurement_failure)])
