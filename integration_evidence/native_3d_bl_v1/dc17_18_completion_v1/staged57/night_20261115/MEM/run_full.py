"""MEM G5 (the QC1 gate 4 relabelled, identity form): GB3/run_full.py for build 702. Changed for MEM:
- labels (build 702, item MEM);
- the S identity gate of S1 AND S2 is the six files of GB3/accepted_reference.json workflows.S (build 701; the same six
  files as F1, PREP1 and SURF1A; MEM_READINGS.txt RM-3: the order's "S = FP3-E entry" is read as the S reference in
  force, which since SURF1A is this chain; the FP3-E files are not produced by any build since SURF1A), read at the
  base (`gb3_comparison`); OFF / CORE keep the FP2-P3 references (unchanged);
- every baseline that GB3 read from F1 build 700 is now GB3's passed run of the same part (GB3/G5/build701/<part>):
  the mesh_output gate by event, the report rows and the time rule (inherited keys keep their names);
- the MEM event-1 rule (report; a miss is OPEN for the user): MEM is a memory item, event-1 native seconds of this part
  minus GB3's same part are expected within -10 .. +10 s (`mem_event1`, the "fall" is GB3 minus MEM);
- runtime_pins.py is GB3's file, read by path (manifest GB3/runtime_20261209, unchanged);
- the scratch replays reported by the self-check are none (MEM's scratch replays are in MEM4/S, not here).
The GB3 text follows (read GB3 -> MEM, F1 build 700 -> GB3 build 701, 701 -> 702):
GB3 G5 (the QC1 gate 4 relabelled, identity form): the standing S workflow with the default
(ADAP_NATIVE_LOCAL_PATCH absent) on build 701, with the FULL standing G5 checks and the isolated restart. Copied from
F1/run_full.py with every check kept; changed:
- labels (build 701, item GB3);
- GB3 is an IDENTITY item (speed only): the gate of S1 AND of S2 is the six files equal to the S reference in force,
  F1/accepted_reference.json workflows.S (build 700; the same six files as PREP1 and SURF1A), read at the base
  (`f1_comparison` in the summary); S2 also equal to S1 (two-run rule, kept). No candidate reference is written:
  record_identity.py writes GB3/accepted_reference.json from the passed receipts, with the SAME payload hashes;
- every baseline that F1 read from PREP1 build 699 is now F1's passed run of the same part (F1/G5/build700/<part>,
  committed summary and run receipt, rank streams equal to their pins): the mesh_output gate by event
  (`mesh_output_by_event`, unchanged rule: GB3 does not touch the mesh_output rows), the report rows `prep1_rows` (now
  beside F1's run: zero deltas expected) and the time rule. The inherited record keys keep their names: `prep1` in
  `mesh_output_by_event` and `prep1_rows`, `preparation_communication_calls_minus_prep1` and `prep1_event1_seconds`
  hold the F1 build-700 run;
- the GB3 event-1 rule (report; a miss is OPEN for the user, never a revert or a gate): event-1 native seconds of this
  part minus F1's same part is expected to fall by about 10 to 30 s (`gb3_event1`; the scratch replays measured
  20.9 s on today's sensor, BT1 262.5 s vs F1 FT1 283.4 s, and 18.7 s on the cyl sensor, BC1 380.1 s vs FC1 398.8 s);
- prep_identity.py is PREP1's file, read by path (no GB3 copy, as in F1); runtime_pins.py is GB3's own
  (GB3/runtime_pins.py: PREP1's with the manifest GB3/runtime_20261209 of the libc6 upgrade of 2026-12-09 06:35; see
  runtime_20261209/NOTE.txt);
- the FP4 check is unchanged: event-2 proof_reused > 0 on some rank. F1's runs (the new baselines) already reuse
  proofs in event 1; the event-1 proof_reused per rank stays a report (`gb3_event1_proof_reused`; expected equal to
  F1's per rank, because GB3 is an identity item), no new gate;
- the scratch replays reported by the self-check are GB3's BT1 (today's sensor) and BC1 (cyl sensor).
F1's changes (F1_PLAN.md 6, 8) stay in substance: F1 was an identity item against PREP1 build 699 (its event-1 rule
expected a fall of 25 to 45 s, scratch FT1 283.4 s vs ST1 318.5 s), and F1 made event-1 proof_reused > 0 (S,
multi-rank; R4-4). The PREP1 text follows; where it names SURF1A 698 as the baseline, read F1 700; where it names
build 699, read 701.

Every SURF1A / PORT1A / QC1 check and schedule gate is kept:
- every rank of both events shows the QC1 schedule per core run (NATIVE3D_LOCAL_PATCH rows for passes 1-6,
  NATIVE3D_LOCAL_SHIFT lower, higher, lower, higher, NATIVE3D_LOCAL_FOCUS rounds 0 and 1; PORT1 / SURF1 rows are not
  schedule tokens);
- the G2 / GQ prefix identity (GB3: against F1 build 700, the PREP1 rule) stays a required scoped receipt.
Report only (no gate): the six files beside the PORT1A, QC1 and ZR2 S references; the far-face counts of the closure
patch rows; the PORT1A counters and the SURF1A counters per event. No coverage gate is added.
Kept: no patch key in the derived configurations, 5400 s per event, the FP4 / PC1 standing rows, the runtime manifest.

SURF1A rev 2 (Codex SURF1A pass 1, blocker 3), kept for PREP1: parts OFF and CORE, the G5 OFF and CORE workflows of build 699 against
their references in force (AGENTS.md 2a: N/FP2_P3/accepted_reference.json, workflows.OFF / workflows.CORE). They reuse
the FP2-P3 runner itself (FP2_P3/run_full.py: attempt, trial_run, envelope, authenticate_run, the C5 / C6 parts, so OFF
keeps the first-collapse admission of FP2-P3 item C5: the patched P6 assessor, count prediction, zero upper
refinements, upper work <= 108459426) with only these bindings changed: the build folder and run folders are this
item's (G5/build699/OFF, CORE), the worker is this script, the configurations are the FP2-P3 effective configurations
(C5 / C6 trial 1 run.cfg, pinned by the reference) with the DEF1 legacy-key insertion (ADAP_NORM= 1.0; ADAP_HGRAD is
explicit), the isolated restart configuration is guarded against the DEF1 derivation of the FP2-P3 restart run.cfg
(DEF1 bound_restart, the same guard as S), and the controller and restart pin the runtime manifest in force
(runtime_pins.py). Environment: FP2-P3's (SU2_NATIVE_GEOMETRY_WORK_TRACE=0, no witness switch, no probe), patch key
absent (neither configuration enables ADAP_NATIVE_LOCAL_SURFACE, so the SURF1A closure branch is not reached). Gate:
the six files equal the reference's payload_hashes, every event <= 5400 s, all inherited standing checks (status_ok:
memory, event gates, timer coverage; isolated restart), fixedstorage=4120 as for S (six rank streams of the full run
and of the isolated restart, each nonempty, every summary row 4120). One trial (the
reference pair already proves repeatability; identity to it is the gate). Usage: run_full.py 702 S1 | S2 | OFF | CORE.
"""

from argparse import ArgumentParser
import hashlib
import inspect
import json
import os
from contextlib import contextmanager
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

import build_fp3 as tol2_build  # the MEM build module; the inherited name keeps the ZR1 text comparable

HERE, DEF1, NIGHT = tol2_build.HERE, tol2_build.DEF1, tol2_build.NIGHT
ZR1, PC1 = tol2_build.ZR1, tol2_build.PC1
SELF = Path(__file__).resolve()
PARTS = ('S1', 'S2')
SCALAR = b'ADAP_HAUSD= 1E-4'
PATCH_KEY = rb'ADAP_NATIVE_LOCAL_PATCH'
SURFACE_LINE = re.compile(rb'(?m)^ADAP_NATIVE_LOCAL_SURFACE= YES\r?$')
EVENT_LIMIT_SECONDS = 5400.0
# One core run in stream order (Codex QC1 pass 3, blocker 4): its first NATIVE3D_LOCAL_CORE row (pass 1, marker C),
# the patch row of pass k (P<k>), the standard shift after passes 1-4 (L / H), the focus rounds after pass 5
# (F<round>), the closure pass 6.
SCHEDULE = ['C', 'P1', 'L', 'P2', 'H', 'P3', 'L', 'P4', 'H', 'P5', 'F0', 'F1', 'P6']
FIXED_STORAGE = '4120'
# MEM writes no candidate: the S reference in force (GB3, build 701) is the gate of S1 and S2.
RANKS = tuple(range(6))
ZR2 = tol2_build.ZR2
ZR2_REFERENCE = ZR2 / 'accepted_reference.json'
QC1 = tol2_build.QC1
QC1_REFERENCE = QC1 / 'accepted_reference.json'  # the S reference before PORT1A (build 696): a report here
QC1_G5 = QC1 / 'G5' / 'build696'
PORT1A = tol2_build.PORT1A
PORT1A_REFERENCE = PORT1A / 'accepted_reference.json'  # the S reference before SURF1A (build 697): a report here
PORT1A_G5 = PORT1A / 'G5' / 'build697'
SURF1A = tol2_build.SURF1A
SURF1A_REFERENCE = SURF1A / 'accepted_reference.json'  # the S reference before PREP1 (build 698; the same six files)
SURF1A_G5 = SURF1A / 'G5' / 'build698'
PREP1 = tol2_build.PREP1
PREP1_REFERENCE = PREP1 / 'accepted_reference.json'  # the S reference before F1 (build 699; the same six files)
PREP1_G5 = PREP1 / 'G5' / 'build699'  # F1's baselines (a time report here)
F1 = tol2_build.F1
F1_REFERENCE_OLD = F1 / 'accepted_reference.json'  # F1's S reference (build 700; the same six files)
# MEM: the names F1_REFERENCE / F1_G5 now hold GB3's record and runs (the inherited code keeps its names).
F1_REFERENCE = tol2_build.GB3 / 'accepted_reference.json'  # the S reference in force: the MEM identity gate
F1_G5 = tol2_build.GB3 / 'G5' / 'build701'  # the baselines of the mesh_output gate, the report rows and the time rule
BASELINE_BUILD = 701
# MEM time rule (report; a miss is OPEN for the user): a memory item, event-1 native seconds within +-10 s of GB3.
EVENT1_FALL_SECONDS = (-10.0, 10.0)
# The PORT1A print-only rows (R11): the pass-6 split counters and the focus field long_marked (report only).
PORT1_FIELDS = ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked', 'left_refused', 'spoke',
                'positivity', 'split_other')
_identity_spec = spec_from_file_location('mem_run_full_identity', PREP1 / 'prep_identity.py')  # PREP1's, by path
prep_identity = module_from_spec(_identity_spec)  # rank_rows (SURF1A/pp1/analyse_pp1.py copy): stamp-safe row reader
_identity_spec.loader.exec_module(prep_identity)


def prep1_rows(case):
    """Report only (PREP1): the rank-0 mesh_output mobility_policy rows (calls, exclusive seconds, in stream order: one
    per event) and per rank the preparation communication calls (boundary, calls, in stream order); None when the run's
    rank streams are not on disk."""
    case = Path(case)
    if not prep_identity.stream_path(case, 0).is_file():
        return None
    output, communication = [], {}
    for rank in RANKS:
        rows = []
        for row in prep_identity.rank_rows(case, rank):
            if not row.startswith('NATIVE3D_TIMER '):
                continue
            fields = prep_identity.fields(row)
            if fields.get('rank') != str(rank):
                continue
            if (rank == 0 and fields.get('root') == 'mesh_output' and fields.get('phase') == 'output'
                    and fields.get('operation') == 'mobility_policy'):
                output.append({'boundary': fields.get('boundary'), 'calls': fields.get('calls'),
                               'exclusive_seconds': fields.get('exclusive_seconds')})
            if (fields.get('root') == 'remesh' and fields.get('phase') == 'preparation'
                    and fields.get('operation') == 'communication'):
                rows.append([fields.get('boundary'), fields.get('calls')])
        communication[str(rank)] = rows
    return {'mesh_output_mobility_rank0': output, 'preparation_communication_calls': communication}


def prep1_rows_report(part, case):
    """This run's PREP1 rows beside F1's run of the same part (report; a missing stream is reported, never zero). The
    inherited keys `prep1` and `preparation_communication_calls_minus_prep1` hold the F1 build-700 run."""
    mine = prep1_rows(case)
    theirs = prep1_rows(F1_G5 / part / 'trial1' / f'full{BASELINE_BUILD}_run1')
    report = {'kind': 'report only (PREP1 rows; not a gate; GB3: beside F1 build 700)', 'this_run': mine,
              'prep1': theirs}
    if mine is not None:
        calls = [row['calls'] for row in mine['mesh_output_mobility_rank0']]
        report['mesh_output_calls_one'] = bool(calls) and all(value == '1' for value in calls)
    if mine is not None and theirs is not None:
        report['mesh_output_seconds'] = [[a['exclusive_seconds'], b['exclusive_seconds']] for a, b in
                                         zip(mine['mesh_output_mobility_rank0'], theirs['mesh_output_mobility_rank0'])]
        delta = {}
        for rank, rows in mine['preparation_communication_calls'].items():
            other = theirs['preparation_communication_calls'].get(rank, [])
            delta[rank] = [[a[0], int(a[1]) - int(b[1])] if a[0] == b[0] and a[1] and b[1] and a[1].isdigit()
                           and b[1].isdigit() else [a[0], None] for a, b in zip(rows, other)]
            if len(rows) != len(other):
                delta[rank].append({'rows': [len(rows), len(other)]})
        report['preparation_communication_calls_minus_prep1'] = delta
    return report


