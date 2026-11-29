"""Seal FP4 gates 1-4 and the new S reference after both same-binary G5 runs passed."""

import hashlib
import json
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
BUILD = HERE / 'build690'
LABEL = 'FP4: final proof reuses accepted bounds; standing checks and the two-run rule passed'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def main():
    status = read(BUILD / 'build_status.json')
    assert status['passed'] and status['build'] == 690
    scoped = HERE / 'controls/build690/step1_scoped.json'
    s1, s2 = (HERE / f'G5/build690/{part}/case_summary.json' for part in ('S1', 'S2'))
    one, two = read(s1), read(s2)
    assert one['status'] == two['status'] == 'passed', (one['status'], two['status'])
    assert two['comparison']['equal'] and one['hashes'] == two['hashes']
    for row in (one, two):
        assert row['binary_sha256'] == status['binary_sha256']
    head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=HERE, text=True).strip()
    assert not subprocess.check_output(['git', 'diff', '--name-only', status['source_commit'], '--', 'Common', 'SU2_CFD',
                                        'UnitTests', 'TestCases', 'config_template.cfg'], cwd=HERE.parents[5])
    pins = [BUILD / 'build_status.json', BUILD / 'source_pins.json', scoped, s1, s2]
    reference = {'item': 'FP4', 'mode': 'S', 'build': 690, 'binary_sha256': status['binary_sha256'],
                 'source_commit': status['source_commit'], 'workflows': {'S': {'payload_hashes': one['hashes'],
                 'runs': [str(s1), str(s2)]}}, 'previous_reference': 'CAP1/accepted_reference.json'}
    (HERE / 'accepted_reference.json').write_text(json.dumps(reference, indent=2) + '\n')
    pins.append(HERE / 'accepted_reference.json')
    seal = {'build': 690, 'binary_sha256': status['binary_sha256'], 'test_binary_sha256': status['test_binary_sha256'],
            'source_pins_sha256': status['source_pins_sha256'], 'status': 'passed', 'passed': True, 'label': LABEL,
            'source_commit': status['source_commit'], 'checkout_commit': head,
            'build_status': {'path': str(BUILD / 'build_status.json'), 'sha256': sha(BUILD / 'build_status.json')},
            'gates': ['build', 'fixtures', 'scoped', 'S1', 'S2'],
            'reference': {'path': str(HERE / 'accepted_reference.json'), 'sha256': sha(HERE / 'accepted_reference.json')},
            'pins': {str(path): sha(path) for path in pins}}
    (BUILD / 'section3.json').write_text(json.dumps(seal, indent=2) + '\n')
    print(LABEL)


if __name__ == '__main__':
    main()
