"""PREP1 identity of the surface-enabled multi-rank paths with an explicit NO, the witness off or a probe (QC1 gate 5.3,
relabelled). PREP1 is an identity item: these paths must stay byte- and row-identical.

Copied from SURF1A/check_no_identity.py; changed: labels, the control side is now SURF1A build 698 (SURF1A's own
build-698 replays and record, the archived build-698 test driver zr_drv/test_driver_surf1a_698), the replay runner is
PREP1/run_replay.py (units su2-prep1-<label>), and the comparator and the self-check mesh record are SURF1A's files,
read by path (SURF1A/compare_rows_strict.py, SURF1A/identity_selfcheck.json; unchanged, committed). The SURF1A text:
Five pairs of the frozen G5 event-1 replay (run_replay.py --patch-no: the ZR2 G5 run.cfg plus
`ADAP_NATIVE_LOCAL_PATCH= NO`, which ZR2 2.3 inserts for every historical S control), each once with the build-698 test
driver and once with the build-699 test driver (PREP1 build tree). The build-698 side is SURF1A's own replay of the
same pair (SURF1A/run_<pair>698, the B side of SURF1A/controls/build698/no_identity.json, committed): it is reused
read-only, never relaunched, and must still hold the digests SURF1A recorded. A missing SURF1A replay refuses (no
build-698 relaunch here):
  NO   ordinary S with the explicit NO (PC1 reference path);
  WOFF the witness-off control: SU2_NATIVE_CONFORMING_WITNESS=0 (ZR2 2.3 inserts NO);
  PRB2, PRB3, PRB4  the lab probe controls SU2_NATIVE_FP3_PROBE=2, 3, 4 (each has its own historical S reference; a
       probe also disables patches; ZR2 2.3 inserts NO).
Gate for each pair:
both accepted, the same output mesh bytes (frozen_geometry_accepted.su2 and its .native_ref when present), every rank
row identical under CO1's strict comparator (compare_rows_strict.py) with the PREP1 report rule (rev 6, Codex PREP1
pass 5, blocker 1; PREP1_PLAN.md 2.3: the calls and seconds of the `communication` timer rows of phase `preparation` are
a report, every other field stays exact), the `Native3D curved mobility:` lines of every rank equal (setup_work
included), and no QC1, PORT1A or SURF1A row in either run
(no NATIVE3D_LOCAL_PATCH, NATIVE3D_LOCAL_FOCUS, NATIVE3D_LOCAL_PORT1, NATIVE3D_LOCAL_SURF1 row). Resumable: a finished
replay folder is reused after its checks. Output: controls/build699/no_identity.json (all five pairs).

Usage: check_no_identity.py 699 | --self-check
"""
from argparse import ArgumentParser
import hashlib
import json
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 699
A_LABEL = 698
# The archived byte copy of the build-698 test driver (the shared build tree holds build 699 after the build); its
# digest must be the SURF1A build-698 receipt's. The serial fixture identity runs it; the replay pairs reuse SURF1A's
# runs. gate_chain.sh makes the copy before the build when it is absent.
A_DRIVER = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_surf1a_698'
SURF1A = NIGHT / 'SURF1A'
SURF1A_RECORD = SURF1A / 'controls/build698/no_identity.json'  # committed; its B side = the build-698 replays reused
COMPARATOR = SURF1A / 'compare_rows_strict.py'  # reused by path (unchanged CO1 strict comparator)
SELFCHECK_MESHES = SURF1A / 'identity_selfcheck.json'  # reused by path (sealed QC2 A/B mesh digests)
OUTPUTS = ('frozen_geometry_accepted.su2', 'frozen_geometry_accepted.su2.native_ref')
NO_LINE = 'ADAP_NATIVE_LOCAL_PATCH= NO'
QC1_ROWS = re.compile(r'NATIVE3D_LOCAL_(?:PATCH|FOCUS|PORT1|SURF1) ')  # QC1, PORT1A, SURF1A rows
WITNESS_OFF = 'NATIVE_SURFACE_CONFORMING_WITNESS enabled=0'
RECORD = re.compile(r'NATIVE3D_TIMER_SUMMARY\b(.*?)(?=NATIVE3D_[A-Z0-9_]+\b|$)')
STAMP = re.compile(r'(?:\w{3} \w{3} +\d{1,2} \d\d:\d\d:\d\d \d{4})?(?:\[\d+,\d+\])?<(?:stdout|stderr)>:')
# (Codex QC1 pass 4, blocker 6) The sealed baseline of the five replay inputs: FP0 case B and the ZR2 G5 run.cfg with
# the explicit-NO line appended (run_replay.py --patch-no). Every case must hold exactly these digests.
SEALED_INPUTS = {
    'm6.su2': '8c839170eb5e359f7de6a41434aa6a9c2d620053f37de6d9360bd04d2a63088b',
    'm6.su2.native_ref': '2e99fb7870e2c718f110da8509e4c0f7e746ce138e7f27ab57aa0dedbb6c42de',
    'baseline_euler_seed.dat': '1eaee788bd62bd92a92ec539577dcbcfc0f8042dcbcec23adb04e825bb01a880',
    'sensor.bin': '55fbb8deeb5ea2b91b5233e1573ca8c94269c17524c7f1d8715c566730964ccb',
    'run.cfg': '19426a36b9eb0a64ff2369001296b63a77c77060bfd019aad8467fcca61c0750',
}
PAIRS = {'NO': (), 'WOFF': ('SU2_NATIVE_CONFORMING_WITNESS=0',), 'PRB2': ('SU2_NATIVE_FP3_PROBE=2',),
         'PRB3': ('SU2_NATIVE_FP3_PROBE=3',), 'PRB4': ('SU2_NATIVE_FP3_PROBE=4',)}


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load(name, path):
    spec = spec_from_file_location(name, path)
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def control_receipt():
    """The SURF1A build-698 receipt as the PREP1 build module authenticates it (baseline: committed evidence)."""
    sys.path.insert(0, str(HERE))
    import build_fp3
    surf1a, _ = build_fp3.baseline()
    assert surf1a['passed'] and surf1a['build'] == A_LABEL, surf1a['build']
    return build_fp3, surf1a


