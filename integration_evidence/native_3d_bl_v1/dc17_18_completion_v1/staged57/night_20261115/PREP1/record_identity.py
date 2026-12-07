"""PREP1: record the identity result (replaces SURF1A/adopt_reference.py; PREP1 is an identity item, so there is no
candidate to adopt). Only when EVERY required gate receipt of build 699 has passed it writes
PREP1/accepted_reference.json: the SAME workflows.S payload hashes as SURF1A/accepted_reference.json (build 698), the
build-699 solver and test-driver digests, the source commit, previous_reference SURF1A/accepted_reference.json, status
ACCEPTED and the rule "identity (no payload change)". It never changes a payload hash and never overwrites a different
existing record (a resumed run accepts an existing record only when it is byte-identical).

Required (SURF1A's adoption list with the PREP1 changes): the build receipt (build_fp3.verify_build 699); the focused
tests (controls/build699/fixtures.json: every run passed, driver 699, the PREP1 runs present); the serial fixture
identity (serial_fixtures.json, 698 vs 699); the scoped standing set (step1_scoped.json, fingerprints, pins) and its
ZR2 2.3 census; the G2 / GQ prefix identity (prefix_identity.json, against SURF1A build 698, PREP1 rule); the identity of
the explicit-NO / witness-off / probe paths (no_identity.json, five pairs, 698 vs 699, saved cases unchanged); G5 OFF
and CORE (identity with the FP2-P3 references in force, through run_full.workflow_expected); G5 S1 and S2 (passed, two
distinct runs, payload files rehashed, each equal to the SURF1A S reference: the PREP1 gate). (Codex PREP1 pass 2,
blocker 4) Each of G5 OFF, CORE, S1 and S2 also needs its passed `mesh_output_by_event` record (run_full.py
mesh_output_by_event_holds: the mesh_output mobility_policy rows as (event, rank, boundary, calls), the event bound by
the NATIVE3D_PARTITION markers, recomputed from the run streams and equal to SURF1A's run of the same part).
Report only (recorded, never required): the scratch receipt (scratch_result.json), the CL14 run (launch, validation,
report label, binding; the CL step is a report for this identity item), and the PREP1 event-1 time rule of S1 / S2
(a miss is OPEN for the user).
Exit 0 when the record is written (or already identical), 1 while a required receipt is missing or not passed.

Usage: record_identity.py 699 [--dry]
"""
from argparse import ArgumentParser
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 699
CONTROLS = HERE / f'controls/build{LABEL}'
ACCEPTED = HERE / 'accepted_reference.json'
PREVIOUS = NIGHT / 'SURF1A' / 'accepted_reference.json'
SCRATCH = HERE / 'scratch_result.json'
CL14 = HERE / 'CL14'
CL14_RUN = CL14 / 'run'
CL14_REPORT = CL14 / f'reports/CL14_{LABEL}.json'
IDENTITY_PAIRS = ('NO', 'WOFF', 'PRB2', 'PRB3', 'PRB4')  # check_no_identity.PAIRS
PREP1_RUNS = ('prep1', 'prep1_mpi1', 'prep1_mpi2', 'prep1_mpi4', 'prep1_m6_2', 'prep1_m6_4', 'fx2_memo')
RULE = 'identity (no payload change)'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def surf1a_adoption():
    """SURF1A's adoption module (reused by path): pins_hold, replay_case_holds, payloads_hold."""
    sys.path.insert(0, str(HERE))  # its `from check_no_identity import SEALED_INPUTS` resolves to PREP1's copy
    return load('prep1_surf1a_adopt', NIGHT / 'SURF1A' / 'adopt_reference.py')


def previous_payloads(build_fp3):
    """The S reference in force (SURF1A, build 698), read at the base: the six files PREP1 must reproduce."""
    record = read(build_fp3.from_base(PREVIOUS))
    assert record['status'] == 'ACCEPTED' and record['build'] == 698 and record['mode'] == 'S', PREVIOUS
    hashes = record['workflows']['S']['payload_hashes']
    assert len(hashes) == 6, hashes
    return record, hashes