class MeshOutputRowsMissing(RuntimeError):
    """A rank stream of a run is not on disk: the mesh_output rows cannot be read (never read as zero rows)."""


# (Codex PREP1 pass 2, blocker 4) The event marker of a rank stream: RepartitionMesh prints one NATIVE3D_PARTITION row
# per rank at the start of each native remesh event (NativeRemeshRun.inc, unchanged by PREP1). The four SURF1A build-698
# baselines carry exactly two per rank, each before that event's mesh_output row on rank 0. A row is bound to the count
# of markers read before it on its own stream (1 = event 1; 0 = before any marker), so the compared tuple is
# (event, rank, boundary, calls) and a row moved to the other event no longer compares equal.
EVENT_MARKER = 'NATIVE3D_PARTITION'
MESH_OUTPUT_TUPLE = ('event', 'rank', 'boundary', 'calls')


def mesh_output_rows(case):
    """(Codex PREP1 pass 1, blocker 6; pass 2, blocker 4) Per rank stream (str rank): `events`, the number of
    NATIVE3D_PARTITION event markers, and `rows`, in stream order, the (event, rank, boundary, calls) of every
    NATIVE3D_TIMER row root=mesh_output phase=output operation=mobility_policy (the stamp-safe reader of prep_identity).
    The seconds are not read (a report). Raises MeshOutputRowsMissing when a rank stream is not on disk."""
    events, rows = {}, {}
    for rank in RANKS:
        if not prep_identity.stream_path(case, rank).is_file():
            raise MeshOutputRowsMissing(f'{prep_identity.stream_path(case, rank)} is missing')
        event, found = 0, []
        for row in prep_identity.rank_rows(case, rank):
            if row.startswith(EVENT_MARKER + ' '):
                event += 1  # (Codex PREP1 pass 2, blocker 4) the rows that follow belong to the next event
                continue
            if not row.startswith('NATIVE3D_TIMER '):
                continue
            fields = prep_identity.fields(row)
            if (fields.get('root') == 'mesh_output' and fields.get('phase') == 'output'
                    and fields.get('operation') == 'mobility_policy'):
                found.append([event, fields.get('rank'), fields.get('boundary'), fields.get('calls')])
        events[str(rank)], rows[str(rank)] = event, found
    return {'events': events, 'rows': rows}


def mesh_output_difference(mine, theirs):
    """The first difference of two mesh_output_rows records (None when equal): another event-marker count on a rank,
    a missing or extra row on a rank, or a row with other event / rank / boundary / calls."""
    for rank in sorted(set(mine['rows']) | set(theirs['rows']) | set(mine['events']) | set(theirs['events']), key=int):
        # (Codex PREP1 pass 2, blocker 4) the events are counted alike, so an event index means the same event
        if mine['events'].get(rank) != theirs['events'].get(rank):
            return {'rank': rank, 'event_markers': [mine['events'].get(rank), theirs['events'].get(rank)]}
        a, b = mine['rows'].get(rank, []), theirs['rows'].get(rank, [])
        for index, (row, reference) in enumerate(zip(a, b), 1):
            if row != reference:
                return {'rank': rank, 'row': index, 'tuple': list(MESH_OUTPUT_TUPLE), 'candidate': row,
                        'reference': reference}
        if len(a) != len(b):
            return {'rank': rank, 'rows': [len(a), len(b)], 'candidate_tail': a[len(b):], 'reference_tail': b[len(a):]}
    return None


def run_case(summary, locate=Path):
    """The case folder of a G5 case summary: its run receipt (summary['run'], at `locate(path)`) unchanged against the
    summary's digest, read for `case`."""
    receipt = locate(Path(summary['run']['path']))
    assert sha(receipt) == summary['run']['sha256'], receipt
    return Path(json.loads(receipt.read_bytes())['case'])


def baseline_case(part):
    """(Codex PREP1 pass 1, blocker 6; GB3: F1's run) F1's passed run of `part` (S1, S2, OFF, CORE; build 700): the
    committed summary and run receipt, and its six rank streams equal to the summary's pins. Returns the case folder."""
    summary = cut.read(tol2_build.from_base(F1_G5 / part / 'case_summary.json'))
    assert summary['status'] == 'passed' and summary['part'] == part and summary['build'] == BASELINE_BUILD, part
    case = run_case(summary, tol2_build.from_base)
    for rank in RANKS:
        stream = prep_identity.stream_path(case, rank)
        assert stream.is_file() and summary['pins'].get(str(stream)) == sha(stream), f'{stream} differs from its pin'
    return case


def baseline_mesh_output(part):
    """The authenticated F1 rows of `part` (build 700); every rank must carry two event markers and rank 0 one row in
    each event, so an empty or unbound baseline never passes a run without rows (Codex PREP1 pass 2, blocker 4)."""
    rows = mesh_output_rows(baseline_case(part))
    assert all(rows['events'][str(rank)] == 2 for rank in RANKS), (part, rows['events'])
    assert [row[0] for row in rows['rows']['0']] == [1, 2], (part, rows['rows']['0'])
    return rows


def mesh_output_gate(part, case, theirs=None):
    """(Codex PREP1 pass 1, blocker 6; pass 2, blocker 4) The gate record of one run (`mesh_output_by_event` in the
    summary, required by record_identity.py): its mesh_output mobility_policy rows, each bound to its event, equal
    F1's of the same part (build 700; the record key `prep1` is inherited); raises E.FailedCheck('result', first
    difference) otherwise (a missing stream included)."""
    theirs = baseline_mesh_output(part) if theirs is None else theirs
    try:
        mine = mesh_output_rows(case)
    except MeshOutputRowsMissing as error:
        raise E.FailedCheck('result', {'field': 'mesh_output mobility_policy rows', 'missing': str(error)})
    first = mesh_output_difference(mine, theirs)
    if first is not None:
        raise E.FailedCheck('result', {'field': 'mesh_output mobility_policy rows by event (against F1)', **first})
    return {'kind': 'gate (Codex PREP1 pass 1, blocker 6; pass 2, blocker 4): event, rank, boundary, calls equal F1',
            'tuple': list(MESH_OUTPUT_TUPLE), 'event_marker': EVENT_MARKER, 'reference': str(F1_G5 / part),
            'this_run': mine, 'prep1': theirs, 'identical': True, 'first_difference': None, 'passed': True}


def mesh_output_by_event_holds(summary, part):
    """(Codex PREP1 pass 2, blocker 4) The acceptance check of record_identity.py on a G5 case summary: its
    `mesh_output_by_event` record passed with the event-bound tuple, and both sides recompute from the streams (the
    run's own, through its pinned run receipt, and F1's authenticated baseline of the same part, build 700)."""
    record = summary['mesh_output_by_event']
    assert record['passed'] is True and record['identical'] is True and record['first_difference'] is None, record
    assert record['tuple'] == list(MESH_OUTPUT_TUPLE) and record['event_marker'] == EVENT_MARKER, record
    try:
        prep1, mine = baseline_mesh_output(part), mesh_output_rows(run_case(summary))
    except MeshOutputRowsMissing as error:  # a refusal of the recorder, never a crash
        raise AssertionError(str(error)) from error
    assert record['prep1'] == prep1, f'{part}: the recorded F1 baseline rows differ from the baseline'
    assert mine == record['this_run'], f'{part}: the recorded rows differ from the run streams'
    first = mesh_output_difference(record['this_run'], record['prep1'])
    assert first is None, first
    return True


def synthetic_mesh_output_case(root, name, rank0=(('1',), ('1',)), others=None, seconds='17.4', drop_stream=None,
                               markers=None):
    """A synthetic run folder of six stamped rank streams. Each rank prints, per event, one NATIVE3D_PARTITION marker
    and then its mesh_output mobility_policy rows (`rank0` / `others[rank]`: one tuple of calls values per event);
    `markers` = {rank: count} prints only that many markers on a rank; `drop_stream` leaves a rank stream out."""
    stamp = 'Sun Dec  6 19:30:43 2026<stdout>:'
    folder = Path(root) / name
    for rank in RANKS:
        lines = []
        per_event = rank0 if rank == 0 else (others or {}).get(rank, ((), ()))
        for event, calls in enumerate(per_event, 1):
            if markers is None or event <= markers.get(rank, len(per_event)):
                lines.append(f'{stamp}{EVENT_MARKER} rank={rank} parts=6 cells_before=50125')
            for value in calls:
                row = (f'NATIVE3D_TIMER root=mesh_output boundary=final rank={rank} phase=output '
                       f'operation=mobility_policy calls={value} inclusive_call_seconds={seconds} '
                       f'exclusive_seconds={seconds}')
                lines.append(f'{stamp}{row[:50]}{stamp}{row[50:]}')  # a row flushed in two pieces
                lines.append(f'{stamp}NATIVE3D_TIMER root=mesh_output boundary=final rank={rank} phase=output '
                             f'operation=output calls=1 exclusive_seconds=1.0')
        if rank == drop_stream:
            continue
        path = prep_identity.stream_path(folder, rank)
        path.parent.mkdir(parents=True)
        path.write_text('\n'.join(lines) + '\n')
    return folder


def mesh_output_self_check():
    """(Codex PREP1 pass 1, blocker 6; pass 2, blocker 4) Synthetic stamped streams: the same rows pass (other seconds
    too); the event-2 row moved into event 1 (same rank / boundary / calls: the Codex pass-2 case), a missing event row,
    calls=2, an extra row on rank 0 or on another rank, a missing event marker and a missing stream fail."""
    with TemporaryDirectory(prefix='mem-mesh-output-') as temp:
        reference = mesh_output_rows(synthetic_mesh_output_case(temp, 'reference'))
        assert reference['rows']['0'] == [[1, '0', 'final', '1'], [2, '0', 'final', '1']], reference
        assert not any(reference['rows'][str(r)] for r in RANKS[1:]), reference
        assert all(count == 2 for count in reference['events'].values()), reference
        assert mesh_output_gate('S1', synthetic_mesh_output_case(temp, 'seconds', seconds='0.9'), reference)['passed']
        negatives = {'event-2 row moved into event 1': {'rank0': (('1', '1'), ())},
                     'missing event-2 row': {'rank0': (('1',), ())}, 'missing event-1 row': {'rank0': ((), ('1',))},
                     'calls=2': {'rank0': (('1',), ('2',))}, 'extra row on rank 0': {'rank0': (('1',), ('1', '1'))},
                     'extra row on rank 3': {'others': {3: ((), ('1',))}}, 'missing event marker on rank 2':
                     {'markers': {2: 1}}, 'missing stream': {'drop_stream': 4}}
        for index, (name, change) in enumerate(negatives.items()):
            try:
                mesh_output_gate('S1', synthetic_mesh_output_case(temp, f'negative{index}', **change), reference)
            except E.FailedCheck as error:
                assert error.kind == 'result', (name, error.kind)
                continue
            raise AssertionError(f'mesh_output gate passed: {name}')
    print(f'GB3 mesh_output gate self-check (by event, marker {EVENT_MARKER}, tuple {MESH_OUTPUT_TUPLE}): equal rows '
          f'(other seconds) pass; {", ".join(negatives)} fail.')


# The SURF1A print-only row (R11): NATIVE3D_LOCAL_SURF1, one per rank and closure pass, printed right after the
# NATIVE3D_LOCAL_PORT1 row; its integer counters (report only), plus `seconds` (a clock value: the largest is reported)
# and `refusals` (`name:count,...`, or `-` for none: summed by name).
SURF1_FIELDS = ('sweeps', 'tried', 'flipped', 'refused', 'unresolved_before', 'unresolved_after', 'long_before',
                'long_after', 'cells_before', 'cells_after')