def drivers():
    """A = the archived build-698 test driver (its sha is the SURF1A build-698 receipt's); B = the build-699 test driver
    as the PREP1 build module authenticates it."""
    # (Codex QC1 pass 11, blocker 2) The build-698 control digest comes from the baseline receipt that build_fp3
    # authenticates against the committed evidence, never from a working-copy file.
    build_fp3, surf1a = control_receipt()
    assert sha(A_DRIVER) == surf1a['test_binary_sha256'], A_DRIVER
    receipt = build_fp3.verify_build(LABEL)
    b_driver = Path(receipt['test_binary'])
    assert sha(b_driver) == receipt['test_binary_sha256'], b_driver
    assert surf1a['test_binary_sha256'] != receipt['test_binary_sha256'], 'the control and the candidate are one driver'
    return {'A': (A_DRIVER, surf1a['test_binary_sha256']), 'B': (b_driver, receipt['test_binary_sha256'])}


def surf1a_side(name, extra_env, compare_rows):
    """The build-698 replay of one pair: SURF1A's own run (SURF1A/run_<name>698), read-only. It must be the B side of
    the committed SURF1A record, with the build-698 driver, the same environment, and every digest SURF1A recorded
    (launch, sealed inputs, output meshes, six streams, acceptance record and stderr streams); check_case re-derives them
    now."""
    _, surf1a = control_receipt()
    record = json.loads(committed_evidence(SURF1A_RECORD).read_text())
    assert record['passed'] and record['build'] == A_LABEL, SURF1A_RECORD
    saved = record['pairs'][name]
    case = SURF1A / f'run_{name}{A_LABEL}'
    assert saved['passed'] and saved['env'] == list(extra_env) and saved['B']['case'] == str(case), (name, saved['B']['case'])
    assert (case / 'construction_result.json').is_file(), f'{case}: the SURF1A build-698 replay is missing (no relaunch here)'
    launch = json.loads((case / 'launch.json').read_text())
    assert launch.get('extra_env', {}) == dict(item.split('=', 1) for item in extra_env), case
    now = check_case(case, surf1a['test_binary_sha256'], compare_rows)
    for key in ('driver_sha256', 'inputs', 'outputs', 'launch_sha256', 'streams', 'evidence', 'accepted', 'final_cells'):
        assert now[key] == saved['B'][key], (case, key)
    return case


