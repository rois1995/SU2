#!/usr/bin/env python3
"""SURF1A rev 10: the cyl scratch rule `SCRATCH_CYL_RULE=equal_to_ord1_lab_unless_refusals_differ` (SURF1A_PLAN.md).

Rev 9 (ORD1): the expected cyl mesh is the ORD1 lab replay N/SURF1A/ord1/run_OC1 (rev 8b + the lab form of ORD1, the
same flip code; mesh a667a6c1e267), whose SURF1 rows already carry the rev-8 refusals (remote_gap 8). The branch is
therefore chosen against that run's counts (LAB_BASELINE), not against zero: the same five counts and the same two sums
-> branch `equal` (SC1 = SC2 = EXPECTED_SCRATCH_MESH_CYL); any difference -> branch `report`. `cyl_rule.py lab`
re-derives LAB_BASELINE and the lab mesh from the lab run. The text below (rev 5) describes the counts; its zero
baseline is ZERO_BASELINE, kept for the synthetic self-check cases.

Two changes of build 698 may change the prototype's cyl result: the five refusal codes added after the prototype
(oversize, contact, height, remote_gap, orientation) may refuse some of its 33 cyl flips, and, after the closure-pass
flips of a rank, the ranks exchange their flip cells into the remote set, so a later closure-pass patch screen may
refuse a patch with the PATCH `contact` code where the prototype accepted it. Two sums are taken over the six ranks of
replay SC1: the NATIVE3D_LOCAL_SURF1 refusal counts of the five codes, and the `contact=` field of the closure-pass
(pass 6) NATIVE3D_LOCAL_PATCH rows (prototype SURF1/d1/run_1_cyl_1: 0 on every rank, PROTOTYPE_CLOSURE_PATCH_CONTACT).
Rev 5 (Codex SURF1A pass 4, blocker 4): the PATCH `contact` counter misses the QC1 flip / move rung refusals, so the
SURF1 row's `exchange_contacts` (patch-screen refusals, optimizer path and rungs, that only exchanged rows caused) is
the third sum. All three 0: branch `equal`, SC1 = SC2 = EXPECTED_SCRATCH_MESH_CYL (as before). Otherwise branch
`report`: the cyl mesh is a report (hash, the five counts and the three sums recorded) and the gate is SC1 = SC2. ST1 =
EXPECTED_SCRATCH_MESH_TODAY in all cases (checked by the callers).

A missing or malformed row is malformed, never zero: every rank stream must exist; each SURF1 row must carry exactly the
printed fields with finite non-negative values, a refusal list of known names that reconciles with its counters, and
pair with the closure-pass PORT1 row; its exchange fields must agree across the ranks (check_exchange); each rank must
carry exactly one pass-6 PATCH row (no duplicate pass), COMPLETE as the staged printer writes it (PATCH_FIELDS, in
order, integers except optimizer_seconds; blocker 5); both layouts are checked against the staged printers. Every row is validated before a branch is chosen. Malformed input refuses (exit 2), a failed
gate exits 1. Used by scratch_chain.sh (decision, written into the receipt) and by
release_steps.sh (the same decision re-derived from the replay stdout and the launch record, compared with the receipt).

  cyl_rule.py rule PLAN                                     -> prints the rule, exit 2 when missing or different
  cyl_rule.py decide RUN_DIR M1 M2 EXPECTED_CYL INC INC_SHA -> prints the decision JSON; exit 0 pass, 1 fail, 2 refused
  cyl_rule.py self-check [INC]                              -> synthetic streams (no solver run)
  cyl_rule.py lab [INC]                                     -> rev 9: LAB_BASELINE / LAB_MESH from the ORD1 lab run

Rev 10 (Codex SURF1A pass 9, blocker 2): the shared bound and the height refusals are validated before the branch.
Per closure row, across the six ranks: `bound` is the same on every rank and equals max(G, MAX over the ranks of
`wedge`) (plan 2.2a: D = max(G, the agreed largest wedge)), G = the replay's scalar ADAP_HAUSD (run.cfg); per rank,
`bound` >= `wedge` and >= `drift_max` (`height` refuses every drift above D). A rank without a flip makes only first
flips, whose wedge height is at most its `wedge` <= D, so it cannot refuse `height`; a rank without a flip and without
a long edge at the pass start has no candidate (`tried` = 0).
"""
import hashlib
import json
import math
import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

RULE = 'equal_to_ord1_lab_unless_refusals_differ'
NEW_CODES = ('oversize', 'contact', 'height', 'remote_gap', 'orientation')
RANKS = tuple(range(6))  # run_replay.py launches mpirun -n 6
# The mpirun --timestamp-output stamp (the CL9 parser's PREFIX).
PREFIX = re.compile(r'(?:\w{3} \w{3} +\d{1,2} \d\d:\d\d:\d\d \d{4})?(?:\[\d+,\d+\])?<(?:stdout|stderr)>:')
ROW = 'NATIVE3D_LOCAL_SURF1'
PORT1_ROW = 'NATIVE3D_LOCAL_PORT1'
PORT1_FIELDS = ('rank', 'stage', 'pass', 'split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked',
                'left_refused', 'spoke', 'positivity', 'split_other')  # PrintLocalPort1 (NativeRemeshRun.inc)
CORE_ROW = re.compile(r'NATIVE3D_LOCAL_CORE rank=(\d+) stage=(\d+) pass=(\d+) ')
# The closure pass: PatchPassCount + 1 = 6 (CNativeLocalCore3D.hpp; run_full.py SCHEDULE); PORT1 and SURF1 rows
# are printed only there (options.port1_split = options.surface_flips = options.closure).
CLOSURE_PASS = 6
# PrintLocalPatch (NativeRemeshRun.inc): `NATIVE3D_LOCAL_PATCH rank=R pass=P` and the PrintPatchFields counters (no
# stage field); NATIVE3D_LOCAL_PATCH_ABORT is another tag.
PATCH_ROW = 'NATIVE3D_LOCAL_PATCH'
PATCH_TAG = re.compile(r'NATIVE3D_LOCAL_PATCH(?=\s)')
PROTOTYPE_CLOSURE_PATCH_CONTACT = 0  # SURF1/d1/run_1_cyl_1, rank_output/1/rank.0-5/stdout, pass 6: contact=0 each
# (rev 9) The baselines of the branch: the ORD1 lab replay (the scratch rule) and the rev-5 zero baseline (self-check).
LAB_RUN = Path(__file__).resolve().parent / 'ord1' / 'run_OC1'
LAB_MESH = 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'
LAB_BASELINE = {'counts': {'oversize': 0, 'contact': 0, 'height': 0, 'remote_gap': 8, 'orientation': 0},
                'exchange_contacts_sum': 0, 'closure_patch_contact_sum': 0}
ZERO_BASELINE = {'counts': {code: 0 for code in NEW_CODES}, 'exchange_contacts_sum': 0,
                 'closure_patch_contact_sum': PROTOTYPE_CLOSURE_PATCH_CONTACT}
