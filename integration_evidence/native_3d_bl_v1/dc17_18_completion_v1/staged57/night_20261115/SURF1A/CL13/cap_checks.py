"""Read-only checks of a terminal CL13 case (SURF1A build 698): copied from N/PORT1A/CL12/cap_checks.py, plus a report
of the SURF1A rows. The CL12 text follows.

SURF1A additions: `surf1(case)` (report only, no gate) sums per event over the six ranks the counters of the
NATIVE3D_LOCAL_SURF1 rows (closure-pass surface flips: sweeps, tried, flipped, refused, unresolved / long / cells before
and after), the largest `seconds` and the `refusals` names; a missing or malformed field is counted, never read as zero;
`zr1_rows` carries it. The QC1 schedule is unchanged (the SURF1 row is not a schedule token). The self-check also
confirms that the CL12 run (PORT1A build 697) passes the QC1 sequence on every rank-event with PORT1 rows and no SURF1
row, and that synthetic streams with the SURF1A row pass it too.

CL12: read-only checks of a terminal CL12 case (PORT1A build 697): N/CL11/cap_checks.py relabelled, plus a report of
the PORT1A rows. The CL11 text follows.

PORT1A additions: `port1(case)` (report only, no gate) sums per event over the six ranks the counters of the
NATIVE3D_LOCAL_PORT1 rows and the long_marked field of the NATIVE3D_LOCAL_FOCUS rows; `zr1_rows` carries it. The QC1
schedule is unchanged (the PORT1 row and the focus field are not schedule tokens). The self-check also confirms that
the CL11 run (QC1 build 696) passes the QC1 sequence on every rank-event and that synthetic streams with the PORT1A rows
pass it too.

CL11: read-only checks of a terminal CL11 case (QC1 build 696): CL10/cap_checks.py (CL9's with its R3 stamp-parser fix)
plus the QC1 schedule.

Differences to CL10: `schedule(case)` checks, per rank and event, ONE ordered sequence of NATIVE3D_LOCAL_PATCH /
NATIVE3D_LOCAL_SHIFT / NATIVE3D_LOCAL_FOCUS rows equal to `P1 L P2 H P3 L P4 H P5 F0 F1 P6` repeated once per core run
(QC1_PLAN.md 5.4; `schedule_rows` / `schedule_good` copied from QC1/run_full.py), and `rank_summary` also lists the
focus rounds. `--zr1` adds the schedule to its output and its failures. The self-check also confirms that the CL10 run
(ZR2 five-pass schedule, no focus rows) fails the QC1 sequence.

The CAP1 wiring checks and flat-cap census (as CL8), plus the ZR1 rows.
ZR1 additions (all read from the six rank logs, per adaptation event):
- `fixedstorage(case)`: the gate that every `NATIVE3D_TIMER_SUMMARY` row of every rank prints `fixedstorage=4120`
  (design ZR1 / work order R10; the CL timer checker alone accepts other values).
- `handover(case)` (report only): the native seconds of each stage of the remesh ledger, H = the sum over the six ranks
  of `geometry_bad_cells` on each rank's FIRST `NATIVE3D_LENGTH ... pass=collapse` row (undefined when a rank lacks it),
  q_bad of each rank at `stage=quality_entry`, each rank's last `NATIVE3D_QUALITY` round, and the patch schedule rows.

Events: a rank's event ends at its own `NATIVE3D_TIMER_SUMMARY root=remesh boundary=final` row; the `replace` and
`mesh_output` summaries printed after it belong to the same event. Rows after the last event (the metric of the
last CFD cycle) are checked as `trailing`.
"""

from argparse import ArgumentParser
import glob
import gzip
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]  # one folder deeper than CL11 (night/SURF1A/CL13, as PORT1A/CL12)
sys.path.insert(0, str(REPO / 'reviewer_handoff/scripts/s13'))
CLASSES = ('deferred', 'open', 'oversize', 'blocked', 'memory', 'tensor', 'progress', 'prepare', 'exact')
ERRORS = ('Native local core cap repair changed the boundary.', 'Native local core cap repair was not written back.')
END = 'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final'
RANKS = tuple(range(6))
EVENTS = 4
FIXED_STORAGE = '4120'
AFTER_REMESH = ('replace', 'mesh_output')  # summaries printed after their event's remesh/final summary
REMESH_PHASES = ('preparation', 'metric', 'construction', 'quality', 'final_proof', 'transfer')
OTHER_ROOTS = ('metric', 'replace', 'mesh_output')
# One core run in stream order (QC1/run_full.py): patch row of pass k (P<k>), standard shift after passes 1-4 (L / H),
# focus rounds after pass 5 (F<round>), closure pass 6.
SCHEDULE = ['C', 'P1', 'L', 'P2', 'H', 'P3', 'L', 'P4', 'H', 'P5', 'F0', 'F1', 'P6']  # QC1/run_full.py SCHEDULE
# PORT1A print-only counters (PORT1A/run_full.py PORT1_FIELDS)
PORT1_FIELDS = ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked', 'left_refused', 'spoke',
                'positivity', 'split_other')
# SURF1A print-only counters (SURF1A/run_full.py SURF1_FIELDS); `seconds` and `refusals` are read apart
SURF1_FIELDS = ('sweeps', 'tried', 'flipped', 'refused', 'unresolved_before', 'unresolved_after', 'long_before',
                'long_after', 'cells_before', 'cells_after')