ZR2_G5 = ZR2 / 'G5' / 'build693'
CL9_CHECKS = NIGHT / 'CL9' / 'cap_checks.py'
TIME_REPORTS = {
    'PC1 (build 691, S reference before ZR2)': {part: PC1 / 'G5/build691' / part / 'trial1/collection.json'
                                                for part in PARTS},
    'ZR1 (build 692, default NO)': {part: ZR1 / 'G5/build692' / part / 'trial1/collection.json' for part in PARTS},
    'ZR2 (build 693, S reference before QC1)': {part: ZR2 / 'G5/build693' / part / 'trial1/collection.json'
                                                for part in PARTS},
    'CO2 (build 695, same files as ZR2)': {part: NIGHT / 'CO2/G5/build695' / part / 'trial1/collection.json'
                                           for part in PARTS},
    'QC1 (build 696, S reference before PORT1A)': {part: QC1_G5 / part / 'trial1/collection.json' for part in PARTS},
    'PORT1A (build 697, S reference before SURF1A)': {part: PORT1A_G5 / part / 'trial1/collection.json'
                                                      for part in PARTS},
    'SURF1A (build 698, S reference before PREP1; same files)': {part: SURF1A_G5 / part / 'trial1/collection.json'
                                                                 for part in PARTS},
    'PREP1 (build 699, S reference before F1; same files)': {part: PREP1_G5 / part / 'trial1/collection.json'
                                                            for part in PARTS},
    'F1 (build 700, S reference before GB3; same files)': {part: F1 / 'G5' / 'build700' / part /
                                                            'trial1/collection.json' for part in PARTS},
    'GB3 (build 701, S reference in force)': {part: F1_G5 / part / 'trial1/collection.json' for part in PARTS},
}
CL8_REPORT = NIGHT / 'CL8/reports/CL8_691.json'
# G5 OFF and CORE (SURF1A rev 2): this item's part -> the FP2-P3 part whose runner and admission are reused.
WORKFLOWS = {'OFF': 'C5', 'CORE': 'C6'}
FP2_P3 = NIGHT / 'FP2_P3'
FP2_P3_REFERENCE = FP2_P3 / 'accepted_reference.json'  # the OFF and CORE references in force (AGENTS.md 2a)
FP2_P3_BUILD = FP2_P3 / 'build673/build_status.json'


def load_by_path(name, path):
    spec = spec_from_file_location(name, path)
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


# The runtime-library manifest in force since 2026-12-02 (ZR1, libudev1 update) and the CL9 row parser (with the R3
# stamp fix), both committed and authenticated at the ZR2 base.
# GB3 (2026-12-09): GB3's runtime_pins.py (PREP1's with the cumulative manifest GB3/runtime_20261209, libc6 update).
runtime_pins = load_by_path('runtime_pins', tol2_build.GB3 / 'runtime_pins.py')  # MEM: GB3's file by path
rows_parser = load_by_path('zr2_cl9_cap_checks', tol2_build.from_base(CL9_CHECKS))


def load_def1():
    path = tol2_build.from_base(DEF1 / 'run_full.py')
    spec = spec_from_file_location('zr2_inherited_def1_full', path)
    module = module_from_spec(spec)
    sys.path.insert(0, str(DEF1))
    try:
        sys.modules.pop('build_fp3')
        spec.loader.exec_module(module)
    finally:
        sys.path.remove(str(DEF1))
        sys.modules['build_fp3'] = tol2_build
        sys.path.insert(0, str(HERE))
    return module


prior = load_def1()
E, p3, cut, workflow = prior.E, prior.p3, prior.cut, prior.workflow
sha, path_pin = E.sha, E.path_pin


def timer_report_padded_day(case, require_wall):
    """(QC1 G5 S1, R5 correction) The FP1 timer report with the N8 stamp pattern accepting the padded day of month
    (`Thu Dec  3`, two spaces for days 1-9). The inherited pattern allows one space only, so a stamp written inside
    a summary row on days 1-9 was not removed (`fixedstorage=41<stamp>20`). Otherwise the FP1 text unchanged."""
    source = workflow.replace_once(workflow.TIMER_REPORT.read_text(), 'if marker not in raw:',
                                   'if marker + " " not in raw:')
    source = workflow.replace_once(source, r'[A-Z][a-z]{2} \d{1,2} ', r'[A-Z][a-z]{2} +\d{1,2} ')
    env = {'__name__': 'qc1_timer_report', '__file__': str(workflow.TIMER_REPORT)}
    exec(compile(source, str(workflow.TIMER_REPORT), 'exec'), env)
    return env['full_wall_timer_report'](case, require_wall=require_wall)


assert workflow.timer_report.__code__.co_filename.endswith('FP1/run_workflow.py'), workflow.timer_report
workflow.timer_report = timer_report_padded_day  # seal_run looks the name up in the FP1 module at call time
legacy = sys.modules['legacy_config']
inherited_core = E.bound_core
ORIGINAL_DERIVED = prior.derived


def bound_core(part, retry=False):
    """The generated full controller pins the runtime manifest in force (runtime_pins.py) instead of the sealed one."""
    return runtime_pins.bind_controller(inherited_core(part, retry))


def derive(original, part):
    """DEF1 applied; the patch key stays absent, so the new default (follow the surface option) applies."""
    assert legacy.derived is ORIGINAL_DERIVED and getattr(legacy.derived, 'zr2_legacy', None) is None, \
        'the ZR2 2.3 hook must not reach the new-default G5 runs'
    data, inserted = prior.derived(original)
    assert len(re.findall(rb'(?m)^' + SCALAR + rb'(?=\r?$)', data)) == 1
    assert PATCH_KEY not in data, 'the new-default S runs must not name ADAP_NATIVE_LOCAL_PATCH'
    return data, inserted


def authenticate_cfg(settings, part, target, launch=None):
    source, receipts, original = settings
    assert sha(source) == original, source
    data, inserted = derive(source.read_bytes(), part)
    if launch is None:
        if not target.exists():
            with target.open('xb') as output:
                output.write(data)
    assert target.read_bytes() == data, target
    if launch:
        case = target.parent
        cfg, metadata, recorded = legacy.metadata_config(case)
        assert cfg == target and recorded == legacy.digest(data), metadata
        command = case / 'command.json'
        if command.is_file():
            env = cut.read(command)['environment']
            if 'SU2_NATIVE_FROZEN_CONFIG' in env:
                assert Path(env['SU2_NATIVE_FROZEN_CONFIG']).resolve() == cfg.resolve(), command
    record = {'sealed_config': path_pin(source), 'sealed_receipts': [path_pin(path) for path in receipts],
              'inserted_lines': inserted, 'replacement': None, 'patch_key': 'absent (ZR2 default)',
              'derived_config': path_pin(target)}
    if launch:
        record['launch_metadata'] = path_pin(metadata)
    legacy.write_json(target.with_suffix('.derivation.json'), record)
    return record


def full_config(label, part):
    return HERE / f'build{label}' / f'{part}_S.cfg'


def bound_restart(part, name, label, build_dir):
    template, source = prior.bound_restart(part, name, label, build_dir)
    return template, runtime_pins.bind_restart(name, source)


@contextmanager
def bound(label, part, config=None):
    target = config or full_config(label, part)
    with patch.dict(E.__dict__, {'HERE': HERE, 'SELF': SELF, 'bound_restart': bound_restart, 'bound_core': bound_core,
                                  'PARTS': {name: ('S', 0) for name in PARTS}}):
        with E.bound(), patch.object(p3, 'config_for', lambda mode: target):
            yield


def root(label, part):
    return HERE / 'G5' / f'build{label}' / part


def reference():
    tol2_build.verify_order()
    prior.check_order()
    payloads = runpy.run_path(str(workflow.PAYLOADS))
    references, historical = prior.inherited_reference(payloads)
    full, restart = prior.reference_configuration()
    assert prior.p3_original_config('S').read_bytes() == full[0].read_bytes()
    assert SURFACE_LINE.search(full[0].read_bytes()), 'the standing S configuration enables the surface option'
    return payloads, references[0]['payload_hashes'], historical, full, restart


def scoped_receipts(label, build):
    """The passed scoped set of this build and its ZR2 2.3 census (no violation)."""
    folder = HERE / 'controls' / f'build{label}'
    scoped = folder / 'step1_scoped.json'
    E.require(scoped, build)
    census = folder / 'zr2_patch_key_census.json'
    record = cut.read(census)
    assert record['build'] == int(label) and record['passed'] and not record['scan']['violations'], census
    prefix = folder / 'prefix_identity.json'  # CO1 gate 1b (G2 / GQ identity, GB3: against F1 build 700)
    identity = cut.read(prefix)
    assert identity['build'] == int(label) and identity['passed'], prefix
    return [scoped, census, prefix, HERE / 'check_prefix_identity.py']


def schedule_rows(records, rank):
    """One rank's schedule tokens of one event in stream order: (token, stage) with the normalization stage of the row
    for a core start, shift or focus row ('missing' when that row prints none; Codex QC1 pass 5, blocker 3) and None for
    a patch row (which prints no stage)."""
    own, tokens = str(rank), []
    for kind, row in records:
        if row.get('rank') != own:
            continue
        stage = row.get('stage', 'missing')
        if kind == 'NATIVE3D_LOCAL_CORE' and row.get('pass') == '1':
            tokens.append(('C', stage))
        elif kind == 'NATIVE3D_LOCAL_PATCH':
            tokens.append((f"P{row.get('pass')}", None))
        elif kind == 'NATIVE3D_LOCAL_SHIFT':
            tokens.append(({'lower': 'L', 'higher': 'H'}.get(row.get('direction'), f"?{row.get('direction')}"), stage))
        elif kind == 'NATIVE3D_LOCAL_FOCUS':
            tokens.append((f"F{row.get('round')}", stage))
    return tokens


def schedule_good(tokens):
    """The QC1 sequence once per core run, in order, r = the number of core-start markers >= 1; (Codex QC1 pass 4,
    blocker 5) run k starts at normalization stage k (0-based) and every staged row of the run has that stage."""
    names = [name for name, _ in tokens]
    repeats = names.count('C')
    if repeats < 1 or names != SCHEDULE * repeats:
        return repeats, False
    for run in range(repeats):
        chunk = tokens[run * len(SCHEDULE):(run + 1) * len(SCHEDULE)]
        if chunk[0][1] != str(run) or any(stage is not None and stage != str(run) for _, stage in chunk):
            return repeats, False
    return repeats, True


def frozen_stage_counts(text):
    """(Codex QC1 pass 11, blocker 3) Per event of a rank-0 stream (the text up to and including that event's final
    remesh summary of rank 0): the `Native3D frozen stages: count=` values inside it. An event must hold exactly one."""
    clean = rows_parser.PREFIX.sub('', text)
    ends = [match.end() for match in re.finditer(r'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=0 ', clean)]
    counts, start = [], 0
    for end in ends:
        counts.append([int(n) for n in re.findall(r'Native3D frozen stages: count=(\d+)', clean[start:end])])
        start = end
    return counts


def schedule(case):
    """Per rank and event: the ordered NATIVE3D_LOCAL_PATCH / NATIVE3D_LOCAL_SHIFT / NATIVE3D_LOCAL_FOCUS rows of the
    full run. A rank's event ends at its `NATIVE3D_TIMER_SUMMARY root=remesh boundary=final` row (CL9 parser). An event
    passes when its sequence is SCHEDULE repeated r >= 1 times."""
    texts, streams = rows_parser.read_ranks(case)
    stage_counts = frozen_stage_counts(texts[0])
    rows, failures = {}, []
    for rank in RANKS:
        complete, trailing = streams[rank]
        # (Codex QC1 pass 13, blocker 1; pass 14, blocker 1) a terminal rank log ends on a complete line; an
        # unterminated last line (a cut row of any kind) fails
        if not texts[rank].endswith('\n'):
            failures.append({'rank': rank, 'event': 'after 2', 'sequence': [texts[rank].rsplit('\n', 1)[-1][:80]],
                             'reason': 'the rank log does not end on a complete line'})
        # (Codex QC1 pass 12, blocker 3) no schedule row after the last event's final summary
        late = schedule_rows(trailing['records'], rank) + [token for extra in complete[2:]
                                                           for token in schedule_rows(extra['records'], rank)]
        if late:
            failures.append({'rank': rank, 'event': 'after 2', 'sequence': [name for name, _ in late],
                             'reason': 'schedule rows after the last event'})
        for event in (1, 2):
            if len(complete) < event:
                failures.append({'rank': rank, 'event': event, 'reason': 'event missing in the rank log'})
                continue
            tokens = schedule_rows(complete[event - 1]['records'], rank)
            repeats, good = schedule_good(tokens)
            sequence = [f'{name}@{stage}' if stage is not None else name for name, stage in tokens]
            rows.setdefault(str(rank), {})[str(event)] = {'sequence': sequence, 'core_runs': repeats, 'schedule': good}
            if not good:
                failures.append({'rank': rank, 'event': event, 'sequence': sequence,
                                 'reason': 'not the QC1 sequence ' + ' '.join(SCHEDULE)})
    for event in (1, 2):  # the core is collective: every rank runs it the same number of times in an event
        runs = {str(rank): rows.get(str(rank), {}).get(str(event), {}).get('core_runs') for rank in RANKS}
        if len(set(runs.values())) != 1:
            failures.append({'event': event, 'core_runs': runs, 'reason': 'ranks ran the core a different number of times'})
        inside = stage_counts[event - 1] if len(stage_counts) >= event else []
        reported = inside[0] if len(inside) == 1 else None  # exactly one count inside the event
        if reported is None or any(count != reported for count in runs.values()):
            failures.append({'event': event, 'core_runs': runs, 'frozen_stages': reported,
                             'reason': 'core runs differ from the reported normalization-stage count'})
    logs = {str(rank): path_pin(rows_parser.rank_log(case, rank)) for rank in RANKS
            if rows_parser.rank_log(case, rank).is_file()}
    return {'rows': rows, 'failures': failures, 'logs': logs, 'frozen_stage_counts': stage_counts}


