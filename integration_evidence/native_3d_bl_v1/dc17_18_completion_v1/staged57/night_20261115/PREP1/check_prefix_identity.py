"""PREP1 gate 4 (SURF1A/check_prefix_identity.py with the build label 699): identity of the G2 and GQ prefix captures
against the SURF1A build-698 captures (SURF1A/controls/build698/G2, GQ; committed receipts, pinned streams). PREP1 is an
identity item: these paths must not change. Changed from SURF1A: labels; the reference is SURF1A build 698 (its captures
passed this rule against PORT1A 697, SURF1A/controls/build698/prefix_identity.json, committed); the dry self-check
re-proves the chain ZR1 692 = ZR2 693 = QC1 696 = PORT1A 697 = SURF1A 698 from the committed captures; and two
PREP1-specific rules:

1. The N22 part C exceptions (AGENTS.md 2a, the comparator of N22 part C, N22/compare_prefix.py C_FIELDS): before the
   strict comparison of a row pair, the fields `calls` and every `*seconds` field of each NATIVE3D_TIMER row with
   operation=communication, and the fields C_FIELDS (collective, election and tracked counters) of every row, are
   removed from both rows. Their differences are written as a report (`report_only` per gate), never a gate. Every
   other field stays exact under SURF1A's comparator (compare_rows_strict.py, prefix mode, reused by path): the
   timer calls of every other operation (mobility_policy and geometry_preparation included), integer rows, modelled
   bytes, decisions, `fixedstorage=4120`, non-clock floats.
2. The rank-0 line `Native3D curved mobility: ... setup_work=<n>` (it carries the preparation work counter and is not a
   NATIVE3D row) is identical in the two captures: the lines of rank 0 in order, compared up to the shorter list, at
   least one on each side; no other rank prints one.

Both sealed receipts must be passed, and every rank stdout file read must match the pin in its receipt.
Writes controls/build<label>/prefix_identity.json once; exit 0 only when both gates are identical.

Usage: check_prefix_identity.py 699 | --self-check
"""

from argparse import ArgumentParser
import hashlib
import importlib.util
import json
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
SURF1A = NIGHT / 'SURF1A'
STRICT = runpy.run_path(str(SURF1A / 'compare_rows_strict.py'), run_name='prep1_prefix_strict')  # reused by path
BUILD = runpy.run_path(str(HERE / 'build_fp3.py'), run_name='prep1_prefix_build')  # from_base: committed evidence
_spec = importlib.util.spec_from_file_location('prep1_identity', HERE / 'prep_identity.py')
IDENTITY = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(IDENTITY)  # mobility_of_stream (prefix-safe reader of the mobility line)
REFERENCE_BUILD = 698
REFERENCE = SURF1A / 'controls' / f'build{REFERENCE_BUILD}'
ZR2_CAPTURES = NIGHT / 'ZR2' / 'controls' / 'build693'
QC1_CAPTURES = NIGHT / 'QC1' / 'controls' / 'build696'
PORT1A_CAPTURES = NIGHT / 'PORT1A' / 'controls' / 'build697'
GATES = ('G2', 'GQ')
# N22 part C (N22/compare_prefix.py): the collective, election and tracked counters are a report.
C_FIELDS = frozenset({'collective_calls', 'collective_seconds', 'tracked_calls', 'election_calls', 'election_seconds',
                      'tracked_collective_seconds', 'tracked_worker_calls', 'nested_tracked_worker',
                      'nested_tracked_collectives', 'tracked_collective_call_seconds'})
TIMER = 'NATIVE3D_TIMER'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def report_only(row):
    """The field names of one parsed row that N22 part C makes a report."""
    names = {key for key in row['fields'] if key in C_FIELDS}
    if row['tag'] == TIMER and row['fields'].get('operation') == 'communication':
        names |= {key for key in row['fields'] if key == 'calls' or key.endswith('seconds')}
    return names


def without_report(rows):
    """The rows with the report-only fields removed, and those removed values (index -> {field: value})."""
    kept, removed = [], {}
    for index, row in enumerate(rows, 1):
        names = report_only(row)
        if names:
            removed[index] = {key: row['fields'][key] for key in sorted(names)}
        kept.append(dict(row, fields={k: v for k, v in row['fields'].items() if k not in names}))
    return kept, removed


