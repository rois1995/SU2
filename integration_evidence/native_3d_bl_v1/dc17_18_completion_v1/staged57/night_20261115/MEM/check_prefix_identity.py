"""MEM gate 4 (GB3/check_prefix_identity.py with the build label 702 and the reference GB3 build 701, whose captures
passed this rule against F1 700, GB3/controls/build701/prefix_identity.json, committed); the dry self-check extends the
chain by F1 700 = GB3 701 under the PREP1 rule. Changed for MEM: the MEM report rule (mem_rule.py, MEM_READINGS.txt
RM-2) is applied after the PREP1 rule in the build-701 / 702 comparison only: the modelled-byte and collective fields
that MEM1..MEM4 change on purpose (their readings) are removed from both rows of a pair, and their differences are the
report `mem` per gate and rank (tracked_parent_calls is the one MEM field outside C_FIELDS; the others are already a
report). Every other field stays exact; the mobility line stays exact. The GB3 text follows (read GB3 -> MEM,
F1 700 -> GB3 701, 701 -> 702):
GB3 gate 4 (F1/check_prefix_identity.py with the build label 701 and the reference F1 build 700, whose captures
passed this rule against PREP1 699 (F1/controls/build700/prefix_identity.json, committed); the dry self-check extends
the chain by PREP1 699 = F1 700 under the PREP1 rule. GB3 is an identity item: the G2 / GQ prefix captures of build
701 must equal F1's under the PREP1 rule, mobility line included. The F1 text follows (read F1 -> GB3, PREP1 699 ->
F1 700 where it names the reference):
F1 gate 4 (PREP1/check_prefix_identity.py with the build label 700): identity of the G2 and GQ prefix captures
against the PREP1 build-699 captures (PREP1/controls/build699/G2, GQ; committed receipts, pinned streams). F1 is an
identity item: these paths must not change. Changed from PREP1: labels; the reference is PREP1 build 699 (its captures
passed this rule against SURF1A 698, PREP1/controls/build699/prefix_identity.json, committed); the dry self-check
re-proves the chain ZR1 692 = ZR2 693 = QC1 696 = PORT1A 697 = SURF1A 698 = PREP1 699 from the committed captures and
(F1_PLAN.md 6, gate readers) that the PREP1 captures hold no `final_proof` row and no NATIVE3D_GEOMETRY_CERTIFICATES
row: the prefix captures end before the final proof, where F1 acts, so the R4-7 rule is not needed here and every
field below stays as PREP1 decided it. The mobility-line reader is PREP1/prep_identity.py (read by path). The two
PREP1 rules, unchanged:

1. The N22 part C exceptions (AGENTS.md 2a, the comparator of N22 part C, N22/compare_prefix.py C_FIELDS): before the
   strict comparison of a row pair, the fields `calls` and every `*seconds` field of each NATIVE3D_TIMER row with
   operation=communication, and the fields C_FIELDS (collective, election and tracked counters) of every row, are
   removed from both rows. Their differences are written as a report (`report_only` per gate), never a gate. Every
   other field stays exact under SURF1A's comparator (compare_rows_strict.py, prefix mode, reused by path): the
   timer calls of every other operation (mobility_policy and geometry_preparation included), integer rows, modelled
   bytes, decisions, `fixedstorage=4120`, non-clock floats.
2. The rank-0 line `Native3D curved mobility: ... setup_work=<n>` (it carries the preparation work counter and is not a
   NATIVE3D row) is identical in the two captures: (Codex PREP1 pass 1, blocker 6) the complete lines of rank 0 (all
   fields, setup_work included) inside the authenticated cutoff of each capture, in order, the same count on both
   sides, at least one. The cutoff of a capture is the physical line of its last rank-0 row in the common prefix that
   the strict comparison checked (the first min(reference rows, candidate rows) rank-0 rows); a missing or an extra
   mobility line inside the cutoff fails; lines after it (the longer capture's tail) are a report. No other rank
   prints one (anywhere in its stream).

Both sealed receipts must be passed, and every rank stdout file read must match the pin in its receipt.
Writes controls/build<label>/prefix_identity.json once; exit 0 only when both gates are identical.

Usage: check_prefix_identity.py 702 | --self-check
"""