def committed_evidence(path):
    """build_fp3.from_base: the file equals its committed copy (at BASE, or at DECLARED_PARENT while BASE is FILL_ME)."""
    return control_receipt()[0].from_base(path)


def replay(label, driver, extra_env):
    case = HERE / f'run_{label}'
    if not (case / 'construction_result.json').is_file():
        assert not case.exists(), f'{case} exists without a result; inspect it before a new launch'
        subprocess.run([sys.executable, '-B', str(HERE / 'run_replay.py'), label, '--no-perf', '--patch-no',
                        '--driver', str(driver), *(word for item in extra_env for word in ('--env', item))],
                       check=True, cwd=HERE)
    launch = json.loads((case / 'launch.json').read_text())
    assert launch.get('extra_env', {}) == dict(item.split('=', 1) for item in extra_env), case
    return case


def final_summary_ok(compare_rows, path, rank):
    """(Codex QC1 passes 8 and 9, blocker 2) The comparator's rows of the stream (`row_parts`, `parse_stream`): its rank
    closes an event with its final remesh summary, and that row's raw text holds every field exactly once, with
    rank = the stream's rank, ranks = 6, fixedstorage = 4120 and the timing fields present; the file ends with a
    complete line."""
    if not Path(path).read_bytes().endswith(b'\n'):
        return False
    # (Codex QC1 pass 10, blocker 3) EVERY summary row the comparator reads holds exactly one fixedstorage=4120.
    with Path(path).open(errors='replace') as stream:
        for raw in stream:
            for part in compare_rows.row_parts(raw):
                if part.startswith('NATIVE3D_TIMER_SUMMARY') and re.findall(r'(?:^|\s)fixedstorage=(\S+)', part) != ['4120']:
                    return False
    closing = []
    with Path(path).open(errors='replace') as stream:
        for raw in stream:
            for part in compare_rows.row_parts(raw):
                if not part.startswith('NATIVE3D_TIMER_SUMMARY '):
                    continue
                pairs = re.findall(r'(\w+)=(\S+)', part)
                fields = dict(pairs)
                if fields.get('root') == 'remesh' and fields.get('boundary') == 'final' and fields.get('rank') == str(rank):
                    closing.append(pairs)
    if not closing:
        return False
    pairs = closing[-1]
    keys = [key for key, _ in pairs]
    fields = dict(pairs)
    events = [row for row in compare_rows.parse_stream(path, rank) if row['tag'] == 'NATIVE3D_TIMER_SUMMARY'
              and row['fields'].get('rank') == str(rank) and row['fields'].get('root') == 'remesh'
              and row['fields'].get('boundary') == 'final']
    return (len(keys) == len(set(keys)) and len(events) == len(closing) and fields.get('ranks') == '6'
            and fields.get('fixedstorage') == '4120'
            and all(key in fields for key in ('root_seconds', 'sumexclusive', 'unattributed', 'coverage')))