def restart_schedule(restart_folder):
    """Report only: the schedule rows of the isolated restart (when it printed rank logs)."""
    logs = sorted(restart_folder.glob('**/rank_output/*/rank.*/stdout'))
    found = {}
    for path in logs:
        text = rows_parser.PREFIX.sub('', path.read_text(errors='replace'))
        found[str(path)] = {'patch_passes': re.findall(r'NATIVE3D_LOCAL_PATCH rank=\d+ pass=(\d+)', text),
                            'shifts': re.findall(r'NATIVE3D_LOCAL_SHIFT rank=\d+ stage=\d+ direction=(\w+)', text),
                            'focus': re.findall(r'NATIVE3D_LOCAL_FOCUS rank=\d+ stage=\d+ round=(\d+)', text)}
    return found


def rank_stdout(folder):
    """Exactly one stdout stream per rank 0-5 under `folder` (rank_output/<n>/rank.<r>/stdout), or a FailedCheck."""
    found = {}
    for path in sorted(folder.glob('**/rank_output/*/rank.*/stdout')):
        rank = int(path.parent.name.split('.')[1])
        if rank in found or rank not in RANKS:
            raise E.FailedCheck('result', {'field': 'rank streams', 'folder': str(folder), 'duplicate': str(path)})
        found[rank] = path
    if sorted(found) != list(RANKS):
        raise E.FailedCheck('result', {'field': 'rank streams', 'folder': str(folder), 'ranks': sorted(found)})
    return found


SUMMARY = re.compile(r'NATIVE3D_TIMER_SUMMARY\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')


def fixedstorage_rows(folder):
    """R10: every NATIVE3D_TIMER_SUMMARY record of each of the six rank streams under `folder` carries exactly one
    fixedstorage field, equal to 4120. The text is stamp-free (an mpirun stamp cannot hide a record) and each record is
    cut at the next NATIVE3D_ tag, so two records on one line are checked separately."""
    counted, bad = {}, []
    for rank, path in rank_stdout(folder).items():
        raw = path.read_text(errors='replace')
        if not raw.endswith('\n'):  # (Codex QC1 pass 15, blocker 2) a cut last line fails, in both runs
            bad.append({'rank': rank, 'reason': 'the rank log does not end on a complete line'})
        text = rows_parser.PREFIX.sub('', raw)
        records = [match.group(1) for line in text.splitlines() for match in SUMMARY.finditer(line)]
        counted[str(path)] = len(records)
        for record in records:
            values = re.findall(r'(?:^|\s)fixedstorage=(\S+)', record)
            if values != [FIXED_STORAGE]:
                bad.append({'rank': rank, 'stream': str(path), 'record': record[:160], 'values': values})
    return counted, bad


def stream_pins(folder):
    """(Codex SURF1A pass 3, blocker 6) The digests of the six rank stdout streams under `folder` (sealed in the
    summary pins, so resume and adoption detect a changed or removed stream)."""
    return {str(path): sha(path) for path in rank_stdout(folder).values()}


def streams_sealed(summary):
    """A passed OFF / CORE summary seals the streams its fixedstorage check read: for the full run and the isolated
    restart, exactly six checked stdout paths (rank.0-5), each pinned in summary['pins'] and unchanged on disk."""
    pins = summary.get('pins') or {}
    for name in ('full', 'isolated_restart'):
        paths = list(((summary.get('fixedstorage') or {}).get(name) or {}).get('rows') or {})
        ranks = sorted(Path(path).parent.name for path in paths)
        if ranks != [f'rank.{rank}' for rank in RANKS]:
            return False
        if not all(path in pins and Path(path).is_file() and sha(path) == pins[path] for path in paths):
            return False
    return True


def stream_seal_check():
    """Dry negative test of streams_sealed (synthetic streams): sealed; a changed, removed or unpinned restart
    stream, or only five checked streams, is not sealed."""
    with TemporaryDirectory(prefix='mem-seal-') as temp:
        def summary():
            pins, rows = {}, {}
            for name in ('full', 'isolated_restart'):
                rows[name] = {}
                for rank in RANKS:
                    path = Path(temp) / name / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text(f'NATIVE3D_TIMER_SUMMARY rank={rank} fixedstorage=4120\n')
                    rows[name][str(path)] = 1
                pins.update(stream_pins(Path(temp) / name))
            return {'pins': pins, 'fixedstorage': {name: {'rows': value, 'failures': []} for name, value in rows.items()}}
        restart = lambda rank: Path(temp) / 'isolated_restart' / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
        assert streams_sealed(summary())
        record = summary()
        restart(3).write_text('NATIVE3D_TIMER_SUMMARY rank=3 fixedstorage=4128\n')
        changed = streams_sealed(record)
        record = summary()
        restart(5).unlink()
        removed = streams_sealed(record)
        record = summary()
        del record['pins'][str(restart(0))]
        unpinned = streams_sealed(record)
        record = summary()
        del record['fixedstorage']['isolated_restart']['rows'][str(restart(1))]
        five = streams_sealed(record)
        record = summary()
        del record['fixedstorage']['isolated_restart']
        missing = streams_sealed(record)
        assert not any((changed, removed, unpinned, five, missing)), (changed, removed, unpinned, five, missing)
    return 'stream seal check passed (sealed; changed, removed, unpinned, five-stream and missing records refused)'


PATCH_RECORD = re.compile(r'NATIVE3D_LOCAL_PATCH\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')


def closure_counters(folder):
    """(Codex QC1 pass 5, blocker 4) The far-face rule summed over the closure-pass patch rows (pass 6) of the six rank
    streams under `folder`: far faces in accepted patches and patches refused by the excess bound."""
    totals = {'far_faces': 0, 'far_refused': 0, 'rows': 0}
    for path in rank_stdout(folder).values():
        text = rows_parser.PREFIX.sub('', path.read_text(errors='replace'))
        for line in text.splitlines():  # each tagged record separately (two records may share a line)
          for match in PATCH_RECORD.finditer(line):
            fields = dict(re.findall(r'(\w+)=(\S+)', match.group(1)))
            if fields.get('pass') != '6':
                continue
            totals['rows'] += 1
            totals['far_faces'] += int(fields.get('far_faces', 0))
            totals['far_refused'] += int(fields.get('far_refused', 0))
    return totals


def port1_counters(case):
    """Report only (PORT1A, no gate): per event, summed over the six ranks, the NATIVE3D_LOCAL_PORT1 counters (one row
    per rank and core run, pass 6) and the long_marked field of the NATIVE3D_LOCAL_FOCUS rows. Each rank's event ends
    at its final remesh summary (the CL9 parser, as `schedule`); a row counts only on the stream of its own rank."""
    _, streams = rows_parser.read_ranks(case)
    events = {}
    for event in (1, 2):
        totals = {'port1_rows': 0, **{key: 0 for key in PORT1_FIELDS}, 'focus_rows': 0, 'focus_long_marked': 0,
                  'port1_passes': [], 'missing_fields': 0}
        for rank in RANKS:
            complete, _ = streams[rank]
            if len(complete) < event:
                continue
            for kind, row in complete[event - 1]['records']:
                if row.get('rank') != str(rank):
                    continue
                if kind == 'NATIVE3D_LOCAL_PORT1':
                    totals['port1_rows'] += 1
                    if row.get('pass') is None:
                        totals['missing_fields'] += 1
                    else:
                        totals['port1_passes'].append(row.get('pass'))
                    for key in PORT1_FIELDS:
                        value = row.get(key)
                        if value is None or not value.isdigit():
                            totals['missing_fields'] += 1
                        else:
                            totals[key] += int(value)
                elif kind == 'NATIVE3D_LOCAL_FOCUS':
                    totals['focus_rows'] += 1
                    value = row.get('long_marked')
                    if value is None or not value.isdigit():
                        totals['missing_fields'] += 1
                    else:
                        totals['focus_long_marked'] += int(value)
        totals['port1_passes'] = sorted(set(totals['port1_passes']))
        events[str(event)] = totals
    return {'kind': 'report only (PORT1A; no coverage gate)', 'events': events}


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


def surf1_totals():
    return {'surf1_rows': 0, **{key: 0 for key in SURF1_FIELDS}, 'seconds_max': 0.0, 'refusals': {},
            'surf1_passes': [], 'missing_fields': 0}


def add_surf1_row(totals, row):
    """Adds one NATIVE3D_LOCAL_SURF1 row (its field dict) to `totals`; a missing or malformed field (counter, pass,
    seconds or refusals) is counted in missing_fields, never read as zero (Codex PORT1A note 4)."""
    totals['surf1_rows'] += 1
    if row.get('pass') is None:
        totals['missing_fields'] += 1
    else:
        totals['surf1_passes'].append(row['pass'])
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
    else:
        for name, count in counts.items():
            totals['refusals'][name] = totals['refusals'].get(name, 0) + count


def surf1_counters(case):
    """Report only (SURF1A, no gate): per event, summed over the six ranks, the NATIVE3D_LOCAL_SURF1 rows (one per rank
    and closure pass). Each rank's event ends at its final remesh summary (the CL9 parser, as `schedule`); a row counts
    only on the stream of its own rank."""
    _, streams = rows_parser.read_ranks(case)
    events = {}
    for event in (1, 2):
        totals = surf1_totals()
        for rank in RANKS:
            complete, _ = streams[rank]
            if len(complete) < event:
                continue
            for kind, row in complete[event - 1]['records']:
                if kind == 'NATIVE3D_LOCAL_SURF1' and row.get('rank') == str(rank):
                    add_surf1_row(totals, row)
        totals['surf1_passes'] = sorted(set(totals['surf1_passes']))
        events[str(event)] = totals
    return {'kind': 'report only (SURF1A; no coverage gate)', 'events': events}


def event_seconds(collection):
    return [event.get('native_seconds') for event in cut.read(collection)['events']]


def time_report(collection):
    """Report only: native seconds per event beside PC1, ZR1 (default NO), ZR2, CO2, QC1, PORT1A and CL8 events 1-2 (not
    back to back)."""
    report = {'this_run': event_seconds(collection), 'limit_seconds': EVENT_LIMIT_SECONDS, 'references': {}}
    for name, parts in TIME_REPORTS.items():
        report['references'][name] = {part: {'seconds': event_seconds(tol2_build.from_base(path)),
                                             'collection': path_pin(path)} for part, path in parts.items()}
    cl8 = cut.read(tol2_build.from_base(CL8_REPORT))
    report['references']['CL8 (build 691, 4-event CL loop; events 1-2)'] = {
        'seconds': [event.get('native_seconds') for event in cl8['events'][:2]], 'report': path_pin(CL8_REPORT)}
    return report


def event1_rule(part, seconds):
    """Report only (GB3 time rule; a miss is OPEN for the user, never a gate): event-1 native seconds of this run
    against F1's run of the same part (F1/G5/build700/<part>, committed collection). The inherited key
    `prep1_event1_seconds` holds F1's seconds."""
    reference = event_seconds(tol2_build.from_base(F1_G5 / part / 'trial1/collection.json'))[0]
    low, high = EVENT1_FALL_SECONDS
    fall = None if seconds is None or reference is None else round(reference - seconds, 3)
    status = 'in range' if fall is not None and low <= fall <= high else 'OPEN for the user'
    return {'kind': 'report (MEM time rule; not a gate)', 'part': part, 'this_run_event1_seconds': seconds,
            'prep1_event1_seconds': reference, 'fall_seconds': fall, 'expected_fall_seconds': [low, high],
            'status': status}


def require_same(field, actual, expected):
    if actual != expected:
        raise E.FailedCheck('result', {'field': field, 'actual': actual, 'expected': expected})


def f1_payloads():
    """The S reference in force (F1/accepted_reference.json, read at the base): the GB3 identity gate."""
    record = cut.read(tol2_build.from_base(F1_REFERENCE))
    assert record['status'] == 'ACCEPTED' and record['build'] == BASELINE_BUILD, F1_REFERENCE
    hashes = record['workflows']['S']['payload_hashes']
    assert len(hashes) == 6, hashes
    return hashes


def payloads_hold(summary):
    """(Codex QC1 pass 7, blocker 2) The six payload files of a G5 run still have their recorded digests (rehashed in
    the run's case folder, named by its authenticated run receipt)."""
    receipt = Path(summary['run']['path'])
    assert sha(receipt) == summary['run']['sha256'], receipt
    case = Path(json.loads(receipt.read_bytes())['case'])
    return len(summary['hashes']) == 6 and all(sha(case / name) == digest for name, digest in summary['hashes'].items())



