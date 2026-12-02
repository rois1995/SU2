"""ZR2 gate 4.2: the configuration fixtures, run as separately launched one-rank processes of test_driver (build 693).

Two parts, each its own process (no mpirun), nice 19, single-threaded libraries, a 600 s wrapper timeout:
- fixtures: `[NativeLocalPatchConfig]` (key omitted with / without the surface option, explicit NO, explicit YES with
  the surface option). Passes on exit 0, Catch "All tests passed" with at least FIXTURE_CASES_MIN test cases, and no
  rejection message in the output.
- reject: the hidden case `[.][NativeLocalPatchConfigReject]` (explicit YES without the surface option), which aborts
  through SU2_MPI::Error. Passes on a non-zero exit that is not the wrapper timeout (124) AND the existing message
  "ADAP_NATIVE_LOCAL_PATCH requires ADAP_NATIVE_LOCAL_SURFACE= YES." in its output (ZR2-06: an unrelated launch
  failure cannot pass).
Receipt: config_reject/build<label>/receipt.json (written once; a rerun verifies and reuses it). Exit 0 passed,
1 FAILED, 75 OPEN (wrapper timeout).
"""

from argparse import ArgumentParser
from pathlib import Path
import re
import sys

import build_fp3

cut = build_fp3.cut
HERE = build_fp3.HERE
SELF = Path(__file__).resolve()
MESSAGE = 'ADAP_NATIVE_LOCAL_PATCH requires ADAP_NATIVE_LOCAL_SURFACE= YES.'
FIXTURE_CASES_MIN = 2  # the staged fixture file has two visible test cases with the four conditions
SECONDS = 600
PARTS = {'fixtures': '[NativeLocalPatchConfig]', 'reject': '[NativeLocalPatchConfigReject]'}
ENVIRONMENT = {'OMP_NUM_THREADS': '1', 'OPENBLAS_NUM_THREADS': '1', 'MKL_NUM_THREADS': '1', 'OMPI_MCA_osc': 'pt2pt',
               'SU2_NATIVE_GEOMETRY_WORK_TRACE': '0', 'SU2_NATIVE_FP3_PROBE': '0'}
UNSET = ('SU2_NATIVE_CONFORMING_WITNESS',)
ANSI = re.compile(r'\x1b\[[0-9;]*m')
PASSED = re.compile(r'All tests passed \((\d+) assertions? in (\d+) test cases?\)')
EXIT = {'passed': 0, 'FAILED': 1, 'OPEN': 75}


def command(case, binary, selector):
    argv = ['env', '-C', str(case), *(word for name in UNSET for word in ('-u', name)),
            *(f'{key}={value}' for key, value in ENVIRONMENT.items()), f'TMPDIR={build_fp3.TMP}',
            'nice', '-n', '19', '/usr/bin/time', '-v', '-o', str(case / 'time.txt'), 'timeout', str(SECONDS),
            str(binary), selector]
    assert 'mpirun' not in argv
    return argv


def judge(part, returncode, output):
    """(status, finding) of one part from its exit code and its output (ANSI removed)."""
    text = ANSI.sub('', output)
    has_message = MESSAGE in text
    if returncode == 124:
        return 'OPEN', {'field': 'wrapper timeout', 'seconds': SECONDS}
    if part == 'reject':
        if returncode == 0:
            return 'FAILED', {'field': 'exit code', 'expected': 'non-zero', 'actual': 0}
        if not has_message:
            return 'FAILED', {'field': 'rejection message', 'expected': MESSAGE, 'actual': 'absent',
                              'exit_code': returncode}
        return 'passed', None
    summary = PASSED.search(text)
    if returncode != 0:
        return 'FAILED', {'field': 'exit code', 'expected': 0, 'actual': returncode}
    if not summary or int(summary[2]) < FIXTURE_CASES_MIN:
        return 'FAILED', {'field': 'Catch summary', 'expected': f'All tests passed in >= {FIXTURE_CASES_MIN} cases',
                          'actual': summary[0] if summary else None}
    if has_message:
        return 'FAILED', {'field': 'rejection message in the fixtures run'}
    return 'passed', None


def run_part(root, binary, part):
    case = root / part
    if (case / 'test_wait.json').is_file():
        wait = cut.read(case / 'test_wait.json')
    else:
        assert not case.exists(), f'{case} exists without a terminal receipt; inspect it (R3) before a rerun'
        case.mkdir(parents=True)
        argv = command(case, binary, PARTS[part])
        cut.save(case / 'command.json', {'argv': argv, 'ranks': 1, 'selector': PARTS[part], 'seconds_limit': SECONDS})
        try:
            wait = cut.run_gate(case, 'test', argv)
        except RuntimeError:  # run_gate raises on a non-zero exit; the reject part expects one
            wait = cut.read(case / 'test_wait.json')
    assert wait['terminal'] and cut.terminal(wait['controller'])
    log = case / 'test_outer.log'
    output = log.read_text(errors='replace')
    status, finding = judge(part, wait['returncode'], output)
    summary = PASSED.search(ANSI.sub('', output))
    return {'status': status, 'first_difference': finding, 'selector': PARTS[part], 'exit_code': wait['returncode'],
            'message_found': MESSAGE in ANSI.sub('', output), 'catch_summary': summary[0] if summary else None,
            'pins': {str(path): cut.sha(path) for path in (case / 'command.json', case / 'test_wait.json', log,
                                                            case / 'time.txt') if path.is_file()}}


