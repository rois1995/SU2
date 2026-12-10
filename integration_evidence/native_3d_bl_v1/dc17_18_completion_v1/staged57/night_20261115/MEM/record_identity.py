"""MEM: record the identity result (GB3/record_identity.py relabelled for build 702; the previous reference is
GB3/accepted_reference.json, build 701). Changed for MEM (MEM_READINGS.txt RM-2, RM-5, RM-8): the focused tests need
the GB3-list runs and the MEM unit runs (run_fixtures.py, the two PREEXISTING sweep runs passed by their build-701
comparison); the scoped standing set passes when step1_scoped.json passed or when mem_scoped_readings.json passed (its
only failed parts G2 / GQ, re-decided under the MEM rule); the prefix and unchanged-path identities apply the MEM rule
(mem_rule); the S gate key is `gb3_comparison`; the scratch receipt (report) is MEM4's (results.json, chain.log
"MEM4 CHAIN PASSED"); CL17 replaces CL16. The GB3 text follows (read GB3 -> MEM, F1 700 -> GB3 701, 701 -> 702):
GB3: record the identity result (F1/record_identity.py relabelled; GB3 is an identity item, so there is no
candidate to adopt). Only when EVERY required gate receipt of build 701 has passed it writes GB3/accepted_reference.json:
the SAME workflows.S payload hashes as F1/accepted_reference.json (build 700), the build-701 solver and test-driver
digests, the source commit, previous_reference F1/accepted_reference.json, status ACCEPTED and the rule "identity
(no payload change)". It never changes a payload hash and never overwrites a different existing record (a resumed run
accepts an existing record only when it is byte-identical).

Required (F1's list, relabelled): the build receipt (build_fp3.verify_build 701); the focused tests
(controls/build701/fixtures.json: every run passed, driver 701, the PREP1 runs and the GB3 runs `gb3` (serial "[GB3]")
and `gb3_m6` (serial "[.][GB3M6]") present); the serial fixture identity (serial_fixtures.json, 700 vs 701); the scoped
standing set (step1_scoped.json, fingerprints, pins) and its ZR2 2.3 census; the G2 / GQ prefix identity
(prefix_identity.json, against F1 build 700, PREP1 rule); the identity of the explicit-NO / witness-off / probe paths
(no_identity.json, five pairs, 700 vs 701, A: F1's committed build-700 replays, saved cases unchanged; STRICT in every
pair: the F1 report rule is applied to no pair (`rule_pairs` empty, each pair's rows identical with `f1_rule` False)
and the FINAL_CERT rows equal); G5 OFF and CORE (identity with the FP2-P3 references in force, through
run_full.workflow_expected); G5 S1 and S2 (passed, two distinct runs, payload files rehashed, each equal to the F1 S
reference: the GB3 gate, `f1_comparison`). Each of G5 OFF, CORE, S1 and S2 also needs its passed
`mesh_output_by_event` record (run_full.py mesh_output_by_event_holds, now against F1's run of the same part; the
inherited record key `prep1` holds the F1 build-700 rows).
Report only (recorded, never required): the scratch receipt (results.json and scratch_chain2.log of the GB3 scratch;
its last line is "GB3 SCRATCH FAILED" because the scratch unit-test launches lacked OMPI_MCA_osc=pt2pt, a harness
fault before any test ran, so passed_line False is expected; unit_rerun.log of the same scratch driver counts the
"rc=0: All tests passed" lines of [GB3], [.][GB3M6] and [NativeAffineGeometry]), the CL16 run (launch, validation,
report label, binding, payloads equal to CL15), the GB3 event-1 time rule of S1 / S2 and the event-1 proof_reused per
rank (a miss is OPEN for the user).
Exit 0 when the record is written (or already identical), 1 while a required receipt is missing or not passed.

Usage: record_identity.py 702 [--dry]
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
LABEL = 702
CONTROLS = HERE / f'controls/build{LABEL}'
ACCEPTED = HERE / 'accepted_reference.json'
PREVIOUS = NIGHT / 'GB3' / 'accepted_reference.json'
PREVIOUS_BUILD = 701
SCRATCH = NIGHT / 'MEM4' / 'results.json'  # the MEM4 scratch result (status 'staged, not released'); report only
SCRATCH_LOG = NIGHT / 'MEM4' / 'chain.log'  # its last line is "MEM4 CHAIN PASSED"
UNIT_RERUN_LOG = NIGHT / 'MEM4' / 'unit' / 'summary.txt'  # the MEM4 unit runs (report)
UNIT_PASSED_LINE = 'rc=0: All tests passed'
CL16 = HERE / 'CL17'  # MEM: the inherited names CL16* hold the CL17 run
CL16_RUN = CL16 / 'run'
CL16_REPORT = CL16 / f'reports/CL17_{LABEL}.json'
IDENTITY_PAIRS = ('NO', 'WOFF', 'PRB2', 'PRB3', 'PRB4')  # check_no_identity.PAIRS
PREP1_RUNS = ('prep1', 'prep1_mpi1', 'prep1_mpi2', 'prep1_mpi4', 'prep1_m6_2', 'prep1_m6_4', 'fx2_memo')
GB3_RUNS = ('gb3', 'gb3_m6')  # serial "[GB3]" and serial "[.][GB3M6]"
# MEM: the MEM unit runs of run_fixtures.py (RM-5), loaded by path under its own name (an inherited module imports
# another night folder's run_fixtures by that name later).
_fixtures_spec = importlib.util.spec_from_file_location('mem_run_fixtures', HERE / 'run_fixtures.py')
_fixtures = importlib.util.module_from_spec(_fixtures_spec)
_fixtures_spec.loader.exec_module(_fixtures)
PREEXISTING = _fixtures.PREEXISTING
MEM_RUNS = tuple(name for name, *_ in _fixtures.RUNS if name.startswith('mem_'))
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
    sys.path.insert(0, str(HERE))  # its `from check_no_identity import SEALED_INPUTS` resolves to GB3's copy
    return load('mem_surf1a_adopt', NIGHT / 'SURF1A' / 'adopt_reference.py')


def previous_payloads(build_fp3):
    """The S reference in force (F1, build 700), read at the base: the six files GB3 must reproduce."""
    record = read(build_fp3.from_base(PREVIOUS))
    assert record['status'] == 'ACCEPTED' and record['build'] == PREVIOUS_BUILD and record['mode'] == 'S', PREVIOUS
    hashes = record['workflows']['S']['payload_hashes']
    assert len(hashes) == 6, hashes
    return record, hashes


def receipts(build, expected):
    """(name, path, passed, detail) of every required receipt; each carries the build-701 fingerprints where it has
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
        and all(r['runs'][name]['passed'] for name in PREP1_RUNS + GB3_RUNS + MEM_RUNS)
        and all(r['runs'][name].get('preexisting') is True for name in PREEXISTING),
        f'passed, test driver 702, PREP1, GB3 and {len(MEM_RUNS)} MEM runs present (PREEXISTING decided against 701)'))
    add('serial fixture identity', CONTROLS / 'serial_fixtures.json', lambda r: (
        r['build'] == LABEL and r['passed'] and r['drivers']['B']['sha256'] == driver, 'passed, driver 702'))
    readings = CONTROLS / 'mem_scoped_readings.json'

    def scoped_passed(r):  # MEM (RM-8): passed, or failed only in G2 / GQ and re-decided under the MEM rule
        if r.get('passed') is True:
            return True
        if not readings.is_file():
            return False
        m = read(readings)
        failed = {name for name, part in r['parts'].items() if part['status'] != 'passed'}
        return (m['passed'] is True and m['build'] == LABEL and failed <= {'G2', 'GQ'}
                and m['step1_scoped']['sha256'] == sha(CONTROLS / 'step1_scoped.json')
                and all(m['gates'][gate]['passed'] is True for gate in ('G2', 'GQ')))
    add('scoped standing set', CONTROLS / 'step1_scoped.json', lambda r: (
        same(r) and scoped_passed(r) and adopt.pins_hold(r),
        'passed (or G2 / GQ re-decided under the MEM rule, mem_scoped_readings.json), fingerprints, pins'))
    add('ZR2 2.3 census', CONTROLS / 'zr2_patch_key_census.json', lambda r: (
        r['build'] == LABEL and r['passed'] and not r['scan']['violations'], 'no violation'))
    add('G2/GQ prefix identity', CONTROLS / 'prefix_identity.json', lambda r: (
        r['build'] == LABEL and r['reference_build'] == PREVIOUS_BUILD and r['passed'] and adopt.pins_hold(r)
        and all(r['gates'][gate]['mobility']['identical'] for gate in ('G2', 'GQ')),
        'passed against GB3 701 (MEM rule), pins, mobility line identical'))
    add('unchanged-path identity', CONTROLS / 'no_identity.json', lambda r: (
        r['build'] == LABEL and r['passed'] and sorted(r['pairs']) == sorted(IDENTITY_PAIRS)
        and all(pair['B']['driver_sha256'] == driver for pair in r['pairs'].values())
        and all(adopt.replay_case_holds(pair[side]) for pair in r['pairs'].values() for side in ('A', 'B'))
        and all(pair.get('final_cert', {}).get('equal') is True for pair in r['pairs'].values())
        # MEM: no F1 report rule; the MEM rule (mem_rule, RM-2) in every pair.
        and r['rule_pairs'] == []
        and all(pair['rows']['identical'] is True and pair['rows']['f1_rule'] is False
                and pair['rows']['mem_rule'] is True for pair in r['pairs'].values()),
        f'{len(IDENTITY_PAIRS)} pairs, driver 702 (A: GB3 build-701 replays), saved cases unchanged, '
        'rows identical under the MEM rule and FINAL_CERT rows equal in every pair'))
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
            'mesh_output rows by event equal GB3'))
    summaries = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        add(f'G5 {part}', path, lambda r, part=part: (
            r['status'] == 'passed' and r['part'] == part and same(r) and adopt.pins_hold(r) and adopt.payloads_hold(r)
            and r['hashes'] == expected and r['gb3_comparison']['equal']
            and run_full.mesh_output_by_event_holds(r, part),  # (Codex PREP1 pass 2, blocker 4)
            f"{r['status']}, part {part}, fingerprints, pins, payload files, six files equal to GB3 S, "
            'mesh_output rows by event equal GB3'))
        if path.is_file():
            summaries[part] = read(path)
    rows.append(('G5 S1 / S2 distinct runs', HERE / f'G5/build{LABEL}', len(summaries) == 2 and
                 summaries['S1']['run']['path'] != summaries['S2']['run']['path']
                 and summaries['S1']['hashes'] == summaries['S2']['hashes'] == expected, 'two runs, equal files'))
    return rows, summaries