# ---- G5 OFF and CORE (SURF1A rev 2, Codex SURF1A pass 1 blocker 3) -------------------------------------------------
def workflow_reference(part, payloads):
    """The FP2-P3 OFF or CORE reference in force: both accepted runs agree; the first run's receipt, full and isolated
    restart configurations are authenticated (committed at the evidence base, digests as recorded); returns the six
    payload hashes, the full and restart configuration settings (DEF1 `prepared` form) and the pinned paths."""
    mode = WORKFLOWS_MODE[part]
    adopted = cut.read(tol2_build.from_base(FP2_P3_REFERENCE))
    build = cut.read(tol2_build.from_base(FP2_P3_BUILD))
    assert adopted['accepted'] and adopted['build'] == build['build'] == 673 and build['passed']
    runs = adopted['workflows'][mode]['runs']
    assert len(runs) == 2 and runs[0]['payload_hashes'] == runs[1]['payload_hashes'], mode
    first = runs[0]
    receipt_path = tol2_build.from_base(Path(first['full_run_receipt']['path']))
    assert sha(receipt_path) == first['full_run_receipt']['sha256'], receipt_path
    receipt = p3.reference_run(receipt_path, mode, build, payloads)
    assert receipt['hashes'] == first['payload_hashes'] and receipt['case'] == first['case'], receipt_path
    config = tol2_build.from_base(Path(first['effective_config']['path']))
    assert sha(config) == first['effective_config']['sha256'] == receipt['config_sha256'], config
    assert config.read_bytes() == prior.p3_original_config(mode).read_bytes(), 'FP2-P3 ran its own configuration'
    restart = tol2_build.from_base(Path(first['isolated_restart_receipt']['path']))
    assert sha(restart) == first['isolated_restart_receipt']['sha256'] and Path(receipt['restart']) == restart
    restart_meta = cut.read(restart)
    assert restart_meta['disk_restart_verified'] and restart_meta['all_inputs_and_pins_unchanged'], restart
    restart_config = tol2_build.from_base(restart.parent / 'run.cfg')
    assert sha(restart_config) == restart_meta['artifact_sha256']['run.cfg'], restart_config
    pins = [FP2_P3_REFERENCE, FP2_P3_BUILD, receipt_path, restart, config, restart_config]
    full = (config, [FP2_P3_REFERENCE, receipt_path], sha(config))
    restart_settings = (restart_config, [FP2_P3_REFERENCE, restart], sha(restart_config))
    return first['payload_hashes'], full, restart_settings, pins


def workflow_expected(part):
    """The six OFF or CORE reference hashes through the one resolver (workflow_reference: the first accepted FP2-P3 run
    authenticated, both runs agree). adopt_reference.py reads them only through this function (Codex SURF1A pass 2,
    blocker 3)."""
    return workflow_reference(part, runpy.run_path(str(workflow.PAYLOADS)))[0]


WORKFLOWS_MODE = {'OFF': 'OFF', 'CORE': 'CORE'}
PART_OF = {inner: part for part, inner in WORKFLOWS.items()}  # 'C5' -> 'OFF', 'C6' -> 'CORE'


def workflow_config(label, part):
    return HERE / f'build{label}' / f'{part}_legacy.cfg'


def workflow_restart(restart_settings):
    """DEF1's restart binding (E's corrected restart sources, then the guard that the generated restart configuration
    is the DEF1 derivation of the reference restart run.cfg), with the reference of this workflow, then the runtime
    manifest in force."""
    def bound(part, name, label, build_dir):
        reference, receipts, digest = restart_settings
        with patch.object(prior, 'reference_configuration', lambda: (None, (reference, receipts, digest))):
            template, source = prior.bound_restart(part, name, label, build_dir)
        return template, runtime_pins.bind_restart(name, source)
    return bound


def mpirun_switch_receipt():
    """FP2-P3's own correction (FP2_P3/p3_full_receipts.py, used for every accepted C5 / C6 run): the rank count is
    the '-n' after 'mpirun', not the '-n 19' of nice. (SURF1A gate run 1: OFF failed at FP2_P3/run_full.py:193.)"""
    source = inspect.getsource(p3.switch_receipt)
    old = "argv[argv.index('-n') + 1]"
    assert source.count(old) == 1
    source = source.replace(old, "argv[argv.index('-n', argv.index('mpirun') + 1) + 1]")
    namespace = vars(p3).copy()
    exec(compile(source, str(SELF), 'exec'), namespace)
    return namespace['switch_receipt']


@contextmanager
def bound_workflow(label, part, restart_settings):
    """The FP2-P3 runner with this item's folders, worker, configuration, runtime pins and restart guard. Its own
    settings (TRACE=0, no switch, no probe), MODES and the C5 / C6 part logic stay unchanged."""
    inner = WORKFLOWS[part]
    target = workflow_config(label, part)
    folders = {inner: part}

    def core(name, retry=False):
        return runtime_pins.bind_controller(E.core_source(name, retry))  # the original FP2-P3 core source

    with patch.multiple(p3, HERE=HERE, SELF=SELF, config_for=lambda mode: target, core_source=core,
                        restart_source=workflow_restart(restart_settings), switch_receipt=mpirun_switch_receipt(),
                        root=lambda label_, name: HERE / 'G5' / f'build{label_}' / folders[name]):
        yield inner


def run_workflow(label, part):
    """G5 OFF or CORE on build 701 (see the module text): one FP2-P3 trial, then identity with the reference."""
    tol2_build.verify_order()
    build = tol2_build.verify_build(label)
    work = root(label, part)
    result = work / 'case_summary.json'
    if result.is_file():
        saved = cut.read(result)
        assert all(saved[key] == build[key] for key in E.FINGERPRINTS) and saved['part'] == part, result
        E.check_pins(saved['pins'])
        assert saved['status'] != 'passed' or streams_sealed(saved), f'{result}: the checked streams are not sealed'
        return saved['status']
    required = scoped_receipts(label, build)
    mesh_output_reference = baseline_mesh_output(part)  # (Codex PREP1 pass 1, blocker 6) read before the run
    payloads = runpy.run_path(str(workflow.PAYLOADS))
    expected, full, restart_settings, reference_pins = workflow_reference(part, payloads)
    runtime_pins.verify()
    target = workflow_config(label, part)
    record = authenticate_cfg(full, part, target)
    assert record['inserted_lines'] == ['ADAP_NORM= 1.0'], record
    inputs = list(dict.fromkeys([
        SELF, tol2_build.ORDER, tol2_build.ORDER.with_suffix('.sha256'), tol2_build.SOURCE_CHECK,
        *runtime_pins.PINNED, target, target.with_suffix('.derivation.json'), *required, *reference_pins,
        Path(p3.__file__).resolve(), p3.ORDER, p3.ORDER.with_suffix('.sha256'), p3.inherited.SELF,
        p3.C3.DRIVER, workflow.WRAPPER, p3.C1 / 'retry_c1_restart.py', p3.FX2 / 'compare_full.py',
        tol2_build.from_base(DEF1 / 'run_full.py'), tol2_build.from_base(DEF1 / 'legacy_config.py'),
        *(target.parent / name for name in ('build_status.json', 'source_pins.json'))]))
    work.mkdir(parents=True, exist_ok=True)
    summary = {key: build[key] for key in E.FINGERPRINTS}
    summary.update(status='passed', passed=True, part=part, mode=WORKFLOWS_MODE[part], fp2_p3_part=WORKFLOWS[part],
                   settings=p3.settings(WORKFLOWS[part]), patch_key='absent', failure_kind=None,
                   first_difference=None, reference=path_pin(FP2_P3_REFERENCE))
    evidence = {}
    try:
        with bound_workflow(label, part, restart_settings) as inner:
            launch = cut.run_gate

            def launch_when_idle(*args):
                tol2_build.require_no_reviewer()
                return launch(*args)

            with patch.object(cut, 'run_gate', launch_when_idle):
                path = p3.trial_run(label, inner, 1, build, inputs, payloads)
            receipt = p3.authenticate_run(path.parent, label, inner, build, payloads)
        summary['run'] = path_pin(path)
        evidence.update({str(path.parent / name): digest for name, digest in receipt['artifacts'].items()})
        case, restart = Path(receipt['case']), Path(receipt['restart'])
        full_proof = authenticate_cfg(full, part, case / 'run.cfg', launch=True)
        restart_proof = authenticate_cfg(restart_settings, part, restart.parent / 'run.cfg', launch=True)
        for cfg in (case / 'run.cfg', restart.parent / 'run.cfg'):
            proof = cfg.with_suffix('.derivation.json')
            evidence[str(proof)] = sha(proof)
        assert cut.read(restart)['artifact_sha256']['run.cfg'] == restart_proof['derived_config']['sha256'], restart
        summary['legacy_configs'] = {'full': full_proof, 'isolated_restart': restart_proof}
        summary['hashes'] = receipt['hashes']
        summary['events'] = {str(row['event']): row['native_seconds'] for row in receipt['events']}
        for event, seconds in summary['events'].items():
            if seconds is None or seconds > EVENT_LIMIT_SECONDS:
                raise E.FailedCheck('result', {'field': f'event {event} native seconds', 'actual': seconds,
                                               'limit': EVENT_LIMIT_SECONDS})
        # R10 (Codex SURF1A pass 2, blocker 4): the S check, on the full AND the isolated-restart streams: exactly six
        # rank streams, each with at least one summary row, every row fixedstorage=4120.
        # (Codex SURF1A pass 3, blocker 6) The checked streams are sealed in the summary pins (both stream sets).
        for name, folder in (('full', case), ('isolated_restart', restart.parent)):
            evidence.update(stream_pins(folder))
            counted, bad = fixedstorage_rows(folder)
            summary.setdefault('fixedstorage', {})[name] = {'rows': counted, 'failures': bad[:5]}
            if not all(counted.values()) or bad:
                raise E.FailedCheck('result', {'field': f'fixedstorage={FIXED_STORAGE} ({name})',
                                               'streams': len(counted), 'failures': bad[:3]})
        summary['comparison'] = p3.compare_hashes(expected, receipt['hashes'])
        if not summary['comparison']['equal']:
            raise E.FailedCheck('result', {'against': f'FP2-P3 {WORKFLOWS_MODE[part]} reference',
                                           **summary['comparison']['first_difference']})
        # (Codex PREP1 pass 1, blocker 6) The mesh_output mobility_policy rows per event equal F1's OFF / CORE run.
        # (Codex PREP1 pass 2, blocker 4) Each row bound to its event; record_identity.py requires this record.
        summary['mesh_output_by_event'] = mesh_output_gate(part, case, mesh_output_reference)
    except E.c3.WatchdogOpen as error:
        summary.update(status='OPEN', passed=False, failure_kind='helper_watchdog', first_difference=str(error))
    except E.FailedCheck as error:
        summary.update(status='FAILED', passed=False, failure_kind=error.kind, first_difference=error.first)
    except (AssertionError, KeyError, OSError, RuntimeError, ValueError) as error:
        # FP2-P3 run(): a failure after the solver started is a result failure (its first observed difference).
        failures = sorted(work.glob('trial*/**/failed_attempt.json'))
        detail = cut.read(failures[-1]) if failures else {}
        stage, status = detail.get('stage'), detail.get('status', {})
        case = Path(detail['case']) if detail else None
        result_kind = (stage == 'full event gates' and status.get('native_case_started')) or (
            stage == 'isolated restart' and case is not None and
            (case.parent / f'disk_restart_{case.name}_event2/status.json').is_file())
        first = p3.collapse_difference(WORKFLOWS[part], status) or detail.get('first_observed_failure')
        summary.update(status='FAILED', passed=False, first_difference=first or str(error) or type(error).__name__,
                       failure_kind='result' if result_kind else 'measurement')

    for name in ('failed_attempt.json', 'full_watchdog.json', 'restart_watchdog.json', 'contact_failure.json'):
        evidence.update({str(path): sha(path) for path in work.glob(f'**/{name}')})
    for path in work.glob('**/failed_attempt.json'):
        evidence.update({str(path.parent / name): digest for name, digest in cut.read(path)['artifacts'].items()})
    summary['pins'] = {str(path): sha(path) for path in inputs} | evidence
    workflow.sealed_write(result, json.loads(json.dumps(summary, default=str)))
    print(f'MEM {part} {summary["status"]}: {result}', flush=True)
    return summary['status']


