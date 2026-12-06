"""SURF1A gate 3 part (PORT1A/check_prefix_identity.py with the build label 698): exact identity of the G2 and GQ
prefix captures against the PORT1A build-697 captures (PORT1A/controls/build697/G2, GQ). SURF1A must not change these
paths. Changed from PORT1A: labels, and the reference is PORT1A build 697 (the build SURF1A changes; its captures passed
this rule against QC1 696, PORT1A/controls/build697/prefix_identity.json, committed). The dry self-check re-proves the
chain ZR1 692 = ZR2 693 = QC1 696 = PORT1A 697 from the committed captures.

PORT1A text: exact identity against the QC1 build-696 captures; QC1 compared with ZR2 build 693.

CO1 text:

The standing G2 / GQ comparators (N22 part C, run inside the scoped set) keep their exceptions (communication calls
and seconds, collective / election / tracked counters are a report there). CO1 is an identical-results item, so this
step additionally compares each build-694 capture with the build-693 capture of the same gate under
compare_rows_strict.py in prefix mode: rank by rank, row by row in stream order up to the shorter stream, every field
exact (timer calls of every operation, collective / election / tracked counters, modelled bytes, integer rows,
decisions, non-clock floats) except measurement names and the frozen clock columns. The capture stops at a
clock-dependent point after its anchor, so the longer stream's tail is a report.

Both sealed receipts must be passed, and every rank stdout file read must match the pin in its receipt.
Writes controls/build<label>/prefix_identity.json once; exit 0 only when both gates are identical.

Usage: check_prefix_identity.py 698 | --self-check
"""

from argparse import ArgumentParser
import hashlib
import json
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
STRICT = runpy.run_path(str(HERE / 'compare_rows_strict.py'), run_name='co1_prefix_strict')
BUILD = runpy.run_path(str(HERE / 'build_fp3.py'), run_name='co1_prefix_build')  # from_base: committed evidence
REFERENCE_BUILD = 697
REFERENCE = NIGHT / 'PORT1A' / 'controls' / f'build{REFERENCE_BUILD}'
ZR2_CAPTURES = NIGHT / 'ZR2' / 'controls' / 'build693'
QC1_CAPTURES = NIGHT / 'QC1' / 'controls' / 'build696'
GATES = ('G2', 'GQ')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def sealed_case(summary_path, build, committed):
    """The passed capture of one gate and its pinned, unchanged rank stdout streams. A reference receipt (`committed`)
    must equal its committed copy at the CO1 base (Codex CO1 pass 2, blocker 3); the streams are resolved by the
    comparator's own resolver (exactly one stream per rank 0-5) and must equal the pins of the receipt."""
    if committed:
        BUILD['from_base'](Path(summary_path))
    summary = json.loads(Path(summary_path).read_text())
    assert summary['status'] == 'passed' and summary['passed'] and summary['build'] == build, summary_path
    case = Path(summary['case'])
    streams = STRICT['rank_streams'](case)
    for path in streams.values():
        assert summary['pins'].get(str(path)) == sha(path), path
    pins = {str(path): summary['pins'][str(path)] for path in streams.values()} | {str(summary_path): sha(summary_path)}
    return streams, pins  # the comparator reads exactly these authenticated paths (Codex CO1 pass 3, blocker 1)


def check(label):
    out = HERE / 'controls' / f'build{label}' / 'prefix_identity.json'
    record = {'build': label, 'reference_build': REFERENCE_BUILD, 'comparator': 'compare_rows_strict.py --prefix',
              'clock_fields': len(STRICT['CLOCK_FIELDS']), 'gates': {}, 'pins': {}}
    for gate in GATES:
        old_case, old_pins = sealed_case(REFERENCE / gate / 'case_summary.json', REFERENCE_BUILD, committed=True)
        new_case, new_pins = sealed_case(HERE / 'controls' / f'build{label}' / gate / 'case_summary.json', label,
                                         committed=False)
        result = STRICT['compare_streams'](gate, old_case, new_case, prefix=True)
        record['gates'][gate] = {key: result.get(key) for key in ('identical', 'first_difference', 'ranks', 'differences')}
        record['pins'].update(old_pins | new_pins)
        print(f"{gate}: identical={result['identical']} first={result.get('first_difference')}", flush=True)
    record['passed'] = all(row['identical'] for row in record['gates'].values())
    if out.exists():  # a resumed check must reproduce the sealed record
        assert json.loads(out.read_text()) == json.loads(json.dumps(record, default=str)), out
    else:
        out.write_text(json.dumps(record, indent=1, default=str) + '\n')
    print(f"SURF1A prefix identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def self_check():
    """Dry: the comparator self-check, then the chain of committed captures under the same rule: ZR1 build 692 = ZR2
    build 693 (QC1's self-check), ZR2 build 693 = QC1 build 696 (QC1's gate) and QC1 build 696 = PORT1A build 697
    (PORT1A's gate, now the SURF1A reference); the PORT1A record of that gate must be passed and name these captures."""
    STRICT['self_check']()
    chain = ((NIGHT / 'ZR1' / 'controls' / 'build692', 692, ZR2_CAPTURES, 693),
             (ZR2_CAPTURES, 693, QC1_CAPTURES, 696),
             (QC1_CAPTURES, 696, REFERENCE, REFERENCE_BUILD))
    for old_root, old_build, new_root, new_build in chain:
        for gate in GATES:
            old_case, _ = sealed_case(old_root / gate / 'case_summary.json', old_build, committed=True)
            new_case, _ = sealed_case(new_root / gate / 'case_summary.json', new_build, committed=True)
            result = STRICT['compare_streams'](gate, old_case, new_case, prefix=True)
            assert result['identical'], (gate, old_build, new_build, result.get('first_difference'))
            tails = {rank: len(row['tail_report']) for rank, row in result['ranks'].items()}
            print(f'{gate}: build{old_build} and build{new_build} captures identical (prefix); tail rows per rank {tails}.')
    port1a = json.loads(BUILD['from_base'](REFERENCE / 'prefix_identity.json').read_text())
    assert port1a['passed'] and port1a['build'] == REFERENCE_BUILD and port1a['reference_build'] == 696, port1a['gates']
    assert all(str(REFERENCE / gate / 'case_summary.json') in port1a['pins'] for gate in GATES)
    assert all(str(QC1_CAPTURES / gate / 'case_summary.json') in port1a['pins'] for gate in GATES)
    print(f'PORT1A record {REFERENCE / "prefix_identity.json"}: passed against QC1 build 696; build {REFERENCE_BUILD} is '
          'the SURF1A reference.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == 698, 'SURF1A checks build698'
    raise SystemExit(not check(args.label))
