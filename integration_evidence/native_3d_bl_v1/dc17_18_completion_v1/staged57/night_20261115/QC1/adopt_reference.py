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


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def receipts():
    """(name, path, passed, detail) of every required receipt."""
    rows = []

    def add(name, path, check):
        if not Path(path).is_file():
            rows.append((name, path, False, 'missing'))
            return
        try:
            passed, detail = check(read(path))
        except (KeyError, TypeError, ValueError) as error:
            passed, detail = False, f'unreadable: {error}'
        rows.append((name, path, bool(passed), detail))

    add('focused tests', CONTROLS / 'fixtures.json', lambda r: (r['build'] == LABEL and r['passed'], 'passed flag'))
    add('serial fixture identity', CONTROLS / 'serial_fixtures.json',
        lambda r: (r['build'] == LABEL and r['passed'], 'passed flag'))
    add('scoped standing set', CONTROLS / 'step1_scoped.json',
        lambda r: (r['build'] == LABEL and r.get('passed') is True, 'passed flag'))
    add('ZR2 2.3 census', CONTROLS / 'zr2_patch_key_census.json',
        lambda r: (r['build'] == LABEL and r['passed'] and not r['scan']['violations'], 'no violation'))
    add('G2/GQ prefix identity', CONTROLS / 'prefix_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'], 'passed flag'))
    add('unchanged-path identity', CONTROLS / 'no_identity.json',
        lambda r: (r['build'] == LABEL and r['passed'] and sorted(r['pairs']) == ['NO', 'PRB', 'WOFF'], 'three pairs'))
    summaries = {}
    for part in ('S1', 'S2'):
        path = HERE / f'G5/build{LABEL}/{part}/case_summary.json'
        add(f'G5 {part}', path, lambda r: (r['status'] == 'passed', r['status']))
        if path.is_file():
            summaries[part] = read(path)
    add('candidate', CANDIDATE, lambda r: (
        r['item'] == 'QC1' and r['build'] == LABEL and len(summaries) == 2
        and r['workflows']['S']['payload_hashes'] == summaries['S1']['hashes'] == summaries['S2']['hashes'],
        'equals S1 and S2 files'))
    add('CL11', CL11_REPORT, lambda r: ('DONE' in r['label'] and 'FAILED' not in r['label'] and 'OPEN' not in r['label'],
                                       r['label'][:120]))
    return rows


def main(dry):
    sys.path.insert(0, str(HERE))
    import build_fp3
    build = build_fp3.verify_build(LABEL)
    rows = receipts()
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