def check_case(case, driver_sha, compare_rows):
    launch = json.loads((case / 'launch.json').read_text())
    assert launch['driver_sha256'] == driver_sha and launch.get('returncode') == 0, case
    lines = (case / 'run.cfg').read_text().splitlines()
    assert sum(line.strip() == NO_LINE for line in lines) == 1 and lines[-1].strip() == NO_LINE, case
    # (Codex QC1 pass 15, blocker 3) each evidence digest is computed from the same bytes that are validated
    evidence = {str(case / 'construction_result.json'): (case / 'construction_result.json').read_bytes()}
    result = json.loads(evidence[str(case / 'construction_result.json')])
    assert result['accepted'], case
    # (Codex QC1 pass 3, blocker 6) The output mesh must exist, and every input of the case keeps its sealed digest.
    assert (case / OUTPUTS[0]).is_file(), case
    assert launch['inputs'] == SEALED_INPUTS, (case, launch['inputs'])
    for name, digest in SEALED_INPUTS.items():
        assert sha(case / name) == digest, (case, name)
    streams = sorted(case.glob('rank_output/*/rank.*/stdout'))
    qc1 = [str(path) for path in streams if QC1_ROWS.search(path.read_text(errors='replace'))]
    # (Codex QC1 pass 10, blocker 4) The witness setting each rank actually used: the witness-off marker on stderr on
    # every rank exactly when the pair sets SU2_NATIVE_CONFORMING_WITNESS=0; no inherited native variable.
    assert launch.get('manager_native_env') == [], case
    witness_off = launch.get('extra_env', {}).get('SU2_NATIVE_CONFORMING_WITNESS') == '0'
    errors = sorted(case.glob('rank_output/*/rank.*/stderr'))
    assert len(errors) == 6, case
    evidence.update({str(path): path.read_bytes() for path in errors})
    marked = [WITNESS_OFF in evidence[str(path)].decode(errors='replace') for path in errors]
    assert all(marked) if witness_off else not any(marked), (case, marked)
    # (Codex QC1 pass 6, blocker 3) Each of the six rank streams holds its rank's final remesh summary, so an empty or
    # cut stream cannot compare as identical.
    assert len(streams) == 6, (case, len(streams))
    for path in streams:
        assert final_summary_ok(compare_rows, path, int(path.parent.name.split('.')[1])), path
    return {'case': str(case), 'driver_sha256': launch['driver_sha256'], 'inputs': launch['inputs'],
            'accepted': result['accepted'], 'seconds': result['seconds'],
            'final_cells': result['final_cells'], 'outputs': {name: sha(case / name) for name in OUTPUTS
                                                              if (case / name).is_file()},
            'patch_or_focus_rows': qc1, 'launch_sha256': sha(case / 'launch.json'),
            # (Codex QC1 pass 5, blocker 2) the six rank streams the comparison read, for adoption to re-verify
            'streams': {str(path): sha(path) for path in sorted(case.glob('rank_output/*/rank.*/stdout'))},
            # (Codex QC1 pass 14, blocker 3) the acceptance record and the six stderr streams the witness check read
            'evidence': {path: hashlib.sha256(data).hexdigest() for path, data in evidence.items()}}


# (Codex PREP1 pass 5, blocker 1) PREP1 adds collectives in the preparation phase (the agreement and the elections of
# the shared edge step; PREP1_PLAN.md 2.3): the calls and seconds of the `communication` timer rows of phase
# `preparation` are a report. The rows keep their place and every other field of them and of every other row is exact.
REPORT_PHASE, REPORT_OPERATION = 'preparation', 'communication'
REPORT_FIELDS = ('calls', 'inclusive_call_seconds', 'exclusive_seconds')


def split_report(rows):
    """The parsed rows of one stream with the report fields removed from the preparation communication timer rows, and
    those fields (with the row's boundary) in stream order."""
    kept, report = [], []
    for row in rows:
        fields = row['fields']
        if (row['tag'] == 'NATIVE3D_TIMER' and fields.get('phase') == REPORT_PHASE
                and fields.get('operation') == REPORT_OPERATION):
            report.append({key: fields.get(key) for key in ('boundary', *REPORT_FIELDS)})
            row = {**row, 'fields': {key: value for key, value in fields.items() if key not in REPORT_FIELDS}}
        kept.append(row)
    return kept, report


PREP_IDENTITY = []  # prep_identity.py, loaded by path on first use


def mobility_lines(path):
    """The `Native3D curved mobility:` lines of one stream (prep_identity.mobility_of_stream, read by path)."""
    if not PREP_IDENTITY:
        PREP_IDENTITY.append(load('prep1_identity_lines', HERE / 'prep_identity.py'))
    return PREP_IDENTITY[0].mobility_of_stream(path)


def compare_streams_prep1(compare_rows, label, old_streams, new_streams):
    """compare_rows.compare_streams with the PREP1 report rule: the same row-by-row comparison (compare_rank) of every
    rank, after split_report on both sides; the mobility lines of every rank must be equal. The report fields are
    returned beside the decision."""
    assert sorted(old_streams) == sorted(new_streams) == list(compare_rows.RANKS), (sorted(old_streams),
                                                                                    sorted(new_streams))
    result = {'label': label, 'reference': {r: str(p) for r, p in old_streams.items()},
              'candidate': {r: str(p) for r, p in new_streams.items()}, 'ranks': {}, 'report': {},
              'first_difference': None, 'differences': 0}
    for rank in sorted(old_streams):
        old_rows, old_report = split_report(compare_rows.parse_stream(old_streams[rank], rank))
        new_rows, new_report = split_report(compare_rows.parse_stream(new_streams[rank], rank))
        failures = compare_rows.compare_rank(rank, old_rows, new_rows)
        old_lines, new_lines = mobility_lines(old_streams[rank]), mobility_lines(new_streams[rank])
        if old_lines != new_lines:
            failures.append({'rank': rank, 'mobility_lines': [old_lines, new_lines]})
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'differences': len(failures)}
        result['report'][rank] = {'reference': old_report, 'candidate': new_report}
        result['differences'] += len(failures)
        if failures and result['first_difference'] is None:
            result['first_difference'] = failures[0]
    result['identical'] = result['first_difference'] is None
    return result