# PrintLocalSurf1 (NativeRemeshRun.inc) and PrintSurfaceFlipFields (CNativeLocalCore3DSurfaceFlips.inc), in order.
FIELDS = ('rank', 'stage', 'pass', 'sweeps', 'tried', 'flipped', 'refused', 'unresolved_before', 'unresolved_after',
          'long_before', 'long_after', 'cells_before', 'cells_after', 'exchange', 'exchange_sent', 'exchange_rows',
          'exchange_contacts', 'bound', 'wedge', 'drift_max', 'orientation_fans', 'seconds', 'refusals')
# (rev 8) The print-only doubles of the SURF1 row (finite, >= 0): the agreed bound D, this rank's largest wedge of the
# pass start and the largest accepted drift; every other field but `refusals` is an integer.
ROW_DOUBLES = ('bound', 'wedge', 'drift_max', 'seconds')
# The complete closure-pass PATCH row, in order: PrintLocalPatch (rank, pass) and PrintPatchFields
# (CNativeLocalCore3DPatch.cpp) with its closure suffix (debt_accepted, far_faces, far_refused) and its rung suffix
# (flips_tried ... flips_existing), both printed in the closure pass (counts.closure = options.closure, counts.rungs =
# options.surface_rungs, set by PatchRepair::Run). Every field is an integer except PATCH_DOUBLES (finite, >= 0).
PATCH_FIELDS = ('rank', 'pass', 'seeds_off', 'seeds_bad', 'attempts', 'capped', 'memo_skips', 'too_big', 'traces_big',
                'params', 'no_geometry', 'sub_error', 'no_change', 'traces', 'interface', 'removed_fixed', 'memory',
                'long', 'prepare', 'exact', 'contact', 'geometry', 'no_gain', 'worse_bad', 'accepted', 'off_before',
                'off_after', 'bad_before', 'bad_after', 'cells', 'coupled', 'atlas_work', 'optimizer_seconds',
                'debt_accepted', 'far_faces', 'far_refused', 'flips_tried', 'flips_accepted', 'moves_tried',
                'moves_accepted', 'flips_border', 'flips_existing')
PATCH_DOUBLES = ('optimizer_seconds',)  # PatchCounters::optimizer_seconds is the one double
# (Codex SURF1A pass 7) One flip of an n-point rim commits 2 (n - 2) = 2 (m - 1) fresh cells (m = the shell's ring
# cells), refused `memory` above PatchMaximumCells = SU2Native3D::MaximumReplacementCells = 128
# (CNativeLocalCore3DSurfaceFlips.inc, SurfaceFlipSweep::Try; Common/include/adaptation/CNativeCavity3D.hpp). The SURF1
# row does not print m, so the checkable bound is: a rank exports at most 128 cells per flip (the record is unique and
# holds only committed flip slots).
FLIP_MAXIMUM_CELLS = 128


class Refused(Exception):
    """Malformed or missing input: the rule cannot be evaluated."""


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def plan_rule(text):
    """The SCRATCH_CYL_RULE value of the plan; refuses when it is missing or any occurrence differs from RULE."""
    values = re.findall(r'SCRATCH_CYL_RULE=([A-Za-z0-9_]*)', text)
    if not values or any(value != RULE for value in values):
        raise Refused(f'SURF1A_PLAN.md must carry SCRATCH_CYL_RULE={RULE}, found {values}')
    return RULE


def refusal_names(inc_text):
    """The SurfaceFlipRefusalNames array of the staged CNativeLocalCore3DSurfaceFlips.inc (index 0 is `none`)."""
    match = re.search(r'SurfaceFlipRefusalNames\[\]\s*=\s*\{(.*?)\};', inc_text, re.S)
    names = re.findall(r'"([a-z_]+)"', match.group(1)) if match else []
    if not names or names[0] != 'none' or len(set(names)) != len(names) or not set(NEW_CODES) <= set(names):
        raise Refused(f'the staged refusal names are not usable: {names}')
    return names[1:]


def parse_refusals(value, names):
    if value == '-':
        return {}
    counts = {}
    for item in value.split(','):
        name, colon, count = item.partition(':')
        if not colon or name not in names or name in counts or not count.isdigit() or int(count) == 0:
            raise Refused(f'malformed refusal item {item!r}')
        counts[name] = int(count)
    return counts


def parse_fields(text, tag, expected, rank):
    """The `key=value` fields of one tagged record; refuses unless the keys are exactly `expected`, in order."""
    items = [token.partition('=') for token in text[len(tag) + 1:].split()]
    keys = tuple(key for key, _, _ in items)
    if keys != expected or any(not equals for _, equals, _ in items):
        raise Refused(f'rank {rank}: {tag} fields {keys}')
    row = {key: value for key, _, value in items}
    integers = [key for key in expected if key not in ROW_DOUBLES + ('refusals',)]
    if not all(row[key].isdigit() for key in integers):  # digits only: finite, non-negative integers
        raise Refused(f'rank {rank}: malformed {tag} counters {row}')
    row.update({key: int(row[key]) for key in integers})
    if row['rank'] != rank:
        raise Refused(f'rank {rank}: a {tag} row of rank {row["rank"]}')
    return row


def parse_row(line, rank, names):
    """One SURF1 row; refuses unless it carries exactly FIELDS, its own rank, finite non-negative values, refusals of
    known names that add up to `refused`, and tried = flipped + refused (the sweep refuses each edge at most once per
    call: refused = refused.size(), so the two must reconcile)."""
    text = PREFIX.sub('', line, count=1).rstrip('\n')
    if not text.startswith(ROW + ' '):
        raise Refused(f'rank {rank}: a {ROW} line is not a row: {line.strip()!r}')
    row = parse_fields(text, ROW, FIELDS, rank)
    for key in ROW_DOUBLES:
        try:
            value = float(row[key])
        except ValueError:
            raise Refused(f'rank {rank}: malformed {key} {row[key]!r}') from None
        if not math.isfinite(value) or value < 0:
            raise Refused(f'rank {rank}: {key} {row[key]!r} is not finite and non-negative')
    row['refusals'] = parse_refusals(row['refusals'], names)
    if sum(row['refusals'].values()) != row['refused'] or row['tried'] != row['flipped'] + row['refused']:
        raise Refused(f'rank {rank}: counts do not reconcile (tried {row["tried"]}, flipped {row["flipped"]}, '
                      f'refused {row["refused"]}, refusals {row["refusals"]})')
    check_rank_bound(row, rank)
    return row


