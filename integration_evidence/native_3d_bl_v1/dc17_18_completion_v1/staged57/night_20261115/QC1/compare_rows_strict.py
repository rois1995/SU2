"""CO1 strict row identity (Codex CO1 pass 1, blockers 1 and 2).

Compares two runs rank by rank, row by row IN STREAM ORDER (no pairing by tag): the n-th `NATIVE3D_*` row of a rank
must have the same tag and the same event index in both runs, and every field must be equal as text, except:
  - timer / summary rows: the inherited measurement fields (seconds, coverage, unattributed) are a report;
  - other rows: a field whose NAME is a measurement (seconds, elapsed, rss, cpu, time, deadline, clock) is a report;
  - CLOCK_FIELDS below: the unnamed clock columns (tag.field), a report only when BOTH values are numbers.
Everything else is exact: integer counters, modelled bytes, timer calls of every operation (communication included),
collective / election / tracked counters (the N22 part-C exceptions are NOT applied here), decisions, text, and every
floating value that is not a clock column (lengths, debts, ratios, coordinates). `fixedstorage=4120` is required.

CLOCK_FIELDS is frozen from same-binary pairs (`--learn`): the fields that differ between two runs of one binary.
Reuses the authenticated ZR1/compare_rows.py parser (MPI prefix stripping, row split, rank streams, case paths).

Usage: compare_rows_strict.py REFERENCE CANDIDATE [--no-restart] [--prefix] [--output JSON]  (exit 0 when identical)
       compare_rows_strict.py --learn [--prefix] REF CAND [REF CAND ...]              (prints the differing clock fields)
--prefix: for captures stopped at a clock-dependent cutoff (G2, GQ): the common prefix of each rank stream is compared
row by row; the longer stream's tail rows are a report.
"""

from argparse import ArgumentParser
import json
import re
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
ROWS = runpy.run_path(str(HERE.parent / 'ZR1' / 'compare_rows.py'), run_name='co1_inherited_compare_rows')
split_fields, case_paths = ROWS['split_fields'], ROWS['case_paths']
FLOAT, SUMMARY, PARSER, EVENT_END = ROWS['FLOAT'], ROWS['SUMMARY'], ROWS['PARSER'], ROWS['EVENT_END']
# Codex CO1 pass 2, blocker 1: the bare `NATIVE3D rank=...` remesh summary (collective counts, tracked bytes, bounds,
# accepted edits) is a row too, beside every `NATIVE3D_<TAG>` row.
ROW_START = re.compile(r'(?=NATIVE3D(?:_[A-Z0-9_]+)? )')
TAG = re.compile(r'NATIVE3D(?:_[A-Z0-9_]+)?')
RANKS = tuple(range(6))


def row_parts(raw):
    """Rows of one physical log line (the inherited MPI-prefix stripping first, then a split at each tag)."""
    line = PARSER.N4.strip_mpi_prefixes(raw)
    return [part.strip() for part in ROW_START.split(line) if TAG.match(part)]


def parse_stream(path, rank):
    """The ordered rows of one rank stream: tag, fields, event index, line number (ZR1 parse_stream with the bare tag)."""
    rows, event = [], 1
    with Path(path).open(errors='replace') as stream:
        for number, raw in enumerate(stream, 1):
            for part in row_parts(raw):
                tag = part.split(' ', 1)[0]
                if not TAG.fullmatch(tag):
                    continue
                fields = PARSER.fields_after(part, tag + ' ') if ' ' in part else {}
                rows.append({'tag': tag, 'fields': fields, 'event': event, 'line': number})
                if (tag == SUMMARY and fields.get('rank') == str(rank)
                        and all(fields.get(key) == value for key, value in EVENT_END.items())):
                    event += 1
    return rows


def rank_streams(case):
    """(Codex CO1 pass 2, blocker 3) The one stream resolver for verification and comparison: the inherited N4 stream
    list, which must hold exactly one stdout stream for each of the six ranks."""
    files = PARSER.source_files(Path(case))
    streams = {}
    for label, path in files.items():
        rank = PARSER.stream_rank(files, label)
        assert rank is not None and rank not in streams, (case, label)
        streams[rank] = path
    assert sorted(streams) == list(RANKS), (case, sorted(streams))
    return streams
INTEGER = re.compile(r'[-+]?\d+')