from argparse import ArgumentParser
import hashlib
import importlib.util
import json
from pathlib import Path
import runpy
import tempfile

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
SURF1A = NIGHT / 'SURF1A'
PREP1 = NIGHT / 'PREP1'
F1 = NIGHT / 'F1'
GB3 = NIGHT / 'GB3'
STRICT = runpy.run_path(str(SURF1A / 'compare_rows_strict.py'), run_name='mem_prefix_strict')  # reused by path
BUILD = runpy.run_path(str(HERE / 'build_fp3.py'), run_name='mem_prefix_build')
MEM_RULE = runpy.run_path(str(HERE / 'mem_rule.py'), run_name='mem_prefix_rule')  # MEM_READINGS.txt RM-2  # from_base: committed evidence
_spec = importlib.util.spec_from_file_location('mem_prep1_identity', PREP1 / 'prep_identity.py')
IDENTITY = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(IDENTITY)  # mobility_of_stream (prefix-safe reader of the mobility line)
REFERENCE_BUILD = 701
REFERENCE = GB3 / 'controls' / f'build{REFERENCE_BUILD}'
F1_CAPTURES = F1 / 'controls' / 'build700'
PREP1_CAPTURES = PREP1 / 'controls' / 'build699'
SURF1A_CAPTURES = SURF1A / 'controls' / 'build698'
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


def numbered_mobility(path):
    """(Codex PREP1 pass 1, blocker 6) The `Native3D curved mobility:` lines of one stream with their physical line
    numbers: prep_identity.mobility_of_stream applied to each physical line (the same prefix removal and the same cut
    at a following NATIVE3D_ row start; that reader never joins two physical lines, so the lines are the same)."""
    found = []
    with Path(path).open(errors='replace') as stream:
        for number, raw in enumerate(stream, 1):
            if IDENTITY.MOBILITY not in IDENTITY.PREFIX.sub('', raw):  # a stamp may sit inside the line
                continue
            with tempfile.NamedTemporaryFile('w', suffix='.stdout') as one:
                one.write(raw)
                one.flush()
                found += [(number, line) for line in IDENTITY.mobility_of_stream(one.name)]
    return found


def mobility_inside(path, cutoff):
    """The mobility lines of a stream at or before physical line `cutoff` (inside the compared prefix), and the
    count after it (a report)."""
    lines = numbered_mobility(path)
    return [line for number, line in lines if number <= cutoff], sum(number > cutoff for number, _ in lines)