def compare_capture(gate, old_streams, new_streams):
    """The strict prefix comparison of two authenticated stream maps with the N22 part C report fields removed, the
    report of those fields, and the rank-0 mobility line check."""
    assert sorted(old_streams) == sorted(new_streams) == list(STRICT['RANKS'])
    result = {'label': gate, 'ranks': {}, 'first_difference': None, 'differences': 0, 'report_only': {}}
    for rank in sorted(old_streams):
        old_rows, old_removed = without_report(STRICT['parse_stream'](old_streams[rank], rank))
        new_rows, new_removed = without_report(STRICT['parse_stream'](new_streams[rank], rank))
        failures = STRICT['compare_rank'](rank, old_rows, new_rows, prefix=True)
        shorter = min(len(old_rows), len(new_rows))
        tail = [row['tag'] for row in (old_rows if len(old_rows) > shorter else new_rows)[shorter:]]
        changed = {index: {'reference': old_removed.get(index), 'candidate': new_removed.get(index)}
                   for index in sorted(old_removed.keys() | new_removed.keys())
                   if index <= shorter and old_removed.get(index) != new_removed.get(index)}
        result['report_only'][rank] = {'rows_with_report_fields': len(old_removed), 'changed_rows': len(changed),
                                       'first_changed': next(iter(changed.items()), None)}
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'tail_report': tail,
                                 'differences': len(failures)}
        result['differences'] += len(failures)
        if failures and result['first_difference'] is None:
            result['first_difference'] = failures[0]
    # The mobility line (setup_work): rank 0 only, identical up to the shorter list, at least one on each side.
    old_lines = IDENTITY.mobility_of_stream(old_streams[0])
    new_lines = IDENTITY.mobility_of_stream(new_streams[0])
    others = {rank: len(IDENTITY.mobility_of_stream(new_streams[rank])) for rank in sorted(new_streams) if rank}
    shorter = min(len(old_lines), len(new_lines))
    mobility_ok = shorter > 0 and old_lines[:shorter] == new_lines[:shorter] and not any(others.values())
    result['mobility'] = {'reference': old_lines, 'candidate': new_lines, 'other_ranks': others,
                          'identical': mobility_ok}
    if not mobility_ok and result['first_difference'] is None:
        result['first_difference'] = {'rank': 0, 'mobility': [old_lines, new_lines], 'other_ranks': others}
    result['identical'] = result['first_difference'] is None
    return result


