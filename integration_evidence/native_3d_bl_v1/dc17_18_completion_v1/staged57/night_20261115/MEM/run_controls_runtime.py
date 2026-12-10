"""MEM scoped standing set (the QC1 gate 3, GB3's set) for build 702. Copied from GB3/run_controls_runtime.py; changed:
the labels (build 702 through this folder's build module, G3 case name MEM_G3) and runtime_pins.py is GB3's file,
loaded by path under its module name (GB3/runtime_pins.py, manifest GB3/runtime_20261209, unchanged: no package
changed since the libc6 upgrade of 2026-12-09; its verify() passes, MEM_READINGS.txt RM-4; no MEM copy). The scoped
G2 / GQ controls keep their DEF1 comparator and references; a G2 / GQ failure whose only differences are MEM fields is
re-decided by mem_scoped_readings.py (MEM_READINGS.txt RM-2), never here. The GB3 text follows.
GB3 scoped standing set (GB3_PLAN.md 6, the QC1 gate 3) for build 701. Copied from F1/run_controls_runtime.py;
changed: the labels (build 701 through this folder's build module, G3 case name GB3_G3); zr2_config.py stays SURF1A's,
read by path. runtime_pins.py is GB3's own (GB3/runtime_pins.py: PREP1's with the cumulative manifest
GB3/runtime_20261209 of the libc6 upgrade of 2026-12-09 06:35, which stopped PREP1's verify(); see
runtime_20261209/NOTE.txt). The F1 text follows.
F1 scoped standing set (F1_PLAN.md 8, the QC1 gate 3) for build 700. Copied from PREP1/run_controls_runtime.py;
changed: the labels (build 700 through this folder's build module, G3 case name F1_G3) and runtime_pins.py is PREP1's
file, loaded by path under its module name (PREP1/runtime_pins.py, manifest PREP1/runtime_20261208, unchanged; no F1
copy). zr2_config.py stays SURF1A's file, loaded by path. The PREP1 text: zr2_config.py is SURF1A's file, loaded by
path under its module name (unchanged; no PREP1 copy), and runtime_pins.py is PREP1's (PREP1/runtime_pins.py: SURF1A's
with the manifest of the libicu74 upgrade of 2026-12-08, PREP1/runtime_20261208; see runtime_20261208/NOTE.txt).
Everything else is QC1's (itself CO2's and CO1's): the ZR2 scoped set (G1
at 1 / 2 / 4 ranks, G2, GQ, first-collapse, exact-c492, merit481, native2d, saved-current, G3, G4) with the existing
comparators, references and admission rules (the standing references of AGENTS.md 2a; the same set and rules that
passed for SURF1A build 698 and PREP1 build 699), the cumulative runtime manifest PREP1/runtime_20261208 (QC1/runtime_20261204 plus the
libicu74 update of 2026-12-08 06:41; read through PREP1/runtime_pins.py), and the ZR2 rule 2.3 (SURF1A/zr2_config.py).
Output: controls/build701.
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
SURF1A = HERE.parent / 'SURF1A'  # zr2_config.py is read from here (reused by path)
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
zr2_config = load('zr2_config', SURF1A / 'zr2_config.py')  # SURF1A's (reused by path), registered by name

zr2_config.LEDGER = HERE / 'controls' / 'patch_key_insertions.jsonl'
G3_COMMITTED = authenticate_g3_rebinding()
# 2. The ZR1 controls under their own names: ZR1/run_controls_runtime.py imports run_controls and runtime_pins by name,
#    and ZR1/run_controls_runtime_g3.py imports run_controls_runtime and runtime_pins by name, so each is registered
#    once (a second import would wrap the DEF1 scope twice).
# (was PREP1's file and manifest PREP1/runtime_20261208 until the libc6 update of 2026-12-09)
# GB3 (2026-12-09): GB3's runtime_pins.py, the manifest GB3/runtime_20261209 (PREP1's plus the libc6 update).
runtime_pins = load('runtime_pins', HERE.parent / 'GB3' / 'runtime_pins.py')  # MEM: GB3's file by path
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
        bindings['CASE'] = 'MEM_G3'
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
    assert g3['ZR1_RUNTIME'] == runtime_pins.NEW_PATH and g3['CASE'] == 'MEM_G3'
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
    with TemporaryDirectory(prefix='mem-controls-') as temp, patch.object(zr2_config, 'LEDGER', None):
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
    print(f'MEM scoped controls bound: runtime manifest {runtime_pins.NEW_PATH.name} in force, workers via {SELF.name}, '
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
        assert args.build == build_fp3.LABEL, f'MEM runs its scoped set on build{build_fp3.LABEL}'
        assert not (args.collect_only and args.control)
        selected = () if args.collect_only else (args.control,) if args.control else scope['CHECKS']
        raise SystemExit(scope['EXIT'][run(args.build, selected, args.finalize_measurement_failure)])
