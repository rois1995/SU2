"""PORT1A: adopt the candidate S reference only after every required gate receipt of build 697 has passed
(QC1/adopt_reference.py relabelled; CL11 -> CL12 in PORT1A/CL12, its payload comparison is with CL11).

Required (the QC1 section 5 gates): the build receipt (build_fp3.verify_build); the focused tests (controls/build697/
fixtures.json); the serial fixture identity (serial_fixtures.json); the scoped standing set (step1_scoped.json, its
ZR2 2.3 census) and the G2 / GQ strict prefix identity (prefix_identity.json, against QC1 build 696); the identity of
the unchanged surface-enabled paths (no_identity.json, five pairs, build 696 vs 697); G5 S1 and S2
(G5/build697/S1|S2/case_summary.json, passed, equal files); the candidate written by run_full.py S2 with those files;
CL12 (PORT1A/CL12/reports/CL12_697.json: label DONE, every CL gate and gate 7 passed). Then accepted_reference.json =
the candidate with status ACCEPTED and the pinned receipts.
Refuses (exit 1) while any receipt is missing or not passed; never overwrites an existing accepted_reference.json.

Usage: adopt_reference.py 697 [--dry]
"""
from argparse import ArgumentParser
import hashlib
import json
import os
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 697
CL_MODE = 'CL12'
CANDIDATE = HERE / 'accepted_reference_candidate.json'
ACCEPTED = HERE / 'accepted_reference.json'
CONTROLS = HERE / f'controls/build{LABEL}'
CL12_REPORT = HERE / f'CL12/reports/{CL_MODE}_{LABEL}.json'
CL12_RUN = HERE / 'CL12/run'
IDENTITY_PAIRS = ('NO', 'WOFF', 'PRB2', 'PRB3', 'PRB4')  # check_no_identity.PAIRS
GATES = ('1', '2', '3', '4', '5', '6', '7')
PAYLOADS = tuple(f'{stem}_{event:05d}{suffix}' for event in (1, 2, 3, 4)
                 for stem, suffix in (('adapted_mesh_adap', '.su2'), ('adapted_mesh_adap', '.su2.native_ref'),
                                      ('restart_flow_adap', '.dat')))  # the CL payload files (run_cl12.PAYLOADS)  # the CL validator gates 1-6 and gate 7 (fixedstorage)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def pins_hold(record):
    """Every pinned evidence file of a receipt still exists with its recorded digest."""
    pins = record.get('pins') or {}
    return bool(pins) and all(Path(path).is_file() and sha(path) == digest for path, digest in pins.items())


def replay_case_holds(case):
    """(Codex QC1 pass 5, blocker 2) A saved replay case of the identity check is unchanged: its launch record, its
    five sealed inputs, its output mesh and its six rank streams."""
    from check_no_identity import SEALED_INPUTS
    folder = Path(case['case'])
    return (sha(folder / 'launch.json') == case['launch_sha256'] and case['inputs'] == SEALED_INPUTS
            and all(sha(folder / name) == digest for name, digest in SEALED_INPUTS.items())
            and bool(case['outputs']) and all(sha(folder / name) == digest for name, digest in case['outputs'].items())
            and len(case['streams']) == 6 and all(sha(path) == digest for path, digest in case['streams'].items())
            and all('NATIVE3D_TIMER_SUMMARY root=remesh boundary=final' in Path(path).read_text(errors='replace')
                    for path in case['streams'])
            # (Codex QC1 pass 14, blocker 3) the acceptance record and the six stderr streams (witness marker)
            and len(case.get('evidence', {})) == 7
            and all(Path(path).is_file() and sha(path) == digest for path, digest in case['evidence'].items()))


def payloads_hold(summary):
    """(Codex QC1 pass 7, blocker 2) The six payload files of a G5 run still have their recorded digests."""
    receipt = Path(summary['run']['path'])
    if sha(receipt) != summary['run']['sha256']:
        return False
    case = Path(json.loads(receipt.read_bytes())['case'])
    return len(summary['hashes']) == 6 and all((case / name).is_file() and sha(case / name) == digest
                                               for name, digest in summary['hashes'].items())


