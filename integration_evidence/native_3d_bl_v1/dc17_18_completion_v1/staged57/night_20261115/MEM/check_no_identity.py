"""MEM identity of the surface-enabled multi-rank paths (GB3/check_no_identity.py relabelled for build 702). Changed
for MEM: the control side is GB3 build 701 (GB3's own build-701 replays GB3/run_<pair>701, the B side of the committed
GB3/controls/build701/no_identity.json (the post-glibc record), and the archived build-701 test driver
zr_drv/test_driver_gb3_701); the replay runner is MEM/run_replay.py (units su2-mem-<label>); and every pair is
compared with the MEM report rule (mem_rule.py, MEM_READINGS.txt RM-2) on top of the PREP1 rule: the modelled-byte and
collective fields that MEM1..MEM4 change on purpose (their readings R-5, R-13) are removed from both sides and
reported (`mem` per rank); every other field stays exact (the F1 rule stays applied to no pair; FINAL_CERT rows,
meshes, mobility lines exact). The self-check proves the rule on real streams: GB3's scratch replay BT1 (build-701
code, today) against MEM4's production-driver replay MEM4/S/run_TP (same inputs) is identical with the MEM rule and
different without it. The GB3 text follows (read GB3 -> MEM, F1 700 -> GB3 701, "strict" -> "strict except the MEM
rule").
GB3 identity of the surface-enabled multi-rank paths (F1/check_no_identity.py relabelled for build 701). Changed
for GB3: the control side is F1 build 700 (F1's own build-700 replays F1/run_<pair>700, the B side of the committed
F1/controls/build700/no_identity.json, and the archived build-700 test driver zr_drv/test_driver_f1_700); the replay
runner is GB3/run_replay.py (units su2-gb3-<label>); and the comparison is STRICT in every pair: GB3 changes only
speed (timer calls, work and every row identical), so the F1 report rule of the final-proof rows is applied to NO pair
(RULE_PAIRS is empty; F1_PAIRS keeps naming the pairs with eligible certificates, and the F1 rule code stays for its
self-check). The self-check also proves the strict comparison on the GB3 scratch replays (BT1 vs F1 FT1, BC1 vs F1
FC1: identical without any rule, FINAL_CERT rows and meshes equal). The F1 text follows (read F1 -> GB3, PREP1 699 ->
F1 700, and "the F1 report rule for NO and WOFF" -> "no report rule"):
F1 identity of the surface-enabled multi-rank paths with an explicit NO, the witness off or a probe (QC1 gate 5.3,
relabelled; PREP1's checker with the F1 reading R4-7). F1 is an identity item: these paths keep their output bytes and
every result row.

Copied from PREP1/check_no_identity.py; changed: labels, the control side is now PREP1 build 699 (PREP1's own
build-699 replays PREP1/run_<pair>699, the B side of the committed PREP1/controls/build699/no_identity.json, and the
archived build-699 test driver zr_drv/test_driver_prep1_699), the replay runner is F1/run_replay.py (units
su2-f1-<label>); the comparator and the self-check mesh record stay SURF1A's files, read by path
(SURF1A/compare_rows_strict.py, SURF1A/identity_selfcheck.json), and the mobility-line reader is PREP1/prep_identity.py,
read by path (all unchanged, committed). The PREP1 text:
Five pairs of the frozen G5 event-1 replay (run_replay.py --patch-no: the ZR2 G5 run.cfg plus
`ADAP_NATIVE_LOCAL_PATCH= NO`, which ZR2 2.3 inserts for every historical S control), each once with the build-699 test
driver and once with the build-700 test driver (F1 build tree). The build-699 side is PREP1's own replay of the
same pair: it is reused read-only, never relaunched, and must still hold the digests PREP1 recorded. A missing PREP1
replay refuses (no build-699 relaunch here):
  NO   ordinary S with the explicit NO (PC1 reference path);
  WOFF the witness-off control: SU2_NATIVE_CONFORMING_WITNESS=0 (ZR2 2.3 inserts NO);
  PRB2, PRB3, PRB4  the lab probe controls SU2_NATIVE_FP3_PROBE=2, 3, 4 (each has its own historical S reference; a
       probe also disables patches; ZR2 2.3 inserts NO).
Gate for each pair:
both accepted, the same output mesh bytes (frozen_geometry_accepted.su2 and its .native_ref when present), every rank
row identical under CO1's strict comparator (compare_rows_strict.py) with the PREP1 report rule (PREP1_PLAN.md 2.3: the
calls and seconds of the `communication` timer rows of phase `preparation` are a report; both builds run the PREP1
preparation, so these rows are expected equal) and, for the pairs NO and WOFF only (F1 active: certificates eligible,
six ranks), the F1 report rule (F1_PLAN.md R4-7 and F1_READINGS.txt R4-9 to R4-11: the work rows of the final proof,
list F1_REPORT below, each only at or after the first final_proof timer row of its event, with
proof_reused + proof_computed exact), the `Native3D curved mobility:` lines of every rank equal (setup_work
included), (F1, F1_PLAN.md 6) the NATIVE3D_FINAL_CERT rows of every rank's stderr equal as text (the proof bounds of
every entity, both directions), and no QC1, PORT1A or SURF1A row in either run (no NATIVE3D_LOCAL_PATCH,
NATIVE3D_LOCAL_FOCUS, NATIVE3D_LOCAL_PORT1, NATIVE3D_LOCAL_SURF1 row). PRB2-4 run without certificates (no F1 store,
no F1 collective): they keep PREP1's rule only. Resumable: a finished replay folder is reused after its checks.
Output: controls/build700/no_identity.json (all five pairs).

Usage: check_no_identity.py 701 | --self-check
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
LABEL = 702
A_LABEL = 701
# The archived byte copy of the build-700 test driver (the shared build tree holds build 701 after the build); its
# digest must be the F1 build-700 receipt's. The serial fixture identity runs it; the replay pairs reuse F1's
# runs. gate_chain.sh makes the copy before the build when it is absent (F1's ab_f1.sh made it).
A_DRIVER = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_gb3_701'
SURF1A = NIGHT / 'SURF1A'
PREP1 = NIGHT / 'PREP1'
F1 = NIGHT / 'F1'
GB3 = NIGHT / 'GB3'
BASELINE = GB3  # the item whose build-A_LABEL replays are the control side
BASELINE_RECORD = GB3 / 'controls/build701/no_identity.json'  # committed; its B side = the build-701 replays reused
sys.path.insert(0, str(HERE))
import mem_rule  # noqa: E402  (MEM_READINGS.txt RM-2)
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
    """The F1 build-700 receipt as the GB3 build module authenticates it (baseline: committed evidence)."""
    sys.path.insert(0, str(HERE))
    import build_fp3
    base, _ = build_fp3.baseline()
    assert base['passed'] and base['build'] == A_LABEL, base['build']
    return build_fp3, base


def drivers():
    """A = the archived build-700 test driver (its sha is the F1 build-700 receipt's); B = the build-701 test driver
    as the GB3 build module authenticates it."""
    # (Codex QC1 pass 11, blocker 2) The build-700 control digest comes from the baseline receipt that build_fp3
    # authenticates against the committed evidence, never from a working-copy file.
    build_fp3, base = control_receipt()
    assert sha(A_DRIVER) == base['test_binary_sha256'], A_DRIVER
    receipt = build_fp3.verify_build(LABEL)
    b_driver = Path(receipt['test_binary'])
    assert sha(b_driver) == receipt['test_binary_sha256'], b_driver
    assert base['test_binary_sha256'] != receipt['test_binary_sha256'], 'the control and the candidate are one driver'
    return {'A': (A_DRIVER, base['test_binary_sha256']), 'B': (b_driver, receipt['test_binary_sha256'])}


def baseline_side(name, extra_env, compare_rows):
    """The build-700 replay of one pair: F1's own run (F1/run_<name>700), read-only. It must be the B side of
    the committed F1 record, with the build-700 driver, the same environment, and every digest F1 recorded
    (launch, sealed inputs, output meshes, six streams, acceptance record and stderr streams); check_case re-derives them
    now."""
    _, base = control_receipt()
    record = json.loads(committed_evidence(BASELINE_RECORD).read_text())
    assert record['passed'] and record['build'] == A_LABEL, BASELINE_RECORD
    saved = record['pairs'][name]
    case = BASELINE / f'run_{name}{A_LABEL}'
    assert saved['passed'] and saved['env'] == list(extra_env) and saved['B']['case'] == str(case), (name, saved['B']['case'])
    assert (case / 'construction_result.json').is_file(), f'{case}: the F1 build-700 replay is missing (no relaunch here)'
    launch = json.loads((case / 'launch.json').read_text())
    assert launch.get('extra_env', {}) == dict(item.split('=', 1) for item in extra_env), case
    now = check_case(case, base['test_binary_sha256'], compare_rows)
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
# Kept for F1 (both builds run the PREP1 preparation: these rows are expected equal; the rule only keeps the reading).
REPORT_PHASE, REPORT_OPERATION = 'preparation', 'communication'
REPORT_FIELDS = ('calls', 'inclusive_call_seconds', 'exclusive_seconds')

# ---- The F1 report rule (F1_PLAN.md R4-7; F1_READINGS.txt R4-9 to R4-11) ----------------------------------------------
# F1 lets the final reverse proof reuse step-C bounds held on any rank: the proof makes fewer geometry queries and two
# more direct collectives, so the work rows of the final proof change while every output and decision stays. In the
# pairs F1_PAIRS (certificates eligible, six ranks: F1 active) these fields are a report, each only in a row at or after
# the first `NATIVE3D_TIMER phase=final_proof` row of its event (the exit boundary of the remesh; earlier rows of the
# event keep every field exact). Every field that is not listed stays exact, the outputs (meshes, .native_ref) and the
# NATIVE3D_FINAL_CERT rows stay exact, and proof_reused + proof_computed is compared exactly as `proof_total`.
F1_PAIRS = ('NO', 'WOFF')
# GB3: the pairs whose comparison applies the F1 report rule. None: GB3 changes only seconds (GB3_READINGS.txt), so
# every pair is compared strictly against F1's build-700 replays (FINAL_CERT rows and proof_total exact as before).
RULE_PAIRS = ()
F1_TIMER_OPERATIONS = ('geometry_bound', 'communication', 'certification')
# The NATIVE3D_STAGE fields read from the geometry authority statistics (GeometryStats g) and the atlas budget
# (EngineReports.cpp NativeStagePrefix / NativeStageSuffix / NativeStageSuffixWork): query counts, work, cache bytes,
# evictions and memo counters of the geometry queries. The configured limits (prepared_limit, memo_limit) and every
# census, debt, edit, round, collective and election field stay exact.
GEOMETRY_STATS = (
    'distinct_facets', 'distinct_scope_keys', 'prepared_facet_builds', 'prepared_facet_mean_bytes', 'atlas_work',
    'atlas_bytes', 'direct_calls', 'direct_exceptions', 'direct_work', 'upper_calls', 'union_exceptions',
    'upper_refusals', 'upper_work', 'upper_refinements', 'upper_deferred_bounds', 'classification_calls',
    'classification_work', 'magnitude_calls', 'magnitude_work', 'limit_calls', 'limit_work', 'full_calls', 'full_work',
    'facet_hits', 'facet_misses', 'facet_resolutions', 'scope_hits', 'scope_misses', 'scope_attempts', 'scope_builds',
    'scope_build_work', 'support_calls', 'support_facets', 'facet_build_work', 'piece_selection_work', 'traversal_work',
    'selected_pieces', 'support_pieces', 'retention_refusals', 'prepared_bytes', 'facet_bytes', 'scope_bytes',
    'facet_entries', 'scope_entries', 'cache_evictions', 'cache_evicted_bytes', 'memo_direct_hits',
    'memo_direct_misses', 'memo_union_hits', 'memo_union_misses', 'memo_stores', 'memo_evictions',
    'memo_evicted_bytes', 'memo_retention_refusals', 'memo_maintenance_work', 'memo_bytes', 'memo_direct_entries',
    'memo_union_entries')
# The geometry-cache and native-peak bytes of NATIVE3D_STORAGE (EngineControl.cpp: the authority's resident and cache
# bytes and stats.maximum_work_bytes, which includes the measured atlas peak). The modelled rows of the same record
# (private_cells, selection, directory, metric_source, parameter, caller_reservation, prepared_reserved) stay exact.
STORAGE_STATS = ('authority_plus_memo_bytes', 'facet_live_bytes', 'scope_live_bytes', 'native_peak_bytes')
# The proof-site query row (NATIVE3D_M27_QUERY stage=final_proof part=g): every count; rank, stage and part stay exact.
QUERY_KEYS = ('rank', 'stage', 'part')
# The query-table row (NATIVE3D_M27_TABLE, printed once per event after the proof): size counters; observer_failed
# (a failure flag) stays exact.
TABLE_STATS = ('faces', 'from_earlier_event', 'estimated_bytes')
# The per-rank summary rows (bare NATIVE3D, gathered after the event): the geometry statistics only.
SUMMARY_STATS = ('geometry_distinct_facets', 'geometry_distinct_scope_keys', 'geometry_prepared_facet_mean_bytes')
# The per-rank detail rows (NATIVE3D_DETAIL, gathered after the event): the atlas work and peak and the native peak.
DETAIL_STATS = ('atlas_arithmetic_work', 'atlas_peak_bytes', 'native_bound')
# NATIVE3D_GEOMETRY_CERTIFICATES: the split of the proof faces into reused and computed (and the loose subset) is a
# report; their sum is exact (`proof_total`). records= and bytes= (the published certificates) stay exact.
PROOF_SPLIT = ('proof_reused', 'proof_computed', 'proof_reused_loose')


def f1_report_fields(tag, fields):
    """The fields of one row that the F1 rule reports (empty for a row it does not touch)."""
    if tag == 'NATIVE3D_TIMER':
        if fields.get('phase') == 'final_proof' and fields.get('operation') in F1_TIMER_OPERATIONS:
            return REPORT_FIELDS
        return ()
    if tag == 'NATIVE3D_STAGE':
        return GEOMETRY_STATS if fields.get('stage') == 'exit' else ()
    if tag == 'NATIVE3D_STORAGE':
        return STORAGE_STATS if fields.get('stage') == 'exit' else ()
    if tag == 'NATIVE3D_M27_QUERY':
        return tuple(key for key in fields if key not in QUERY_KEYS) if fields.get('stage') == 'final_proof' else ()
    if tag == 'NATIVE3D_M27_TABLE':
        return TABLE_STATS
    if tag == 'NATIVE3D':
        return SUMMARY_STATS
    if tag == 'NATIVE3D_DETAIL':
        return DETAIL_STATS
    if tag == 'NATIVE3D_GEOMETRY_CERTIFICATES':
        return PROOF_SPLIT
    return ()


def proof_total(fields):
    """proof_reused + proof_computed as text (the exact field that replaces the split); 'missing' when one is absent."""
    reused, computed = fields.get('proof_reused'), fields.get('proof_computed')
    if reused is None or computed is None or not reused.isdigit() or not computed.isdigit():
        return 'missing'
    return str(int(reused) + int(computed))


def split_report(rows, f1_rule=False):
    """The parsed rows of one stream with the report fields removed, and those fields in stream order:
    - always (PREP1 rule): the calls and seconds of the preparation communication timer rows;
    - with `f1_rule` (pairs F1_PAIRS): the fields of f1_report_fields, only in rows at or after the first
      `NATIVE3D_TIMER phase=final_proof` row of the row's event; a certificate row gets the exact field proof_total.
    Returns (kept rows, PREP1 report list, F1 report list)."""
    kept, report, f1_report = [], [], []
    proof_started = set()  # events whose final proof timer rows have begun
    for row in rows:
        fields = row['fields']
        tag = row['tag']
        if (tag == 'NATIVE3D_TIMER' and fields.get('phase') == REPORT_PHASE
                and fields.get('operation') == REPORT_OPERATION):
            report.append({key: fields.get(key) for key in ('boundary', *REPORT_FIELDS)})
            row = {**row, 'fields': {key: value for key, value in fields.items() if key not in REPORT_FIELDS}}
        elif f1_rule:
            if tag == 'NATIVE3D_TIMER' and fields.get('phase') == 'final_proof':
                proof_started.add(row['event'])
            names = f1_report_fields(tag, fields) if row['event'] in proof_started else ()
            if names:
                f1_report.append({'tag': tag, 'event': row['event'], 'line': row['line'],
                                  'fields': {key: fields[key] for key in names if key in fields}})
                remaining = {key: value for key, value in fields.items() if key not in names}
                if tag == 'NATIVE3D_GEOMETRY_CERTIFICATES':
                    remaining['proof_total'] = proof_total(fields)
                row = {**row, 'fields': remaining}
        kept.append(row)
    return kept, report, f1_report


def f1_changes(old_report, new_report):
    """Report only: the F1 report fields that differ, paired in stream order (the comparison of the kept rows decides)."""
    changed = []
    for old, new in zip(old_report, new_report):
        for key in sorted(old['fields'].keys() | new['fields'].keys()):
            a, b = old['fields'].get(key), new['fields'].get(key)
            if a != b:
                changed.append([old['tag'], old['line'], new['line'], key, a, b])
    return {'rows': [len(old_report), len(new_report)], 'changed': changed}


PREP_IDENTITY = []  # PREP1/prep_identity.py, loaded by path on first use


def mobility_lines(path):
    """The `Native3D curved mobility:` lines of one stream (PREP1/prep_identity.mobility_of_stream, read by path)."""
    if not PREP_IDENTITY:
        PREP_IDENTITY.append(load('f1_prep1_identity_lines', PREP1 / 'prep_identity.py'))
    return PREP_IDENTITY[0].mobility_of_stream(path)


def final_cert_rows(compare_rows, case):
    """Per rank, the NATIVE3D_FINAL_CERT rows of the rank's stderr stream (prefixes stripped by the comparator's row
    reader): the proof bounds of every entity, both directions, as printed (%.17g)."""
    rows = {}
    for rank, path in compare_rows.rank_streams(case).items():
        stderr = Path(path).with_name('stderr')
        found = []
        with stderr.open(errors='replace') as stream:
            for raw in stream:
                found.extend(part for part in compare_rows.row_parts(raw) if part.startswith('NATIVE3D_FINAL_CERT '))
        rows[rank] = found
    return rows


def final_cert_equal(compare_rows, old_case, new_case):
    """(F1_PLAN.md 6) The NATIVE3D_FINAL_CERT rows of every rank are equal as text, and rank 0 has at least one."""
    old, new = final_cert_rows(compare_rows, old_case), final_cert_rows(compare_rows, new_case)
    first = next(({'rank': rank, 'reference': old[rank], 'candidate': new.get(rank)} for rank in sorted(old)
                  if old[rank] != new.get(rank)), None)
    return {'rank0_rows': [len(old.get(0, [])), len(new.get(0, []))], 'first_difference': first,
            'equal': first is None and bool(old.get(0)) and sorted(old) == sorted(new)}


def compare_streams_f1(compare_rows, label, old_streams, new_streams, f1_rule, mem=True):
    """compare_rows.compare_streams with the PREP1 report rule and (f1_rule) the F1 report rule: the same row-by-row
    comparison (compare_rank) of every rank, after split_report on both sides; the mobility lines of every rank must be
    equal. The report fields are returned beside the decision (for F1: the fields that differ).
    MEM: with `mem` (every MEM pair) the MEM report rule (mem_rule.split, MEM_READINGS.txt RM-2) also removes the
    fields that MEM1..MEM4 change on purpose from both sides; their differences are the report `mem` of each rank.
    The inherited self-checks of the PREP1 and F1 rules pass mem=False (their decisions stay as recorded)."""
    assert sorted(old_streams) == sorted(new_streams) == list(compare_rows.RANKS), (sorted(old_streams),
                                                                                    sorted(new_streams))
    result = {'label': label, 'reference': {r: str(p) for r, p in old_streams.items()},
              'candidate': {r: str(p) for r, p in new_streams.items()}, 'ranks': {}, 'report': {},
              'f1_rule': bool(f1_rule), 'mem_rule': bool(mem), 'first_difference': None, 'differences': 0}
    for rank in sorted(old_streams):
        old_rows, old_report, old_f1 = split_report(compare_rows.parse_stream(old_streams[rank], rank), f1_rule)
        new_rows, new_report, new_f1 = split_report(compare_rows.parse_stream(new_streams[rank], rank), f1_rule)
        if mem:  # MEM_READINGS.txt RM-2: the MEM fields are a report, every other field stays exact
            old_rows, old_mem = mem_rule.split(old_rows)
            new_rows, new_mem = mem_rule.split(new_rows)
        failures = compare_rows.compare_rank(rank, old_rows, new_rows)
        old_lines, new_lines = mobility_lines(old_streams[rank]), mobility_lines(new_streams[rank])
        if old_lines != new_lines:
            failures.append({'rank': rank, 'mobility_lines': [old_lines, new_lines]})
        result['ranks'][rank] = {'rows': [len(old_rows), len(new_rows)], 'differences': len(failures)}
        result['report'][rank] = {'reference': old_report, 'candidate': new_report}
        if f1_rule:
            result['report'][rank]['f1'] = f1_changes(old_f1, new_f1)
        if mem:
            result['report'][rank]['mem'] = mem_rule.changes(old_mem, new_mem)
        result['differences'] += len(failures)
        if failures and result['first_difference'] is None:
            result['first_difference'] = failures[0]
    result['identical'] = result['first_difference'] is None
    return result


def edited_copy(streams, root, name, edit):
    """Six edited stream copies under root/name/rank.<r>/stdout (with the rank's stderr copied beside)."""
    edited = {}
    for rank, path in streams.items():
        target = Path(root) / name / f'rank.{rank}' / 'stdout'
        target.parent.mkdir(parents=True)
        target.write_text(edit(rank, Path(path).read_text(errors='replace')))
        edited[rank] = target
    assert any(edited[r].read_text() != Path(streams[r]).read_text(errors='replace') for r in streams), name
    return edited


def report_rule_self_check(compare_rows, case):
    """(Codex PREP1 pass 5, blocker 1) The PREP1 report rule on edited copies of the six streams of `case`: +6 calls on
    every preparation communication row pass (and fail under the plain strict comparator); a changed setup_work, a
    changed preparation import call count or +6 construction communication calls fail. setup_work is not in a NATIVE3D
    row: the plain comparator does not see it, the mobility-line check of the rule does. Decided with and without the
    F1 rule (it touches none of these rows)."""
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
    with tempfile.TemporaryDirectory(prefix='f1-prep1-report-') as temp:
        for name, (edit, passes, plain_passes) in edits.items():
            edited = edited_copy(streams, temp, name, edit)
            for f1_rule in (False, True):
                result = compare_streams_f1(compare_rows, name, streams, edited, f1_rule, mem=False)
                assert result['identical'] == passes, (name, f1_rule, result['first_difference'])
            plain = compare_rows.compare_streams(name, streams, edited)
            assert plain['identical'] == plain_passes, name
            if name == 'plus6':
                for rank in streams:
                    old, new = (result['report'][rank][side] for side in ('reference', 'candidate'))
                    assert old and [int(r['calls']) + 6 for r in old] == [int(r['calls']) for r in new], rank
    return sorted(edits)


def sub_field(tag, field, change, selector=''):
    """An edit of one rank's text: in every row `tag ...` whose text holds `selector`, the integer field `field` is
    changed by `change` (the row is cut at the next NATIVE3D tag)."""
    pattern = re.compile(r'(' + re.escape(tag) + r' [^\n]*?)(?=NATIVE3D|\n|$)')
    field_re = re.compile(r'(?<=\s)(' + re.escape(field) + r'=)(\d+)')

    def edit_row(match):
        row = match[1]
        if selector not in row:
            return row
        return field_re.sub(lambda m: m[1] + str(change(int(m[2]))), row, count=1)
    return lambda rank, text: pattern.sub(edit_row, text)


def f1_rule_self_check(compare_rows):
    """(F1_PLAN.md 6, R4-7) The F1 rule on the F1 scratch replays and on edited copies.
    Accept: FT1 vs PREP1 ST1 (today) and FC1 vs PREP1 SC1 (cyl) (F1 active, same inputs, meshes equal) are identical
    with the F1 rule and different without it; FT2 / FC2 (the verify runs) also pass.
    Reject (edited copies of FT1, every one compared with the F1 rule against the unedited FT1): records+1 or bytes+8 of
    the certificate row, proof_computed+1 alone (the sum changes), the final cell count (bare NATIVE3D final=), a
    construction geometry_bound call count, a quality communication call count, a geometry statistic of an earlier stage
    row (quality_entry), observer_failed of the query table, the job_peak_rss_lower of the exit stage row is a measurement
    (not edited); and the FINAL_CERT check refuses a changed bound and an empty rank-0 list.
    Accept (edited copies): proof_reused+1 with proof_computed-1 (sum kept), final_proof geometry_bound calls+5,
    exit-stage classification_calls+3, final_proof query hits+2, DETAIL native_bound+64.
    The scratch runs are git-ignored: when FT1 / ST1 are not on disk the run-based part is reported as absent."""
    pairs = {'FT1': ('PREP1/run_ST1', 'F1/run_FT1'), 'FC1': ('PREP1/run_SC1', 'F1/run_FC1'),
             'FT2': ('PREP1/run_ST1', 'F1/run_FT2'), 'FC2': ('PREP1/run_SC1', 'F1/run_FC2')}
    present = {name: (NIGHT / a, NIGHT / b) for name, (a, b) in pairs.items()
               if (NIGHT / a / 'rank_output').is_dir() and (NIGHT / b / 'rank_output').is_dir()}
    accepted = {}
    for name, (old_case, new_case) in present.items():
        old, new = compare_rows.rank_streams(old_case), compare_rows.rank_streams(new_case)
        with_rule = compare_streams_f1(compare_rows, name, old, new, True, mem=False)
        assert with_rule['identical'], (name, with_rule['first_difference'])
        assert not compare_streams_f1(compare_rows, name, old, new, False, mem=False)['identical'], name
        assert final_cert_equal(compare_rows, old_case, new_case)['equal'], name
        assert sha(old_case / OUTPUTS[0]) == sha(new_case / OUTPUTS[0]), name
        accepted[name] = sum(len(rank['f1']['changed']) for rank in with_rule['report'].values())
    if 'FT1' not in present:
        return accepted, [], []
    base_case = NIGHT / 'F1/run_FT1'
    base = compare_rows.rank_streams(base_case)
    rejects = {
        'records+1': sub_field('NATIVE3D_GEOMETRY_CERTIFICATES', 'records', lambda v: v + 1),
        'bytes+8': sub_field('NATIVE3D_GEOMETRY_CERTIFICATES', 'bytes', lambda v: v + 8),
        'proof_computed+1': sub_field('NATIVE3D_GEOMETRY_CERTIFICATES', 'proof_computed', lambda v: v + 1),
        'final_cells': sub_field('NATIVE3D', 'final', lambda v: v + 1, 'ranks=6 workers=6 complete=1 detailed='),
        'construction_geometry_bound': sub_field('NATIVE3D_TIMER', 'calls', lambda v: v + 1,
                                                 'phase=construction operation=geometry_bound'),
        'quality_communication': sub_field('NATIVE3D_TIMER', 'calls', lambda v: v + 1,
                                           'phase=quality operation=communication'),
        'earlier_stage_statistic': sub_field('NATIVE3D_STAGE', 'classification_calls', lambda v: v + 1,
                                             'stage=quality_entry'),
        'table_observer_failed': sub_field('NATIVE3D_M27_TABLE', 'observer_failed', lambda v: v + 1),
    }
    accepts = {
        'proof_split_moved': lambda rank, text: sub_field('NATIVE3D_GEOMETRY_CERTIFICATES', 'proof_computed',
                                                          lambda v: v - 1)(rank, sub_field(
            'NATIVE3D_GEOMETRY_CERTIFICATES', 'proof_reused', lambda v: v + 1)(rank, text)),
        'final_proof_geometry_bound+5': sub_field('NATIVE3D_TIMER', 'calls', lambda v: v + 5,
                                                  'phase=final_proof operation=geometry_bound'),
        'exit_classification_calls+3': sub_field('NATIVE3D_STAGE', 'classification_calls', lambda v: v + 3,
                                                 'stage=exit'),
        'final_proof_query_hits+2': sub_field('NATIVE3D_M27_QUERY', 'hits', lambda v: v + 2, 'stage=final_proof'),
        'detail_native_bound+64': sub_field('NATIVE3D_DETAIL', 'native_bound', lambda v: v + 64),
    }
    with tempfile.TemporaryDirectory(prefix='f1-rule-') as temp:
        for name, edit in rejects.items():
            edited = edited_copy(base, temp, name, edit)
            assert not compare_streams_f1(compare_rows, name, base, edited, True, mem=False)['identical'], f'accepted: {name}'
        for name, edit in accepts.items():
            edited = edited_copy(base, temp, name, edit)
            result = compare_streams_f1(compare_rows, name, base, edited, True, mem=False)
            assert result['identical'], (name, result['first_difference'])
            assert not compare_streams_f1(compare_rows, name, base, edited, False, mem=False)['identical'], name
        # The FINAL_CERT check on edited stderr copies (rank 0): one bound changed, and every row removed.
        for name, change in (('final_cert_bound', lambda text: text.replace('mesh_to_model=', 'mesh_to_model=1', 1)),
                             ('final_cert_removed', lambda text: '\n'.join(
                                 line for line in text.splitlines() if 'NATIVE3D_FINAL_CERT' not in line) + '\n')):
            case = Path(temp) / f'case_{name}'
            for rank, path in base.items():
                relative = Path(path).relative_to(base_case)
                (case / relative).parent.mkdir(parents=True, exist_ok=True)
                (case / relative).write_bytes(Path(path).read_bytes())
                stderr = Path(path).with_name('stderr')
                text = stderr.read_text(errors='replace')
                (case / relative).with_name('stderr').write_text(change(text) if rank == 0 else text)
            assert not final_cert_equal(compare_rows, base_case, case)['equal'], name
        assert final_cert_equal(compare_rows, base_case, base_case)['equal']
    return accepted, sorted(rejects) + ['final_cert_bound', 'final_cert_removed'], sorted(accepts)


def gb3_strict_self_check(compare_rows):
    """GB3 (identity, speed only): the scratch replays of the staged code (BT1 today, BC1 cyl; GB3_PLAN.md 5) against
    F1's scratch replays of build-700 code on the same inputs (F1/run_FT1, F1/run_FC1) are identical under the strict
    comparison WITHOUT any report rule (the final-proof rows included), with equal FINAL_CERT rows and meshes. Returns
    the labels checked (empty when the git-ignored runs are not on disk)."""
    pairs = {'BT1': ('F1/run_FT1', 'GB3/run_BT1'), 'BC1': ('F1/run_FC1', 'GB3/run_BC1')}
    checked = []
    for name, (a, b) in pairs.items():
        old_case, new_case = NIGHT / a, NIGHT / b
        if not ((old_case / 'rank_output').is_dir() and (new_case / 'rank_output').is_dir()):
            continue
        old, new = compare_rows.rank_streams(old_case), compare_rows.rank_streams(new_case)
        strict = compare_streams_f1(compare_rows, name, old, new, False, mem=False)
        assert strict['identical'], (name, strict['first_difference'])
        assert final_cert_equal(compare_rows, old_case, new_case)['equal'], name
        assert sha(old_case / OUTPUTS[0]) == sha(new_case / OUTPUTS[0]), name
        checked.append(name)
    return checked


def mem_rule_self_check(compare_rows):
    """MEM (MEM_READINGS.txt RM-2) on real streams: GB3's scratch replay BT1 (staged GB3 code = build-701 code, today's
    sensor, production driver) against MEM4's production-driver replay MEM4/S/run_TP (the staged MEM1..MEM4 code, the
    same five inputs) is identical with the MEM rule and different without it; FINAL_CERT rows and meshes are equal.
    Returns the per-field change counts (empty when the git-ignored runs are not on disk)."""
    old_case, new_case = NIGHT / 'GB3/run_BT1', NIGHT / 'MEM4/S/run_TP'
    if not ((old_case / 'rank_output').is_dir() and (new_case / 'rank_output').is_dir()):
        return {}
    old_launch, new_launch = (json.loads((case / 'launch.json').read_text()) for case in (old_case, new_case))
    assert old_launch['inputs'] == new_launch['inputs'] and old_launch['extra_env'] == new_launch['extra_env'] == {}
    old, new = compare_rows.rank_streams(old_case), compare_rows.rank_streams(new_case)
    with_rule = compare_streams_f1(compare_rows, 'BT1 vs MEM4 TP', old, new, False, mem=True)
    assert with_rule['identical'], with_rule['first_difference']
    without = compare_streams_f1(compare_rows, 'BT1 vs MEM4 TP', old, new, False, mem=False)
    assert not without['identical'], 'the MEM fields did not change: the rule is not exercised'
    assert final_cert_equal(compare_rows, old_case, new_case)['equal']
    assert sha(old_case / OUTPUTS[0]) == sha(new_case / OUTPUTS[0])
    counts = {}
    for rank in with_rule['report'].values():
        for key, value in rank['mem']['by_field'].items():
            counts[key] = counts.get(key, 0) + value
    assert counts and set(counts) <= {f'{tag}.{field}' for tag, fields in mem_rule.MEM_FIELDS.items() for field in fields}
    return counts


def compare(name, first, second, compare_rows):
    a, b = check_case(*first, compare_rows), check_case(*second, compare_rows)
    streams_a, streams_b = compare_rows.rank_streams(first[0]), compare_rows.rank_streams(second[0])
    # The comparator reads exactly the streams that were checked and pinned.
    assert sorted(map(str, streams_a.values())) == sorted(a['streams']), first[0]
    assert sorted(map(str, streams_b.values())) == sorted(b['streams']), second[0]
    f1_rule = name in RULE_PAIRS
    rows = compare_streams_f1(compare_rows, f'{name}, build {A_LABEL} vs {LABEL}', streams_a, streams_b, f1_rule)
    cert = final_cert_equal(compare_rows, first[0], second[0])
    record = {'A': a, 'B': b, 'rows': {key: rows.get(key) for key in ('identical', 'first_difference', 'differences',
                                                                      'report', 'f1_rule', 'mem_rule')},
              'final_cert': cert,
              'same_outputs': OUTPUTS[0] in a['outputs'] and a['outputs'] == b['outputs'] and a['inputs'] == b['inputs'],
              'no_patch_rows': not a['patch_or_focus_rows'] and not b['patch_or_focus_rows']}
    record['passed'] = bool(record['rows']['identical'] and record['same_outputs'] and record['no_patch_rows']
                            and cert['equal'])
    return record


def main():
    compare_rows = load('mem_compare_rows_strict', COMPARATOR)
    paths = drivers()
    record = {'build': LABEL, 'reference_build': A_LABEL, 'reference_record': str(BASELINE_RECORD),
              'gate': 'MEM identity of the unchanged surface-enabled paths (QC1_PLAN.md 5.3), build 701 vs 702, '
                      'strict in every pair except the MEM report rule (mem_rule.py, MEM_READINGS.txt RM-2); '
                      'FINAL_CERT rows exact',
              'mem_fields': {tag: list(fields) for tag, fields in mem_rule.MEM_FIELDS.items()},
              'f1_pairs': list(F1_PAIRS), 'rule_pairs': list(RULE_PAIRS), 'pairs': {}}
    for name, extra in PAIRS.items():
        first = (baseline_side(name, extra, compare_rows), paths['A'][1])
        second = (replay(f'{name}{LABEL}', paths['B'][0], extra), paths['B'][1])
        record['pairs'][name] = {'env': list(extra), **compare(name, first, second, compare_rows)}
        print(f"{name}: {'passed' if record['pairs'][name]['passed'] else 'FAILED'}", flush=True)
    record['passed'] = all(pair['passed'] for pair in record['pairs'].values())
    out = HERE / f'controls/build{LABEL}/no_identity.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"MEM unchanged-path identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def self_check():
    """Dry: the comparator on two committed replays of one driver (QC2 A/B runs FAB2B and FAB3B: identical rows and
    mesh) and of two behaviours (FAB4A vs FAB2B: different), with and without the F1 rule; the PREP1 rule on edited
    copies; the F1 rule on the F1 scratch replays and edited copies (f1_rule_self_check); the QC1 / PORT1A / SURF1A row
    detector, the case checks, and the five reused F1 build-700 replays (each re-derived against the committed F1
    record)."""
    compare_rows = load('mem_compare_rows_strict', COMPARATOR)
    q = NIGHT / 'QC2'  # (self_check)
    same = compare_rows.compare_streams('FAB2B vs FAB3B', compare_rows.rank_streams(q / 'run_FAB2B'),
                                        compare_rows.rank_streams(q / 'run_FAB3B'))
    other = compare_rows.compare_streams('FAB4A vs FAB2B', compare_rows.rank_streams(q / 'run_FAB4A'),
                                         compare_rows.rank_streams(q / 'run_FAB2B'))
    assert same['identical'] and not other['identical'], (same.get('first_difference'), other.get('first_difference'))
    for f1_rule in (False, True):
        for mem in (False, True):  # MEM: one binary stays identical, two behaviours stay different, rule or not
            assert compare_streams_f1(compare_rows, 'FAB2B vs FAB3B', compare_rows.rank_streams(q / 'run_FAB2B'),
                                      compare_rows.rank_streams(q / 'run_FAB3B'), f1_rule, mem)['identical']
            assert not compare_streams_f1(compare_rows, 'FAB4A vs FAB2B', compare_rows.rank_streams(q / 'run_FAB4A'),
                                          compare_rows.rank_streams(q / 'run_FAB2B'), f1_rule, mem)['identical']
    edits = report_rule_self_check(compare_rows, q / 'run_FAB2B')
    f1_accepted, f1_rejects, f1_accepts = f1_rule_self_check(compare_rows)
    gb3_strict = gb3_strict_self_check(compare_rows)
    mem_counts = mem_rule_self_check(compare_rows)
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
    with tempfile.TemporaryDirectory(prefix='f1-final-') as temp:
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
    # The build-700 side of every pair: F1's replays, unchanged since F1 recorded them, without any QC1 / PORT1A /
    # SURF1A row; each has rank-0 FINAL_CERT rows (the F1 check needs them) and the pairs F1_PAIRS run certificates.
    assert not RULE_PAIRS, 'MEM applies no F1 report rule (only the MEM rule)'
    reused = {name: baseline_side(name, extra, compare_rows) for name, extra in PAIRS.items()}
    for name, case in reused.items():
        streams = sorted(case.glob('rank_output/*/rank.*/stdout'))
        assert not any(QC1_ROWS.search(path.read_text(errors='replace')) for path in streams), case
        assert final_cert_equal(compare_rows, case, case)['equal'], case
        eligible = 'eligible_stages=1' in (case / 'rank_output/1/rank.0/stdout').read_text(errors='replace')
        assert eligible == (name in F1_PAIRS), (name, eligible)
    print(f'PREP1 report rule: edited FAB2B copies {edits} decide as planned with and without the F1 rule (plus6 '
          'passes, the others fail).')
    if f1_accepted:
        print(f'F1 report rule: scratch replays {sorted(f1_accepted)} identical to their PREP1 controls with the rule '
              f'(F1 field changes reported: {f1_accepted}), different without it, FINAL_CERT and meshes equal; '
              f'edited FT1 copies refused: {f1_rejects}; accepted: {f1_accepts}.')
    else:
        print('F1 report rule: the F1 scratch replays are not on disk (git-ignored): run-based checks absent.')
    if gb3_strict:
        print(f'GB3 strict rule: scratch replays {gb3_strict} identical to F1 FT1 / FC1 without any report rule, '
              'FINAL_CERT rows and meshes equal.')
    else:
        print('GB3 strict rule: the GB3 / F1 scratch replays are not on disk (git-ignored): run-based check absent.')
    if mem_counts:
        print(f'MEM rule: GB3 BT1 vs MEM4 TP (same inputs) identical with the rule, different without it; FINAL_CERT '
              f'rows and meshes equal; changed MEM fields (rows over all ranks): {mem_counts}.')
    else:
        print('MEM rule: GB3 BT1 / MEM4 TP not on disk (git-ignored): run-based check absent.')
    print('MEM identity self-check (GB3 text): comparator identical on FAB2B/FAB3B, different on FAB4A/FAB2B (with and without the '
          'F1 rule); output meshes agree; the QC1 / PORT1A / SURF1A row detector finds the patch rows, the PORT1 row '
          f'and the SURF1 row; sealed inputs hold; {len(PAIRS)} pairs: {sorted(PAIRS)} (F1 rule: {list(F1_PAIRS)}, '
          f'exactly the pairs with eligible certificates; GB3 applies it to {list(RULE_PAIRS)}); the build-700 side reuses '
          f'{", ".join(c.name for c in reused.values())} (digests equal to {BASELINE_RECORD.name} of F1, no QC1 / '
          'PORT1A / SURF1A row, rank-0 FINAL_CERT rows present).')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == LABEL, f'MEM checks build{LABEL}'
    raise SystemExit(not main())