def run(label, part):
    tol2_build.verify_order()
    build = tol2_build.verify_build(label)
    work = root(label, part)
    result = work / 'case_summary.json'
    if result.is_file():
        saved = cut.read(result)
        assert all(saved[key] == build[key] for key in E.FINGERPRINTS)
        assert saved['part'] == part
        E.check_pins(saved['pins'])
        if saved['status'] == 'passed':  # a resumed pass must still hold its files (GB3 writes no candidate)
            assert payloads_hold(saved), 'a G5 payload file changed or is missing'
        return saved['status']
    required = scoped_receipts(label, build)
    first = None
    if part == 'S2':
        first_path = root(label, 'S1') / 'case_summary.json'
        first = E.require(first_path, build)
        E.check_pins(first['pins'])
        assert first['status'] == 'passed', first_path
        required.append(first_path)

    payloads, expected, historical, full, restart_settings = reference()
    identity = f1_payloads()
    mesh_output_reference = baseline_mesh_output(part)  # (Codex PREP1 pass 1, blocker 6) read before the run
    runtime_pins.verify()
    target = full_config(label, part)
    authenticate_cfg(full, part, target)
    time_sources = [tol2_build.from_base(path) for parts in TIME_REPORTS.values() for path in parts.values()]
    inputs = [SELF, tol2_build.ORDER, tol2_build.ORDER.with_suffix('.sha256'), tol2_build.SOURCE_CHECK,
              *runtime_pins.PINNED, CL9_CHECKS, *time_sources, tol2_build.from_base(CL8_REPORT),
              tol2_build.from_base(SURF1A_REFERENCE), tol2_build.from_base(PREP1_REFERENCE),
              tol2_build.from_base(F1_REFERENCE),
              target, target.with_suffix('.derivation.json'), *required,
              *(path for path in prior.sources(DEF1 / 'build681', DEF1 / 'controls/build681/step1_scoped.json', historical)
                if DEF1 / 'build681' not in path.parents),
              *(target.parent / name for name in ('build_status.json', 'source_pins.json'))]
    work.mkdir(parents=True, exist_ok=True)
    summary = {key: build[key] for key in E.FINGERPRINTS}
    summary.update(status='passed', passed=True, part=part, mode='S', probe=0, patch_key='absent',
                   failure_kind=None, first_difference=None)
    evidence = {}
    try:
        with bound(label, part):
            launch = cut.run_gate

            def launch_when_idle(*args):
                tol2_build.require_no_reviewer()
                return launch(*args)

            with patch.object(cut, 'run_gate', launch_when_idle):
                path = E.run_trial(label, part, build, inputs, payloads)
            receipt = E.authenticate(path.parent, label, part, build, payloads)
        summary['run'] = path_pin(path)
        summary['collection'] = receipt['collection']
        evidence = E.full_pins(path, receipt)
        restart = Path(receipt['restart'])
        case = Path(receipt['case'])
        full_proof = authenticate_cfg(full, part, case / 'run.cfg', launch=True)
        restart_proof = authenticate_cfg(restart_settings, part, restart.parent / 'run.cfg', launch=True)
        for cfg in (case / 'run.cfg', restart.parent / 'run.cfg'):
            proof = cfg.with_suffix('.derivation.json')
            evidence[str(proof)] = sha(proof)
        assert cut.read(restart)['artifact_sha256']['run.cfg'] == restart_proof['derived_config']['sha256'], restart
        summary['legacy_configs'] = {'full': full_proof, 'isolated_restart': restart_proof}
        summary['hashes'] = receipt['hashes']
        # Report only: the FP3-E S meshes (already different since PC1).
        summary['historical_comparison'] = p3.compare_hashes(expected, receipt['hashes'])
        collection = Path(receipt['collection']['path'])
        summary['times'] = time_report(collection)
        for event, seconds in enumerate(summary['times']['this_run'], 1):
            if seconds is None or seconds > EVENT_LIMIT_SECONDS:
                raise E.FailedCheck('result', {'field': f'event {event} native seconds', 'actual': seconds,
                                               'limit': EVENT_LIMIT_SECONDS})
        summary['mem_event1'] = event1_rule(part, summary['times']['this_run'][0])
        # Report only: the ZR2 S reference (QC1 changed the mesh), the QC1 S reference (PORT1A changed the mesh) and
        # the PORT1A S reference (SURF1A changed the mesh).
        summary['zr2_comparison'] = p3.compare_hashes(cut.read(tol2_build.from_base(ZR2_REFERENCE))['workflows']['S']
                                                      ['payload_hashes'], receipt['hashes'])
        summary['qc1_comparison'] = p3.compare_hashes(cut.read(tol2_build.from_base(QC1_REFERENCE))['workflows']['S']
                                                      ['payload_hashes'], receipt['hashes'])
        summary['port1a_comparison'] = p3.compare_hashes(
            cut.read(tol2_build.from_base(PORT1A_REFERENCE))['workflows']['S']['payload_hashes'], receipt['hashes'])
        # Report only: the SURF1A S reference (the same six files as PREP1's and F1's).
        summary['surf1a_comparison'] = p3.compare_hashes(
            cut.read(tol2_build.from_base(SURF1A_REFERENCE))['workflows']['S']['payload_hashes'], receipt['hashes'])
        # The MEM gate (identity item): the six files equal the S reference in force (GB3, build 701).
        summary['gb3_comparison'] = p3.compare_hashes(identity, receipt['hashes'])
        if not summary['gb3_comparison']['equal']:
            raise E.FailedCheck('result', {'against': 'GB3/accepted_reference.json workflows.S (identity)',
                                           **summary['gb3_comparison']['first_difference']})
        if first is not None:  # the QC1 gate 4: the two-run rule
            summary['comparison'] = p3.compare_hashes(first['hashes'], receipt['hashes'])
            if not summary['comparison']['equal']:
                raise E.FailedCheck('result', {'against': 'S1 (two-run rule)',
                                               **summary['comparison']['first_difference']})
        # (Codex PREP1 pass 1, blocker 6) The mesh_output mobility_policy rows per event equal F1's run of this part
        # (the report rows below keep the seconds and the communication calls).
        # (Codex PREP1 pass 2, blocker 4) Each row bound to its event; record_identity.py requires this record.
        summary['mesh_output_by_event'] = mesh_output_gate(part, case, mesh_output_reference)
        for name, folder in (('full', case), ('isolated_restart', restart.parent)):
            counted, bad = fixedstorage_rows(folder)
            summary.setdefault('fixedstorage', {})[name] = {'rows': counted, 'failures': bad[:5]}
            if not all(counted.values()) or bad:
                raise E.FailedCheck('result', {'field': f'fixedstorage={FIXED_STORAGE} ({name})',
                                               'streams': len(counted), 'failures': bad[:3]})
        far = closure_counters(case)
        summary['closure_counters'] = far
        # User decision 2026-12-04 (answer "2"): the far-face counts of G5 are a REPORT. The G5 event-1 input reaches
        # no far face (two QC1 S1 runs: 0 / 0); the rule is exercised by the QC1 code in the QC1 scratch replays,
        # sealed in QC1/scratch_counters.json (QS1/QS2: far_faces 5, far_refused 1). PORT1A and SURF1A keep that
        # decision.
        far['kind'] = 'report only (user decision 2026-12-04); coverage evidence: QC1/scratch_counters.json'
        # PORT1A report (no gate): the pass-6 split counters and the focus long_marked per event.
        summary['port1_counters'] = port1_counters(case)
        # SURF1A report (no gate): the closure-pass surface flip counters per event.
        summary['surf1_counters'] = surf1_counters(case)
        plan = schedule(case)
        summary['schedule'] = plan
        evidence.update({row['path']: row['sha256'] for row in plan['logs'].values()})
        summary['isolated_restart_schedule_report'] = restart_schedule(restart.parent)
        if plan['failures']:
            raise E.FailedCheck('result', {'field': 'QC1 schedule (ordered LOCAL_PATCH / LOCAL_SHIFT / LOCAL_FOCUS)',
                                           **plan['failures'][0], 'failures': len(plan['failures'])})
        reuse = proof_reuse(case)
        summary['proof_reuse'] = reuse
        if not any(row.get(2, 0) > 0 for row in reuse.values()):  # FP4 gate 4, unchanged (F1 hits counted)
            raise E.FailedCheck('result', {'field': 'event 2 proof_reused', 'rows': reuse})
        # GB3 report (no gate): event-1 proof_reused per rank (F1 hits; expected equal to F1's runs per rank, GB3
        # being an identity item).
        summary['mem_event1_proof_reused'] = {rank: row.get(1) for rank, row in reuse.items()}
        defer = phase_defer(case)
        summary['phase_defer'] = defer
        for event in (1, 2):
            if sum(sum(max(value, 0) for value in rows.get(event, [])) for rows in defer.values()) <= 0:
                raise E.FailedCheck('result', {'field': f'event {event} deferred rows', 'rows': defer})
        mobility, tolerance = mobility_and_tolerance(case)
        summary['prep1_rows'] = prep1_rows_report(part, case)  # report only
        summary['mobility'] = mobility
        summary['tolerance_rows'] = tolerance
    except E.c3.WatchdogOpen as error:
        summary.update(status='OPEN', passed=False, failure_kind='helper_watchdog', first_difference=str(error))
    except E.FailedCheck as error:
        summary.update(status='FAILED', passed=False, failure_kind=error.kind, first_difference=error.first)

    for name in ('failed_attempt.json', 'full_watchdog.json', 'partial_collection.json', 'collection.json',
                 'contact_failure.json', 'restart_watchdog.json', 'fp3_restart_result_failure.json'):
        evidence.update({str(path): sha(path) for path in work.glob(f'**/{name}')})
    for path in work.glob('**/failed_attempt.json'):
        evidence.update({str(path.parent / name): digest for name, digest in cut.read(path)['artifacts'].items()})
    summary['pins'] = {str(path): sha(path) for path in inputs} | evidence
    workflow.sealed_write(result, summary)
    print(f'MEM {part} {summary["status"]}: {result}', flush=True)
    if summary['status'] == 'passed':
        print(f'MEM {part}: six files identical to GB3/accepted_reference.json; event-1 time rule (report): '
              f'{summary["mem_event1"]}; event-1 proof_reused {summary["mem_event1_proof_reused"]}', flush=True)
    return summary['status']


# The standing FP4 / PC1 checks, copied unchanged from ZR1/run_full.py (proof reuse, phase deferral) and its
# report rows (curved mobility, tolerance rows).
def mobility_and_tolerance(case):
    from collect_fp3_full import PREFIX

    paths = sorted(case.glob('rank_output/*/rank.0/stdout'))
    assert len(paths) == 1, (case, paths)
    mobility, tolerance = [], []
    for line in paths[0].open(errors='replace'):
        line = PREFIX.sub('', line)
        if 'Native3D curved mobility:' in line:
            match = re.search(r'Native3D curved mobility: protected_edges=(\d+) corners=(\d+)', line)
            assert match, line
            mobility.append({'protected_edges': int(match[1]), 'corners': int(match[2])})
        if line.startswith('NATIVE3D_TOLERANCE '):
            tolerance.append(dict(re.findall(r'(\w+)=([^\s]+)', line)))
    return mobility, tolerance


def proof_reuse(case):
    """Per rank, the published-stage proof_reused of each event (design FP4 gate 4)."""
    result = {}
    for path in sorted(case.glob('rank_output/*/rank.*/stdout')):
        rank, event = path.parent.name, 0
        rows = {}
        for line in path.open(errors='replace'):
            for part in line.split('<stdout>:')[1:] or [line]:
                if part.startswith('NATIVE3D_GEOMETRY_CERTIFICATES '):
                    event += 1
                    found = re.search(r' proof_reused=(\d+)', part)
                    rows[event] = int(found.group(1)) if found else -1
        result[rank] = rows
    return result


def phase_defer(case):
    """Per rank and event, the deferred rows of each NATIVE3D_PHASE_DEFER row (design PC1 rev 5, §4 step 6).

    A rank's event ends with its NATIVE3D_GEOMETRY_CERTIFICATES row, so rows before the k-th one belong to event k."""
    result = {}
    for path in sorted(case.glob('rank_output/*/rank.*/stdout')):
        rank, event = path.parent.name, 1
        rows = {}
        for line in path.open(errors='replace'):
            for part in line.split('<stdout>:')[1:] or [line]:
                if part.startswith('NATIVE3D_GEOMETRY_CERTIFICATES '):
                    event += 1
                if part.startswith('NATIVE3D_PHASE_DEFER '):
                    found = re.search(r' deferred=(\d+)', part)
                    rows.setdefault(event, []).append(int(found.group(1)) if found else -1)
        result[rank] = rows
    return result


def port1_counters_replay(case):
    """Report only: the PORT1A counters of a frozen event-1 replay (one event per rank), summed over the six ranks."""
    _, streams = rows_parser.read_ranks(case)
    totals = {'port1_rows': 0, **{key: 0 for key in PORT1_FIELDS}, 'focus_long_marked': 0}
    for rank in RANKS:
        for event in streams[rank][0]:
            for kind, row in event['records']:
                if row.get('rank') != str(rank):
                    continue
                if kind == 'NATIVE3D_LOCAL_PORT1':
                    totals['port1_rows'] += 1
                    for key in PORT1_FIELDS:
                        totals[key] += int(row.get(key, 0))
                elif kind == 'NATIVE3D_LOCAL_FOCUS':
                    totals['focus_long_marked'] += int(row.get('long_marked', 0))
    return totals


def surf1_counters_replay(case):
    """Report only: the SURF1A counters of a frozen event-1 replay (one event per rank), summed over the six ranks."""
    _, streams = rows_parser.read_ranks(case)
    totals = surf1_totals()
    for rank in RANKS:
        for event in streams[rank][0]:
            for kind, row in event['records']:
                if kind == 'NATIVE3D_LOCAL_SURF1' and row.get('rank') == str(rank):
                    add_surf1_row(totals, row)
    totals['surf1_passes'] = sorted(set(totals['surf1_passes']))
    return totals


SURF1_SAMPLE = ('sweeps=2 tried=6 flipped=4 refused=2 unresolved_before=9 unresolved_after=3 long_before=7 '
                'long_after=3 cells_before=100 cells_after=100 seconds=0.25 refusals=near:1,bad:1')