def check_rank_bound(row, rank):
    """(Rev 10, Codex SURF1A pass 9) The rank-local facts of the bound D (plan 2.2a): D >= this rank's largest pass-start
    wedge and >= every accepted drift; without a flip on this rank every trial is a first flip (wedge height <= `wedge`
    <= D), so no `height` refusal; without a flip and without a long edge at the pass start, no trial at all."""
    bound, wedge, drift = (float(row[key]) for key in ('bound', 'wedge', 'drift_max'))
    if bound < wedge or bound < drift:
        raise Refused(f'rank {rank}: bound={row["bound"]} below wedge={row["wedge"]} or drift_max={row["drift_max"]}')
    if row['flipped'] == 0 and row['refusals'].get('height', 0):
        raise Refused(f'rank {rank}: height={row["refusals"]["height"]} on a rank without a flip (a first flip passes '
                      f'the bound)')
    # (Codex SURF1A pass 10) Every trial and every refusal needs a candidate: a sweep counts only when its candidate
    # list is not empty (`sweeps`), and the first candidates are long edges of the pass start (`long_before`), which
    # every later (chained) candidate needs a flip of. So `long_before` = 0 or `sweeps` = 0 means no trial, whatever
    # `flipped` says.
    if (row['long_before'] == 0 or row['sweeps'] == 0) and (row['tried'] or row['flipped'] or row['refused']):
        raise Refused(f'rank {rank}: tried={row["tried"]} flipped={row["flipped"]} refused={row["refused"]} with '
                      f'long_before={row["long_before"]} sweeps={row["sweeps"]}')


def parse_port1(line, rank):
    text = PREFIX.sub('', line, count=1).rstrip('\n')
    if not text.startswith(PORT1_ROW + ' '):
        raise Refused(f'rank {rank}: a {PORT1_ROW} line is not a row: {line.strip()!r}')
    return parse_fields(text, PORT1_ROW, PORT1_FIELDS, rank)


def printer_fields(source, function):
    """The `name=` fields one C++ printer writes, in order (the text between `void <function>(` and its closing
    brace at column 0)."""
    start = source.index(f'void {function}(')
    body = source[start:source.index('\n}\n', start)]
    return tuple(re.findall(r'" (\w+)="', body))


def check_printers(staged_dir):
    """The row layouts this rule parses are the staged printers' layouts (refuses otherwise)."""
    patch = printer_fields((Path(staged_dir) / 'CNativeLocalCore3DPatch.cpp').read_text(), 'PrintPatchFields')
    flips = printer_fields((Path(staged_dir) / 'CNativeLocalCore3DSurfaceFlips.inc').read_text(),
                           'PrintSurfaceFlipFields')
    if ('rank', 'pass') + patch != PATCH_FIELDS or ('rank', 'stage', 'pass') + flips != FIELDS:
        raise Refused(f'the staged printers changed: PATCH {patch}, SURF1 {flips}')


def parse_patch(line, rank):
    """One PATCH row as (pass, closure counters or None). Every row starts `rank=R pass=P` (integers, its own rank). The
    closure-pass row must be COMPLETE (Codex SURF1A pass 4, blocker 5): exactly PATCH_FIELDS, in order, each once,
    integers except PATCH_DOUBLES (finite, non-negative), nothing after the last field; only then is its contact
    count returned. Rows of other passes return None (they only take part in the duplicate check). (Codex SURF1A pass
    7) The closure row returns contact, attempts, flips_tried and moves_tried; `contact` is at most `attempts` (only
    the optimizer patch, PatchRepair::Repair, counts a refusal, once per attempt; the rungs do not count)."""
    text = PREFIX.sub('', line, count=1).rstrip('\n')
    if not text.startswith(PATCH_ROW + ' '):
        raise Refused(f'rank {rank}: a {PATCH_ROW} line is not a row: {line.strip()!r}')
    items = [token.partition('=') for token in text[len(PATCH_ROW) + 1:].split()]
    keys = tuple(key for key, _, _ in items)
    row = {key: value for key, _, value in items}
    if keys[:2] != ('rank', 'pass') or not (row['rank'].isdigit() and row['pass'].isdigit()) \
            or int(row['rank']) != rank:
        raise Refused(f'rank {rank}: malformed {PATCH_ROW} rank / pass {keys[:2]} {row.get("rank")} {row.get("pass")}')
    if int(row['pass']) != CLOSURE_PASS:
        return int(row['pass']), None
    if keys != PATCH_FIELDS or any(not equals for _, equals, _ in items):
        raise Refused(f'rank {rank}: the closure {PATCH_ROW} row is not complete: {len(keys)} fields, '
                      f'first difference at {next((k for k, (a, b) in enumerate(zip(keys, PATCH_FIELDS)) if a != b), min(len(keys), len(PATCH_FIELDS)))}')
    for key in PATCH_FIELDS:
        if key in PATCH_DOUBLES:
            try:
                value = float(row[key])
            except ValueError:
                raise Refused(f'rank {rank}: {PATCH_ROW} {key}={row[key]!r} is not a number') from None
            if not math.isfinite(value) or value < 0:
                raise Refused(f'rank {rank}: {PATCH_ROW} {key}={row[key]!r} is not finite and non-negative')
        elif not row[key].isdigit():
            raise Refused(f'rank {rank}: {PATCH_ROW} {key}={row[key]!r} is not a non-negative integer')
    counters = {key: int(row[key]) for key in ('contact', 'attempts', 'flips_tried', 'moves_tried')}
    if counters['contact'] > counters['attempts']:
        raise Refused(f'rank {rank}: closure {PATCH_ROW} contact={counters["contact"]} above '
                      f'attempts={counters["attempts"]}')
    return CLOSURE_PASS, counters


def rank_rows(path, rank, names):
    """The SURF1 rows of one rank stream, after the structure check: exactly one SURF1 row for each PORT1 row (same
    rank, stage and pass) and none other, no duplicate, every pair in the closure pass (CLOSURE_PASS, and the last
    NATIVE3D_LOCAL_CORE pass of its stage on this rank), and at least one pair (a missing row is malformed)."""
    text = path.read_text(errors='replace')
    last_core = {}
    for match in CORE_ROW.finditer(text):
        if int(match.group(1)) == rank:
            stage, number = int(match.group(2)), int(match.group(3))
            last_core[stage] = max(last_core.get(stage, 0), number)
    surf1, port1, patch = {}, set(), {}
    for line in text.splitlines():
        if PATCH_TAG.search(line):
            number, contact = parse_patch(line, rank)
            if number in patch:
                raise Refused(f'rank {rank}: duplicate {PATCH_ROW} row for pass {number}')
            patch[number] = contact
        elif PORT1_ROW in line:
            row = parse_port1(line, rank)
            key = (row['stage'], row['pass'])
            if key in port1:
                raise Refused(f'rank {rank}: duplicate {PORT1_ROW} row for stage/pass {key}')
            port1.add(key)
        elif ROW in line:
            row = parse_row(line, rank, names)
            key = (row['stage'], row['pass'])
            if key in surf1:
                raise Refused(f'rank {rank}: duplicate {ROW} row for stage/pass {key}')
            surf1[key] = row
    if not port1 or set(surf1) != port1:
        raise Refused(f'rank {rank}: {ROW} rows {sorted(surf1)} do not match the closure {PORT1_ROW} rows '
                      f'{sorted(port1)} (missing counts as malformed, never as zero)')
    for stage, number in port1:
        if number != CLOSURE_PASS or last_core.get(stage) != number:
            raise Refused(f'rank {rank}: stage {stage} pass {number} is not the closure pass (expected {CLOSURE_PASS},'
                          f' last core pass {last_core.get(stage)})')
    if CLOSURE_PASS not in patch:
        raise Refused(f'rank {rank}: no closure-pass {PATCH_ROW} row (missing counts as malformed, never as zero)')
    return [surf1[key] for key in sorted(surf1)], patch[CLOSURE_PASS]