def sealed_case(summary_path, build, committed):
    """The passed capture of one gate and its pinned, unchanged rank stdout streams. A reference receipt (`committed`)
    must equal its committed copy at the base (Codex CO1 pass 2, blocker 3); the streams are resolved by the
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
    record = {'build': label, 'reference_build': REFERENCE_BUILD,
              'comparator': 'SURF1A/compare_rows_strict.py --prefix with the N22 part C report fields removed, plus the '
                            'rank-0 mobility line', 'clock_fields': len(STRICT['CLOCK_FIELDS']),
              'report_fields': sorted(C_FIELDS) + ['communication timer calls and *seconds'], 'gates': {}, 'pins': {}}
    for gate in GATES:
        old_case, old_pins = sealed_case(REFERENCE / gate / 'case_summary.json', REFERENCE_BUILD, committed=True)
        new_case, new_pins = sealed_case(HERE / 'controls' / f'build{label}' / gate / 'case_summary.json', label,
                                         committed=False)
        result = compare_capture(gate, old_case, new_case)
        record['gates'][gate] = {key: result.get(key) for key in
                                 ('identical', 'first_difference', 'ranks', 'differences', 'report_only', 'mobility')}
        record['pins'].update(old_pins | new_pins)
        print(f"{gate}: identical={result['identical']} first={result.get('first_difference')} "
              f"mobility={result['mobility']['identical']}", flush=True)
    record['passed'] = all(row['identical'] for row in record['gates'].values())
    if out.exists():  # a resumed check must reproduce the sealed record
        assert json.loads(out.read_text()) == json.loads(json.dumps(record, default=str)), out
    else:
        out.write_text(json.dumps(record, indent=1, default=str) + '\n')
    print(f"PREP1 prefix identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def synthetic_check():
    """The report filter on synthetic rows: communication calls / seconds and C_FIELDS removed, every other field kept."""
    row = lambda tag, **fields: {'tag': tag, 'fields': {k: str(v) for k, v in fields.items()}, 'event': 1, 'line': 1}
    rows = [row(TIMER, operation='communication', calls=257, exclusive_seconds=7.6, boundary='final'),
            row(TIMER, operation='mobility_policy', calls=3, exclusive_seconds=16.4, boundary='final'),
            row('NATIVE3D', rank=0, collective_calls=12, tracked_calls=4, fixedstorage=4120)]
    kept, removed = without_report(rows)
    assert kept[0]['fields'] == {'operation': 'communication', 'boundary': 'final'}, kept[0]
    assert kept[1]['fields']['calls'] == '3' and 'exclusive_seconds' in kept[1]['fields']
    assert kept[2]['fields'] == {'rank': '0', 'fixedstorage': '4120'} and set(removed) == {1, 3}
    changed = [dict(r, fields=dict(r['fields'])) for r in rows]
    changed[0]['fields']['calls'] = '253'
    changed[2]['fields']['collective_calls'] = '13'
    assert not STRICT['compare_rank'](0, kept, without_report(changed)[0], prefix=True), 'a report field gated'
    changed[1]['fields']['calls'] = '4'
    assert STRICT['compare_rank'](0, kept, without_report(changed)[0], prefix=True), 'mobility_policy calls not exact'


def self_check():
    """Dry: the comparator self-check, the report filter, then the chain of committed captures under the SURF1A rule
    (ZR1 692 = ZR2 693 = QC1 696 = PORT1A 697 = SURF1A 698) and the PREP1 rule on PORT1A 697 = SURF1A 698 (mobility line
    included); the SURF1A record of its gate must be passed and name these captures."""
    STRICT['self_check']()
    synthetic_check()
    chain = ((NIGHT / 'ZR1' / 'controls' / 'build692', 692, ZR2_CAPTURES, 693),
             (ZR2_CAPTURES, 693, QC1_CAPTURES, 696),
             (QC1_CAPTURES, 696, PORT1A_CAPTURES, 697),
             (PORT1A_CAPTURES, 697, REFERENCE, REFERENCE_BUILD))
    for old_root, old_build, new_root, new_build in chain:
        for gate in GATES:
            old_case, _ = sealed_case(old_root / gate / 'case_summary.json', old_build, committed=True)
            new_case, _ = sealed_case(new_root / gate / 'case_summary.json', new_build, committed=True)
            result = STRICT['compare_streams'](gate, old_case, new_case, prefix=True)
            assert result['identical'], (gate, old_build, new_build, result.get('first_difference'))
            tails = {rank: len(row['tail_report']) for rank, row in result['ranks'].items()}
            print(f'{gate}: build{old_build} and build{new_build} captures identical (prefix); tail rows per rank {tails}.')
            if new_build == REFERENCE_BUILD:
                prep = compare_capture(gate, old_case, new_case)
                assert prep['identical'], (gate, prep['first_difference'])
                print(f"{gate}: PREP1 rule on build697 / build698: identical; mobility {prep['mobility']['candidate']}")
    surf1a = json.loads(BUILD['from_base'](REFERENCE / 'prefix_identity.json').read_text())
    assert surf1a['passed'] and surf1a['build'] == REFERENCE_BUILD and surf1a['reference_build'] == 697, surf1a['gates']
    assert all(str(REFERENCE / gate / 'case_summary.json') in surf1a['pins'] for gate in GATES)
    assert all(str(PORT1A_CAPTURES / gate / 'case_summary.json') in surf1a['pins'] for gate in GATES)
    print(f'SURF1A record {REFERENCE / "prefix_identity.json"}: passed against PORT1A build 697; build {REFERENCE_BUILD} '
          'is the PREP1 reference.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == 699, 'PREP1 checks build699'
    raise SystemExit(not check(args.label))