# Frozen with --learn (bare row included) on ZR2 G5 S1/S2 (build 693, full runs and isolated restarts) and the ZR1 build692 / ZR2 build693
# G2 and GQ captures (see CO1/clock_fields_learned.json). Each entry: TAG.field.
CLOCK_FIELDS = frozenset({
    'NATIVE3D.communicator',
    'NATIVE3D.donor_migration',
    'NATIVE3D.import',
    'NATIVE3D.nested_tracked_collectives',
    'NATIVE3D.nested_tracked_import',
    'NATIVE3D.nested_tracked_parent',
    'NATIVE3D.nested_tracked_worker',
    'NATIVE3D.other',
    'NATIVE3D.partition',
    'NATIVE3D.policy',
    'NATIVE3D.reassessment',
    'NATIVE3D.reference',
    'NATIVE3D.refine',
    'NATIVE3D.return',
    'NATIVE3D.source',
    'NATIVE3D.support',
    'NATIVE3D.total',
    'NATIVE3D.wait',
    'NATIVE3D.weights',
    'NATIVE3D_DETAIL.build',
    'NATIVE3D_DETAIL.cells',
    'NATIVE3D_DETAIL.collision',
    'NATIVE3D_DETAIL.dependency',
    'NATIVE3D_DETAIL.donor',
    'NATIVE3D_DETAIL.faces',
    'NATIVE3D_DETAIL.geometry_estimate',
    'NATIVE3D_DETAIL.graph',
    'NATIVE3D_DETAIL.initialization',
    'NATIVE3D_DETAIL.metric',
    'NATIVE3D_DETAIL.migration',
    'NATIVE3D_DETAIL.nested_change_notifications',
    'NATIVE3D_DETAIL.nested_collapse_geometry',
    'NATIVE3D_DETAIL.nested_collapse_orientation',  # QC1 PRB2 (R5 correction): collapse_orientation_seconds, a timer
    'NATIVE3D_DETAIL.nested_directory',
    'NATIVE3D_DETAIL.nested_directory_election',
    'NATIVE3D_DETAIL.nested_edge',
    'NATIVE3D_DETAIL.nested_edge_integral',
    'NATIVE3D_DETAIL.nested_envelope_payload',
    'NATIVE3D_DETAIL.nested_field_build',
    'NATIVE3D_DETAIL.nested_field_query',
    'NATIVE3D_DETAIL.nested_search',
    'NATIVE3D_DETAIL.nested_source_envelope',
    'NATIVE3D_DETAIL.nested_tracked_collectives',
    'NATIVE3D_DETAIL.other',
    'NATIVE3D_DETAIL.parmetis',
    'NATIVE3D_DETAIL.points',
    'NATIVE3D_DETAIL.publication',
    'NATIVE3D_DETAIL.query',
    'NATIVE3D_DETAIL.reader',
    'NATIVE3D_DETAIL.reconstruction',
    'NATIVE3D_DETAIL.reduction',
    'NATIVE3D_DETAIL.reservation',
    'NATIVE3D_DETAIL.routing',
    'NATIVE3D_DETAIL.seed',
    'NATIVE3D_DETAIL.selection',
    'NATIVE3D_DETAIL.source',
    'NATIVE3D_DETAIL.source_point_interpolation',
    'NATIVE3D_DETAIL.source_point_search',
    'NATIVE3D_DETAIL.total',
    'NATIVE3D_DETAIL.update',
    'NATIVE3D_STAGE.complexity_gradation_audit',
    'NATIVE3D_STAGE.construction',
    'NATIVE3D_STAGE.finalize',
    'NATIVE3D_STAGE.geometry',
    'NATIVE3D_STAGE.geometry_checks',
    'NATIVE3D_STAGE.geometry_rule',
    'NATIVE3D_STAGE.halo',
    'NATIVE3D_STAGE.hessian',
    'NATIVE3D_STAGE.mesh',
    'NATIVE3D_STAGE.migration',
    'NATIVE3D_STAGE.nested_gradation',
    'NATIVE3D_STAGE.nested_gradation_halo',
    'NATIVE3D_STAGE.nested_gradation_reduction',
    'NATIVE3D_STAGE.original_family',
    'NATIVE3D_STAGE.other',
    'NATIVE3D_STAGE.partition',
    'NATIVE3D_STAGE.preprocess',
    'NATIVE3D_STAGE.publication',
    'NATIVE3D_STAGE.reference',
    'NATIVE3D_STAGE.sensor_frames',
    'NATIVE3D_STAGE.sensors',
    'NATIVE3D_STAGE.setup',
    'NATIVE3D_STAGE.solver',
    'NATIVE3D_STAGE.total',
    'NATIVE3D_STAGE.transfer',
})


def is_float(value):
    return value is not None and bool(FLOAT.fullmatch(value))