def check_exchange(validated, screens):
    """The flip-cell exchange fields of the closure pass, across the six ranks (per stage and pass): every rank has a
    row; `exchange` is the same on all ranks and 0 or 1 (2 = failed cannot appear in a completed run); it is 1 exactly
    when some rank flipped; `exchange_sent` is 0 when it is 0; each rank's `exchange_rows` is the other ranks'
    `exchange_sent` sum; (Codex SURF1A pass 5, blocker 4; pass 6, blocker 2) a rank sends rows exactly when it flipped
    (every flip leaves a live cell; a rank without flips has nothing to send), and a rank that received no rows reports
    no exchange-only contact. (Codex SURF1A pass 7) A rank exports at most FLIP_MAXIMUM_CELLS cells per flip, and its
    `exchange_contacts` (one at most per shared patch screen) are at most `screens[rank]`, the screens of its closure
    PATCH row: attempts + flips_tried + moves_tried (the optimizer patch screens once per attempt at most, each rung
    trial once; the flip sweep's own screen does not count). Returns the per-rank and summed
    `exchange_contacts` (refusals that only exchanged rows caused)."""
    keyed = {rank: {(row['stage'], row['pass']): row for row in rows} for rank, rows in validated.items()}
    keys = set(keyed[RANKS[0]])
    if any(set(rows) != keys for rows in keyed.values()):
        raise Refused(f'the ranks have different closure rows: { {rank: sorted(rows) for rank, rows in keyed.items()} }')
    contacts = {str(rank): 0 for rank in RANKS}
    for key in sorted(keys):
        rows = {rank: keyed[rank][key] for rank in RANKS}
        modes = {row['exchange'] for row in rows.values()}
        flipped = sum(row['flipped'] for row in rows.values())
        sent = sum(row['exchange_sent'] for row in rows.values())
        if len(modes) != 1 or not modes <= {0, 1}:
            raise Refused(f'stage/pass {key}: exchange values {sorted(modes)} (one value, 0 or 1)')
        mode = modes.pop()
        if mode != (1 if flipped > 0 else 0):
            raise Refused(f'stage/pass {key}: exchange={mode} with {flipped} flips')
        if mode == 0 and sent:
            raise Refused(f'stage/pass {key}: exchange_sent={sent} without an exchange')
        for rank, row in rows.items():
            if row['exchange_rows'] != sent - row['exchange_sent']:
                raise Refused(f'rank {rank} stage/pass {key}: exchange_rows={row["exchange_rows"]}, the other ranks '
                              f'sent {sent - row["exchange_sent"]}')
            if (row['flipped'] > 0) != (row['exchange_sent'] > 0):  # (Codex SURF1A pass 6, blocker 2) both ways
                raise Refused(f'rank {rank} stage/pass {key}: flipped={row["flipped"]} but exchange_sent='
                              f'{row["exchange_sent"]} (a rank sends rows exactly when it flipped)')
            if row['exchange_sent'] > FLIP_MAXIMUM_CELLS * row['flipped']:  # (Codex SURF1A pass 7)
                raise Refused(f'rank {rank} stage/pass {key}: exchange_sent={row["exchange_sent"]} above '
                              f'{FLIP_MAXIMUM_CELLS} cells per flip ({row["flipped"]} flips)')
            if row['exchange_contacts'] > 0 and row['exchange_rows'] == 0:
                raise Refused(f'rank {rank} stage/pass {key}: exchange_contacts={row["exchange_contacts"]} without a '
                              f'received exchange row')
            contacts[str(rank)] += row['exchange_contacts']
    for rank in RANKS:  # (Codex SURF1A pass 7) the contacts need shared patch screens of the closure pass
        if contacts[str(rank)] > screens[rank]:
            raise Refused(f'rank {rank}: exchange_contacts={contacts[str(rank)]} above the {screens[rank]} closure '
                          f'patch screens (attempts + flips_tried + moves_tried)')
    return {'exchange_contacts': contacts, 'exchange_contacts_sum': sum(contacts.values())}


def replay_tolerance(run_dir):
    """G of the replay: its scalar ADAP_HAUSD (run.cfg); refuses when missing, repeated, a marker list or not a finite
    positive number (the cyl replays use the scalar 1E-4)."""
    values = re.findall(r'^\s*ADAP_HAUSD\s*=\s*(.*?)\s*$', (Path(run_dir) / 'run.cfg').read_text(), re.M)
    if len(values) != 1 or '(' in values[0]:
        raise Refused(f'{run_dir}/run.cfg: ADAP_HAUSD {values} is not one scalar')
    try:
        tolerance = float(values[0])
    except ValueError:
        raise Refused(f'{run_dir}/run.cfg: ADAP_HAUSD {values[0]!r} is not a number') from None
    if not math.isfinite(tolerance) or tolerance <= 0:
        raise Refused(f'{run_dir}/run.cfg: ADAP_HAUSD {values[0]!r} is not finite and positive')
    return tolerance


def check_bound(validated, tolerance):
    """(Rev 10, Codex SURF1A pass 9) The shared bound of each closure row: the same `bound` text on all six ranks, equal
    to max(G, MAX over the ranks of `wedge`) (the agreed MAX of exact doubles, printed by one printer, so equal values
    print equal text), hence >= G."""
    keyed = {rank: {(row['stage'], row['pass']): row for row in rows} for rank, rows in validated.items()}
    for key in sorted(keyed[RANKS[0]]):
        rows = {rank: keyed[rank][key] for rank in RANKS}
        bounds = {row['bound'] for row in rows.values()}
        if len(bounds) != 1:
            raise Refused(f'stage/pass {key}: the ranks print different bounds {sorted(bounds)}')
        bound = float(bounds.pop())
        agreed = max([tolerance] + [float(row['wedge']) for row in rows.values()])
        if bound != agreed:
            raise Refused(f'stage/pass {key}: bound={bound} is not max(G={tolerance}, largest wedge) = {agreed}')


