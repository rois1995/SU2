"""ZR1 scoped standing set, second runtime rebinding (test code, R3).

G3's inherited driver (N4/.../N22C/validation/run_g3_591.py, `old_input_pins`) re-checks the N14 G3 fixture pins, which
also hold the runtime library updated by the system on 2026-11-30 (libudev, see runtime_20261202/change_record.json).
This wrapper accepts exactly the recorded change there (old digest in the pins, new digest on disk) and leaves every
other pin and check as it is. It wraps run_controls_runtime.py unchanged, so the rows that already passed keep their
pins; new rows also pin this file.
"""

from argparse import ArgumentParser
import json
from pathlib import Path
import runpy
import sys
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_controls_runtime as rt  # noqa: E402
import runtime_pins  # noqa: E402

SELF = Path(__file__).resolve()
base, scope = rt.base, rt.scope
CHANGED = {row['path']: (row['old_sha256'], row['new_sha256'])
           for row in json.loads(runtime_pins.RECORD.read_text())['changed']}
G3_ANCHOR = '    inherited.update(HERE=root, BUILD=data,'
G3_BOUND = ('    inherited.update(RUNTIME=ZR1_RUNTIME, old_input_pins=ZR1_G3_OLD_INPUT_PINS(inherited), '
            'HERE=root, BUILD=data,')


def rebind_pins(pins):
    """The recorded runtime change only: the old digest must be the pinned one and the new digest the one on disk."""
    out = dict(pins)
    for path, (old, new) in CHANGED.items():
        if path in out:
            assert out[path] == old, path
            assert runtime_pins.sha(path) == new, path
            out[path] = new
    return out


def g3_old_input_pins(g):
    """run_g3_591.old_input_pins with the recorded runtime change applied before its unchanged digest check."""
    def old_input_pins():
        old = json.loads((g['REFERENCE'] / 'pins.json').read_text())
        old_source = json.loads((g['OLD_BUILD'] / 'source_pins.json').read_text())
        old_status = json.loads((g['OLD_BUILD'] / 'build_status.json').read_text())
        excluded = set(old_source) | {old_status['binary'], old_status['test_binary']}
        result = rebind_pins({path: digest for path, digest in old.items() if path not in excluded})
        assert result and all(g['sha'](Path(path)) == digest for path, digest in result.items())
        return result
    return old_input_pins


def inherit(name, edits, **bindings):
    own = rt.EDITS.get(name, ())
    if name == 'run_g3_p3.py':
        own = ((G3_ANCHOR, G3_BOUND),)
    return rt.inherited['inherit'](name, (*edits, *own), **bindings,
                                   ZR1_BIND_REMAINING=runtime_pins.bind_remaining, ZR1_RUNTIME=runtime_pins.NEW_PATH,
                                   ZR1_G3_OLD_INPUT_PINS=g3_old_input_pins)


def support(build):
    return (*rt.support(build), SELF)


scope.update(SELF=SELF, inherit=inherit, support=support)


def self_check():
    rt.self_check()
    g3 = scope['g3_adapter']()
    assert 'ZR1_G3_OLD_INPUT_PINS' in g3['owned'].__code__.co_names
    module = runpy.run_path(str(g3['G3']), run_name='zr1_g3_check')
    pins = g3_old_input_pins(module)()
    assert all(pins[path] == new for path, (_, new) in CHANGED.items() if path in pins)
    print(f'ZR1 G3 old fixture pins rebound for the recorded runtime change ({len(pins)} pins hold now).')


if __name__ == '__main__':
    if sys.argv[1:2] == ['--worker']:
        raise SystemExit(scope['worker'](sys.argv[2], sys.argv[3:]))
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('build', type=int, nargs='?')
    parser.add_argument('control', choices=scope['CHECKS'], nargs='?')
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--finalize-measurement-failure', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check()
    else:
        assert args.build is not None
        runtime_pins.verify()
        names = (args.control,) if args.control else scope['CHECKS']
        for name in names:
            if name in base.EXTERNAL_CONFIGS:
                base.gate_reference(name)
        launch = base.cut.run_gate

        def launch_when_idle(*args):
            base.require_no_reviewer()
            return launch(*args)

        with patch.object(base.cut, 'run_gate', launch_when_idle):
            status = scope['run'](args.build, names, args.finalize_measurement_failure)
        raise SystemExit(scope['EXIT'][status])