STAMP = re.compile(r'(?:[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4})?<stdout>:')
PREFIX = re.compile(r'(?:\w{3} \w{3} +\d{1,2} \d\d:\d\d:\d\d \d{4})?(?:\[\d+,\d+\])?<(?:stdout|stderr)>:')
RECORD = re.compile(r'\b(NATIVE3D_[A-Z0-9_]+)\s+(?=\w+=)')
FIELD = re.compile(r'(\w+)=(\S+)')


def stream_parts(path):
    """Rebuild the rank's rows: mpirun timestamps cut long writes, so a cut row continues in a later chunk."""
    text = open(path, errors='replace').read()
    if '<stdout>:' not in text:
        yield from text.splitlines()
        return
    pending = ''
    for chunk in STAMP.split(text):
        for piece in chunk.split('\n'):
            if not piece:
                continue
            # A cut core row continues in the next chunk until its last field has arrived.
            unfinished = pending.startswith('NATIVE3D_LOCAL_CORE ') and 'cap_left_exact=' not in pending
            if pending and (unfinished or piece[0].islower()):
                pending += piece
                continue
            if pending:
                yield pending
            pending = piece
    if pending:
        yield pending


def rows(case):
    """Per event and rank: the core pass rows and the accepted cap splits, split at each remesh end."""
    core, caps, errors = {}, {}, []
    for path in sorted(glob.glob(str(case / 'rank_output/1/rank.*/std*'))):
        event = 1
        for line in open(path, errors='replace'):
            errors += [text for text in ERRORS if text in line]
        for part in stream_parts(path):
            if part.startswith('NATIVE3D_LOCAL_CORE '):
                fields = dict(re.findall(r'(\w+)=(\S+)', part))
                core.setdefault(event, []).append(fields)
            elif part.startswith('NATIVE3D_LOCAL_CAP '):
                caps.setdefault(event, []).append(dict(re.findall(r'(\w+)=(\S+)', part)))
            elif part.startswith(END):
                event += 1
    return core, caps, errors


def check(case):
    core, caps, errors = rows(case)
    result = {'errors': errors, 'events': {}, 'failures': []}
    if errors:
        result['failures'].append({'check': 'runtime cap errors', 'lines': errors})
    for event in sorted(core):
        incomplete = [row for row in core[event] if row.get('applicable') == '1' and 'cap_left_exact' not in row]
        passes = [row for row in core[event] if 'cap_left_exact' in row]
        if incomplete:
            result['failures'].append({'check': f'event {event} core rows without cap fields', 'rows': incomplete[:2]})
        splits = sum(int(row['cap_splits']) for row in passes)
        bad = [row for row in passes if int(row['caps_out']) != sum(int(row['cap_left_' + c]) for c in CLASSES)]
        result['events'][event] = {
            'pass_rows': len(passes), 'cap_splits': splits,
            'caps_in': sum(int(row['caps_in']) for row in passes),
            'caps_out': sum(int(row['caps_out']) for row in passes),
            'junction_low': sum(int(row['junction_low']) for row in passes),
            'left': {c: sum(int(row['cap_left_' + c]) for row in passes) for c in CLASSES},
            'named_splits': len(caps.get(event, [])), 'residual_sum_failures': len(bad)}
        if bad:
            result['failures'].append({'check': f'event {event} caps_out != sum of classes', 'rows': bad[:3]})
    if result['events'].get(1, {}).get('cap_splits', 0) < 1:
        result['failures'].append({'check': 'event 1 has no cap split'})
    result['caps_rows'] = caps
    return result


def census(case, events):
    import cap_replay3 as replay
    out = {}
    for k in events:
        mesh = case / f'adapted_mesh_adap_{k:05d}.su2'
        metric = case / f'restart_flow_adap_{k:05d}.dat'
        if not (mesh.is_file() and metric.is_file()):
            out[k] = 'not available'
            continue
        rows_k = replay.run(str(mesh), str(metric))
        flat = [r for r in rows_k if r['kind'] == 'cap']
        out[k] = {'flat_caps_below_1.5': len(flat), 'below_1': sum(r['margin'] < 1 for r in flat),
                  'junction_low': sum(r['kind'] == 'nonflat_low' for r in rows_k)}
    return out


def named(case, caps):
    """Report only: how many named repair points are present in the published mesh of their event."""
    import numpy as np
    sys.path.insert(0, str(REPO / 'TestCases/adaptation/capability'))
    import capcheck
    out = {}
    for event, splits in caps.items():
        mesh = case / f'adapted_mesh_adap_{event:05d}.su2'
        if not mesh.is_file():
            continue
        points = capcheck.read_su2(str(mesh)).P
        present = 0
        for row in splits:
            x = np.array([float(v) for v in row['x'].split(',')])
            present += bool(np.min(np.max(np.abs(points - x), axis=1)) <= 1e-9 * max(1, np.max(np.abs(x))))
        out[event] = {'named': len(splits), 'point_present': present}
    return out


# ---------------------------------------------------------------- ZR1 rows

def rank_log(case, rank):
    return Path(case) / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'


def log_file(path):
    """The file read for a rank log: the log itself, else its committed gzip copy."""
    path = Path(path)
    return path if path.is_file() else path.with_name(path.name + '.gz')


def file_sha(path):
    path = Path(path)
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None


def read_log(path):
    """A rank log, or its committed gzip copy (`stdout.gz`, the CL10 logs exceed the commit size rule) when the log
    itself is absent from this checkout; '' when neither exists."""
    path = Path(path)
    if path.is_file():
        return path.read_text(errors='replace')
    packed = path.with_name(path.name + '.gz')
    return gzip.decompress(packed.read_bytes()).decode(errors='replace') if packed.is_file() else ''


