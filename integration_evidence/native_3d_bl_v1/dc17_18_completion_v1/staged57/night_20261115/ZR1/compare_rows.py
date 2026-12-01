"""ZR1 gate 4 (ZR1-27): compare the printed rows of a ZR1 G5 run with the PC1 run that made the S reference.

For each rank, in stream order, every `NATIVE3D_*` key=value row of the full run (both events) and of its isolated
restart is compared field by field:
  - timer rows: `calls` of EVERY operation (communication included) and all identity fields; the timer seconds
    (`inclusive_call_seconds`, `exclusive_seconds`) are a report;
  - timer summaries: all identity fields, `fixedstorage=4120` required on both sides; `root_seconds`,
    `sumexclusive`, `unattributed`, `coverage` are a report;
  - every other row: each field is exact (integers: counts, modelled bytes, collective / election / tracked
    counters; text: stages, kinds, decisions, integer lists) unless its name is a measurement (seconds, RSS, CPU,
    clock) or its value is a floating-point number on either side (lengths, debts, ratios, coordinates, and the
    unnamed time columns of NATIVE3D_STAGE / NATIVE3D_DETAIL); those are a report (differences are counted).
Reuses the inherited N4 / N8 parser (MPI prefix stripping, field syntax, rank streams) through N22/compare_prefix.py.
Prints the first difference or "ROWS IDENTICAL"; exit 0 only when identical.
"""

from argparse import ArgumentParser
import json
from pathlib import Path
import re
import runpy

NIGHT = Path(__file__).resolve().parent.parent
PREFIX = runpy.run_path(str(NIGHT / 'N22/compare_prefix.py'))
PARSER = PREFIX['PARSER']
C_FIELDS = PREFIX['C_FIELDS']
ROW_START = re.compile(r'(?=NATIVE3D_[A-Z0-9_]+ )')
TIMER, SUMMARY = 'NATIVE3D_TIMER', 'NATIVE3D_TIMER_SUMMARY'
EVENT_END = {'root': 'remesh', 'boundary': 'final'}

# Fields that measure the clock or the process, never a decision or a modelled quantity. Names only; every other
# integer field is exact. `process_peak_rss`, `current_rss`, `rss_before`, `rss_after` are measured RSS.
MEASURED_NAME = re.compile(r'(seconds|elapsed|rss|cpu|_time$|^time$|deadline|clock|wall_?time)', re.IGNORECASE)
# A floating-point value (or a list of them): never an integer counter, so a report.
FLOAT = re.compile(r'(?:[-+]?(?:\d+\.\d*|\.\d+|\d+(?:\.\d*)?[eE][-+]?\d+|nan|inf)(?:,|$))+', re.IGNORECASE)


def row_parts(raw):
    """Rows of one physical log line. The MPI prefix can cut a row inside a word (`NATIVE3D_DETA<prefix>IL`), so
    the inherited N4 rule removes every prefix first; rows that the flush joined are then split at each tag."""
    line = PARSER.N4.strip_mpi_prefixes(raw)
    return [part.strip() for part in ROW_START.split(line) if part.startswith('NATIVE3D_')]


def parse_stream(path, rank):
    """Return the ordered rows of one rank stream: tag, fields, event index, line number."""
    rows, event = [], 1
    with path.open(errors='replace') as stream:
        for number, raw in enumerate(stream, 1):
            for part in row_parts(raw):
                tag = part.split(' ', 1)[0]
                if not re.fullmatch(r'NATIVE3D_[A-Z0-9_]+', tag):
                    continue
                # Rank 0 also prints gathered rows of other ranks; the stream is compared as printed.
                fields = PARSER.fields_after(part, tag + ' ') if ' ' in part else {}
                rows.append({'tag': tag, 'fields': fields, 'event': event, 'line': number})
                if (tag == SUMMARY and fields.get('rank') == str(rank)
                        and all(fields.get(key) == value for key, value in EVENT_END.items())):
                    event += 1  # rows after the final remesh summary of event k belong to segment k + 1
    return rows


def split_fields(tag, fields):
    """Split one row into its exact fields and its report-only fields."""
    if tag == TIMER:
        report = PARSER.TIMER_MEASUREMENTS
        return ({key: value for key, value in fields.items() if key not in report},
                {key: value for key, value in fields.items() if key in report})
    if tag == SUMMARY:
        report = PARSER.SUMMARY_MEASUREMENTS
        return ({key: value for key, value in fields.items() if key not in report},
                {key: value for key, value in fields.items() if key in report})
    exact, report = {}, {}
    for key, value in fields.items():
        (report if MEASURED_NAME.search(key) else exact)[key] = value
    return exact, report


def compare_exact(tag, old, new):
    """Return (gate differences, floating-point report differences) of the exact fields of one row pair.
    A missing field is a gate difference; timer and summary identity fields are never floating point."""
    differences, floats = {}, {}
    for key in sorted(old.keys() | new.keys()):
        a, b = old.get(key), new.get(key)
        if a == b:
            continue
        floating = (tag not in (TIMER, SUMMARY) and a is not None and b is not None
                    and (FLOAT.fullmatch(a) or FLOAT.fullmatch(b)))
        (floats if floating else differences)[key] = [a, b]
    return differences, floats


def case_paths(path):
    """Resolve a G5 part folder, a trial folder or a case folder to (full case, isolated restart case or None)."""
    path = Path(path).resolve()
    summary = path / 'case_summary.json'
    receipt = path / 'run_receipt.json'
    if summary.is_file():
        receipt = Path(json.loads(summary.read_text())['run']['path'])
    if receipt.is_file():
        data = json.loads(receipt.read_text())
        restart = Path(data['restart']).parent if data.get('restart') else None
        return Path(data['case']), restart
    if (path / 'rank_output').is_dir():
        return path, None
    raise ValueError(f'No case_summary.json, run_receipt.json or rank_output under {path}')