def new_refusals(run_dir, names):
    """The four new refusal counts summed over the six rank streams of one replay, with the stream digests. Every row
    of every rank is validated before any count is used (the branch is selected only from validated rows)."""
    run_dir = Path(run_dir)
    launch = json.loads((run_dir / 'launch.json').read_text())
    argv = launch.get('argv', [])
    mpi = argv[argv.index('mpirun'):] if 'mpirun' in argv else []  # `nice -n 19` comes before mpirun
    if launch.get('returncode') != 0 or '-n' not in mpi or mpi[mpi.index('-n') + 1:][:1] != [str(len(RANKS))]:
        raise Refused(f'{run_dir}/launch.json: not a finished six-rank launch')
    found = sorted(path.parent.name for path in (run_dir / 'rank_output' / '1').glob('rank.*/stdout'))
    if found != sorted(f'rank.{rank}' for rank in RANKS):
        raise Refused(f'{run_dir}: rank streams {found}')
    validated, contact, screens, streams = {}, {}, {}, {}
    for rank in RANKS:
        path = run_dir / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
        streams[str(rank)] = sha(path)
        validated[rank], closure = rank_rows(path, rank, names)
        contact[str(rank)] = closure['contact']
        screens[rank] = closure['attempts'] + closure['flips_tried'] + closure['moves_tried']
    exchange = check_exchange(validated, screens)
    check_bound(validated, replay_tolerance(run_dir))
    counts = {code: sum(row['refusals'].get(code, 0) for rows in validated.values() for row in rows)
              for code in NEW_CODES}
    return {'counts': counts, 'sum': sum(counts.values()), **exchange, 'closure_patch_contact': contact,
            'closure_patch_contact_sum': sum(contact.values()),
            'prototype_closure_patch_contact': PROTOTYPE_CLOSURE_PATCH_CONTACT,
            'rows_per_rank': {str(rank): len(rows) for rank, rows in validated.items()},
            'passes': sorted({row['pass'] for rows in validated.values() for row in rows}),
            'stream_sha256': streams, 'launch_sha256': sha(run_dir / 'launch.json')}


def differs(measured, baseline):
    """True when the five refusal counts or the two sums of a replay differ from the baseline's."""
    return (measured['counts'] != baseline['counts'] or
            measured['exchange_contacts_sum'] != baseline['exchange_contacts_sum'] or
            measured['closure_patch_contact_sum'] != baseline['closure_patch_contact_sum'])


def decide(run_dir, mesh_1, mesh_2, expected_cyl, inc, inc_sha, baseline=LAB_BASELINE):
    """The rule's decision for SC1 (run_dir) and the meshes of SC1 / SC2: branch, counts and the gate."""
    if sha(inc) != inc_sha:
        raise Refused(f'{inc} is not the pinned staged file')
    if not all(re.fullmatch(r'[0-9a-f]{64}', value) for value in (mesh_1, mesh_2, expected_cyl)):
        raise Refused('a mesh digest is malformed')
    check_printers(Path(inc).parent)
    measured = new_refusals(run_dir, refusal_names(Path(inc).read_text()))
    branch = 'report' if differs(measured, baseline) else 'equal'
    passed = mesh_1 == mesh_2 and (branch == 'report' or mesh_1 == expected_cyl)
    return {'rule': RULE, 'branch': branch, 'passed': passed, 'replay': Path(run_dir).name, **measured,
            'baseline': baseline,
            'mesh_cyl_sha256': mesh_1, 'mesh_sc2_sha256': mesh_2, 'expected_mesh_cyl_sha256': expected_cyl,
            'staged_inc_sha256': inc_sha}