def receipts(build):
    """(name, path, passed, detail) of every required receipt (Codex QC1 pass 3, blocker 2): each must carry the
    fingerprints of the current build 697 (solver and/or test driver) and, where it pins evidence, its pins must hold."""
    rows = []
    solver, driver = build['binary_sha256'], build['test_binary_sha256']
    fingerprints = {key: build[key] for key in ('build', 'binary_sha256', 'test_binary_sha256', 'source_pins_sha256')}

    def add(name, path, check):
        if not Path(path).is_file():
            rows.append((name, path, False, 'missing'))
            return
        try:
            passed, detail = check(read(path))
        except (KeyError, TypeError, ValueError, IndexError) as error:
            passed, detail = False, f'unreadable: {error}'
        rows.append((name, path, bool(passed), detail))

    same = lambda r: all(r.get(key) == value for key, value in fingerprints.items())
    add('focused tests', CONTROLS / 'fixtures.json',
        lambda r: (r['build'] == LABEL and r['passed'] and r['driver_sha256'] == driver, 'passed, test driver 697'))
    add('serial fixture identity', CONTROLS / 'serial_fixtures.json',
        lambda r: (r['build'] == LABEL and r['passed'] and r['drivers']['B']['sha256'] == driver, 'passed, driver 697'))
    add('scoped standing set', CONTROLS / 'step1_scoped.json',
        lambda r: (same(r) and r.get('passed') is True and pins_hold(r), 'passed, fingerprints, pins'))
    add('ZR2 2.3 census', CONTROLS / 'zr2_patch_key_census.json',
        lambda r: (r['build'] == LABEL and r['passed'] and not r['scan']['violations'], 'no violation'))
    add('G2/GQ prefix identity', CONTROLS / 'prefix_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'] and pins_hold(r), 'passed, pins'))
    add('unchanged-path identity', CONTROLS / 'no_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'] and sorted(r['pairs']) == sorted(IDENTITY_PAIRS)
                   and all(pair['B']['driver_sha256'] == driver for pair in r['pairs'].values())
                   and all(replay_case_holds(pair[side]) for pair in r['pairs'].values() for side in ('A', 'B')),
                   f'{len(IDENTITY_PAIRS)} pairs, driver 697 (A: QC1 build-696 replays), saved cases unchanged'))
    summaries = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        add(f'G5 {part}', path, lambda r, part=part: (
            r['status'] == 'passed' and r['part'] == part and same(r) and pins_hold(r) and payloads_hold(r),
            f"{r['status']}, part {part}, fingerprints, pins, payload files"))
        if path.is_file():
            summaries[part] = read(path)
    add('candidate', CANDIDATE, lambda r: (
        r['item'] == 'PORT1A' and r['build'] == LABEL and r['binary_sha256'] == solver and len(summaries) == 2
        and r['workflows']['S']['payload_hashes'] == summaries['S1']['hashes'] == summaries['S2']['hashes']
        # (Codex QC1 pass 12, blocker 2) two distinct runs, each receipt the one the candidate recorded
        and summaries['S1']['run']['path'] != summaries['S2']['run']['path']
        and all(r['workflows']['S']['run_receipts'].get(str(HERE / f'G5/build{LABEL}/{part}/case_summary.json'))
                == sha(HERE / f'G5/build{LABEL}/{part}/case_summary.json') for part in ('S1', 'S2')),
        'equals S1 and S2 files; two distinct runs; receipt digests'))
    # (Codex QC1 pass 13, blocker 2) The launch's pinned configuration and inputs still hold in the case folder.
    add('CL12 launch', CL12_RUN / 'launch.json', lambda r: (
        r['mode'] == CL_MODE and r['build'] == LABEL and r['binary_sha256'] == solver
        and (CL12_RUN / 'run.cfg').is_file() and sha(CL12_RUN / 'run.cfg') == r['config_sha256']
        and bool(r['original_inputs']) and all((CL12_RUN / name).is_file() and sha(CL12_RUN / name) == row['sha256']
                                               for name, row in r['original_inputs'].items()),
        'build 697 binary, pinned run.cfg and inputs'))
    add('CL12 validation', CL12_RUN / 'validation.json', lambda r: (
        [int(event['event']) for event in r['events']] == [1, 2, 3, 4]
        and all(event['gates'][g]['status'] == 'passed' for event in r['events'] for g in GATES)
        and all(isinstance(event.get('native_seconds'), (int, float)) and 0 < event['native_seconds'] <= 5400
                for event in r['events']),
        'events 1-4 each, gates 1-7 passed'))
    # (Codex QC1 pass 4, blocker 4) The report embeds this launch and terminal and the validation it was made from.
    add('CL12 report', CL12_REPORT, lambda r: (
        'DONE' in r['label'] and 'FAILED' not in r['label'] and 'OPEN' not in r['label']
        and r['launch'] == read(CL12_RUN / 'launch.json') and r['terminal'] == read(CL12_RUN / 'terminal.json')
        and r['validation_sha256'] == sha(CL12_RUN / 'validation.json') and r['binding'] == read(CL12_RUN / 'binding.json'),
        r['label'][:120]))
    # (Codex QC1 pass 11, blocker 4) The CL12 payload files of every event still have the digests the report recorded.
    add('CL12 logs', CL12_REPORT, lambda r: (  # (Codex QC1 pass 14, blocker 2) the six logs behind gate 7
        sorted(r['zr1']['logs']) == ['0', '1', '2', '3', '4', '5']
        and all(row['complete'] and row['sha256'] and Path(row['path']).is_file() and sha(row['path']) == row['sha256']
                for row in r['zr1']['logs'].values()),
        'six complete rank logs rehashed'))
    add('CL12 payloads', CL12_REPORT, lambda r: (
        sorted(r['payload_comparison_cl11']['events']) == ['1', '2', '3', '4']
        # (Codex QC1 pass 12, blocker 4) exactly the twelve payload names (three per event)
        and sorted(name for event in r['payload_comparison_cl11']['events'].values() for name in event['files'])
        == sorted(PAYLOADS)
        and all(row['actual'] and (CL12_RUN / name).is_file() and sha(CL12_RUN / name) == row['actual']
                for event in r['payload_comparison_cl11']['events'].values() for name, row in event['files'].items()),
        'payload files of events 1-4 rehashed'))
    # (Codex QC1 pass 5, blocker 1) The terminal record belongs to this launch.
    add('CL12 binding', CL12_RUN / 'binding.json', lambda r: (
        r['launch_sha256'] == sha(CL12_RUN / 'launch.json') and r['terminal_sha256'] == sha(CL12_RUN / 'terminal.json')
        and r['mode'] == CL_MODE and r['build'] == LABEL and r['natural_end'] and r['returncode'] == 0
        and r['inputs_verified_after'], 'launch and terminal bound, post-run checks'))
    return rows