def compare_capture(gate, old_streams, new_streams, mem=False):
    """The strict prefix comparison of two authenticated stream maps with the N22 part C report fields removed, the
    report of those fields, and the rank-0 mobility line check. MEM: with `mem` the MEM fields (mem_rule) are removed
    too and reported per rank (`mem`)."""
    assert sorted(old_streams) == sorted(new_streams) == list(STRICT['RANKS'])
    result = {'label': gate, 'ranks': {}, 'first_difference': None, 'differences': 0, 'report_only': {}, 'mem': {}}
    cutoff = None
    for rank in sorted(old_streams):
        old_rows, old_removed = without_report(STRICT['parse_stream'](old_streams[rank], rank))
        new_rows, new_removed = without_report(STRICT['parse_stream'](new_streams[rank], rank))
        if mem:  # MEM_READINGS.txt RM-2: the fields MEM1..MEM4 change on purpose are a report
            old_rows, old_mem = MEM_RULE['split'](old_rows)
            new_rows, new_mem = MEM_RULE['split'](new_rows)
        failures = STRICT['compare_rank'](rank, old_rows, new_rows, prefix=True)
        shorter = min(len(old_rows), len(new_rows))
        if rank == 0:  # (Codex PREP1 pass 1, blocker 6) the cutoff line of each capture: its last compared rank-0 row
            cutoff = [rows[shorter - 1]['line'] if shorter else 0 for rows in (old_rows, new_rows)]
        tail = [row['tag'] for row in (old_rows if len(old_rows) > shorter else new_rows)[shorter:]]
        changed = {index: {'reference': old_removed.get(index), 'candidate': new_removed.get(index)}
                   for index in sorted(old_removed.keys() | new_removed.keys())
                   if index <= shorter and old_removed.get(index) != new_removed.get(index)}
        result['report_only'][rank] = {'rows_with_report_fields': len(old_removed), 'changed_rows': len(changed),
                                       'first_changed': next(iter(changed.items()), None)}
        if mem:  # paired inside the compared prefix only
            shorter_mem = [[entry for entry in report if entry[0] <= shorter] for report in (old_mem, new_mem)]
            result['mem'][rank] = MEM_RULE['changes'](*shorter_mem)
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'tail_report': tail,
                                 'differences': len(failures)}
        result['differences'] += len(failures)
        if failures and result['first_difference'] is None:
            result['first_difference'] = failures[0]
    # The mobility line (setup_work): rank 0 only. (Codex PREP1 pass 1, blocker 6) The complete lines inside the cutoff
    # of each capture are equal (same count, at least one); a line after the cutoff is a report.
    old_lines, old_after = mobility_inside(old_streams[0], cutoff[0])
    new_lines, new_after = mobility_inside(new_streams[0], cutoff[1])
    others = {rank: len(IDENTITY.mobility_of_stream(new_streams[rank])) for rank in sorted(new_streams) if rank}
    mobility_ok = bool(old_lines) and old_lines == new_lines and not any(others.values())
    result['mobility'] = {'reference': old_lines, 'candidate': new_lines, 'other_ranks': others,
                          'cutoff_lines': cutoff, 'after_cutoff_report': [old_after, new_after],
                          'identical': mobility_ok}
    if not mobility_ok and result['first_difference'] is None:
        result['first_difference'] = {'rank': 0, 'mobility': [old_lines, new_lines], 'cutoff_lines': cutoff,
                                      'other_ranks': others}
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
              'comparator': 'SURF1A/compare_rows_strict.py --prefix with the N22 part C report fields and the MEM '
                            'report fields (mem_rule.py, MEM_READINGS.txt RM-2) removed, plus the rank-0 mobility line',
              'mem_fields': {tag: list(fields) for tag, fields in MEM_RULE['MEM_FIELDS'].items()}, 'clock_fields': len(STRICT['CLOCK_FIELDS']),
              'report_fields': sorted(C_FIELDS) + ['communication timer calls and *seconds'], 'gates': {}, 'pins': {}}
    for gate in GATES:
        old_case, old_pins = sealed_case(REFERENCE / gate / 'case_summary.json', REFERENCE_BUILD, committed=True)
        new_case, new_pins = sealed_case(HERE / 'controls' / f'build{label}' / gate / 'case_summary.json', label,
                                         committed=False)
        result = compare_capture(gate, old_case, new_case, mem=True)
        record['gates'][gate] = {key: result.get(key) for key in
                                 ('identical', 'first_difference', 'ranks', 'differences', 'report_only', 'mobility',
                                  'mem')}
        record['pins'].update(old_pins | new_pins)
        print(f"{gate}: identical={result['identical']} first={result.get('first_difference')} "
              f"mobility={result['mobility']['identical']}", flush=True)
    record['passed'] = all(row['identical'] for row in record['gates'].values())
    if out.exists():  # a resumed check must reproduce the sealed record
        assert json.loads(out.read_text()) == json.loads(json.dumps(record, default=str)), out
    else:
        out.write_text(json.dumps(record, indent=1, default=str) + '\n')
    print(f"MEM prefix identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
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


def mobility_check():
    """(Codex PREP1 pass 1, blocker 6) The mobility rule on synthetic six-rank captures: identical lines pass, and a
    mobility line after the cutoff of the longer capture is a report; an extra line inside the cutoff, a missing line,
    another setup_work and a line on rank 3 fail."""
    stamp = 'Sun Dec  6 19:30:43 2026<stdout>:'
    line = 'Native3D curved mobility: protected_edges=674 corners=2 surface_points=23806 setup_work=181938600'

    def capture(root, name, rows=4, mobility=(line,), extra_after=False, rank3=False):
        folder = Path(root) / name
        folder.mkdir()
        streams = {}
        for rank in STRICT['RANKS']:
            text = [f'{stamp}NATIVE3D_PARTITION rank={rank} parts=6']
            if rank == 0:
                text += [f'{stamp}{value}' for value in mobility]
            if rank == 3 and rank3:
                text.append(f'{stamp}{line}')
            text += [f'{stamp}NATIVE3D_STAGE rank={rank} stage=s{index} cells=10' for index in range(rows)]
            if rank == 0 and extra_after:
                text.append(f'{stamp}{line}')
            streams[rank] = folder / f'rank{rank}.stdout'
            streams[rank].write_text('\n'.join(text) + '\n')
        return streams

    with tempfile.TemporaryDirectory(prefix='mem-mobility-') as temp:
        reference = capture(temp, 'reference')
        same = compare_capture('G2', reference, capture(temp, 'same'))
        assert same['identical'], same['first_difference']
        # the candidate stops later; its tail (beyond the reference's cutoff) holds a second mobility line: a report
        tail = compare_capture('G2', reference, capture(temp, 'tail', rows=6, extra_after=True))
        assert tail['identical'] and tail['mobility']['after_cutoff_report'] == [0, 1], tail['mobility']
        negatives = {'extra line inside the cutoff': {'mobility': (line, line)},
                     'missing line': {'mobility': ()},
                     'another setup_work': {'mobility': (line.replace('181938600', '181938601'),)},
                     'another field': {'mobility': (line.replace('corners=2', 'corners=3'),)},
                     'a line on rank 3': {'rank3': True}}
        for name, change in negatives.items():
            result = compare_capture('G2', reference, capture(temp, name.replace(' ', '_'), **change))
            assert not result['identical'] and result['first_difference'].get('mobility') is not None, name
    print(f'mobility rule self-check: identical lines pass, a line after the cutoff is a report; {", ".join(negatives)} '
          'fail.')


def mem_synthetic_check():
    """MEM: on the committed GB3 build-701 captures, a copy whose MEM fields are changed (every listed field of every
    row, +1) is identical with the MEM rule (the change reported) and different without it; a changed unlisted field
    (bytes_sent of NATIVE3D_OWNERSHIP_MEMORY, or the cells of a NATIVE3D_STAGE row) fails with the rule."""
    import re
    for gate in GATES:
        case, _ = sealed_case(REFERENCE / gate / 'case_summary.json', REFERENCE_BUILD, committed=True)
        with tempfile.TemporaryDirectory(prefix='mem-rule-') as temp:
            def edited(name, fields_of):
                streams = {}
                for rank, path in case.items():
                    text = []
                    for line in Path(path).read_text(errors='replace').splitlines(keepends=True):
                        tag = re.search(r'(NATIVE3D[A-Z_]*) ', line)
                        names = fields_of(tag.group(1)) if tag else ()
                        for field in names:
                            line = re.sub(rf'(?<![A-Za-z_]){field}=(\d+)', lambda m: f'{field}={int(m.group(1)) + 1}',
                                          line)
                        text.append(line)
                    streams[rank] = Path(temp) / f'{name}{rank}.stdout'
                    streams[rank].write_text(''.join(text))
                return streams
            mem_copy = edited('mem', lambda tag: MEM_RULE['MEM_FIELDS'].get(tag, ()))
            with_rule = compare_capture(gate, case, mem_copy, mem=True)
            assert with_rule['identical'], (gate, with_rule['first_difference'])
            changed = sum(len(rank['changed']) for rank in with_rule['mem'].values())
            assert changed, gate
            assert not compare_capture(gate, case, mem_copy, mem=False)['identical'], gate
            other = edited('other', lambda tag: {'NATIVE3D_OWNERSHIP_MEMORY': ('bytes_sent',),
                                                 'NATIVE3D_STAGE': ('cells',)}.get(tag, ()))
            assert not compare_capture(gate, case, other, mem=True)['identical'], gate
        print(f'MEM rule on the GB3 build-701 {gate} capture: {changed} changed MEM fields reported and identical with '
              'the rule; different without it; an unlisted field (bytes_sent / cells) fails with it.')


def no_final_proof_rows(case):
    """(F1_PLAN.md 6) A prefix capture holds no row of phase final_proof and no certificate row (F1 acts only there;
    kept for GB3: the reference captures of F1 700 are checked too)."""
    for rank in STRICT['RANKS']:
        for row in STRICT['parse_stream'](case[rank], rank):
            assert row['fields'].get('phase') != 'final_proof' and row['fields'].get('stage') != 'final_proof', \
                (case[rank], row['line'])
            assert row['tag'] != 'NATIVE3D_GEOMETRY_CERTIFICATES', (case[rank], row['line'])


def self_check():
    """Dry: the comparator self-check, the report filter, then the chain of committed captures under the SURF1A rule
    (ZR1 692 = ZR2 693 = QC1 696 = PORT1A 697 = SURF1A 698) and the PREP1 rule on SURF1A 698 = PREP1 699 = F1 700
    (mobility line included); the PREP1 and F1 records of their gates must be passed and name these captures; the
    PREP1 and F1 captures hold no final_proof or certificate row."""
    STRICT['self_check']()
    synthetic_check()
    mobility_check()
    chain = ((NIGHT / 'ZR1' / 'controls' / 'build692', 692, ZR2_CAPTURES, 693),
             (ZR2_CAPTURES, 693, QC1_CAPTURES, 696),
             (QC1_CAPTURES, 696, PORT1A_CAPTURES, 697),
             (PORT1A_CAPTURES, 697, SURF1A_CAPTURES, 698),
             (SURF1A_CAPTURES, 698, PREP1_CAPTURES, 699),
             (PREP1_CAPTURES, 699, F1_CAPTURES, 700),
             (F1_CAPTURES, 700, REFERENCE, REFERENCE_BUILD))
    for old_root, old_build, new_root, new_build in chain:
        for gate in GATES:
            old_case, _ = sealed_case(old_root / gate / 'case_summary.json', old_build, committed=True)
            new_case, _ = sealed_case(new_root / gate / 'case_summary.json', new_build, committed=True)
            if new_build < 699:  # the plain strict rule (the PREP1 link added preparation collectives)
                result = STRICT['compare_streams'](gate, old_case, new_case, prefix=True)
                assert result['identical'], (gate, old_build, new_build, result.get('first_difference'))
                tails = {rank: len(row['tail_report']) for rank, row in result['ranks'].items()}
                print(f'{gate}: build{old_build} and build{new_build} captures identical (prefix); tail rows per rank '
                      f'{tails}.')
            else:  # SURF1A 698 = PREP1 699 = F1 700 = GB3 701 under the PREP1 rule (N22 part C report fields), as recorded
                prep = compare_capture(gate, old_case, new_case)
                assert prep['identical'], (gate, prep['first_difference'])
                # (Codex PREP1 pass 1, blocker 6) the per-line reader gives the lines of prep_identity's stream reader
                for streams in (old_case, new_case):
                    assert [text for _, text in numbered_mobility(streams[0])] == \
                        IDENTITY.mobility_of_stream(streams[0]), streams[0]
                no_final_proof_rows(new_case)
                print(f"{gate}: PREP1 rule on build{old_build} / build{new_build}: identical; mobility "
                      f"{prep['mobility']['candidate']}; no final_proof or certificate row in the build-{new_build} capture")
    for root, build, older_root, older in ((PREP1_CAPTURES, 699, SURF1A_CAPTURES, 698),
                                           (F1_CAPTURES, 700, PREP1_CAPTURES, 699),
                                           (REFERENCE, REFERENCE_BUILD, F1_CAPTURES, 700)):
        saved = json.loads(BUILD['from_base'](root / 'prefix_identity.json').read_text())
        assert saved['passed'] and saved['build'] == build and saved['reference_build'] == older, saved['gates']
        assert all(str(root / gate / 'case_summary.json') in saved['pins'] for gate in GATES)
        assert all(str(older_root / gate / 'case_summary.json') in saved['pins'] for gate in GATES)
        print(f'record {root / "prefix_identity.json"}: passed against build {older}.')
    mem_synthetic_check()
    print(f'build {REFERENCE_BUILD} (GB3) is the MEM reference.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == 702, 'MEM checks build702'
    raise SystemExit(not check(args.label))
