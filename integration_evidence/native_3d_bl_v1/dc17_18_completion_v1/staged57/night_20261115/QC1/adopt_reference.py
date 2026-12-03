"""QC1: adopt the candidate S reference only after every required gate receipt of build 696 has passed.

Required (QC1_PLAN.md section 5): the build receipt (build_fp3.verify_build); the focused tests (controls/build696/
fixtures.json); the serial fixture identity (serial_fixtures.json); the scoped standing set (step1_scoped.json, its
ZR2 2.3 census) and the G2 / GQ strict prefix identity (prefix_identity.json); the identity of the unchanged
surface-enabled paths (no_identity.json, three pairs); G5 S1 and S2 (G5/build696/S1|S2/case_summary.json, passed, equal
files); the candidate written by run_full.py S2 with those files; CL11 (N/CL11/reports/CL11_696.json: label DONE, every
CL gate and gate 7 passed). Then accepted_reference.json = the candidate with status ACCEPTED and the pinned receipts.
Refuses (exit 1) while any receipt is missing or not passed; never overwrites an existing accepted_reference.json.

Usage: adopt_reference.py 696 [--dry]
"""
from argparse import ArgumentParser
import hashlib
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 696
CANDIDATE = HERE / 'accepted_reference_candidate.json'
ACCEPTED = HERE / 'accepted_reference.json'
CONTROLS = HERE / f'controls/build{LABEL}'
CL11_REPORT = NIGHT / f'CL11/reports/CL11_{LABEL}.json'
CL11_RUN = NIGHT / 'CL11/run'
IDENTITY_PAIRS = ('NO', 'WOFF', 'PRB2', 'PRB3', 'PRB4')  # check_no_identity.PAIRS


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def pins_hold(record):
    """Every pinned evidence file of a receipt still exists with its recorded digest."""
    pins = record.get('pins') or {}
    return bool(pins) and all(Path(path).is_file() and sha(path) == digest for path, digest in pins.items())


def receipts(build):
    """(name, path, passed, detail) of every required receipt (Codex QC1 pass 3, blocker 2): each must carry the
    fingerprints of the current build 696 (solver and/or test driver) and, where it pins evidence, its pins must hold."""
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
        lambda r: (r['build'] == LABEL and r['passed'] and r['driver_sha256'] == driver, 'passed, test driver 696'))
    add('serial fixture identity', CONTROLS / 'serial_fixtures.json',
        lambda r: (r['build'] == LABEL and r['passed'] and r['drivers']['B']['sha256'] == driver, 'passed, driver 696'))
    add('scoped standing set', CONTROLS / 'step1_scoped.json',
        lambda r: (same(r) and r.get('passed') is True and pins_hold(r), 'passed, fingerprints, pins'))
    add('ZR2 2.3 census', CONTROLS / 'zr2_patch_key_census.json',
        lambda r: (r['build'] == LABEL and r['passed'] and not r['scan']['violations'], 'no violation'))
    add('G2/GQ prefix identity', CONTROLS / 'prefix_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'] and pins_hold(r), 'passed, pins'))
    add('unchanged-path identity', CONTROLS / 'no_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'] and sorted(r['pairs']) == sorted(IDENTITY_PAIRS)
                   and all(pair['B']['driver_sha256'] == driver for pair in r['pairs'].values()),
                   f'{len(IDENTITY_PAIRS)} pairs, driver 696'))
    summaries = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        add(f'G5 {part}', path, lambda r: (r['status'] == 'passed' and same(r) and pins_hold(r),
                                          f"{r['status']}, fingerprints, pins"))
        if path.is_file():
            summaries[part] = read(path)
    add('candidate', CANDIDATE, lambda r: (
        r['item'] == 'QC1' and r['build'] == LABEL and r['binary_sha256'] == solver and len(summaries) == 2
        and r['workflows']['S']['payload_hashes'] == summaries['S1']['hashes'] == summaries['S2']['hashes'],
        'equals S1 and S2 files'))
    add('CL11 launch', CL11_RUN / 'launch.json',
        lambda r: (r['mode'] == 'CL11' and r['build'] == LABEL and r['binary_sha256'] == solver, 'build 696 binary'))
    add('CL11 validation', CL11_RUN / 'validation.json', lambda r: (
        len(r['events']) == 4 and all(event['gates'][g]['status'] == 'passed'
                                      for event in r['events'] for g in ('1', '2', '3', '4', '5', '6', '7')),
        'four events, gates 1-7 passed'))
    add('CL11 report', CL11_REPORT, lambda r: ('DONE' in r['label'] and 'FAILED' not in r['label']
                                              and 'OPEN' not in r['label'], r['label'][:120]))
    return rows


def main(dry):
    sys.path.insert(0, str(HERE))
    import build_fp3
    build = build_fp3.verify_build(LABEL)
    rows = receipts(build)
    for name, path, passed, detail in rows:
        print(f"{'ok ' if passed else 'NO '} {name}: {detail} ({path})", flush=True)
    if not all(row[2] for row in rows):
        print('QC1 reference NOT adopted: a required receipt is missing or not passed.', flush=True)
        return False
    assert not ACCEPTED.exists(), ACCEPTED
    record = read(CANDIDATE)
    assert record['binary_sha256'] == build['binary_sha256'] and record['source_commit'] == build['source_commit']
    record.update(status='ACCEPTED', adopted_from={'path': str(CANDIDATE), 'sha256': sha(CANDIDATE)},
                  receipts={str(path): sha(path) for _, path, _, _ in rows})
    if dry:
        print(f'QC1 reference would be adopted ({len(rows)} receipts passed); --dry writes nothing.', flush=True)
        return True
    ACCEPTED.write_text(json.dumps(record, indent=2, sort_keys=True) + '\n')
    print(f'QC1 reference ADOPTED: {ACCEPTED}', flush=True)
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    parser.add_argument('--dry', action='store_true')
    args = parser.parse_args()
    assert args.label == LABEL, f'QC1 adopts build{LABEL}'
    raise SystemExit(not main(args.dry))