def report_rule_self_check(compare_rows, case):
    """(Codex PREP1 pass 5, blocker 1) The report rule on edited copies of the six streams of `case`: +6 calls on every
    preparation communication row pass (and fail under the plain strict comparator); a changed setup_work, a changed
    preparation import call count or +6 construction communication calls fail. setup_work is not in a NATIVE3D row:
    the plain comparator does not see it, the mobility-line check of the rule does."""
    streams = compare_rows.rank_streams(case)
    prep_comm = re.compile(r'(phase=preparation operation=communication calls=)(\d+)')
    # name: (edit of one rank's text, verdict with the rule, verdict of the plain strict comparator)
    edits = {
        'plus6': (lambda rank, text: prep_comm.sub(lambda m: m[1] + str(int(m[2]) + 6), text), True, False),
        'setup_work': (lambda rank, text: re.sub(r'(setup_work=)(\d+)', lambda m: m[1] + str(int(m[2]) + 1), text)
                       if rank == 0 else text, False, True),
        'import': (lambda rank, text: re.sub(r'(phase=preparation operation=import calls=)(\d+)',
                                             lambda m: m[1] + str(int(m[2]) + 1), text, count=1), False, False),
        'construction': (lambda rank, text: re.sub(r'(phase=construction operation=communication calls=)(\d+)',
                                                   lambda m: m[1] + str(int(m[2]) + 6), text), False, False),
    }
    with tempfile.TemporaryDirectory(prefix='prep1-report-') as temp:
        for name, (edit, passes, plain_passes) in edits.items():
            edited = {}
            for rank, path in streams.items():
                text = path.read_text(errors='replace')
                target = Path(temp) / name / f'rank.{rank}' / 'stdout'
                target.parent.mkdir(parents=True)
                target.write_text(edit(rank, text))
                edited[rank] = target
            assert any(edited[r].read_text() != streams[r].read_text(errors='replace') for r in streams), name
            result = compare_streams_prep1(compare_rows, name, streams, edited)
            assert result['identical'] == passes, (name, result['first_difference'])
            plain = compare_rows.compare_streams(name, streams, edited)
            assert plain['identical'] == plain_passes, name
            if name == 'plus6':
                for rank in streams:
                    old, new = (result['report'][rank][side] for side in ('reference', 'candidate'))
                    assert old and [int(r['calls']) + 6 for r in old] == [int(r['calls']) for r in new], rank
    return sorted(edits)


def compare(name, first, second, compare_rows):
    a, b = check_case(*first, compare_rows), check_case(*second, compare_rows)
    streams_a, streams_b = compare_rows.rank_streams(first[0]), compare_rows.rank_streams(second[0])
    # The comparator reads exactly the streams that were checked and pinned.
    assert sorted(map(str, streams_a.values())) == sorted(a['streams']), first[0]
    assert sorted(map(str, streams_b.values())) == sorted(b['streams']), second[0]
    rows = compare_streams_prep1(compare_rows, f'{name}, build {A_LABEL} vs {LABEL}', streams_a, streams_b)
    record = {'A': a, 'B': b, 'rows': {key: rows.get(key) for key in ('identical', 'first_difference', 'differences',
                                                                      'report')},
              'same_outputs': OUTPUTS[0] in a['outputs'] and a['outputs'] == b['outputs'] and a['inputs'] == b['inputs'],
              'no_patch_rows': not a['patch_or_focus_rows'] and not b['patch_or_focus_rows']}
    record['passed'] = bool(record['rows']['identical'] and record['same_outputs'] and record['no_patch_rows'])
    return record