def native_records(text):
    """(kind, fields) of every NATIVE3D_* record on the complete lines of one rank log.
    mpirun stamps each write; a stamp inside a line marks a cut write, so removing every stamp rebuilds the row."""
    for line in text.splitlines(keepends=True):
        if not line.endswith(('\n', '\r')):
            continue  # a live stream may end inside a row
        clean = PREFIX.sub('', line).rstrip('\r\n')
        found = list(RECORD.finditer(clean))
        for index, match in enumerate(found):
            end = found[index + 1].start() if index + 1 < len(found) else len(clean)
            yield match[1], dict(FIELD.findall(clean[match.end():end]))


def rank_events(text, rank):
    """Split one rank's records into events. Each event holds its records and its timer snapshots
    (a summary with the operation rows printed before it under the same root, boundary and rank)."""
    events, pending, finals = [{'records': [], 'snapshots': []}], {}, 0
    for kind, row in native_records(text):
        if kind == 'NATIVE3D_TIMER':
            key = (row.get('root'), row.get('boundary'), row.get('rank'))
            pending.setdefault(key, []).append(row)
            continue
        target = events[finals]
        if kind == 'NATIVE3D_TIMER_SUMMARY':
            key = (row.get('root'), row.get('boundary'), row.get('rank'))
            if row.get('root') in AFTER_REMESH and finals:
                target = events[finals - 1]
            target['snapshots'].append({'summary': row, 'rows': pending.pop(key, [])})
        target['records'].append((kind, row))
        if (kind == 'NATIVE3D_TIMER_SUMMARY' and row.get('root') == 'remesh' and row.get('boundary') == 'final'
                and row.get('rank') == str(rank)):
            finals += 1
            events.append({'records': [], 'snapshots': []})
    return events[:finals], events[finals]


def read_ranks(case):
    texts = {rank: read_log(rank_log(case, rank)) for rank in RANKS}
    return texts, {rank: rank_events(text, rank) for rank, text in texts.items()}


def gate(status, reason=None, values=None):
    return {'status': status, 'reason': reason, 'values': values or {}}


def storage_rows(snapshots, rank):
    """Summary rows whose fixedstorage is not the required value (missing counts as wrong)."""
    return [{'rank': rank, 'root': item['summary'].get('root'), 'boundary': item['summary'].get('boundary'),
             'fixedstorage': item['summary'].get('fixedstorage')}
            for item in snapshots if item['summary'].get('fixedstorage') != FIXED_STORAGE]


SUMMARY_RECORD = re.compile(r'NATIVE3D_TIMER_SUMMARY\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')


def raw_storage_records(text):
    """(Codex QC1 pass 4, blocker 7) Summary records whose raw stamp-free text does not hold exactly one
    `fixedstorage=4120` field (the parsed dictionary keeps only the last duplicate, so it cannot see a second value)."""
    bad = []
    for line in PREFIX.sub('', text).splitlines():
        for match in SUMMARY_RECORD.finditer(line):
            values = re.findall(r'(?:^|\s)fixedstorage=(\S+)', match.group(1))
            if values != [FIXED_STORAGE]:
                bad.append({'record': match.group(1)[:160], 'values': values})
    return bad


def fixedstorage(case, total=EVENTS, parsed=None):
    """Gate: every NATIVE3D_TIMER_SUMMARY row of every rank of every event prints fixedstorage=4120.
    FAILED on any other or missing value; OPEN when a rank lacks the event or a summary row could not be read."""
    texts, streams = parsed or read_ranks(case)
    # Count on the stamp-free text: an mpirun stamp can cut the record name itself (R3 fix after CL9: the raw count
    # missed such rows, so the parser 'saw' more rows than it counted).
    counted = {rank: PREFIX.sub('', texts[rank]).count('NATIVE3D_TIMER_SUMMARY') for rank in RANKS}
    seen = {rank: sum(len(event['snapshots']) for event in complete) + len(trailing['snapshots'])
            for rank, (complete, trailing) in streams.items()}
    unread = {rank: counted[rank] - seen[rank] for rank in RANKS if counted[rank] != seen[rank]}
    raw = {rank: raw_storage_records(texts[rank]) for rank in RANKS}
    raw_bad = {str(rank): rows[:3] for rank, rows in raw.items() if rows}
    result = {'events': {}, 'unread_summary_rows': unread, 'raw_wrong_records': raw_bad}
    for event in range(1, total + 1):
        present = {rank: complete[event - 1]['snapshots'] for rank, (complete, _) in streams.items()
                   if len(complete) >= event}
        bad = [row for rank, snapshots in present.items() for row in storage_rows(snapshots, rank)]
        values = {'rows_by_rank': {str(rank): len(rows) for rank, rows in present.items()},
                  'values': sorted({item['summary'].get('fixedstorage') or 'missing'
                                    for rows in present.values() for item in rows}),
                  'wrong_rows': bad[:12], 'wrong_count': len(bad)}
        if bad:
            first = bad[0]
            result['events'][event] = gate('FAILED', f'rank {first["rank"]} {first["root"]}/{first["boundary"]} '
                                           f'prints fixedstorage={first["fixedstorage"]}, required {FIXED_STORAGE}',
                                           values)
        elif set(present) != set(RANKS):
            result['events'][event] = gate('OPEN', f'ranks without event {event}: '
                                           f'{sorted(set(RANKS) - set(present))}', values)
        elif raw_bad:
            result['events'][event] = gate('FAILED', f'summary records without exactly one fixedstorage={FIXED_STORAGE}: '
                                           f'{raw_bad}', values)
        elif unread:
            result['events'][event] = gate('OPEN', f'summary rows not read (incomplete line): {unread}', values)
        else:
            result['events'][event] = gate('passed', values=values)
    extra = [row for rank, (complete, trailing) in streams.items()
             for row in storage_rows([*trailing['snapshots'], *(item for event in complete[total:]
                                                                for item in event['snapshots'])], rank)]
    result['trailing'] = gate('FAILED' if extra else 'passed',
                              'rows after the last event without fixedstorage=4120' if extra else None,
                              {'rows_by_rank': {str(rank): len(trailing['snapshots'])
                                                for rank, (_, trailing) in streams.items()},
                               'wrong_rows': extra[:12]})
    return result