def port1_synthetic_check():
    """Synthetic six-rank, two-event streams with the PORT1A rows and the SURF1A row (stamped as mpirun writes them):
    the QC1 schedule passes on every rank-event and the PORT1A and SURF1A counters are summed per event; a PORT1 or
    SURF1 row of another rank and the rows after the last event are not counted; a SURF1 row without a field or with
    a malformed refusal list is counted in missing_fields. Returns a short text for the self-check line."""
    stamp = 'Sun Dec  6 23:00:00 2026<stdout>:'
    with TemporaryDirectory(prefix='mem-rows-') as temp:
        case = Path(temp)
        for rank in RANKS:
            lines = []
            for event in (1, 2):
                for token in SCHEDULE:
                    if token == 'C':
                        lines.append(f'NATIVE3D_LOCAL_CORE rank={rank} stage=0 pass=1 applicable=1')
                    elif token == 'P6':
                        patch = f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=0 far_refused=0'
                        port1 = (f'NATIVE3D_LOCAL_PORT1 rank={rank} stage=0 pass=6 split_tried=7 split_done=3 '
                                 'left_physical=1 left_border=1 left_blocked=1 left_refused=4 spoke=2 positivity=1 '
                                 'split_other=1')
                        surf1 = f'NATIVE3D_LOCAL_SURF1 rank={rank} stage=0 pass=6 {SURF1_SAMPLE}'
                        # event 1: three rows on three lines; event 2: all three records on one line
                        lines.extend([patch, port1, surf1] if event == 1 else [f'{patch} {port1} {surf1}'])
                    elif token[0] == 'P':
                        lines.append(f'NATIVE3D_LOCAL_PATCH rank={rank} pass={token[1:]} far_faces=0 far_refused=0')
                    elif token in ('L', 'H'):
                        direction = 'lower' if token == 'L' else 'higher'
                        lines.append(f'NATIVE3D_LOCAL_SHIFT rank={rank} stage=0 direction={direction} sent=1')
                    else:
                        lines.append(f'NATIVE3D_LOCAL_FOCUS rank={rank} stage=0 round={token[1:]} bad=2 pull=3 '
                                     f'long_marked=5 border_points=1 sent=1 received=1 cells_after=9 seconds=0.1')
                if rank == 0:
                    lines.append('Native3D frozen stages: count=1')
                lines.append(f'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank={rank} root_seconds=1 '
                             'fixedstorage=4120')
            # a PORT1 or SURF1 row printed on this stream for another rank is not counted
            lines.insert(1, f'NATIVE3D_LOCAL_PORT1 rank={(rank + 1) % 6} stage=0 pass=6 split_tried=100 split_done=100')
            lines.insert(1, f'NATIVE3D_LOCAL_SURF1 rank={(rank + 1) % 6} stage=0 pass=6 tried=100 flipped=100')
            # rows after the last event are not counted
            lines.append(f'NATIVE3D_LOCAL_SURF1 rank={rank} stage=1 pass=6 {SURF1_SAMPLE}')
            stream = rows_parser.rank_log(case, rank)
            stream.parent.mkdir(parents=True)
            stream.write_text(''.join(f'{stamp}{line}\n' for line in lines))
        found = schedule(case)
        assert not found['failures'], found['failures'][:2]
        assert all(row['core_runs'] == 1 and row['schedule'] for ranks in found['rows'].values()
                   for row in ranks.values())
        counters = port1_counters(case)['events']
        for event in ('1', '2'):
            row = counters[event]
            assert row['port1_rows'] == 6 and row['port1_passes'] == ['6'] and row['missing_fields'] == 0, row
            assert (row['split_tried'], row['split_done'], row['left_refused'], row['split_other']) == (42, 18, 24, 6)
            assert row['focus_rows'] == 12 and row['focus_long_marked'] == 60, row
        surf1 = surf1_counters(case)['events']
        for event in ('1', '2'):
            row = surf1[event]
            assert row['surf1_rows'] == 6 and row['surf1_passes'] == ['6'] and row['missing_fields'] == 0, row
            assert (row['tried'], row['flipped'], row['refused'], row['long_before'], row['long_after']) == \
                (36, 24, 12, 42, 18), row
            assert row['refusals'] == {'near': 6, 'bad': 6} and row['seconds_max'] == 0.25, row
        assert closure_counters(case) == {'far_faces': 0, 'far_refused': 0, 'rows': 12}
        # a focus row without long_marked is counted as a missing field (report), never as zero silently
        stream = rows_parser.rank_log(case, 0)
        stream.write_text(stream.read_text().replace(' long_marked=5', '', 1))
        assert port1_counters(case)['events']['1']['missing_fields'] == 1
        # a SURF1 row without `flipped` and one with a malformed refusal list: two missing fields, nothing read as zero
        text = stream.read_text().replace(' flipped=4', '', 1)
        stream.write_text(text.replace('refusals=near:1,bad:1', 'refusals=near', 1))
        broken = surf1_counters(case)['events']
        assert broken['1']['missing_fields'] == 2 and broken['1']['flipped'] == 20, broken['1']
        assert broken['2']['missing_fields'] == 0, broken['2']
        assert not schedule(case)['failures']
    return ('event 1/2: PORT1 rows 6, split_tried 42, split_done 18, focus long_marked 60; SURF1 rows 6, tried 36, '
            'flipped 24, long 42 -> 18')