def reports():
    """Report only: scratch receipt (with the unit-test rerun), CL16 state, the event-1 time rule and event-1
    proof_reused of S1 / S2."""
    out = {}
    out['scratch'] = ({'path': str(SCRATCH), 'sha256': sha(SCRATCH), 'passed': read(SCRATCH).get('passed'),
                       'log': {'path': str(SCRATCH_LOG), 'sha256': sha(SCRATCH_LOG),
                               'passed_line': 'MEM4 CHAIN PASSED' in SCRATCH_LOG.read_text()}
                       if SCRATCH_LOG.is_file() else 'missing',
                       'unit_rerun': {'path': str(UNIT_RERUN_LOG), 'sha256': sha(UNIT_RERUN_LOG),
                                      'passed_lines': UNIT_RERUN_LOG.read_text().count(UNIT_PASSED_LINE)}
                       if UNIT_RERUN_LOG.is_file() else 'missing'}
                      if SCRATCH.is_file() else 'missing')
    cl16 = {}
    for name, path in (('launch', CL16_RUN / 'launch.json'), ('validation', CL16_RUN / 'validation.json'),
                       ('binding', CL16_RUN / 'binding.json'), ('report', CL16_REPORT)):
        cl16[name] = {'path': str(path), 'sha256': sha(path)} if path.is_file() else 'missing'
    if CL16_REPORT.is_file():
        report = read(CL16_REPORT)
        cl16['label'] = report.get('label')
        cl16['payloads_equal_to_cl16'] = report.get('payload_comparison_cl16', {}).get('equal')
    out['cl17'] = cl16
    times, reuse = {}, {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        summary = read(path) if path.is_file() else {}
        times[part] = summary.get('mem_event1', 'missing')
        reuse[part] = summary.get('mem_event1_proof_reused', 'missing')
    out['event1_time_rule'] = times
    out['event1_proof_reused'] = reuse
    return out


def record_text(build, rows, summaries, previous):
    record = {
        'item': 'MEM', 'status': 'ACCEPTED', 'mode': 'S', 'build': LABEL, 'rule': RULE,
        'binary_sha256': build['binary_sha256'], 'test_binary_sha256': build['test_binary_sha256'],
        'source_commit': build['source_commit'], 'base': build['base'],
        'workflows': {'S': {'payload_hashes': previous['workflows']['S']['payload_hashes'],
                            'runs': [str(HERE / f'G5/build{LABEL}/{part}/case_summary.json') for part in ('S1', 'S2')],
                            'run_receipts': {str(HERE / f'G5/build{LABEL}/{part}/case_summary.json'):
                                             sha(HERE / f'G5/build{LABEL}/{part}/case_summary.json')
                                             for part in summaries}}},
        'previous_reference': 'GB3/accepted_reference.json',
        'previous_reference_sha256': sha(PREVIOUS),
        'previous_reference_scope': 'the S reference in force before MEM (build 701); MEM reproduces its six files '
                                    '(identity), so the payload hashes are unchanged',
        'readings': {'path': str(HERE / 'MEM_READINGS.txt'), 'sha256': sha(HERE / 'MEM_READINGS.txt')},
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
        print('MEM identity NOT recorded: a required receipt is missing or not passed.', flush=True)
        return False
    text = record_text(build, rows, summaries, previous)
    if ACCEPTED.exists():
        if ACCEPTED.read_text() != text:
            print(f'MEM identity NOT recorded: {ACCEPTED} exists and differs from the record of these receipts.',
                  flush=True)
            return False
        print(f'MEM identity already recorded (identical record): {ACCEPTED}', flush=True)
        return True
    if dry:
        print(f'MEM identity would be recorded ({len(rows)} receipts passed); --dry writes nothing.', flush=True)
        return True
    temporary = ACCEPTED.with_name(ACCEPTED.name + '.tmp')
    temporary.write_text(text)
    os.replace(temporary, ACCEPTED)
    print(f'MEM identity RECORDED: {ACCEPTED} (payload hashes = GB3 S reference, build {LABEL}).', flush=True)
    return True


def self_check():
    """Dry, no build needed: the F1 S reference reads at HEAD (six files, equal to the F1 S1 / S2 runs); the
    SURF1A adoption helpers load; with a synthetic build receipt every required row is missing (refusal), the record
    text carries the F1 payload hashes, the rule and the previous reference."""
    sys.path.insert(0, str(HERE))
    import build_fp3
    previous, expected = previous_payloads(build_fp3)
    for part in ('S1', 'S2'):
        saved = read(build_fp3.from_base(NIGHT / f'GB3/G5/build{PREVIOUS_BUILD}/{part}/case_summary.json'))
        assert saved['hashes'] == expected, part
    fake = {'build': LABEL, 'binary_sha256': '0' * 64, 'test_binary_sha256': '1' * 64, 'source_pins_sha256': '2' * 64,
            'source_commit': 'f' * 40, 'base': 'e' * 10}
    # RM-10 addendum: the refusal check needs a tree without receipts of this build; on a resumed chain the scoped
    # and prefix receipts of build LABEL already exist, so it is skipped then (the rest of the self-check still runs).
    resumed = (HERE / f'controls/build{LABEL}/step1_scoped.json').exists()
    if not (HERE / f'G5/build{LABEL}').exists() and not resumed:
        rows, summaries = receipts(fake, expected)
        assert rows and not any(row[2] for row in rows), [row[:3] for row in rows if row[2]]
        record = json.loads(record_text(fake, rows, summaries, previous))
        assert record['workflows']['S']['payload_hashes'] == expected and record['rule'] == RULE
        assert record['previous_reference'] == 'GB3/accepted_reference.json' and record['status'] == 'ACCEPTED'
        assert record['item'] == 'MEM' and record['build'] == LABEL
        # The scratch receipt is a report (never required): results.json passed; the chain log's passed_line is
        # expected False (harness fault, see SCRATCH_LOG) and unit_rerun counts the passed unit-test lines.
        scratch = record['reports']['scratch']
        assert scratch['passed'] is None and scratch['log']['passed_line'] is True, scratch  # MEM4: status, no 'passed'
        log, rerun = scratch['log'], scratch['unit_rerun']
        print(f'record_identity self-check passed: GB3 S reference ({len(expected)} files, equal to its S1 / S2); '
              f'{len(rows)} required rows, all refused without receipts; record text carries the F1 hashes; '
              f"scratch receipt passed (report: log passed_line {log if log == 'missing' else log['passed_line']}, "
              f"unit_rerun passed lines {rerun if rerun == 'missing' else rerun['passed_lines']}).")
    else:
        print(f'record_identity self-check: GB3 S reference ({len(expected)} files) verified; G5 build{LABEL} exists, '
              'the synthetic refusal check is skipped.')
    mesh_output_requirement_self_check()
    return True


def mesh_output_requirement_self_check():
    """(Codex PREP1 pass 2, blocker 4) The G5 requirement on synthetic receipts (run_full's synthetic streams, against
    the authenticated F1 S1 baseline, build 700: rank 0 one row in each of two events): a passed record on matching
    streams is accepted; the record missing, not passed, or with an unbound tuple, and streams with the event-2 row
    moved into event 1, a row missing or calls=2 behind a record copied from a passed run, are all refused."""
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

    with tempfile.TemporaryDirectory(prefix='mem-record-mesh-output-') as temp:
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
    assert args.label == LABEL, f'MEM records build{LABEL}'
    raise SystemExit(not main(args.dry))