def first(records, kind, **match):
    return next((row for found, row in records if found == kind
                 and all(row.get(key) == value for key, value in match.items())), None)


def number(row, key, kind=int):
    try:
        return kind(row[key]) if row is not None else None
    except (KeyError, ValueError):
        return None


def rank_summary(event, rank):
    """One rank's ZR1 rows for one event."""
    records = event['records']
    own = str(rank)
    length = first(records, 'NATIVE3D_LENGTH', rank=own, **{'pass': 'collapse'})
    entry = first(records, 'NATIVE3D_STAGE', rank=own, stage='quality_entry')
    rounds = [number(row, 'round') for kind, row in records
              if kind == 'NATIVE3D_QUALITY' and row.get('rank') == own and 'round' in row]
    finals = {item['summary'].get('root'): item for item in event['snapshots']
              if item['summary'].get('boundary') == 'final' and item['summary'].get('rank') == own}
    remesh = finals.get('remesh')
    phases = {phase: (sum(float(row['exclusive_seconds']) for row in remesh['rows'] if row.get('phase') == phase)
                      if remesh else None) for phase in REMESH_PHASES}
    return {
        'geometry_bad_cells_first_collapse': number(length, 'geometry_bad_cells'),
        'q_bad_quality_entry': number(entry, 'q_bad'),
        'last_quality_round': rounds[-1] if rounds else None,
        'remesh_root_seconds': number(remesh['summary'], 'root_seconds', float) if remesh else None,
        'remesh_phase_seconds': phases,
        'other_root_seconds': {root: number(finals[root]['summary'], 'root_seconds', float) if root in finals else None
                               for root in OTHER_ROOTS},
        'patch_passes': [row.get('pass') for kind, row in records
                         if kind == 'NATIVE3D_LOCAL_PATCH' and row.get('rank') == own],
        'shift_directions': [row.get('direction') for kind, row in records
                             if kind == 'NATIVE3D_LOCAL_SHIFT' and row.get('rank') == own],
        'focus_rounds': [row.get('round') for kind, row in records
                         if kind == 'NATIVE3D_LOCAL_FOCUS' and row.get('rank') == own],
    }


# ---------------------------------------------------------------- QC1 schedule

def schedule_rows(records, rank):
    """One rank's schedule tokens of one event in stream order (patch passes, shift directions, focus rounds)."""
    own, tokens = str(rank), []
    for kind, row in records:
        if row.get('rank') != own:
            continue
        if kind == 'NATIVE3D_LOCAL_CORE' and row.get('pass') == '1':
            tokens.append('C')
        elif kind == 'NATIVE3D_LOCAL_PATCH':
            tokens.append(f"P{row.get('pass')}")
        elif kind == 'NATIVE3D_LOCAL_SHIFT':
            tokens.append({'lower': 'L', 'higher': 'H'}.get(row.get('direction'), f"?{row.get('direction')}"))
        elif kind == 'NATIVE3D_LOCAL_FOCUS':
            tokens.append(f"F{row.get('round')}")
    return tokens


def schedule_good(tokens):
    """The QC1 sequence once per core run, in order: r = the number of core-start markers, r >= 1."""
    repeats = tokens.count('C')
    return repeats, repeats >= 1 and tokens == SCHEDULE * repeats


def schedule(case, total=EVENTS, parsed=None):
    """Per rank and event (QC1/run_full.py `schedule`, here for all `total` events): the ordered schedule tokens. An
    event of a rank passes when its sequence is SCHEDULE repeated r >= 1 times; a missing event fails."""
    _, streams = parsed or read_ranks(case)
    rows, failures = {}, []
    for rank in RANKS:
        complete, _ = streams[rank]
        for event in range(1, total + 1):
            if len(complete) < event:
                failures.append({'rank': rank, 'event': event, 'reason': 'event missing in the rank log'})
                continue
            tokens = schedule_rows(complete[event - 1]['records'], rank)
            repeats, good = schedule_good(tokens)
            rows.setdefault(str(rank), {})[str(event)] = {'sequence': tokens, 'core_runs': repeats, 'schedule': good}
            if not good:
                failures.append({'rank': rank, 'event': event, 'sequence': tokens,
                                 'reason': 'not the QC1 sequence ' + ' '.join(SCHEDULE)})
    return {'rows': rows, 'failures': failures, 'passed': not failures}


def maximum(values):
    values = [value for value in values if value is not None]
    return max(values) if values else None