def main(dry):
    sys.path.insert(0, str(HERE))
    import build_fp3
    build = build_fp3.verify_build(LABEL)
    rows = receipts(build)
    for name, path, passed, detail in rows:
        print(f"{'ok ' if passed else 'NO '} {name}: {detail} ({path})", flush=True)
    if not all(row[2] for row in rows):
        print('PORT1A reference NOT adopted: a required receipt is missing or not passed.', flush=True)
        return False
    record = read(CANDIDATE)
    assert record['binary_sha256'] == build['binary_sha256'] and record['source_commit'] == build['source_commit']
    record.update(status='ACCEPTED', adopted_from={'path': str(CANDIDATE), 'sha256': sha(CANDIDATE)},
                  receipts={str(path): sha(path) for _, path, _, _ in rows})
    text = json.dumps(record, indent=2, sort_keys=True) + '\n'
    # (Codex QC1 pass 8, blocker 3) A resumed adoption accepts an existing record only when it is exactly this one.
    if ACCEPTED.exists():
        if ACCEPTED.read_text() != text:
            print(f'PORT1A reference NOT adopted: {ACCEPTED} exists and differs from the record of these receipts.', flush=True)
            return False
        print(f'PORT1A reference already adopted (identical record): {ACCEPTED}', flush=True)
        return True
    if dry:
        print(f'PORT1A reference would be adopted ({len(rows)} receipts passed); --dry writes nothing.', flush=True)
        return True
    temporary = ACCEPTED.with_name(ACCEPTED.name + '.tmp')  # published atomically: a temporary file, then a rename
    temporary.write_text(text)
    os.replace(temporary, ACCEPTED)
    print(f'PORT1A reference ADOPTED: {ACCEPTED}', flush=True)
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    parser.add_argument('--dry', action='store_true')
    args = parser.parse_args()
    assert args.label == LABEL, f'PORT1A adopts build{LABEL}'
    raise SystemExit(not main(args.dry))
