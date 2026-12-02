"""QC1 gate 3 part (CO1/check_prefix_identity.py with the build label 696): exact identity of the G2 and GQ prefix
captures against ZR2 build 693 (CO1 694 and CO2 695 passed the same check; QC1 must not change these paths, so ZR2 693 stays their reference).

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

Usage: check_prefix_identity.py 696 | --self-check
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
REFERENCE = NIGHT / 'ZR2' / 'controls' / 'build693'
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
    record = {'build': label, 'reference_build': 693, 'comparator': 'compare_rows_strict.py --prefix',
              'clock_fields': len(STRICT['CLOCK_FIELDS']), 'gates': {}, 'pins': {}}
    for gate in GATES:
        old_case, old_pins = sealed_case(REFERENCE / gate / 'case_summary.json', 693, committed=True)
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
    print(f"QC1 prefix identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def self_check():
    """Dry: the comparator self-check and the ZR2 captures against the ZR1 build-692 captures (same production
    behaviour for these gates), which must be identical under the same rule."""
    STRICT['self_check']()
    for gate in GATES:
        old_case, _ = sealed_case(NIGHT / 'ZR1' / 'controls' / 'build692' / gate / 'case_summary.json', 692, committed=True)
        new_case, _ = sealed_case(REFERENCE / gate / 'case_summary.json', 693, committed=True)
        result = STRICT['compare_streams'](gate, old_case, new_case, prefix=True)
        assert result['identical'], (gate, result.get('first_difference'))
        tails = {rank: len(row['tail_report']) for rank, row in result['ranks'].items()}
        print(f'{gate}: ZR1 build692 and ZR2 build693 captures identical (prefix); tail rows per rank {tails}.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == 696, 'QC1 checks build696'
    raise SystemExit(not check(args.label))