def handover(case, total=EVENTS, parsed=None):
    """Report only: per event the stage seconds (max over ranks), H, q_bad at quality entry and the last round."""
    _, streams = parsed or read_ranks(case)
    result = {}
    for event in range(1, total + 1):
        ranks = {rank: rank_summary(complete[event - 1], rank) for rank, (complete, _) in streams.items()
                 if len(complete) >= event}
        if not ranks:
            result[event] = None
            continue
        h_rows = {str(rank): row['geometry_bad_cells_first_collapse'] for rank, row in ranks.items()}
        defined = set(ranks) == set(RANKS) and all(value is not None for value in h_rows.values())
        q_rows = {str(rank): row['q_bad_quality_entry'] for rank, row in ranks.items()}
        last = {str(rank): row['last_quality_round'] for rank, row in ranks.items()}
        result[event] = {
            'ranks_present': sorted(ranks),
            'H': sum(h_rows.values()) if defined else None,
            'H_by_rank': h_rows,
            'q_bad_quality_entry_by_rank': q_rows,
            'q_bad_quality_entry_sum': (sum(q_rows.values()) if None not in q_rows.values() and len(q_rows) == 6
                                        else None),
            'last_quality_round_by_rank': last,
            'last_quality_round_max': maximum(last.values()),
            'remesh_root_seconds_max': maximum(row['remesh_root_seconds'] for row in ranks.values()),
            'remesh_phase_seconds_max': {phase: maximum(row['remesh_phase_seconds'][phase] for row in ranks.values())
                                         for phase in REMESH_PHASES},
            'other_root_seconds_max': {root: maximum(row['other_root_seconds'][root] for row in ranks.values())
                                       for root in OTHER_ROOTS},
            'patch_schedule_by_rank': {str(rank): {'passes': row['patch_passes'], 'shifts': row['shift_directions'],
                                                   'focus': row['focus_rounds']}
                                       for rank, row in ranks.items()},
            'by_rank': {str(rank): row for rank, row in ranks.items()},
        }
    return result


def port1(case, total=EVENTS, parsed=None):
    """Report only (PORT1A, no gate): per event, summed over the six ranks (a row counts on its own rank's stream), the
    NATIVE3D_LOCAL_PORT1 counters and the long_marked field of the NATIVE3D_LOCAL_FOCUS rows; a missing or non-integer
    field is counted in missing_fields, never read as zero."""
    _, streams = parsed or read_ranks(case)
    events = {}
    for event in range(1, total + 1):
        totals = {'port1_rows': 0, **{key: 0 for key in PORT1_FIELDS}, 'focus_rows': 0, 'focus_long_marked': 0,
                  'missing_fields': 0}
        for rank in RANKS:
            complete, _ = streams[rank]
            if len(complete) < event:
                continue
            for kind, row in complete[event - 1]['records']:
                if row.get('rank') != str(rank):
                    continue
                if kind == 'NATIVE3D_LOCAL_PORT1':
                    totals['port1_rows'] += 1
                    keys = PORT1_FIELDS
                elif kind == 'NATIVE3D_LOCAL_FOCUS':
                    totals['focus_rows'] += 1
                    keys = ('long_marked',)
                else:
                    continue
                for key in keys:
                    value = row.get(key)
                    if value is None or not value.isdigit():
                        totals['missing_fields'] += 1
                    else:
                        totals['focus_long_marked' if key == 'long_marked' else key] += int(value)
        events[event] = totals
    return {'kind': 'report only (PORT1A; no gate)', 'events': events}


def refusal_counts(value):
    """The `refusals` field of a NATIVE3D_LOCAL_SURF1 row as {name: count}: `-` is none; None when malformed."""
    if value == '-':
        return {}
    counts = {}
    for item in value.split(','):
        name, _, count = item.partition(':')
        if not name or not count.isdigit():
            return None
        counts[name] = counts.get(name, 0) + int(count)
    return counts


def surf1(case, total=EVENTS, parsed=None):
    """Report only (SURF1A, no gate): per event, summed over the six ranks (a row counts on its own rank's stream), the
    NATIVE3D_LOCAL_SURF1 counters, the largest `seconds` and the `refusals` names; a missing or malformed field is
    counted in missing_fields, never read as zero."""
    _, streams = parsed or read_ranks(case)
    events = {}
    for event in range(1, total + 1):
        totals = {'surf1_rows': 0, **{key: 0 for key in SURF1_FIELDS}, 'seconds_max': 0.0, 'refusals': {},
                  'missing_fields': 0}
        for rank in RANKS:
            complete, _ = streams[rank]
            if len(complete) < event:
                continue
            for kind, row in complete[event - 1]['records']:
                if kind != 'NATIVE3D_LOCAL_SURF1' or row.get('rank') != str(rank):
                    continue
                totals['surf1_rows'] += 1
                for key in SURF1_FIELDS:
                    value = row.get(key)
                    if value is None or not value.isdigit():
                        totals['missing_fields'] += 1
                    else:
                        totals[key] += int(value)
                try:
                    totals['seconds_max'] = max(totals['seconds_max'], float(row['seconds']))
                except (KeyError, ValueError):
                    totals['missing_fields'] += 1
                counts = refusal_counts(row['refusals']) if 'refusals' in row else None
                if counts is None:
                    totals['missing_fields'] += 1
                    continue
                for name, count in counts.items():
                    totals['refusals'][name] = totals['refusals'].get(name, 0) + count
        events[event] = totals
    return {'kind': 'report only (SURF1A; no gate)', 'events': events}