def self_check(inc):
    """Synthetic six-rank SC1 streams (core passes 1-6, the closure PORT1 row, then the SURF1 row, stamped as mpirun
    writes them): zero new refusals -> equal; a new refusal -> report; the refused inputs (Codex SURF1A pass 3,
    blocker 5: rows that do not pair with a closure PORT1 row, duplicates, non-finite or negative values, counts that
    do not reconcile, the parsed example row of that finding)."""
    names = refusal_names(Path(inc).read_text())
    stamp = 'Sun Dec  6 23:00:00 2026<stdout>:'
    expected, other = 'a' * 64, 'b' * 64

    def surf1(rank, refusals='-', flipped=4, tried=None, refused=None, seconds='0.25', pass_=CLOSURE_PASS, extra='',
              exchange=1, sent=2, rows=10, contacts=0, long_before=7, bound='0.0006', wedge='0.0006', drift='0.0004',
              sweeps=2):
        """Defaults: every rank flips 4 and sends 2 exchange rows, so each receives 10 (consistent)."""
        if refused is None:  # a well-formed list: `refused` is its sum
            refused = 0 if refusals == '-' else sum(int(item.split(':')[1]) for item in refusals.split(','))
        tried = flipped + refused if tried is None else tried
        return (f'{stamp}{ROW} rank={rank} stage=0 pass={pass_} sweeps={sweeps} tried={tried} flipped={flipped} '
                f'refused={refused} unresolved_before=9 unresolved_after=3 long_before={long_before} long_after=3 '
                f'cells_before=100 cells_after=100 exchange={exchange} exchange_sent={sent} exchange_rows={rows} '
                f'exchange_contacts={contacts} bound={bound} wedge={wedge} drift_max={drift} orientation_fans=0 '
                f'seconds={seconds} refusals={refusals}{extra}')

    def quiet(rank, **options):  # no rank flips: no exchange
        return surf1(rank, flipped=0, exchange=0, sent=0, rows=0, **options)

    def port1(rank, pass_=CLOSURE_PASS):
        return (f'{stamp}{PORT1_ROW} rank={rank} stage=0 pass={pass_} split_tried=3 split_done=2 left_physical=0 '
                f'left_border=0 left_blocked=1 left_refused=0 spoke=0 positivity=0 split_other=0')

    def stream(rank, rows, core_last=CLOSURE_PASS, port1_pass=CLOSURE_PASS, patch_of=None):
        lines = [f'{stamp}NATIVE3D_LOCAL_CORE rank={rank} stage=0 pass={k} applicable=1 cells_in=1'
                 for k in range(1, core_last + 1)]
        patches = patch_of(rank) if patch_of else [patch(rank, k) for k in range(1, CLOSURE_PASS + 1)]
        return lines + patches + [f'{stamp}NATIVE3D_LOCAL_PATCH_ABORT rank={rank} pass=6 reason=x'] + \
            [port1(rank, port1_pass)] + rows

    def patch(rank, pass_, contact='0', extra='', values=None, drop=()):
        """A complete PrintPatchFields row (closure and rung suffixes); `values` overrides fields, `drop` omits them."""
        fields = {key: '0' for key in PATCH_FIELDS[2:]}
        fields.update(attempts='3', accepted='2', atlas_work='123456', optimizer_seconds='0.5', contact=contact)
        fields.update(values or {})
        body = ' '.join(f'{key}={value}' for key, value in fields.items() if key not in drop)
        return f'{stamp}{PATCH_ROW} rank={rank} pass={pass_} {body}{extra}'

    def run(rows_of, mesh_1=expected, mesh_2=expected, exit_code=False, baseline=ZERO_BASELINE, **stream_options):
        with TemporaryDirectory(prefix='surf1a-cyl-') as temp:
            case = Path(temp)
            (case / 'launch.json').write_text(json.dumps({'argv': ['nice', '-n', '19', 'mpirun', '-n', '6'],
                                                          'returncode': 0}))
            (case / 'run.cfg').write_text('ADAP_HAUSD= 1E-4\n')  # (rev 10) G of the synthetic replay
            for rank in RANKS:
                folder = case / 'rank_output' / '1' / f'rank.{rank}'
                folder.mkdir(parents=True)
                (folder / 'stdout').write_text('\n'.join(stream(rank, rows_of(rank), **stream_options)) + '\n')
            fake_inc = case / 'CNativeLocalCore3DSurfaceFlips.inc'
            fake_inc.write_bytes(Path(inc).read_bytes())
            patch_source = Path(inc).parent / 'CNativeLocalCore3DPatch.cpp'
            (case / patch_source.name).write_bytes(patch_source.read_bytes())
            if exit_code:  # the command line, as scratch_chain.sh calls it
                return subprocess.run([sys.executable, '-B', str(Path(__file__).resolve()), 'decide', str(case), mesh_1,
                                       mesh_2, expected, str(fake_inc), sha(fake_inc)],
                                      capture_output=True, text=True).returncode
            try:
                return decide(case, mesh_1, mesh_2, expected, fake_inc, sha(fake_inc), baseline)
            except Refused as error:
                return f'refused: {error}'

    zero = run(lambda rank: [surf1(rank, 'bad:1,far:2' if rank == 1 else '-')])
    assert isinstance(zero, dict) and zero['branch'] == 'equal' and zero['passed'] and zero['sum'] == 0, zero
    assert run(lambda rank: [surf1(rank)], mesh_1=other, mesh_2=other)['passed'] is False  # equal: the expected mesh
    some = run(lambda rank: [surf1(rank, 'oversize:2,contact:1' if rank == 3 else 'remote_gap:4' if rank == 5 else '-')],
               mesh_1=other, mesh_2=other)
    assert isinstance(some, dict) and some['branch'] == 'report' and some['passed'] and some['counts'] == {
        'oversize': 2, 'contact': 1, 'height': 0, 'remote_gap': 4, 'orientation': 0}, some
    assert run(lambda rank: [surf1(rank, 'height:1')], mesh_1=other, mesh_2=expected)['passed'] is False  # SC1 = SC2
    assert some['closure_patch_contact_sum'] == 0 and zero['closure_patch_contact_sum'] == 0, (some, zero)
    oriented = run(lambda rank: [surf1(rank, 'orientation:2' if rank == 0 else '-')], mesh_1=other, mesh_2=other)
    assert oriented['branch'] == 'report' and oriented['passed'] and oriented['counts']['orientation'] == 2, oriented
    closure_6 = lambda contact: (lambda rank: [patch(rank, k, contact if (k == 6 and rank == 4) else '0')
                                               for k in range(1, 7)])
    contacted = run(lambda rank: [surf1(rank)], mesh_1=other, mesh_2=other, patch_of=closure_6('3'))
    assert contacted['branch'] == 'report' and contacted['passed'] and contacted['sum'] == 0 and \
        contacted['closure_patch_contact_sum'] == 3 and contacted['closure_patch_contact']['4'] == 3, contacted
    earlier = run(lambda rank: [surf1(rank)], patch_of=lambda rank: [patch(rank, k, '5' if k == 2 else '0')
                                                                       for k in range(1, 7)])
    assert earlier['branch'] == 'equal' and earlier['passed'], earlier  # only the closure pass counts
    still = run(lambda rank: [quiet(rank)])
    assert still['branch'] == 'equal' and still['passed'] and still['exchange_contacts_sum'] == 0, still
    caused = run(lambda rank: [surf1(rank, contacts=2 if rank == 1 else 0)], mesh_1=other, mesh_2=other)
    assert caused['branch'] == 'report' and caused['passed'] and caused['sum'] == 0 and \
        caused['closure_patch_contact_sum'] == 0 and caused['exchange_contacts_sum'] == 2, caused
    sender = run(lambda rank: [surf1(rank, sent=3, rows=0) if rank == 0 else
                               surf1(rank, flipped=0, sent=0, rows=3, contacts=1 if rank == 5 else 0)],
                 mesh_1=other, mesh_2=other)  # a receiving rank may report an exchange-only contact
    assert sender['branch'] == 'report' and sender['passed'] and sender['exchange_contacts_sum'] == 1, sender
    uneven = run(lambda rank: [surf1(rank, sent=3 if rank == 0 else 2, rows=10 if rank == 0 else 11)])
    assert uneven['branch'] == 'equal' and uneven['passed'], uneven  # rows = the others' sum, per rank
    cut = lambda rank: [patch(rank, k) for k in range(1, 6)] + (
        [f'{stamp}{PATCH_ROW} rank={rank} pass=6 ' + ' '.join(
            f'{key}=0' for key in PATCH_FIELDS[2:PATCH_FIELDS.index('contact')]) + ' contact=1'] if rank == 2
        else [patch(rank, 6)])
    assert run(lambda rank: [surf1(rank)], mesh_1=other, mesh_2=other, exit_code=True, patch_of=cut) == 2
    assert run(lambda rank: [surf1(rank)], exit_code=True) == 0  # the same command line passes a complete stream
    bad = lambda rank, row: [row] if rank == 2 else [surf1(rank)]
    refused = {
        'missing row': run(lambda rank: [] if rank == 4 else [surf1(rank)]),
        'bad count': run(lambda rank: bad(rank, surf1(rank, 'oversize:x', refused=1))),
        'unknown name': run(lambda rank: bad(rank, surf1(rank, 'unknown:1'))),
        'repeated name': run(lambda rank: bad(rank, surf1(rank, 'oversize:1,oversize:1'))),
        'empty list': run(lambda rank: bad(rank, surf1(rank, '', refused=0))),
        'cut row': run(lambda rank: bad(rank, f'{ROW} rank={rank} stage=0 pass=6 sweeps=1')),
        'duplicate row': run(lambda rank: [surf1(rank)] * (2 if rank == 0 else 1)),
        'not closure pass': run(lambda rank: bad(rank, surf1(rank, pass_=2))),
        'extra pass-2 row': run(lambda rank: [surf1(rank)] + ([surf1(rank, 'height:1', pass_=2)] if rank == 1 else [])),
        'nan seconds': run(lambda rank: bad(rank, surf1(rank, seconds='nan'))),
        'inf seconds': run(lambda rank: bad(rank, surf1(rank, seconds='inf'))),
        'negative seconds': run(lambda rank: bad(rank, surf1(rank, seconds='-0.5'))),
        'nan bound (rev 8)': run(lambda rank: bad(rank, surf1(rank).replace(' bound=0.0006', ' bound=nan'))),
        'negative wedge (rev 8)': run(lambda rank: bad(rank, surf1(rank).replace(' wedge=0.0006', ' wedge=-1'))),
        'non-integer orientation_fans (rev 8)': run(lambda rank: bad(rank, surf1(rank).replace(
            ' orientation_fans=0', ' orientation_fans=0.5'))),
        'negative counter': run(lambda rank: bad(rank, surf1(rank, flipped=-1, tried=0))),
        'refused != refusals': run(lambda rank: bad(rank, surf1(rank, 'height:1', refused=0, tried=4))),
        'tried != flipped + refused': run(lambda rank: bad(rank, surf1(rank, 'height:1', tried=9))),
        'Codex pass 3 example': run(lambda rank: bad(rank, surf1(rank, 'height:1', flipped=0, tried=0, refused=0,
                                                                   seconds='nan', pass_=2))),
        'Codex example, finite seconds': run(lambda rank: bad(rank, surf1(rank, 'height:1', flipped=0, tried=0,
                                                                            refused=0, pass_=2))),
        'closure PORT1 not last core pass': run(lambda rank: [surf1(rank)], core_last=7),
        'PORT1 outside the closure pass': run(lambda rank: [surf1(rank, pass_=5)], port1_pass=5, core_last=5),
        'extra field': run(lambda rank: bad(rank, surf1(rank, extra=' more=1'))),
        'PATCH cut after contact=1': run(lambda rank: [surf1(rank)], mesh_1=other, mesh_2=other, patch_of=cut),
        'PATCH missing trailing field': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, drop=('flips_existing',) if (k == 6 and rank == 1) else ()) for k in range(1, 7)]),
        'PATCH extra field': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, extra=' more=1' if (k == 6 and rank == 1) else '') for k in range(1, 7)]),
        'PATCH optimizer_seconds nan': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, values={'optimizer_seconds': 'nan'} if (k == 6 and rank == 0) else None)
            for k in range(1, 7)]),
        'PATCH non-integer counter': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, values={'accepted': '1.5'} if (k == 6 and rank == 0) else None) for k in range(1, 7)]),
        'PATCH fields reordered': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, drop=('geometry',) if k == 6 else (), extra=' geometry=0' if k == 6 else '')
            for k in range(1, 7)]),
        'exchange differs across ranks': run(lambda rank: [surf1(rank, exchange=0 if rank == 3 else 1)]),
        'exchange 2 (failed)': run(lambda rank: [surf1(rank, exchange=2)]),
        'exchange 1 without flips': run(lambda rank: [surf1(rank, flipped=0, exchange=1, sent=0, rows=0)]),
        'exchange 0 with flips': run(lambda rank: [surf1(rank, exchange=0, sent=0, rows=0)]),
        'exchange_rows not the others sent': run(lambda rank: [surf1(rank, rows=11 if rank == 5 else 10)]),
        'exchange_sent without exchange': run(lambda rank: [quiet(rank) if rank else
                                                            surf1(rank, flipped=0, exchange=0, sent=1, rows=0)]),
        'Codex pass 5: contacts, no flips, no rows': run(lambda rank: [quiet(rank, contacts=1 if rank == 2 else 0)]),
        'flipped without exchange_sent': run(lambda rank: [surf1(rank, sent=0 if rank == 4 else 2,
                                                                 rows=10 if rank == 4 else 8)]),
        # only rank 0 flips and sends 3 rows: it receives none, the others receive 3 each
        'contacts on a rank with no rows': run(lambda rank: [
            surf1(rank, sent=3, rows=0, contacts=1) if rank == 0 else surf1(rank, flipped=0, sent=0, rows=3)]),
        # Codex pass 6: rank 1 sends a row without a flip; receive totals reconcile (sent 3: rows 1, 2, 3, 3, 3, 3)
        'Codex pass 6: sent without a flip': run(lambda rank: [
            surf1(rank, flipped=1, sent=2, rows=1, contacts=1) if rank == 0 else
            surf1(rank, flipped=0, sent=1, rows=2) if rank == 1 else surf1(rank, flipped=0, sent=0, rows=3)],
            mesh_1=other, mesh_2=other),
        'exchange field missing': run(lambda rank: [surf1(rank).replace(' exchange_contacts=0', '')]),
        'PATCH row missing': run(lambda rank: [surf1(rank)],
                                 patch_of=lambda rank: [patch(rank, k) for k in range(1, 6 if rank == 3 else 7)]),
        'PATCH row duplicated': run(lambda rank: [surf1(rank)],
                                    patch_of=lambda rank: [patch(rank, k) for k in range(1, 7)] + [patch(rank, 6)]),
        'PATCH contact non-integer': run(lambda rank: [surf1(rank)], patch_of=closure_6('x')),
        'PATCH contact negative': run(lambda rank: [surf1(rank)], patch_of=closure_6('-1')),
        'PATCH contact twice': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank, k, extra=' contact=0' if k == 6 else '') for k in range(1, 7)]),
        'PATCH row of another rank': run(lambda rank: [surf1(rank)], patch_of=lambda rank: [
            patch(rank if k < 6 else (rank + 1) % 6, k) for k in range(1, 7)]),
        # Codex pass 7, case 1: one flip exports 129 cells (above the 128-cell fan cap); receive totals reconcile
        'Codex pass 7: 129 cells from one flip': run(lambda rank: [
            surf1(rank, flipped=1, sent=129, rows=0) if rank == 0 else surf1(rank, flipped=0, sent=0, rows=129)],
            mesh_1=other, mesh_2=other),
        # Codex pass 7, case 2: one flip exports two cells; rank 5 reports an exchange-only contact with no patch
        # attempt and no flip or move trial in its closure PATCH row
        'Codex pass 7: contact without a screen': run(lambda rank: [
            surf1(rank, flipped=1, sent=2, rows=0) if rank == 0 else
            surf1(rank, flipped=0, sent=0, rows=2, contacts=1 if rank == 5 else 0)],
            mesh_1=other, mesh_2=other, patch_of=lambda rank: [
                patch(rank, k, values={'attempts': '0', 'accepted': '0'} if (k == 6 and rank == 5) else None)
                for k in range(1, 7)]),
        # Codex pass 7, case 3: a complete closure PATCH row with contact=1 and attempts=0
        'Codex pass 7: PATCH contact without an attempt': run(lambda rank: [surf1(rank)], mesh_1=other,
                                                               mesh_2=other, patch_of=lambda rank: [
            patch(rank, k, '1' if (k == 6 and rank == 3) else '0',
                  values={'attempts': '0', 'accepted': '0'} if (k == 6 and rank == 3) else None)
            for k in range(1, 7)]),
        # Codex pass 9, case 1: rank 5 reports one height refusal with no long edge, no flip and a zero wedge (it
        # sends nothing: the others receive 8 rows, rank 5 receives 10); two matching non-reference meshes
        'Codex pass 9: height without a flip or a long edge': run(lambda rank: [
            surf1(rank, 'height:1', flipped=0, sent=0, rows=10, long_before=0, wedge='0', drift='0') if rank == 5
            else surf1(rank, rows=8)], mesh_1=other, mesh_2=other),
        # Codex pass 9, case 2: rank 0 reports a zero bound, below its accepted drift and different from its peers
        'Codex pass 9: zero bound on one rank': run(lambda rank: [surf1(rank, bound='0' if rank == 0 else '0.0006')],
                                                    mesh_1=other, mesh_2=other),
        'rev 10: height on a rank without a flip': run(lambda rank: [
            surf1(rank, 'height:1', flipped=0, sent=0, rows=10) if rank == 2 else surf1(rank, rows=8)],
            mesh_1=other, mesh_2=other),
        'rev 10: a trial without a flip or a long edge': run(lambda rank: [
            surf1(rank, 'bad:1', flipped=0, sent=0, rows=10, long_before=0) if rank == 2 else surf1(rank, rows=8)]),
        'rev 10: bounds differ across ranks': run(lambda rank: [surf1(rank, bound='0.0007' if rank == 3 else '0.0006')]),
        'rev 10: bound below a wedge': run(lambda rank: [surf1(rank, wedge='0.0008' if rank == 1 else '0.0006')]),
        'rev 10: bound below G': run(lambda rank: [surf1(rank, bound='0.00005', wedge='0.00005', drift='0.00004')]),
        'rev 10: bound above max(G, wedge)': run(lambda rank: [surf1(rank, bound='0.0009')]),
        # Codex pass 10: rank 0 keeps its flips and its refusals are relabelled `height`, with long_before = 0, or with
        # sweeps = 0; two matching non-reference meshes
        'Codex pass 10: flips and height with long_before 0': run(lambda rank: [
            surf1(rank, 'height:3', long_before=0) if rank == 0 else surf1(rank)], mesh_1=other, mesh_2=other),
        'Codex pass 10: flips and height with sweeps 0': run(lambda rank: [
            surf1(rank, 'height:3', sweeps=0) if rank == 0 else surf1(rank)], mesh_1=other, mesh_2=other),
    }
    # Rev 10: a bound of G (every wedge below G) and quiet ranks without long edges are well formed.
    at_g = run(lambda rank: [surf1(rank, bound='0.0001', wedge='0.00005', drift='0.00009')])
    assert isinstance(at_g, dict) and at_g['branch'] == 'equal' and at_g['passed'], at_g
    idle = run(lambda rank: [surf1(rank, sent=4, rows=4) if rank < 2 else  # ranks 0 and 1 flip and send 4 rows each
                             surf1(rank, flipped=0, sent=0, rows=8, long_before=0, wedge='0', drift='0')])
    assert isinstance(idle, dict) and idle['branch'] == 'equal' and idle['passed'], idle
    # Rev 9: the lab baseline (remote_gap 8 over the ranks, no other refusal) -> equal; the gate is then the lab mesh.
    lab_rows = lambda rank: [surf1(rank, 'remote_gap:5' if rank == 0 else 'remote_gap:3' if rank == 3 else '-')]
    lab = run(lab_rows, baseline=LAB_BASELINE)
    assert lab['branch'] == 'equal' and lab['passed'] and lab['baseline'] == LAB_BASELINE, lab
    assert run(lab_rows, mesh_1=other, mesh_2=other, baseline=LAB_BASELINE)['passed'] is False
    assert run(lab_rows, exit_code=True) == 0  # the command line uses the lab baseline
    fewer = run(lambda rank: [surf1(rank, 'remote_gap:7' if rank == 0 else '-')], mesh_1=other, mesh_2=other,
                baseline=LAB_BASELINE)
    assert fewer['branch'] == 'report' and fewer['passed'], fewer
    none = run(lambda rank: [surf1(rank)], mesh_1=other, mesh_2=other, baseline=LAB_BASELINE)
    assert none['branch'] == 'report' and none['passed'], none  # zero refusals differ from the lab baseline
    swapped = run(lambda rank: [surf1(rank, 'height:8' if rank == 0 else '-')], mesh_1=other, mesh_2=other,
                  baseline=LAB_BASELINE)
    assert swapped['branch'] == 'report', swapped  # the same sum with another code differs
    accepted = {name: item for name, item in refused.items() if not (isinstance(item, str) and item.startswith('refused'))}
    assert not accepted, accepted
    results = []
    for text, good in ((f'x\n`SCRATCH_CYL_RULE={RULE}` beside\n', True), ('no rule\n', False),
                       ('SCRATCH_CYL_RULE=equal\n', False), (f'SCRATCH_CYL_RULE={RULE}\nSCRATCH_CYL_RULE=other\n', False)):
        try:
            results.append(plan_rule(text) == RULE and good)
        except Refused:
            results.append(not good)
    assert all(results), results
    return (f'cyl rule self-check passed (equal, report by new code, by orientation, by exchange contacts and by '
            f'closure patch contact, '
            f'2 gate failures, {len(refused)} refusals, 4 plan texts; rev 9 lab baseline: equal, gate failure, '
            f'3 report cases; rev 10: bound at G, idle ranks)')


