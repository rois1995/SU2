"""Run the pinned TOL1 negative seam fixture and the TOL2 subdivision fixture."""

from argparse import ArgumentParser
import os
from pathlib import Path
import signal
import subprocess
from tempfile import TemporaryDirectory
import xml.etree.ElementTree as ET

from build_fp3 import HERE, cut, require_no_reviewer, verify_build

TAGS = ('TOL1Seam', 'TOL2')
SECONDS = 5400


def read_result(log):
    try:
        tree = ET.parse(log)
    except ET.ParseError:
        return [], False, [], None
    cases = tree.findall('.//TestCase')
    reports = [case.find('OverallResult') for case in cases]
    success = bool(cases) and all(row is not None and row.get('success') == 'true' for row in reports)
    observations = [line.strip() for text in tree.getroot().itertext()
                    for line in text.splitlines() if line.strip().startswith('TOL2_FIXTURE ')]
    failed = tree.find('.//Expression[@success="false"]')
    first_difference = ({'line': int(failed.get('line')), 'assertion': (failed.findtext('Original') or '').strip(),
                         'observed': (failed.findtext('Expanded') or '').strip()} if failed is not None else None)
    if first_difference is None and (error := tree.find('.//Exception')) is not None:
        first_difference = {'exception': (error.text or '').strip()}
    return [case.get('name') for case in cases], success, observations, first_difference


def invoke(root, binary, tag):
    require_no_reviewer()
    case = root / tag
    case.mkdir()
    preflight, stdout, stderr = (case / name for name in ('host_preflight.json', 'stdout', 'stderr'))
    subprocess.run([cut.PYTHON, '-B', str(cut.PREFLIGHT), str(preflight)], check=True, cwd=cut.REPO)
    settings = dict.fromkeys(('OMP_NUM_THREADS', 'OPENBLAS_NUM_THREADS', 'MKL_NUM_THREADS'), '1')
    settings.update(OMPI_MCA_osc='pt2pt', TMPDIR=str(HERE.parents[4] / 'build-integrated-v2/compile-tmp'))
    environment = {key: value for key, value in os.environ.items() if not key.startswith('SU2_NATIVE_')} | settings
    argv = ['nice', '-n', '19', str(binary), f'[{tag}]', '-s', '-r', 'xml']
    with stdout.open('wb') as out, stderr.open('wb') as err:
        process = subprocess.Popen(argv, cwd=case, env=environment, stdout=out, stderr=err, start_new_session=True)
        handle = cut.actual_identity(process.pid)
        timed_out = False
        try:
            process.wait(timeout=SECONDS)
        except subprocess.TimeoutExpired:
            timed_out = True
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
    names, success, observations, first = read_result(stdout)
    # Keep explicit normal-output observations if the Catch version emits them outside its XML.
    if not observations:
        observations = [line.strip() for line in stdout.read_text(errors='replace').splitlines()
                        if line.strip().startswith('TOL2_FIXTURE ')]
    terminal = cut.terminal(handle)
    record = dict(name=tag, argv=argv, settings=settings, returncode=process.returncode,
                  child=handle, terminal=terminal, timed_out=timed_out, seconds_limit=SECONDS,
                  selected_tests=names, observations=observations, first_difference=first,
                  stdout=str(stdout), stderr=str(stderr),
                  host_preflight=str(preflight), passed=terminal and not timed_out and process.returncode == 0
                  and success and len(names) == 1)
    receipt = case / 'receipt.json'
    cut.save(receipt, record)
    print(f'{tag}: {"passed" if record["passed"] else "FAILED"}', flush=True)
    return record, [preflight, stdout, stderr, receipt]


def execute(label):
    build = verify_build(label)
    binary = Path(build['test_binary'])
    folder = HERE / f'build{label}'
    result = folder / 'fixtures.json'
    fingerprints = {key: build[key] for key in ('build', 'binary_sha256', 'test_binary_sha256', 'source_pins_sha256')}
    if result.is_file():
        saved = cut.read(result)
        assert all(saved[key] == value for key, value in fingerprints.items()), result
        assert all(cut.sha(path) == digest for path, digest in saved['pins'].items()), result
        return saved['passed']
    root = folder / 'fixtures' / str(os.getpid())
    root.mkdir(parents=True)
    cases = []
    evidence = [Path(__file__).resolve(), cut.PREFLIGHT, folder / 'build_status.json']
    for tag in TAGS:
        row, paths = invoke(root, binary, tag)
        cases.append(row)
        evidence.extend(paths)
        if not row['passed']:
            break
    passed = len(cases) == len(TAGS) and all(row['passed'] for row in cases)
    assert verify_build(label) == build
    cut.save(result, {
        **fingerprints,
        'status': 'passed' if passed else 'FAILED', 'passed': passed, 'cases': cases,
        'failure_kind': None if passed else ('result' if cases[-1]['first_difference'] else 'measurement'),
        'first_difference': None if passed else {
            'fixture': cases[-1]['name'], 'expected_cases': 1, 'selected_tests': cases[-1]['selected_tests'],
            'returncode': cases[-1]['returncode'], 'assertion': cases[-1]['first_difference'],
        },
        'pins': {str(path): cut.sha(path) for path in evidence},
    })
    return passed


def self_check():
    with TemporaryDirectory(prefix='tol2-fixture-') as temp:
        log = Path(temp) / 'test.xml'
        template = '<Catch><Group><TestCase name="example">{}</TestCase></Group></Catch>'
        log.write_text(template.format('<StdOut>TOL2_FIXTURE height=1</StdOut><OverallResult success="true"/>'))
        assert read_result(log) == (['example'], True, ['TOL2_FIXTURE height=1'], None)
        log.write_text(template.format('<Expression success="false" line="123"><Original>size == 1</Original>'
                                       '<Expanded>0 == 1</Expanded></Expression><OverallResult success="false"/>'))
        assert read_result(log) == (['example'], False, [], {'line': 123, 'assertion': 'size == 1', 'observed': '0 == 1'})


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('build', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        self_check()
    elif args.build is None:
        parser.error('the frozen build number is required')
    else:
        raise SystemExit(not execute(args.build))