def zr1_rows(case, total=EVENTS):
    # (Codex QC1 pass 15, blocker 3) the recorded digests are those of the bytes parsed: equal before and after
    before = {rank: file_sha(log_file(rank_log(case, rank))) for rank in RANKS}
    parsed = read_ranks(case)
    after = {rank: file_sha(log_file(rank_log(case, rank))) for rank in RANKS}
    assert before == after, f'a rank log of {case} changed while it was read'
    return {'fixedstorage': fixedstorage(case, total, parsed), 'handover': handover(case, total, parsed),
            'schedule': schedule(case, total, parsed), 'port1': port1(case, total, parsed),
            'surf1': surf1(case, total, parsed),
            # (Codex QC1 pass 14, blocker 2) the digest of each log file read and whether it ends on a complete line,
            # so adoption can re-verify the six logs behind gate 7
            'logs': {str(rank): {'path': str(log_file(rank_log(case, rank))), 'bytes': len(parsed[0][rank]),
                                 'sha256': file_sha(log_file(rank_log(case, rank))),
                                 'complete': parsed[0][rank].endswith('\n')} for rank in RANKS}}


def self_check():
    """Synthetic event split and gate states, then the terminal CL8 case: every summary row has 4120 and the
    remesh ledger seconds equal those of the committed CL8 report."""
    def stamped(line):
        return f'Sun Nov 29 19:00:00 2026<stdout>:{line}\n'

    text = ''
    for _ in range(2):
        text += stamped('NATIVE3D_TIMER root=metric boundary=final rank=0 phase=metric operation=a calls=1 '
                        'inclusive_call_seconds=1 exclusive_seconds=1')
        text += stamped('NATIVE3D_TIMER_SUMMARY root=metric boundary=final rank=0 root_seconds=1 fixedstorage=4120')
        text += stamped('NATIVE3D_LENGTH rank=0 pass=collapse geometry_bad_cells=7 elapsed=1')
        text += stamped('NATIVE3D_LENGTH rank=0 pass=collapse geometry_bad_cells=99 elapsed=1')
        text += stamped('NATIVE3D_STAGE rank=0 stage=quality_entry q_bad=3')
        text += stamped('NATIVE3D_QUALITY rank=0 stage=improvement round=4')
        text += stamped('NATIVE3D_QUALITY rank=0 stage=exit round=9')
        # A cut write: the stamp of the continuation sits inside the line.
        text += ('Sun Nov 29 19:00:00 2026<stdout>:NATIVE3D_TIMER root=remesh boundary=final rank=0 phase=quality '
                 'operation=b calls=1 inclusive_call_seconds=2 exclusiSun Nov 29 19:00:01 2026<stdout>:'
                 've_seconds=2\n')
        text += stamped('NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=0 root_seconds=3 fixedstorage=4120')
        text += stamped('NATIVE3D_TIMER_SUMMARY root=replace boundary=final rank=0 root_seconds=1 fixedstorage=4120')
    text += stamped('NATIVE3D_TIMER_SUMMARY root=metric boundary=final rank=0 root_seconds=1 fixedstorage=4120')
    complete, trailing = rank_events(text, 0)
    assert len(complete) == 2 and len(trailing['snapshots']) == 1
    assert [item['summary']['root'] for item in complete[0]['snapshots']] == ['metric', 'remesh', 'replace']
    row = rank_summary(complete[1], 0)
    assert row['geometry_bad_cells_first_collapse'] == 7 and row['q_bad_quality_entry'] == 3
    assert row['last_quality_round'] == 9 and row['remesh_phase_seconds']['quality'] == 2.0
    texts = {rank: text.replace('rank=0', f'rank={rank}') for rank in RANKS}
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    good = fixedstorage(None, 2, parsed)
    assert [good['events'][k]['status'] for k in (1, 2)] == ['passed', 'passed'] and good['trailing']['status'] == 'passed'
    assert handover(None, 2, parsed)[1]['H'] == 42
    texts[3] = texts[3].replace('root=replace boundary=final rank=3 root_seconds=1 fixedstorage=4120',
                                'root=replace boundary=final rank=3 root_seconds=1 fixedstorage=4128', 1)
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    assert fixedstorage(None, 2, parsed)['events'][1]['status'] == 'FAILED'
    texts[3] = texts[3].replace(' fixedstorage=4128', '')
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    assert fixedstorage(None, 2, parsed)['events'][1]['status'] == 'FAILED'
    texts[5] = ''
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    states = fixedstorage(None, 2, parsed)['events']
    assert states[1]['status'] == 'FAILED' and states[2]['status'] == 'OPEN'  # rank 5 has no events
    assert handover(None, 2, parsed)[2]['H'] is None
    # (Codex QC1 pass 4, blocker 7) A duplicate field cannot hide a wrong value.
    texts = {rank: text.replace('rank=0', f'rank={rank}') for rank in RANKS}
    texts[2] = texts[2].replace('root=metric boundary=final rank=2 root_seconds=1 fixedstorage=4120',
                                'root=metric boundary=final rank=2 root_seconds=1 fixedstorage=9000 fixedstorage=4120', 1)
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    assert fixedstorage(None, 2, parsed)['events'][1]['status'] == 'FAILED'

    cl8 = HERE.parents[1] / 'CL8'  # night/CL8 (CL13 is one folder deeper than CL11)
    rows_cl8 = zr1_rows(cl8 / 'run')
    storage = rows_cl8['fixedstorage']
    assert all(storage['events'][k]['status'] == 'passed' for k in range(1, 5)), storage
    assert storage['trailing']['status'] == 'passed' and not storage['unread_summary_rows']
    report = json.loads((cl8 / 'reports/CL8_691.json').read_text())
    for event in report['events']:
        mine = rows_cl8['handover'][event['event']]
        expected = event['phase_seconds']['max_rank']
        assert mine['remesh_root_seconds_max'] == expected['root_seconds']
        for phase in ('construction', 'quality', 'final_proof'):
            assert mine['remesh_phase_seconds_max'][phase] == expected[phase], (event['event'], phase)
        assert mine['H'] is not None and mine['q_bad_quality_entry_sum'] is not None
    return rows_cl8