def self_check(label):
    # (Codex PREP1 pass 1, blocker 6) The mesh_output gate: synthetic negatives, and the four F1 baselines read and
    # authenticated (each passes against itself). Before verify_order, so it also runs before the release.
    mesh_output_self_check()
    for part in (*PARTS, *WORKFLOWS):
        rows = baseline_mesh_output(part)
        record = mesh_output_gate(part, baseline_case(part), rows)
        assert record['passed'], part
        # (Codex PREP1 pass 2, blocker 4) The recorder check on the baseline itself (its run receipt, the record read
        # back from JSON) passes; the same record with the event-2 row moved into event 1 is refused.
        baseline = cut.read(tol2_build.from_base(F1_G5 / part / 'case_summary.json'))
        run = {'path': str(tol2_build.from_base(Path(baseline['run']['path']))), 'sha256': baseline['run']['sha256']}
        stored = json.loads(json.dumps(record))
        assert mesh_output_by_event_holds({'run': run, 'mesh_output_by_event': stored}, part), part
        moved = json.loads(json.dumps(record))
        moved['this_run']['rows']['0'][1][0] = 1
        try:
            mesh_output_by_event_holds({'run': run, 'mesh_output_by_event': moved}, part)
        except AssertionError:
            pass
        else:
            raise AssertionError(f'{part}: the recorder check accepted a row moved to event 1')
        print(f"GB3 mesh_output gate baseline F1 {part}: markers per rank {sorted(set(rows['events'].values()))}; "
              f"rank 0 {rows['rows']['0']}; other ranks {sum(len(rows['rows'][str(rank)]) for rank in RANKS[1:])} "
              f"rows; recorder check passes, moved row refused.")
    tol2_build.verify_order()
    runtime_pins.self_check()
    assert legacy.derived is ORIGINAL_DERIVED
    _, _, _, full, restart_settings = reference()
    with TemporaryDirectory(prefix='zr2-full-') as temp:
        base_dir = Path(temp)
        for part in PARTS:
            config = base_dir / f'{part}.cfg'
            record = authenticate_cfg(full, part, config)
            assert record['replacement'] is None and record['inserted_lines'] == ['ADAP_NORM= 1.0']
            data = config.read_bytes()
            assert PATCH_KEY not in data and SURFACE_LINE.search(data)
            restart, _ = derive(restart_settings[0].read_bytes(), part)
            assert SCALAR in restart and PATCH_KEY not in restart
            for retry in (False, True):
                work = base_dir / f'{part}-{retry}'
                work.mkdir()
                with bound(label, part, config):
                    p3.campaign(part, [SELF], retry)['prepare'](work, label, tol2_build.BASE_BUILD, config)
                    p3.verify_generated(work, part, label, retry)
                module = runpy.run_path(str(work / f'run_restart{label}.py'))
                source = module['runner_context']().load_base().retargeted_source()
                compile(source, '<ZR2 restart worker>', 'exec')
                full_source = (work / 'full_controller.py').read_text()
                validator = runpy.run_path(str(work / f'validate_restart{label}.py'))['context']()[2]
                for text in (full_source, source, validator):
                    assert runtime_pins.OLD not in text and text.count(runtime_pins.NEW) == 1
                assert full_source.count(str(runtime_pins.RECORD)) == 2 and runtime_pins.RECORD_NAME in source
                marker = 'config = (SOURCE / "run.cfg").read_text()'
                start = source.index(marker)
                derive_restart = source[start:source.index('FOLDER.mkdir()', start)]
                guard_start = source.index('from pathlib import Path\nexpected_restart', start)
                guard = source[guard_start:source.index('(FOLDER / "run.cfg").write_text(config)', guard_start)]
                scope = {'SOURCE': config.parent}
                target_config = config.parent / 'run.cfg'
                target_config.write_bytes(config.read_bytes())
                exec(compile(derive_restart + guard, '<ZR2 restart derivation>', 'exec'), scope)
                assert scope['config'].encode() == restart
        workflow_self_check(label, base_dir)
    print('GB3 S1/S2 full/restart derivations authenticated offline (patch key absent, surface option on).')
    identity = f1_payloads()
    for name, path in (('SURF1A', SURF1A_REFERENCE), ('PREP1', PREP1_REFERENCE), ('F1', F1_REFERENCE_OLD)):
        older = cut.read(tol2_build.from_base(path))['workflows']['S']['payload_hashes']
        assert older == identity, f'GB3 and {name} S references must hold the same six files'
    for part in PARTS:
        saved = cut.read(tol2_build.from_base(F1_G5 / part / 'case_summary.json'))
        assert saved['status'] == 'passed' and saved['hashes'] == identity, part
        # F1's runs (the GB3 baselines): event 1 reuses proofs on some rank (F1 hits), event 2 passes the FP4 check.
        assert any(row['1'] > 0 for row in saved['proof_reuse'].values()), saved['proof_reuse']
        assert any(row['2'] > 0 for row in saved['proof_reuse'].values()), saved['proof_reuse']
        rule = event1_rule(part, event_seconds(tol2_build.from_base(F1_G5 / part / 'trial1/collection.json'))[0])
        assert rule['fall_seconds'] == 0 and rule['status'] == 'in range', rule  # MEM: equal times are in range
        assert event1_rule(part, rule['prep1_event1_seconds'] + 20)['status'] == 'OPEN for the user'
        assert event1_rule(part, rule['prep1_event1_seconds'] - 20)['status'] == 'OPEN for the user'
    for part in PARTS:
        case = F1_G5 / part / 'trial1' / f'full{BASELINE_BUILD}_run1'
        rows = prep1_rows_report(part, case)
        if rows['this_run'] is not None:
            assert rows['mesh_output_calls_one'] and len(rows['this_run']['mesh_output_mobility_rank0']) == 2, rows
            assert all(value == 0 for ranks in rows['preparation_communication_calls_minus_prep1'].values()
                       for _, value in ranks), 'the F1 run against itself must report zero'
            print(f"GB3 report rows on F1 {part} (against itself): mesh_output mobility_policy rank 0 "
                  f"{[(r['calls'], r['exclusive_seconds']) for r in rows['this_run']['mesh_output_mobility_rank0']]}; "
                  f"preparation communication rows per rank "
                  f"{ {k: len(v) for k, v in rows['this_run']['preparation_communication_calls'].items()} }.")
        else:
            print(f'GB3 report rows: F1 {part} rank streams not on disk (the report will say so).')
    print(f'MEM identity gate: GB3 S reference ({len(identity)} files, = F1 = PREP1 = SURF1A) equals the GB3 S1 / S2 '
          f'runs; event-1 rule checked on the GB3 times (change 0 s: in range; +-20 s: OPEN); GB3 event-1 '
          f'proof_reused > 0 on some rank, event 2 passes FP4.')
    # The schedule gate on committed-run logs: the ZR2 S1 run (ZR1 sequence, no closure) fails on every rank-event; a
    # synthetic QC1 run passes; a misplaced focus round, a missing round, an extra pass and a wrong order fail.
    zr2_case = ZR2 / 'G5/build693/S1/trial1/full693_run1'
    old = schedule(zr2_case)
    assert len([row for row in old['failures'] if 'sequence' in row]) == 12, old['failures'][:2]
    assert all(not any(token.startswith('F') for token in row['sequence']) for row in old['failures'] if 'sequence' in row)
    assert old['frozen_stage_counts'] == [[1], [1]], old['frozen_stage_counts']
    final = 'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=0 root_seconds=1\n'
    count = 'Native3D frozen stages: count=1\n'
    assert frozen_stage_counts(count + final + count + final) == [[1], [1]]
    assert frozen_stage_counts(count + count + final + final) == [[1, 1], []]  # both counts in event 1
    staged = lambda names, stage='0': [(name, None if name[0] == 'P' else stage) for name in names]
    assert schedule_good(staged(SCHEDULE) + staged(SCHEDULE, '1')) == (2, True)
    assert not schedule_good(staged(SCHEDULE) * 2)[1]  # the second run must be stage 1
    mixed = staged(SCHEDULE)
    mixed[10] = ('F0', '1')  # a focus row of another stage inside a stage-0 run
    assert not schedule_good(mixed)[1]
    unstaged = staged(SCHEDULE)
    unstaged[10] = ('F0', 'missing')  # a focus row without its stage field
    assert not schedule_good(unstaged)[1]
    assert schedule_good(schedule_rows([('NATIVE3D_LOCAL_FOCUS', {'rank': '1', 'round': '0'})], 1)) == (0, False)
    assert schedule_rows([('NATIVE3D_LOCAL_FOCUS', {'rank': '1', 'round': '0'})], 1) == [('F0', 'missing')]
    broken = [SCHEDULE[:9] + ['F0'] + SCHEDULE[9:10] + ['F1'] + SCHEDULE[12:],  # a focus round before pass 5
              SCHEDULE[:11] + SCHEDULE[12:],                                 # one focus round missing
              SCHEDULE + ['P6'],                                             # an extra pass
              SCHEDULE[:10] + ['F1', 'F0'] + SCHEDULE[12:],                  # rounds out of order
              [token for token in SCHEDULE if token[0] != 'F'],              # the ZR1 sequence plus pass 6
              SCHEDULE + SCHEDULE[1:]]                                       # a second run without its start row
    for tokens in broken:
        assert not schedule_good(staged(tokens))[1], tokens
    records = [('NATIVE3D_LOCAL_CORE', {'rank': '3', 'stage': '0', 'pass': '1'}) if token == 'C' else
               ('NATIVE3D_LOCAL_PATCH', {'rank': '3', 'pass': token[1]}) if token[0] == 'P' else
               ('NATIVE3D_LOCAL_FOCUS', {'rank': '3', 'stage': '0', 'round': token[1]}) if token[0] == 'F' else
               ('NATIVE3D_LOCAL_SHIFT', {'rank': '3', 'stage': '0', 'direction': {'L': 'lower', 'H': 'higher'}[token]})
               for token in SCHEDULE] + [('NATIVE3D_LOCAL_FOCUS', {'rank': '2', 'round': '0'})]
    assert schedule_good(schedule_rows(records, 3)) == (1, True) and not schedule_good(schedule_rows(records, 2))[1]
    # PORT1A / SURF1A: the new rows do not disturb the schedule parser. A synthetic stream of every rank with the QC1
    # sequence, each focus row carrying long_marked right after pull, and the NATIVE3D_LOCAL_PORT1 and
    # NATIVE3D_LOCAL_SURF1 rows right after the pass-6 patch row (each alone on its line, and also all on the patch
    # row's line): the schedule passes on every rank, and the PORT1A and SURF1A counters are read per event.
    synthetic = port1_synthetic_check()
    print(stream_seal_check())
    # A real QC1 run (build 696, no PORT1 row, focus rows without long_marked): the schedule passes on every rank-event.
    qc1_case = QC1_G5 / 'S1/trial1/full696_run1'
    real = None
    if rows_parser.rank_log(qc1_case, 0).is_file():
        real = schedule(qc1_case)
        assert not real['failures'], real['failures'][:2]
        counters = port1_counters(qc1_case)['events']
        assert all(row['port1_rows'] == 0 and row['focus_rows'] > 0 and row['missing_fields'] == row['focus_rows']
                   for row in counters.values()), counters
    # A real PORT1A run (build 697: PORT1 rows, no SURF1 row): the schedule passes on every rank-event.
    port1a_case = PORT1A_G5 / 'S1/trial1/full697_run1'
    real_port1a = None
    if rows_parser.rank_log(port1a_case, 0).is_file():
        real_port1a = schedule(port1a_case)
        assert not real_port1a['failures'], real_port1a['failures'][:2]
        counters = port1_counters(port1a_case)['events']
        assert all(row['port1_rows'] > 0 for row in counters.values()), counters
        assert all(row['surf1_rows'] == 0 for row in surf1_counters(port1a_case)['events'].values())
    # The QC1 scratch replays of the QC1 staged code: their far-face counters are sealed in the committed
    # QC1/scratch_counters.json (Codex QC1 pass 8, blocker 4); read-only here (a parser self-check of the far-face
    # report, which PORT1A keeps as a report); when the QC1 replay folders are present they are re-derived.
    sealed = json.loads(tol2_build.from_base(QC1 / 'scratch_counters.json').read_text())['replays']
    for label, entry in sealed.items():
        far = entry['counters']
        assert far['rows'] >= 6 and far['far_faces'] >= 1 and far['far_refused'] >= 1, (label, far)
        if (QC1 / f'run_{label}').is_dir():
            assert closure_counters(QC1 / f'run_{label}') == far, label
    assert closure_counters(zr2_case) == {'far_faces': 0, 'far_refused': 0, 'rows': 0}
    # The GB3 scratch replays (BT1 on today's sensor, BC1 on the cyl sensor, of the staged code), when present:
    # report only, printed.
    scratch = {label: {**port1_counters_replay(HERE / f'run_{label}'), **surf1_counters_replay(HERE / f'run_{label}')}
               for label in () if (HERE / f'run_{label}').is_dir()}  # MEM: none (MEM4/S holds the replays)
    with TemporaryDirectory(prefix='mem-far-') as temp:  # two pass-6 records on one line keep their own fields
        base_dir = Path(temp)
        for rank in RANKS:
            stream = base_dir / 'rank_output/1' / f'rank.{rank}' / 'stdout'
            stream.parent.mkdir(parents=True)
            stream.write_text(f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=5 far_refused=1 '
                              f'NATIVE3D_LOCAL_PATCH rank={rank} pass=6 far_faces=0 far_refused=0\n')
        assert closure_counters(base_dir) == {'far_faces': 30, 'far_refused': 6, 'rows': 12}
    counted, bad = fixedstorage_rows(zr2_case)
    assert len(counted) == 6 and all(counted.values()) and not bad, (len(counted), bad[:2])
    with TemporaryDirectory(prefix='mem-storage-') as temp:  # the two pass-2 false passes now fail
        base_dir = Path(temp)
        line = 'NATIVE3D_TIMER_SUMMARY rank=0 root=remesh fixedstorage=4120 NATIVE3D_TIMER_SUMMARY rank=0 fixedstorage=9000'
        for rank in RANKS:
            stream = base_dir / 'rank_output/1' / f'rank.{rank}' / 'stdout'
            stream.parent.mkdir(parents=True)
            stream.write_text(line + '\n')
        assert len(fixedstorage_rows(base_dir)[1]) == 6
        (base_dir / 'rank_output/1/rank.3/stdout').unlink()
        try:
            fixedstorage_rows(base_dir)
            raise AssertionError('five streams must fail')
        except E.FailedCheck:
            pass
    print(f'Schedule gate: ZR2 S1 (no closure) fails on all {len(old["failures"])} rank-events; the synthetic QC1 '
          f'sequence passes, {len(broken)} broken ones fail; with the PORT1A and SURF1A rows the synthetic stream still '
          f'passes ({synthetic}); the QC1 build-696 S1 run passes on every rank-event: '
          f'{"not on disk" if real is None else "yes"}; the PORT1A build-697 S1 run (PORT1 rows, no SURF1 row) passes: '
          f'{"not on disk" if real_port1a is None else "yes"}. fixedstorage gate: ZR2 S1 '
          f'{sum(counted.values())} summary rows in {len(counted)} streams, all {FIXED_STORAGE}.')
    for label, counters in scratch.items():
        print(f'GB3 scratch replay {label} (report): ' + '; '.join(
            f'{key}={value}' for key, value in counters.items()))
    times = time_report(ZR1 / 'G5/build692/S1/trial1/collection.json')
    print('Time report sources authenticated: ' + '; '.join(
        f'{name}: ' + (', '.join(f'{part} {[round(s, 1) for s in row["seconds"]]}' for part, row in entry.items())
                       if 'seconds' not in entry else str([round(s, 1) for s in entry['seconds']]))
        for name, entry in times['references'].items()) + '.')
    assert not (HERE / 'accepted_reference_candidate.json').exists(), 'MEM writes no candidate reference'


def workflow_self_check(label, base_dir):
    """Dry (SURF1A rev 2): the OFF and CORE references authenticate, their DEF1 derivations insert ADAP_NORM= 1.0
    only, neither configuration names the patch key or enables the surface option, and the FP2-P3 generator writes the
    full controller and restart wrapper with this item's bindings (C5 assessor for OFF only, runtime manifest in force,
    restart guard) without starting a solver."""
    payloads = runpy.run_path(str(workflow.PAYLOADS))
    for part, inner in WORKFLOWS.items():
        expected, full, restart_settings, _ = workflow_reference(part, payloads)
        assert len(expected) == 6
        config = base_dir / f'{part}_legacy.cfg'
        record = authenticate_cfg(full, part, config)
        assert record['inserted_lines'] == ['ADAP_NORM= 1.0'], record
        data = config.read_bytes()
        assert PATCH_KEY not in data and not SURFACE_LINE.search(data), part
        restart, inserted = derive(restart_settings[0].read_bytes(), part)
        assert inserted == ['ADAP_NORM= 1.0'] and not SURFACE_LINE.search(restart), part
        for retry in (False, True):
            work = base_dir / f'{part}-{retry}'
            work.mkdir()
            with bound_workflow(label, part, restart_settings), patch.object(p3, 'config_for', lambda mode: config):
                p3.campaign(inner, [SELF], retry)['prepare'](work, label, tol2_build.BASE_BUILD, config)
                p3.verify_generated(work, inner, label, retry)
            full_source = (work / 'full_controller.py').read_text()
            assert ('P3_C5_ASSESS = assess_p6' in full_source) == (part == 'OFF'), work  # the C5 admission
            module = runpy.run_path(str(work / f'run_restart{label}.py'))
            source = module['runner_context']().load_base().retargeted_source()
            compile(source, '<SURF1A OFF/CORE restart worker>', 'exec')
            validator = runpy.run_path(str(work / f'validate_restart{label}.py'))['context']()[2]
            for text in (full_source, source, validator):  # the runtime manifest in force, as for S
                assert runtime_pins.OLD not in text and text.count(runtime_pins.NEW) == 1, work
            assert full_source.count(str(runtime_pins.RECORD)) == 2 and runtime_pins.RECORD_NAME in source, work
            # The restart guard of this workflow: the generated restart configuration (from the full run.cfg) is the
            # DEF1 derivation of the FP2-P3 restart run.cfg (the S self-check pattern).
            marker = 'config = (SOURCE / "run.cfg").read_text()'
            start = source.index(marker)
            derive_restart = source[start:source.index('FOLDER.mkdir()', start)]
            guard_start = source.index('from pathlib import Path\nexpected_restart', start)
            guard = source[guard_start:source.index('(FOLDER / "run.cfg").write_text(config)', guard_start)]
            assert str(restart_settings[0]) in guard, work
            scope = {'SOURCE': config.parent}
            (config.parent / 'run.cfg').write_bytes(config.read_bytes())
            exec(compile(derive_restart + guard, '<SURF1A OFF/CORE restart derivation>', 'exec'), scope)
            assert scope['config'].encode() == restart, part
    print('GB3 OFF / CORE: FP2-P3 references authenticated; legacy derivations and generated controllers / restart '
          'wrappers checked without starting a solver.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    parser.add_argument('part', choices=(*PARTS, *WORKFLOWS, *PART_OF), nargs='?')
    # S workers get `--worker`; the FP2-P3 runner (OFF / CORE, parts C5 / C6) passes `--worker <trial>`.
    parser.add_argument('--worker', type=int, nargs='?', const=1, default=None)
    parser.add_argument('--retry-full', action='store_true')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check(args.label)
    elif not args.part:
        parser.error('choose a workflow')
    elif args.worker is not None and args.part in PART_OF:
        part = PART_OF[args.part]
        payloads = runpy.run_path(str(workflow.PAYLOADS))
        _, _, restart_settings, _ = workflow_reference(part, payloads)
        with bound_workflow(args.label, part, restart_settings) as inner:
            p3.launch_child(args.label, inner, args.worker, args.retry_full)
    elif args.worker is not None and args.part in PARTS:
        with bound(args.label, args.part):
            p3.launch_child(args.label, args.part, 1, args.retry_full)
    elif args.worker is None and args.part in WORKFLOWS:
        assert args.label == tol2_build.LABEL, f'MEM runs G5 on build{tol2_build.LABEL}'
        raise SystemExit({'passed': 0, 'FAILED': 1, 'OPEN': 75}[run_workflow(args.label, args.part)])
    elif args.worker is None and args.part in PARTS:
        assert args.label == tol2_build.LABEL, f'MEM runs G5 on build{tol2_build.LABEL}'
        raise SystemExit({'passed': 0, 'FAILED': 1, 'OPEN': 75}[run(args.label, args.part)])
    else:
        parser.error(f'{args.part}: C5 / C6 only as an OFF / CORE worker')