def rank_streams(case):
    files = PARSER.source_files(case)
    streams = {PARSER.stream_rank(files, label): path for label, path in files.items()}
    assert None not in streams, case
    return streams


def row_differences(rank, old_rows, new_rows, result):
    """Pair the rows of each tag in stream order and list every exact-field difference."""
    by_tag = {}
    for side, rows in ((0, old_rows), (1, new_rows)):
        for row in rows:
            by_tag.setdefault(row['tag'], ([], []))[side].append(row)
    failures = []
    for tag, (old_list, new_list) in sorted(by_tag.items()):
        for index, (old, new) in enumerate(zip(old_list, new_list), 1):
            old_exact, old_report = split_fields(tag, old['fields'])
            new_exact, new_report = split_fields(tag, new['fields'])
            if old_report != new_report:
                result['report_only_differences'] += 1
            differences, floats = compare_exact(tag, old_exact, new_exact)
            if floats:
                result['float_differences'] += 1
                result.setdefault('float_fields', set()).update(f'{tag}.{key}' for key in floats)
            if not differences:
                continue
            kinds = sorted({'collective/election' if key in C_FIELDS else 'calls' if key == 'calls' else 'field'
                            for key in differences})
            identity = {key: old['fields'][key] for key in
                        ('root', 'boundary', 'phase', 'operation', 'stage', 'pass', 'kind') if key in old['fields']}
            failures.append({'rank': rank, 'event': old['event'], 'tag': tag, 'occurrence': index, 'kinds': kinds,
                             'reference_line': old['line'], 'candidate_line': new['line'], 'identity': identity,
                             'fields': differences})
    return failures


def compare_case(label, reference, candidate):
    old_streams, new_streams = rank_streams(reference), rank_streams(candidate)
    result = {'label': label, 'reference': str(reference), 'candidate': str(candidate), 'ranks': {},
              'first_difference': None, 'report_only_differences': 0, 'float_differences': 0}
    if sorted(old_streams) != sorted(new_streams):
        result['first_difference'] = {'ranks': [sorted(old_streams), sorted(new_streams)]}
        return result
    for rank in sorted(old_streams):
        old_rows = parse_stream(old_streams[rank], rank)
        new_rows = parse_stream(new_streams[rank], rank)
        counts = {}
        for side, rows in ((0, old_rows), (1, new_rows)):
            for row in rows:
                counts.setdefault(row['tag'], [0, 0])[side] += 1
        events = [max((row['event'] for row in rows), default=0) for rows in (old_rows, new_rows)]
        summaries = [row for row in new_rows if row['tag'] == SUMMARY]
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'events_seen': events,
                                 'summaries': len(summaries)}
        failures = []
        for side, rows in ((0, old_rows), (1, new_rows)):
            failures += [{'rank': rank, 'side': ('reference', 'candidate')[side], 'line': row['line'],
                          'fixedstorage': row['fields'].get('fixedstorage'), 'expected': '4120'}
                         for row in rows if row['tag'] == SUMMARY and row['fields'].get('fixedstorage') != '4120']
        unequal = {tag: count for tag, count in counts.items() if count[0] != count[1]}
        if unequal:
            failures.append({'rank': rank, 'reference_line': 0, 'row_counts': unequal})
        failures += row_differences(rank, old_rows, new_rows, result)
        result['ranks'][rank]['exact_differences'] = len(failures)
        if failures and result['first_difference'] is None:
            # The first rank with a difference names the first difference: its earliest reference line.
            result['first_difference'] = min(failures, key=lambda row: row.get('reference_line', row.get('line', 0)))
    result['float_fields'] = sorted(result.get('float_fields', ()))
    result['identical'] = result['first_difference'] is None
    return result


def compare(reference, candidate, restart=True):
    old_full, old_restart = case_paths(reference)
    new_full, new_restart = case_paths(candidate)
    results = [compare_case('full run (events 1 and 2)', old_full, new_full)]
    if restart and (old_restart or new_restart):
        if not (old_restart and new_restart):
            results.append({'label': 'isolated restart', 'identical': False,
                            'first_difference': {'restart_case': [str(old_restart), str(new_restart)]}})
        else:
            results.append(compare_case('isolated restart', old_restart, new_restart))
    return results


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('candidate', type=Path, help='ZR1 G5 part folder (e.g. ZR1/G5/build692/S1) or case folder')
    parser.add_argument('reference', type=Path, help='matching PC1 folder (e.g. PC1/G5/build691/S1)')
    parser.add_argument('--no-restart', action='store_true', help='compare the full run only')
    parser.add_argument('--output', type=Path, help='write the whole result as JSON')
    args = parser.parse_args()
    results = compare(args.reference, args.candidate, not args.no_restart)
    if args.output:
        args.output.write_text(json.dumps(results, indent=1, default=str) + '\n')
    for result in results:
        ranks = result.get('ranks', {})
        print(f"{result['label']}: ranks={sorted(ranks)} rows={[ranks[r]['rows'] for r in sorted(ranks)]} "
              f"events={[ranks[r]['events_seen'] for r in sorted(ranks)]} "
              f"measurement_rows_differing={result.get('report_only_differences')} "
              f"float_rows_differing={result.get('float_differences')} "
              f"float_fields={sorted(result.get('float_fields', ()))[:12]}")
        if not result['identical']:
            print('FIRST DIFFERENCE', result['label'], json.dumps(result['first_difference'], default=str))
    identical = all(result['identical'] for result in results)
    if identical:
        print('ROWS IDENTICAL')
    return 0 if identical else 1


if __name__ == '__main__':
    raise SystemExit(main())