def is_number(value):
    return value is not None and (is_float(value) or bool(INTEGER.fullmatch(value)))


def row_report(tag, key, a, b):
    """True when a differing field may differ: a listed clock column with a number on both sides (a zero duration
    prints as `0`). Every unlisted field, integers and floats alike, is exact."""
    return f'{tag}.{key}' in CLOCK_FIELDS and is_number(a) and is_number(b)


def compare_rank(rank, old_rows, new_rows, learned=None, prefix=False):
    """Return the ordered differences of one rank stream (empty when identical). With `prefix` (a capture stopped
    at a clock-dependent cutoff: G2, GQ) only the common prefix is compared; the longer side's tail is a report."""
    failures = []
    if len(old_rows) != len(new_rows) and not prefix:
        failures.append({'rank': rank, 'row_count': [len(old_rows), len(new_rows)]})
    for index, (old, new) in enumerate(zip(old_rows, new_rows), 1):
        if old['tag'] != new['tag'] or old['event'] != new['event']:
            failures.append({'rank': rank, 'row': index, 'reference_line': old['line'], 'candidate_line': new['line'],
                             'tag': [old['tag'], new['tag']], 'event': [old['event'], new['event']]})
            break  # the streams are out of step; later rows cannot be paired
        tag = old['tag']
        if tag == SUMMARY:
            for side, row in (('reference', old), ('candidate', new)):
                if row['fields'].get('fixedstorage') != '4120':
                    failures.append({'rank': rank, 'row': index, 'side': side, 'line': row['line'],
                                     'fixedstorage': row['fields'].get('fixedstorage')})
        old_exact, _ = split_fields(tag, old['fields'])
        new_exact, _ = split_fields(tag, new['fields'])
        differences = {}
        for key in sorted(old_exact.keys() | new_exact.keys()):
            a, b = old_exact.get(key), new_exact.get(key)
            if a == b:
                continue
            if learned is not None and is_float(a) and is_float(b):
                learned.add(f'{tag}.{key}')
                continue
            if not row_report(tag, key, a, b):
                differences[key] = [a, b]
        if differences:
            failures.append({'rank': rank, 'row': index, 'event': old['event'], 'tag': tag,
                             'reference_line': old['line'], 'candidate_line': new['line'], 'fields': differences})
    return failures


def compare_case(label, reference, candidate, learned=None, prefix=False):
    """Resolve both cases once, then compare those exact streams."""
    return compare_streams(label, rank_streams(reference), rank_streams(candidate), learned, prefix)


def compare_streams(label, old_streams, new_streams, learned=None, prefix=False):
    """Compare two given rank -> stdout path maps (Codex CO1 pass 3, blocker 1: a gate passes the maps whose files it has
    just authenticated, so no receipt or directory is read again between the pin check and the comparison)."""
    assert sorted(old_streams) == sorted(new_streams) == list(RANKS), (sorted(old_streams), sorted(new_streams))
    result = {'label': label, 'reference': {r: str(p) for r, p in old_streams.items()},
              'candidate': {r: str(p) for r, p in new_streams.items()}, 'ranks': {},
              'first_difference': None, 'differences': 0}
    for rank in sorted(old_streams):
        old_rows = parse_stream(old_streams[rank], rank)
        new_rows = parse_stream(new_streams[rank], rank)
        failures = compare_rank(rank, old_rows, new_rows, learned, prefix)
        shorter = min(len(old_rows), len(new_rows))
        tail = [row['tag'] for row in (old_rows if len(old_rows) > shorter else new_rows)[shorter:]]
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'tail_report': tail,
                                 'events': [max((r['event'] for r in rows), default=0) for rows in (old_rows, new_rows)],
                                 'differences': len(failures)}
        result['differences'] += len(failures)
        if failures and result['first_difference'] is None:
            result['first_difference'] = failures[0]
    result['identical'] = result['first_difference'] is None
    return result


def compare(reference, candidate, restart=True, learned=None, prefix=False):
    """G5 part / trial / case folders (full run and isolated restart), or a plain case folder (G2, GQ: prefix)."""
    old_full, old_restart = case_paths(reference)
    new_full, new_restart = case_paths(candidate)
    results = [compare_case('full run', old_full, new_full, learned, prefix)]
    if restart and (old_restart or new_restart):
        if not (old_restart and new_restart):
            results.append({'label': 'isolated restart', 'identical': False,
                            'first_difference': {'restart_case': [str(old_restart), str(new_restart)]}})
        else:
            results.append(compare_case('isolated restart', old_restart, new_restart, learned))
    return results