def lab_check(inc):
    """Rev 9: LAB_BASELINE and LAB_MESH are the counts and the mesh of the ORD1 lab replay (validated rows)."""
    measured = new_refusals(LAB_RUN, refusal_names(Path(inc).read_text()))
    if differs(measured, LAB_BASELINE):
        raise Refused(f'{LAB_RUN}: counts {measured["counts"]} / {measured["exchange_contacts_sum"]} / '
                      f'{measured["closure_patch_contact_sum"]} are not LAB_BASELINE')
    if sha(LAB_RUN / 'frozen_geometry_accepted.su2') != LAB_MESH:
        raise Refused(f'{LAB_RUN}: the mesh is not LAB_MESH')
    return f'lab baseline verified: {LAB_RUN.name} counts {measured["counts"]}, mesh {LAB_MESH[:12]}'



def main(argv):
    try:
        if argv[:1] == ['rule'] and len(argv) == 2:
            print(plan_rule(Path(argv[1]).read_text()))
            return 0
        if argv[:1] == ['decide'] and len(argv) == 7:
            decision = decide(*argv[1:])
            print(json.dumps(decision, indent=1, sort_keys=True))
            return 0 if decision['passed'] else 1
        if argv[:1] == ['lab'] and len(argv) <= 2:
            inc = argv[1] if len(argv) == 2 else Path(__file__).resolve().parent / 'staged_code' / \
                'CNativeLocalCore3DSurfaceFlips.inc'
            print(lab_check(inc))
            return 0
        if argv[:1] == ['self-check'] and len(argv) <= 2:
            inc = argv[1] if len(argv) == 2 else Path(__file__).resolve().parent / 'staged_code' / \
                'CNativeLocalCore3DSurfaceFlips.inc'
            print(self_check(inc))
            return 0
    except (Refused, OSError, ValueError, KeyError, IndexError) as error:
        print(f'CYL RULE REFUSED: {error}', file=sys.stderr)
        return 2
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