def main():
    compare_rows = load('prep1_compare_rows_strict', COMPARATOR)
    paths = drivers()
    record = {'build': LABEL, 'reference_build': A_LABEL, 'reference_record': str(SURF1A_RECORD),
              'gate': 'PREP1 identity of the unchanged surface-enabled paths (QC1_PLAN.md 5.3), build 698 vs 699',
              'pairs': {}}
    for name, extra in PAIRS.items():
        first = (surf1a_side(name, extra, compare_rows), paths['A'][1])
        second = (replay(f'{name}{LABEL}', paths['B'][0], extra), paths['B'][1])
        record['pairs'][name] = {'env': list(extra), **compare(name, first, second, compare_rows)}
        print(f"{name}: {'passed' if record['pairs'][name]['passed'] else 'FAILED'}", flush=True)
    record['passed'] = all(pair['passed'] for pair in record['pairs'].values())
    out = HERE / f'controls/build{LABEL}/no_identity.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"PREP1 unchanged-path identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def self_check():
    """Dry: the comparator on two committed replays of one driver (QC2 A/B runs FAB2B and FAB3B: identical rows and
    mesh) and of two behaviours (FAB4A vs FAB2B: different), the QC1 / PORT1A / SURF1A row detector, the case checks,
    and the five reused SURF1A build-698 replays (each re-derived against the committed SURF1A record)."""
    compare_rows = load('prep1_compare_rows_strict', COMPARATOR)
    q = NIGHT / 'QC2'  # (self_check)
    same = compare_rows.compare_streams('FAB2B vs FAB3B', compare_rows.rank_streams(q / 'run_FAB2B'),
                                        compare_rows.rank_streams(q / 'run_FAB3B'))
    other = compare_rows.compare_streams('FAB4A vs FAB2B', compare_rows.rank_streams(q / 'run_FAB4A'),
                                         compare_rows.rank_streams(q / 'run_FAB2B'))
    assert same['identical'] and not other['identical'], (same.get('first_difference'), other.get('first_difference'))
    # (Codex PREP1 pass 5, blocker 1) The PREP1 report rule: the same decisions on these pairs, then the edited copies.
    assert compare_streams_prep1(compare_rows, 'FAB2B vs FAB3B', compare_rows.rank_streams(q / 'run_FAB2B'),
                                 compare_rows.rank_streams(q / 'run_FAB3B'))['identical']
    assert not compare_streams_prep1(compare_rows, 'FAB4A vs FAB2B', compare_rows.rank_streams(q / 'run_FAB4A'),
                                     compare_rows.rank_streams(q / 'run_FAB2B'))['identical']
    edits = report_rule_self_check(compare_rows, q / 'run_FAB2B')
    # Where present (not committed): the PREP1 value A/B pair, build 698 vs the scratch-5 code on ST1 (same inputs).
    ab = (HERE / 'run_V1A', HERE / 'run_V2B')
    ab_checked = all((case / 'rank_output').is_dir() for case in ab)
    if ab_checked:
        pair = [compare_rows.rank_streams(case) for case in ab]
        assert compare_streams_prep1(compare_rows, 'V1A vs V2B', *pair)['identical']
        assert not compare_rows.compare_streams('V1A vs V2B', *pair)['identical']
    # The replay meshes are not committed (17 MB): their digests are sealed in identity_selfcheck.json and re-derived
    # when the meshes exist (Codex QC1 pass 9, blocker 4).
    meshes = json.loads(SELFCHECK_MESHES.read_text())['meshes']
    for case, digest in meshes.items():
        if (q / case / OUTPUTS[0]).is_file():
            assert sha(q / case / OUTPUTS[0]) == digest, case
    assert meshes['run_FAB2B'] == meshes['run_FAB3B'] != meshes['run_FAB4A']
    assert QC1_ROWS.search((q / 'run_FAB2B/rank_output/1/rank.0/stdout').read_text(errors='replace'))
    assert QC1_ROWS.search('x NATIVE3D_LOCAL_PORT1 rank=0 stage=0 pass=6 split_tried=1\n')  # the PORT1A row
    assert QC1_ROWS.search('x NATIVE3D_LOCAL_SURF1 rank=0 stage=0 pass=6 sweeps=1 tried=1\n')  # the SURF1A row
    assert not QC1_ROWS.search('NATIVE3D_LOCAL_CORE rank=0 stage=0 pass=1 NATIVE3D_LOCAL_SHIFT rank=0\n')
    for case in ('run_FAB2B', 'run_FAB4A'):  # every stream holds its rank's final remesh summary
        for path in sorted((q / case).glob('rank_output/*/rank.*/stdout')):
            assert final_summary_ok(compare_rows, path, int(path.parent.name.split('.')[1])), path
    good = ('NATIVE3D_TIMER_SUMMARY root=remesh boundary=final rank=3 ranks=6 root_seconds=1 sumexclusive=1 '
            'unattributed=0 coverage=1 fixedstorage=4120')
    with tempfile.TemporaryDirectory(prefix='prep1-final-') as temp:
        sample = Path(temp) / 'stdout'
        sample.write_text(good + '\n')
        assert final_summary_ok(compare_rows, sample, 3)
        for bad in (good.replace('rank=3', 'rank=3 rank=99'),         # the comparator reads rank 99
                    good.replace('fixedstorage=4120', 'fixedstorage=9000 fixedstorage=4120'),  # a duplicate field
                    good.replace('ranks=6', 'ranks=1'),                 # a wrong rank count
                    good.replace('root=remesh', 'root=remesh root=x'),  # the comparator reads root x
                    good.replace(' coverage=1', ''),                    # an incomplete record
                    good.replace('4120', '9000')):
            sample.write_text(bad + '\n')
            assert not final_summary_ok(compare_rows, sample, 3), bad
        earlier = ('NATIVE3D_TIMER_SUMMARY root=remesh boundary=construction_entry rank=3 fixedstorage=9000 '
                   'fixedstorage=4120\n')
        sample.write_text(earlier + good + '\n')  # an earlier summary with a hidden wrong value
        assert not final_summary_ok(compare_rows, sample, 3)
        sample.write_text(good)  # an unterminated last line
        assert not final_summary_ok(compare_rows, sample, 3)
    for case in ('run_FAB2B', 'run_FAB4A'):  # default configuration: the four data inputs equal the sealed ones
        launch = json.loads((q / case / 'launch.json').read_text())
        assert all(launch['inputs'][name] == digest for name, digest in SEALED_INPUTS.items() if name != 'run.cfg'), case
    source = NIGHT / 'FP0/cases/B'
    if source.is_dir():  # the frozen case inputs (large, not committed) re-derive the sealed digests where present
        assert all(sha(source / name) == digest for name, digest in SEALED_INPUTS.items() if name != 'run.cfg')
    config = NIGHT / 'ZR2/G5/build693/S1/trial1/full693_run1/run.cfg'
    derived = config.read_bytes() + f'\n{NO_LINE}\n'.encode()
    assert hashlib.sha256(derived).hexdigest() == SEALED_INPUTS['run.cfg']
    # The build-698 side of every pair: SURF1A's replays, unchanged since SURF1A recorded them, without any QC1 / PORT1A /
    # SURF1A row.
    reused = {name: surf1a_side(name, extra, compare_rows) for name, extra in PAIRS.items()}
    for name, case in reused.items():
        streams = sorted(case.glob('rank_output/*/rank.*/stdout'))
        assert not any(QC1_ROWS.search(path.read_text(errors='replace')) for path in streams), case
    print(f'PREP1 report rule: edited FAB2B copies {edits} decide as planned (plus6 passes, the others fail); '
          f'value pair V1A/V2B {"identical with the rule, different without" if ab_checked else "absent (not checked)"}')
    print('PREP1 identity self-check: comparator identical on FAB2B/FAB3B, different on FAB4A/FAB2B; output meshes '
          f'agree; the QC1 / PORT1A / SURF1A row detector finds the patch rows, the PORT1 row and the SURF1 row; sealed '
          f'inputs hold; {len(PAIRS)} pairs: {sorted(PAIRS)}; the build-698 side reuses '
          f'{", ".join(c.name for c in reused.values())} (digests equal to {SURF1A_RECORD.name} of SURF1A, no QC1 / '
          'PORT1A / SURF1A row).')
    return True

if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == LABEL, f'PREP1 checks build{LABEL}'
    raise SystemExit(not main())