def receipts(build, expected):
    """(name, path, passed, detail) of every required receipt; each carries the build-699 fingerprints where it has
    them, and its pins hold where it pins evidence."""
    adopt = surf1a_adoption()
    rows = []
    driver = build['test_binary_sha256']
    fingerprints = {key: build[key] for key in ('build', 'binary_sha256', 'test_binary_sha256', 'source_pins_sha256')}

    def add(name, path, check):
        if not Path(path).is_file():
            rows.append((name, path, False, 'missing'))
            return
        try:
            passed, detail = check(read(path))
        except (KeyError, TypeError, ValueError, IndexError, AssertionError, OSError) as error:
            passed, detail = False, f'unreadable: {error!r}'
        rows.append((name, path, bool(passed), detail))

    same = lambda r: all(r.get(key) == value for key, value in fingerprints.items())
    add('focused tests', CONTROLS / 'fixtures.json', lambda r: (
        r['build'] == LABEL and r['passed'] and r['driver_sha256'] == driver
        and all(r['runs'][name]['passed'] for name in PREP1_RUNS), 'passed, test driver 699, PREP1 runs present'))
    add('serial fixture identity', CONTROLS / 'serial_fixtures.json', lambda r: (
        r['build'] == LABEL and r['passed'] and r['drivers']['B']['sha256'] == driver, 'passed, driver 699'))
    add('scoped standing set', CONTROLS / 'step1_scoped.json', lambda r: (
        same(r) and r.get('passed') is True and adopt.pins_hold(r), 'passed, fingerprints, pins'))
    add('ZR2 2.3 census', CONTROLS / 'zr2_patch_key_census.json', lambda r: (
        r['build'] == LABEL and r['passed'] and not r['scan']['violations'], 'no violation'))
    add('G2/GQ prefix identity', CONTROLS / 'prefix_identity.json', lambda r: (
        r['build'] == LABEL and r['reference_build'] == 698 and r['passed'] and adopt.pins_hold(r)
        and all(r['gates'][gate]['mobility']['identical'] for gate in ('G2', 'GQ')),
        'passed against SURF1A 698, pins, mobility line identical'))
    add('unchanged-path identity', CONTROLS / 'no_identity.json', lambda r: (
        r['build'] == LABEL and r['passed'] and sorted(r['pairs']) == sorted(IDENTITY_PAIRS)
        and all(pair['B']['driver_sha256'] == driver for pair in r['pairs'].values())
        and all(adopt.replay_case_holds(pair[side]) for pair in r['pairs'].values() for side in ('A', 'B')),
        f'{len(IDENTITY_PAIRS)} pairs, driver 699 (A: SURF1A build-698 replays), saved cases unchanged'))
    import run_full
    for part in ('OFF', 'CORE'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        try:
            reference = run_full.workflow_expected(part)
        except (AssertionError, KeyError, OSError, ValueError) as error:
            rows.append((f'G5 {part}', path, False, f'FP2-P3 {part} reference not authenticated: {error!r}'))
            continue
        add(f'G5 {part}', path, lambda r, part=part, reference=reference: (
            r['status'] == 'passed' and r['part'] == part and r['mode'] == part and same(r) and adopt.pins_hold(r)
            and adopt.payloads_hold(r) and r['comparison']['equal'] and r['hashes'] == reference
            and run_full.streams_sealed(r)
            and run_full.mesh_output_by_event_holds(r, part),  # (Codex PREP1 pass 2, blocker 4)
            f"{r['status']}, part {part}, fingerprints, pins, sealed streams, six files equal to FP2-P3 {part}, "
            'mesh_output rows by event equal SURF1A'))
    summaries = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        add(f'G5 {part}', path, lambda r, part=part: (
            r['status'] == 'passed' and r['part'] == part and same(r) and adopt.pins_hold(r) and adopt.payloads_hold(r)
            and r['hashes'] == expected and r['surf1a_comparison']['equal']
            and run_full.mesh_output_by_event_holds(r, part),  # (Codex PREP1 pass 2, blocker 4)
            f"{r['status']}, part {part}, fingerprints, pins, payload files, six files equal to SURF1A S, "
            'mesh_output rows by event equal SURF1A'))
        if path.is_file():
            summaries[part] = read(path)
    rows.append(('G5 S1 / S2 distinct runs', HERE / f'G5/build{LABEL}', len(summaries) == 2 and
                 summaries['S1']['run']['path'] != summaries['S2']['run']['path']
                 and summaries['S1']['hashes'] == summaries['S2']['hashes'] == expected, 'two runs, equal files'))
    return rows, summaries


def reports():
    """Report only: scratch receipt, CL14 state, the event-1 time rule of S1 / S2."""
    out = {}
    out['scratch'] = ({'path': str(SCRATCH), 'sha256': sha(SCRATCH), 'passed': read(SCRATCH).get('passed')}
                      if SCRATCH.is_file() else 'missing')
    cl14 = {}
    for name, path in (('launch', CL14_RUN / 'launch.json'), ('validation', CL14_RUN / 'validation.json'),
                       ('binding', CL14_RUN / 'binding.json'), ('report', CL14_REPORT)):
        cl14[name] = {'path': str(path), 'sha256': sha(path)} if path.is_file() else 'missing'
    if CL14_REPORT.is_file():
        report = read(CL14_REPORT)
        cl14['label'] = report.get('label')
        cl14['payloads_equal_to_cl13'] = report.get('payload_comparison_cl13', {}).get('equal')
    out['cl14'] = cl14
    times = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        times[part] = read(path).get('prep1_event1') if path.is_file() else 'missing'
    out['event1_time_rule'] = times
    return out


def record_text(build, rows, summaries, previous):
    record = {
        'item': 'PREP1', 'status': 'ACCEPTED', 'mode': 'S', 'build': LABEL, 'rule': RULE,
        'binary_sha256': build['binary_sha256'], 'test_binary_sha256': build['test_binary_sha256'],
        'source_commit': build['source_commit'], 'base': build['base'],
        'workflows': {'S': {'payload_hashes': previous['workflows']['S']['payload_hashes'],
                            'runs': [str(HERE / f'G5/build{LABEL}/{part}/case_summary.json') for part in ('S1', 'S2')],
                            'run_receipts': {str(HERE / f'G5/build{LABEL}/{part}/case_summary.json'):
                                             sha(HERE / f'G5/build{LABEL}/{part}/case_summary.json')
                                             for part in summaries}}},
        'previous_reference': 'SURF1A/accepted_reference.json',
        'previous_reference_sha256': sha(PREVIOUS),
        'previous_reference_scope': 'the S reference in force before PREP1 (build 698); PREP1 reproduces its six files '
                                    '(identity), so the payload hashes are unchanged',
        'receipts': {str(path): sha(path) for _, path, _, _ in rows if Path(path).is_file()},
        'reports': reports(),
    }
    return json.dumps(record, indent=2, sort_keys=True) + '\n'


def main(dry):
    sys.path.insert(0, str(HERE))
    import build_fp3
    build = build_fp3.verify_build(LABEL)
    previous, expected = previous_payloads(build_fp3)
    rows, summaries = receipts(build, expected)
    for name, path, passed, detail in rows:
        print(f"{'ok ' if passed else 'NO '} {name}: {detail} ({path})", flush=True)
    if not all(row[2] for row in rows):
        print('PREP1 identity NOT recorded: a required receipt is missing or not passed.', flush=True)
        return False
    text = record_text(build, rows, summaries, previous)
    if ACCEPTED.exists():
        if ACCEPTED.read_text() != text:
            print(f'PREP1 identity NOT recorded: {ACCEPTED} exists and differs from the record of these receipts.',
                  flush=True)
            return False
        print(f'PREP1 identity already recorded (identical record): {ACCEPTED}', flush=True)
        return True
    if dry:
        print(f'PREP1 identity would be recorded ({len(rows)} receipts passed); --dry writes nothing.', flush=True)
        return True
    temporary = ACCEPTED.with_name(ACCEPTED.name + '.tmp')
    temporary.write_text(text)
    os.replace(temporary, ACCEPTED)
    print(f'PREP1 identity RECORDED: {ACCEPTED} (payload hashes = SURF1A S reference, build {LABEL}).', flush=True)
    return True


def self_check():
    """Dry, no build needed: the SURF1A S reference reads at HEAD (six files, equal to the SURF1A S1 / S2 runs); the
    SURF1A adoption helpers load; with a synthetic build receipt every required row is missing (refusal), the record
    text carries the SURF1A payload hashes, the rule and the previous reference."""
    sys.path.insert(0, str(HERE))
    import build_fp3
    previous, expected = previous_payloads(build_fp3)
    for part in ('S1', 'S2'):
        saved = read(build_fp3.from_base(NIGHT / f'SURF1A/G5/build698/{part}/case_summary.json'))
        assert saved['hashes'] == expected, part
    fake = {'build': LABEL, 'binary_sha256': '0' * 64, 'test_binary_sha256': '1' * 64, 'source_pins_sha256': '2' * 64,
            'source_commit': 'f' * 40, 'base': 'e' * 10}
    if not (HERE / f'G5/build{LABEL}').exists():
        rows, summaries = receipts(fake, expected)
        assert rows and not any(row[2] for row in rows), [row[:3] for row in rows if row[2]]
        record = json.loads(record_text(fake, rows, summaries, previous))
        assert record['workflows']['S']['payload_hashes'] == expected and record['rule'] == RULE
        assert record['previous_reference'] == 'SURF1A/accepted_reference.json' and record['status'] == 'ACCEPTED'
        print(f'record_identity self-check passed: SURF1A S reference ({len(expected)} files, equal to its S1 / S2); '
              f'{len(rows)} required rows, all refused without receipts; record text carries the SURF1A hashes.')
    else:
        print(f'record_identity self-check: SURF1A S reference ({len(expected)} files) verified; G5 build{LABEL} exists, '
              'the synthetic refusal check is skipped.')
    mesh_output_requirement_self_check()
    return True


def mesh_output_requirement_self_check():
    """(Codex PREP1 pass 2, blocker 4) The G5 requirement on synthetic receipts (run_full's synthetic streams, against
    the authenticated SURF1A S1 baseline: rank 0 one row in each of two events): a passed record on matching streams is
    accepted; the record missing, not passed, or with an unbound tuple, and streams with the event-2 row moved into
    event 1, a row missing or calls=2 behind a record copied from a passed run, are all refused."""
    import tempfile
    import run_full

    def receipt(root, name, **change):
        case = run_full.synthetic_mesh_output_case(root, name, **change)
        run = Path(root) / f'{name}_run_receipt.json'
        run.write_text(json.dumps({'case': str(case)}))
        return {'run': {'path': str(run), 'sha256': sha(run)}}

    def holds(summary):
        try:
            return run_full.mesh_output_by_event_holds(json.loads(json.dumps(summary)), 'S1')
        except (KeyError, TypeError, AssertionError):  # exceptions that add() reads as a refusal
            return False

    with tempfile.TemporaryDirectory(prefix='prep1-record-mesh-output-') as temp:
        good = receipt(temp, 'good')
        good['mesh_output_by_event'] = run_full.mesh_output_gate('S1', run_full.run_case(good))
        assert holds(good), 'a passed record on matching streams was refused'
        refused = {'record missing': {'run': good['run']},
                   'record not passed': {**good, 'mesh_output_by_event': {**good['mesh_output_by_event'],
                                                                         'passed': False}},
                   'tuple without event': {**good, 'mesh_output_by_event': {**good['mesh_output_by_event'],
                                                                           'tuple': ['rank', 'boundary', 'calls']}}}
        streams = {'event-2 row moved into event 1': {'rank0': (('1', '1'), ())},
                   'event-2 row missing': {'rank0': (('1',), ())}, 'calls=2': {'rank0': (('1',), ('2',))}}
        for index, (name, change) in enumerate(streams.items()):
            forged = receipt(temp, f'forged{index}', **change)  # streams of a bad run behind a passed record
            forged['mesh_output_by_event'] = good['mesh_output_by_event']
            refused[name] = forged
        for name, summary in refused.items():
            assert not holds(summary), f'record_identity accepted: {name}'
    print(f'record_identity mesh_output by event (Codex PREP1 pass 2, blocker 4): a passed record on matching streams '
          f'is accepted; {", ".join(refused)} are refused.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--dry', action='store_true')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == LABEL, f'PREP1 records build{LABEL}'
    raise SystemExit(not main(args.dry))