def schedule_self_check():
    """Synthetic schedule streams (one and two core runs pass; ZR2's five-pass run, a missing focus round, a wrong
    shift and an empty event fail), then the terminal CL10 case, which must FAIL the QC1 sequence on every rank."""
    def stamped(line):
        return f'Sun Nov 29 19:00:00 2026<stdout>:{line}\n'

    def core_run(rank, tokens):
        text = ''
        for token in tokens:
            if token == 'C':
                text += stamped(f'NATIVE3D_LOCAL_CORE rank={rank} stage=0 pass=1 applicable=1')
            elif token[0] == 'P':
                text += stamped(f'NATIVE3D_LOCAL_PATCH rank={rank} pass={token[1:]} seeds_off=0')
            elif token in ('L', 'H'):
                direction = 'lower' if token == 'L' else 'higher'
                text += stamped(f'NATIVE3D_LOCAL_SHIFT rank={rank} stage=0 direction={direction}')
            else:
                text += stamped(f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round={token[1:]} moved=1')
        return text

    def event_end(rank):
        return stamped(f'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank={rank} root_seconds=1 '
                       'fixedstorage=4120')

    def verdicts(per_event):
        """per_event: one list of core runs (token lists) per event, the same on every rank."""
        texts = {rank: ''.join(''.join(core_run(rank, tokens) for tokens in runs) + event_end(rank)
                               for runs in per_event) for rank in RANKS}
        parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
        return schedule(None, len(per_event), parsed)

    zr2_run = ['C', 'P1', 'L', 'P2', 'H', 'P3', 'L', 'P4', 'H', 'P5']
    good = verdicts([[SCHEDULE], [SCHEDULE, SCHEDULE]])
    assert good['passed'] and good['rows']['0']['2']['core_runs'] == 2, good['failures'][:2]
    assert schedule_good(SCHEDULE) == (1, True) and schedule_good([]) == (0, False)
    for bad in ([[zr2_run]], [[SCHEDULE[:10] + SCHEDULE[11:]]], [[['P1', 'H', *SCHEDULE[2:]]]], [[]],
                [[SCHEDULE + ['P1']]], [[SCHEDULE + SCHEDULE[1:]]]):
        found = verdicts(bad)
        assert not found['passed'] and len(found['failures']) == len(RANKS), bad
    short = verdicts([[SCHEDULE]])  # a second event that no rank reached fails as missing
    texts = {rank: core_run(rank, SCHEDULE) + event_end(rank) for rank in RANKS}
    missing = schedule(None, 2, (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS}))
    assert short['passed'] and not missing['passed']
    assert all(row['reason'] == 'event missing in the rank log' for row in missing['failures'])

    # PORT1A rows: a PORT1 row after the pass-6 patch row (own line, and on the patch row's line) and the focus field
    # long_marked after pull leave the schedule decision unchanged and are summed per event by `port1`.
    def with_port1(text, rank):
        text = text.replace(f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round=0 moved=1',
                            f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round=0 bad=1 pull=2 long_marked=4 moved=1')
        text = text.replace(f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round=1 moved=1',
                            f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round=1 bad=1 pull=2 long_marked=1 moved=1')
        own_line = stamped(f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 seeds_off=0')
        row = (f'NATIVE3D_LOCAL_PORT1 rank={rank} stage=0 pass=6 split_tried=5 split_done=2 left_physical=1 '
               'left_border=0 left_blocked=1 left_refused=1 spoke=1 positivity=0 split_other=0')
        first = text.index(own_line)
        text = text[:first + len(own_line)] + stamped(row) + text[first + len(own_line):]
        second = text.index(own_line, first + len(own_line) + 1)
        return text[:second] + stamped(f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 seeds_off=0 {row}') + \
            text[second + len(own_line):]

    texts = {rank: with_port1(''.join(core_run(rank, SCHEDULE) + event_end(rank) for _ in range(2)), rank)
             for rank in RANKS}
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    found = schedule(None, 2, parsed)
    assert found['passed'], found['failures'][:2]
    counted = port1(None, 2, parsed)['events']
    for event in (1, 2):
        assert counted[event]['port1_rows'] == 6 and counted[event]['split_tried'] == 30, counted[event]
        assert counted[event]['split_done'] == 12 and counted[event]['missing_fields'] == 0, counted[event]
        assert counted[event]['focus_rows'] == 12 and counted[event]['focus_long_marked'] == 30, counted[event]

    # SURF1A row: a SURF1 row right after the PORT1 row (own line, and also on the patch row's line) leaves the
    # schedule decision unchanged and is summed per event by `surf1`; a SURF1 row of another rank is not counted.
    surf1_fields = ('sweeps=2 tried=6 flipped=4 refused=2 unresolved_before=9 unresolved_after=3 long_before=7 '
                    'long_after=3 cells_before=100 cells_after=100 seconds=0.25 refusals=near:1,bad:1')

    def with_surf1(text, rank):
        row = f'NATIVE3D_LOCAL_SURF1 rank={rank} stage=0 pass=6 {surf1_fields}'
        port1_line = f'NATIVE3D_LOCAL_PORT1 rank={rank} stage=0 pass=6 split_tried=5'
        first = text.index(port1_line)
        end = text.index('\n', first) + 1
        text = text[:end] + stamped(row) + stamped(f'NATIVE3D_LOCAL_SURF1 rank={(rank + 1) % 6} stage=0 pass=6 '
                                                   'tried=100 flipped=100') + text[end:]
        second = text.index(port1_line, end + 1)
        end = text.index('\n', second)
        return text[:end] + ' ' + row + text[end:]

    texts = {rank: with_surf1(texts[rank], rank) for rank in RANKS}
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    found = schedule(None, 2, parsed)
    assert found['passed'], found['failures'][:2]
    flips = surf1(None, 2, parsed)['events']
    for event in (1, 2):
        row = flips[event]
        assert row['surf1_rows'] == 6 and row['missing_fields'] == 0, row
        assert (row['tried'], row['flipped'], row['refused'], row['long_before'], row['long_after']) == \
            (36, 24, 12, 42, 18), row
        assert row['refusals'] == {'near': 6, 'bad': 6} and row['seconds_max'] == 0.25, row
    assert port1(None, 2, parsed)['events'] == counted  # the PORT1A counters are unchanged by the SURF1 row
    texts[0] = texts[0].replace(' flipped=4', '', 1).replace('refusals=near:1,bad:1', 'refusals=near', 1)
    parsed = (texts, {rank: rank_events(texts[rank], rank) for rank in RANKS})
    broken = surf1(None, 2, parsed)['events'][1]
    assert broken['missing_fields'] == 2 and broken['flipped'] == 20, broken

    # The CL11 run (QC1 build 696): the QC1 sequence on every rank-event, no PORT1 row, focus rows without long_marked.
    cl11 = schedule(HERE.parents[1] / 'CL11' / 'run')
    assert cl11['passed'], cl11['failures'][:2]
    old = port1(HERE.parents[1] / 'CL11' / 'run')['events']
    assert all(row['port1_rows'] == 0 and row['focus_rows'] > 0 and row['missing_fields'] == row['focus_rows']
               for row in old.values()), old
    # The CL12 run (PORT1A build 697): the QC1 sequence on every rank-event, PORT1 rows, no SURF1 row.
    cl12_case = HERE.parents[1] / 'PORT1A' / 'CL12' / 'run'
    cl12 = schedule(cl12_case)
    assert cl12['passed'], cl12['failures'][:2]
    assert all(row['port1_rows'] > 0 for row in port1(cl12_case)['events'].values())
    assert all(row['surf1_rows'] == 0 for row in surf1(cl12_case)['events'].values())

    cl10 = schedule(HERE.parents[1] / 'CL10' / 'run')
    assert not cl10['passed'], 'the CL10 run (ZR2 build 693) must fail the QC1 sequence'
    assert len(cl10['failures']) == len(RANKS) * EVENTS, len(cl10['failures'])
    tokens = {token for ranks in cl10['rows'].values() for row in ranks.values() for token in row['sequence']}
    assert not any(token.startswith('F') for token in tokens) and 'P6' not in tokens, sorted(tokens)
    return cl10, cl11, cl12


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('case', type=Path, nargs='?')
    parser.add_argument('--census', action='store_true')
    parser.add_argument('--zr1', action='store_true',
                        help='also print the fixedstorage gate, the ZR1 rows and the QC1 schedule check')
    parser.add_argument('--self-check', action='store_true',
                        help='synthetic rows, the terminal CL8 case and the QC1 schedule (CL10 must fail it, CL11 '
                             'and CL12 must pass it)')
    args = parser.parse_args()
    if args.self_check:
        rows_cl8 = self_check()
        print('CL13 cap_checks self-check passed. CL8 per event: ' + '; '.join(
            f'event {k}: H {row["H"]}, q_bad entry {row["q_bad_quality_entry_sum"]}, last round '
            f'{row["last_quality_round_max"]}, remesh {row["remesh_root_seconds_max"]:.1f} s'
            for k, row in rows_cl8['handover'].items()))
        cl10, cl11, cl12 = schedule_self_check()
        example = cl10['failures'][0]
        shown = ' '.join(example['sequence'][:12]) + (' ...' if len(example['sequence']) > 12 else '')
        print(f'QC1 schedule self-check passed: synthetic streams decided as expected (also with the PORT1A and SURF1A '
              f'rows); the CL10 run fails the QC1 sequence on {len(cl10["failures"])} of {len(RANKS) * EVENTS} '
              f'rank-events (rank {example["rank"]} event {example["event"]}: {shown}); the CL11 run (QC1 build 696) '
              f'and the CL12 run (PORT1A build 697, PORT1 rows, no SURF1 row) pass it on all {len(RANKS) * EVENTS}.')
        raise SystemExit(0)
    if args.case is None:
        parser.error('case is required unless --self-check')
    result = check(args.case)
    result['named_in_published'] = named(args.case, result.pop('caps_rows'))
    if args.census:
        result['census'] = census(args.case, (1, 2, 3, 4))
    if args.zr1:
        result['zr1'] = zr1_rows(args.case)
        storage = result['zr1']['fixedstorage']
        if any(row['status'] == 'FAILED' for row in (*storage['events'].values(), storage['trailing'])):
            result['failures'].append({'check': 'fixedstorage=4120 on every timer summary row'})
        if not result['zr1']['schedule']['passed']:
            result['failures'].append({'check': 'QC1 schedule ' + ' '.join(SCHEDULE) + ' per rank, event and core run',
                                       'first': result['zr1']['schedule']['failures'][0]})
    result['passed'] = not result['failures']
    print(json.dumps(result, indent=1, default=str))