def run(label):
    build_fp3.verify_order()
    receipt = build_fp3.verify_build(label)
    root = HERE / 'config_reject' / f'build{label}'
    result = root / 'receipt.json'
    if result.is_file():
        saved = cut.read(result)
        assert saved['build'] == label and saved['test_binary_sha256'] == receipt['test_binary_sha256']
        assert all(cut.sha(path) == digest for path, digest in saved['pins'].items())
        print(f'ZR2 gate 4.2 {saved["status"]} (sealed): {result}', flush=True)
        return saved['status']
    binary = Path(receipt['test_binary'])
    parts = {part: run_part(root, binary, part) for part in PARTS}
    statuses = [row['status'] for row in parts.values()]
    status = 'FAILED' if 'FAILED' in statuses else 'OPEN' if 'OPEN' in statuses else 'passed'
    pins = {str(path): cut.sha(path) for path in (SELF, HERE / 'build_fp3.py', build_fp3.ORDER,
                                                   HERE / f'build{label}' / 'build_status.json')}
    for row in parts.values():
        pins.update(row['pins'])
    record = {'build': label, 'test_binary': str(binary), 'test_binary_sha256': receipt['test_binary_sha256'],
              'status': status, 'passed': status == 'passed', 'message': MESSAGE, 'parts': parts, 'pins': pins}
    cut.save(result, record)
    print(f'ZR2 gate 4.2 {status}: ' + ', '.join(f'{part} {row["status"]} (exit {row["exit_code"]}, message '
                                                 f'{row["message_found"]}, {row["catch_summary"]})'
                                                 for part, row in parts.items()) + f'; receipt {result}', flush=True)
    return status


def self_check():
    """Dry: the command lines and the judgement on synthetic outputs; no binary is started."""
    case = Path('/nonexistent/case')
    for part, selector in PARTS.items():
        argv = command(case, Path('/build/UnitTests/test_driver'), selector)
        assert argv[-2:] == ['/build/UnitTests/test_driver', selector] and argv[argv.index('timeout') + 1] == '600'
        assert argv[3:5] == ['-u', 'SU2_NATIVE_CONFORMING_WITNESS'] and 'SU2_NATIVE_FP3_PROBE=0' in argv
    abort = (f'Error in "Run": \n-------\n{MESSAGE}\n------\n'
             '--------------------------------------------------------------------------\nMPI_ABORT was invoked\n')
    cases = (
        ('reject', 1, abort, 'passed'),
        ('reject', 134, '\x1b[31m' + MESSAGE + '\x1b[0m', 'passed'),
        ('reject', 0, abort, 'FAILED'),                      # no abort
        ('reject', 1, 'No test cases matched', 'FAILED'),    # unrelated failure, no message
        ('reject', 124, abort, 'OPEN'),                      # wrapper timeout
        ('fixtures', 0, 'All tests passed (8 assertions in 2 test cases)\n', 'passed'),
        ('fixtures', 0, 'All tests passed (2 assertions in 1 test case)\n', 'FAILED'),
        ('fixtures', 2, 'test cases: 2 | 1 passed | 1 failed\n', 'FAILED'),
        ('fixtures', 0, 'No tests ran\n', 'FAILED'),
        ('fixtures', 0, MESSAGE + '\nAll tests passed (8 assertions in 2 test cases)\n', 'FAILED'),
    )
    for part, code, output, expected in cases:
        assert judge(part, code, output)[0] == expected, (part, code, output, judge(part, code, output))
    staged = HERE / 'staged_code' / 'CNativeLocalPatchConfig_tests.cpp'
    if staged.is_file():
        text = staged.read_text()
        visible = len(re.findall(r'TEST_CASE\([^)]*"\[NativeLocalPatchConfig\]"\)', text, re.S))
        hidden = len(re.findall(r'"\[\.\]\[NativeLocalPatchConfigReject\]"', text))
        print(f'Staged fixture file: {visible} visible [NativeLocalPatchConfig] cases, {hidden} hidden reject case.')
    state = 'present' if (HERE / 'build693' / 'build_status.json').is_file() else 'absent (run refuses)'
    print(f'ZR2 gate 4.2 runner self-check passed: {len(cases)} judgements; build693 receipt {state}.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check()
    else:
        assert args.label == build_fp3.LABEL, f'ZR2 runs gate 4.2 on build{build_fp3.LABEL}'
        raise SystemExit(EXIT[run(args.label)])
