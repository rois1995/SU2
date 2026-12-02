"""ZR1 scoped standing set (run_controls.py) bound to the runtime-library manifest in force (runtime_pins.py).

run_controls.py is used unchanged: its digest is pinned in the sealed G1 summaries of controls/build692, so editing it
would invalidate those passed rows. This entry point loads it and rebinds four names of its private DEF1 scope:
- prefix_source / first_source: the N4 prefix controller (G2, GQ) and the first-collapse controller pin the new
  manifest and the change record (runtime_pins.bind_controller);
- inherit: two added exact edits, run_shared.py (the P6c remaining-check driver of exact-c492 / merit481 / native2d /
  saved-current goes through runtime_pins.bind_remaining) and run_g3_p3.py (the inherited G3 driver gets RUNTIME = the
  new manifest);
- SELF / support: the workers are launched through this file, and every new row pins this file, runtime_pins.py, the
  new manifest and the change record.
Rows that already have a case_summary.json (the passed G1 rows) are verified and reused by the unchanged DEF1 logic.
"""

from argparse import ArgumentParser
from pathlib import Path
import runpy
import sys
from unittest.mock import patch

import run_controls as base
import runtime_pins

SELF = Path(__file__).resolve()
scope = base.scoped
inherited = {name: scope[name] for name in ('prefix_source', 'first_source', 'inherit')}
EDITS = {
    'run_shared.py': (('    source = other_source(build)\n', '    source = ZR1_BIND_REMAINING(other_source(build))\n'),),
    'run_g3_p3.py': (('    inherited.update(HERE=root, BUILD=data,',
                      '    inherited.update(RUNTIME=ZR1_RUNTIME, HERE=root, BUILD=data,'),),
}


def prefix_source(source, gate, reference):
    return runtime_pins.bind_controller(inherited['prefix_source'](source, gate, reference))


def first_source(source):
    return runtime_pins.bind_controller(inherited['first_source'](source))


def inherit(name, edits, **bindings):
    return inherited['inherit'](name, (*edits, *EDITS.get(name, ())), **bindings,
                                ZR1_BIND_REMAINING=runtime_pins.bind_remaining, ZR1_RUNTIME=runtime_pins.NEW_PATH)


def support(build):
    return (*base.support(build), SELF, *runtime_pins.PINNED)


scope.update(SELF=SELF, prefix_source=prefix_source, first_source=first_source, inherit=inherit, support=support)


def self_check():
    """Dry: the unchanged run_controls self-check through the rebound scope, then every bound source. No launch."""
    runtime_pins.self_check()
    base.self_check()
    old, new = runtime_pins.OLD, runtime_pins.NEW

    def bound(text, count=1):
        assert old not in text and text.count(new) == count, (text.count(old), text.count(new))

    prefix = scope['prefix_adapter']()
    template = runpy.run_path(str(prefix['prefix'].CAPTURE))['load_runner']()['patched_controller']()
    for gate, reference in prefix['HISTORY'].items():
        text = prefix_source(template, gate, reference)
        bound(text)
        assert str(runtime_pins.RECORD) in text
    shared, _ = scope['shared_adapter'](base.HERE / 'build692')
    bound(first_source(shared['FIRST'].read_text()))
    assert 'ZR1_BIND_REMAINING' in shared['other'].__code__.co_names
    remaining = runtime_pins.bind_remaining(shared['other_source'](base.HERE / 'build692'))
    compile(remaining, 'remaining', 'exec')
    # The two direct run_cases.main calls (bl, 2d*), the merit481 constant and the saved-surface text replacement.
    assert remaining.count(f'checks.main(R/{new!r})') == 2 and f'checks.main(R/{old!r})' not in remaining
    assert remaining.count(f'module.RUNTIME_PINS=R/{new!r}') == 1
    assert remaining.count(f'text=text.replace({old!r},{new!r})') == 1
    merit = (runtime_pins.R / 'check_geometry_magnitude481.py').read_text()
    assert merit.count(old) == 1 and merit.count(f'RUNTIME_PINS = R / {old!r}') == 1
    saved = (runtime_pins.R / 'check_saved_surface_corrections481.py').read_text()
    assert saved.count(old) == 1 and saved.count(f'checks.main(R/{old!r})') == 1
    g3 = scope['g3_adapter']()
    assert 'ZR1_RUNTIME' in g3['owned'].__code__.co_names and g3['ZR1_RUNTIME'] == runtime_pins.NEW_PATH
    assert (g3['G3'].read_text()).count(f'RUNTIME = STAGED / "{old}"') == 1
    # The passed G1 rows of build 692 stay reusable: their pins (run_controls.py included) still hold.
    for name in base.scoped['CHECKS'][:3]:
        summary = base.HERE / 'controls/build692' / name / 'case_summary.json'
        row = base.cut.read(summary)
        assert row['status'] == 'passed' and row['build'] == 692, summary
        scope['verify_pins'](row['pins'])
    print('ZR1 scoped controls bound to the runtime manifest in force; G1 rows of build 692 verified for reuse.')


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
        assert args.build is not None
        assert not (args.collect_only and args.control)
        runtime_pins.verify()
        names = () if args.collect_only else (args.control,) if args.control else scope['CHECKS']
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