def self_check():
    """Synthetic rows: a moved row, an integer turned float and a clock column."""
    row = lambda tag, event, line, **fields: {'tag': tag, 'fields': {k: str(v) for k, v in fields.items()},
                                              'event': event, 'line': line}
    base = [row('NATIVE3D_STORAGE', 1, 1, native_peak_bytes=42), row('NATIVE3D_TIMER_SUMMARY', 1, 2, root='remesh',
            boundary='final', rank=0, fixedstorage=4120), row('NATIVE3D_STAGE', 2, 3, cells=7, q_debt='0.5', hessian='0.25')]
    assert not compare_rank(0, base, base)
    moved = [base[1], dict(base[0], event=2), base[2]]
    assert compare_rank(0, base, moved), 'a row moved across the event boundary must fail'
    floated = [base[0], dict(base[1], fields=dict(base[1]['fields'], fixedstorage='4119.0')), base[2]]
    assert compare_rank(0, base, floated), 'fixedstorage 4120 -> 4119.0 must fail'
    integer = [dict(base[0], fields={'native_peak_bytes': '42.0'}), base[1], base[2]]
    assert compare_rank(0, base, integer), 'an integer turned float must fail'
    unlisted = [base[0], base[1], dict(base[2], fields=dict(base[2]['fields'], q_debt='0.7'))]
    assert compare_rank(0, base, unlisted), 'an unlisted float column is exact'
    learned = set()
    assert not compare_rank(0, base, unlisted, learned) and learned == {'NATIVE3D_STAGE.q_debt'}
    bare = [base[0], {'tag': 'NATIVE3D', 'fields': {'rank': '0', 'tracked_calls': '12'}, 'event': 1, 'line': 2}, *base[1:]]
    tracked = [base[0], {'tag': 'NATIVE3D', 'fields': {'rank': '0', 'tracked_calls': '13'}, 'event': 1, 'line': 2},
               *base[1:]]
    assert not compare_rank(0, bare, bare) and compare_rank(0, bare, tracked), 'a bare-row counter change must fail'
    assert [part.split(' ')[0] for part in row_parts('NATIVE3D rank=0 tracked_calls=4 NATIVE3D_STAGE rank=0 cells=1')] \
        == ['NATIVE3D', 'NATIVE3D_STAGE'], 'the bare tag must be parsed'
    clock = [base[0], base[1], dict(base[2], fields=dict(base[2]['fields'], hessian='0.75'))]
    assert not compare_rank(0, base, clock), 'a listed clock column with floats on both sides is a report'
    clock_zero = [base[0], base[1], dict(base[2], fields=dict(base[2]['fields'], hessian='0'))]
    assert not compare_rank(0, base, clock_zero), 'a listed clock column may print a zero duration'
    clock_text = [base[0], base[1], dict(base[2], fields=dict(base[2]['fields'], hessian='late'))]
    assert compare_rank(0, base, clock_text), 'a listed clock column with a non-number is exact'
    assert compare_rank(0, base, base[:2]) and not compare_rank(0, base, base[:2], prefix=True)
    print('compare_rows_strict self-check passed (moved row, int->float, unlisted float, clock column, learn, prefix).')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('paths', nargs='*', type=Path)
    parser.add_argument('--learn', action='store_true')
    parser.add_argument('--no-restart', action='store_true')
    parser.add_argument('--prefix', action='store_true', help='prefix captures (G2, GQ): compare the common prefix')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check()
        return 0
    if args.learn:
        learned = set()
        pairs = list(zip(args.paths[::2], args.paths[1::2]))
        for reference, candidate in pairs:
            results = compare(reference, candidate, not args.no_restart, learned, args.prefix)
            print(f'{reference} vs {candidate}: ' + '; '.join(
                f"{r['label']} identical={r['identical']} first={r.get('first_difference')}" for r in results))
        print(json.dumps(sorted(learned), indent=1))
        return 0
    reference, candidate = args.paths
    results = compare(reference, candidate, not args.no_restart, prefix=args.prefix)
    if args.output:
        args.output.write_text(json.dumps(results, indent=1, default=str) + '\n')
    for result in results:
        print(f"{result['label']}: ranks={sorted(result.get('ranks', {}))} differences={result.get('differences')} "
              f"identical={result['identical']} first={result.get('first_difference')}")
    identical = all(result['identical'] for result in results)
    print('ROWS IDENTICAL (strict)' if identical else 'ROWS DIFFER (strict)')
    return 0 if identical else 1


if __name__ == '__main__':
    raise SystemExit(main())
