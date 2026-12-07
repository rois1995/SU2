"""PP1 lab analysis (plan PP1_PLAN.txt). Reads SURF1A/pp1/run_GT1 (the S1 event-1 sensor, SU2_NATIVE_PP1=1), the optional
control run_GT0 and the reference SURF1A/run_ST1; writes results.txt and results.json here.

Per rank: the PP1 rows of pp1_r<rank>.txt (PP1_B / W / E / P / M / O, columns in PP1_PLAN.txt), the remesh preparation
timer rows at boundary=construction_entry (mobility_policy, geometry_preparation, import), the mesh_output timer rows
(boundary=final) and the hand-over NATIVE3D_STAGE row.
Answers:
  P1 (rank 0): is the event-1 policy recorded (W recorded, deadline); is the event authority alive at mesh output (O
     registered with the W object; M output_object_alive and its memo entries); the content digest of the reread
     authority against the event authority (M content = W content), a cached policy with equal content that matches
     angle / roles / FP environment (M content_matches), the rebuilt policy byte-equal to the cached one (M
     rebuilt_eq_cached) and to the persisted one; the seconds of the output rebuild (B decode total, the mesh_output
     mobility_policy timer row);
  P2 (every rank): mobility_policy split into setup / edge loop / corners / union-find / hash / the rest of the build /
     WithMobilityPolicy coverage + copy / the rest of PrepareMobility; geometry_preparation split into copy / trace
     resolve / trace normalize / faces / features / rest; the edge-loop count, steps and seconds; the saving of a split by
     6 contiguous index ranges (from the 24 blocks: the loop seconds minus the largest group of 4 blocks), for the edge
     loop, the trace loop and the face loop.
Checks (exit 0 only when all hold): run present and accepted; mesh = 3ef2a8ae6d40 (ST1); run with SU2_NATIVE_PP1=1;
hand-over H per rank = ST1's; on every rank exactly one B (context prepare), one W, one E and one full P; on rank 0
exactly one O and one output M (output_object set), and one output B (context decode, at_output 1) when it missed; no
O, output M or output B on the other ranks; the sidecar pp1_output.su2.native_ref exists with version 9. The answers are
a report, and so are the event-time memo lookups (M with output_object 0: FromPayload / Rebind states during the event;
their hits, misses and the seconds of the rebuilds after a miss).
Usage: analyse_pp1.py [--require GT1] | --self-check"""
from argparse import ArgumentParser
import hashlib
import json
import math
from pathlib import Path
import re
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SURF1A = HERE.parent
RANKS = 6
TODAY = '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9'
LABELS = ('GT1', 'GT0')
ENV = {'GT1': {'SU2_NATIVE_PP1': '1'}, 'GT0': {}}
PROBE = ('GT1',)
BLOCKS = 24
GROUPS = 6
PREP_OPS = ('mobility_policy', 'geometry_preparation', 'import')
OUT_OPS = ('mobility_policy', 'output')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def fields(row):
    return dict(re.findall(r'(\w+)=(\S+)', row))


PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def rank_rows(case, rank):
    """The NATIVE rows of one rank stream (analyse_gb1.py): every mpirun timestamp prefix is removed wherever it
    stands, a row start inside a line begins a new row, a line that does not start a row continues the previous one."""
    path = case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
    if not path.is_file():
        return []
    rows, current = [], None
    text = re.sub(r'(?<=\S)(?=NATIVE3D_[A-Z0-9_]+ (?:rank|root|stage)=)', '\n',
                  PREFIX.sub('', path.read_text(errors='replace')))
    for body in text.splitlines():
        if body.startswith('NATIVE'):
            if current is not None:
                rows.append(current)
            current = body
        elif current is not None:
            current += body
    if current is not None:
        rows.append(current)
    return rows


def stream(case, rank):
    """Hand-over H, the first remesh preparation rows at construction_entry and the last mesh_output rows."""
    out = {'H': None, 'prep': {}, 'output': {}}
    for row in rank_rows(case, rank):
        if row.startswith('NATIVE3D_STAGE ') and ' stage=length_collapse_exit ' in row and out['H'] is None:
            out['H'] = int(fields(row).get('geometry_bad', 0))
        elif row.startswith('NATIVE3D_TIMER '):
            f = fields(row)
            seconds = float(f.get('exclusive_seconds', 'nan'))
            if (f.get('root') == 'remesh' and f.get('boundary') == 'construction_entry'
                    and f.get('phase') == 'preparation' and f.get('operation') in PREP_OPS):
                out['prep'].setdefault(f['operation'], seconds)
            elif f.get('root') == 'mesh_output' and f.get('operation') in OUT_OPS:
                out['output'][f['operation']] = seconds
    return out


def read_probe(case, rank):
    """{kind: [fields]} of pp1_r<rank>.txt."""
    rows = {k: [] for k in 'BWEPMO'}
    path = case / f'pp1_r{rank}.txt'
    if path.is_file():
        for line in path.read_text().splitlines():
            m = re.match(r'PP1_([BWEPMO]) ', line)
            if m:
                rows[m.group(1)].append(fields(line))
    return rows


def num(row, key):
    try:
        return float(row[key])
    except (KeyError, TypeError, ValueError):
        return math.nan


def blocks(row, key):
    try:
        values = [float(x) for x in row[key].split(',')]
    except (KeyError, ValueError):
        return [math.nan] * BLOCKS
    return values if len(values) == BLOCKS else [math.nan] * BLOCKS


def split_saving(values):
    """A split of the loop by GROUPS contiguous index ranges: (loop seconds, largest group, saving)."""
    total = sum(values)
    size = BLOCKS // GROUPS
    largest = max(sum(values[g * size:(g + 1) * size]) for g in range(GROUPS))
    return {'loop_s': total, 'largest_group_s': largest, 'saving_s': total - largest}


NULL = '0000000000000000'


def analyse_rank(probe, timers):
    prepare = [b for b in probe['B'] if b.get('context') == 'prepare']
    decode = [b for b in probe['B'] if b.get('context') == 'decode' and b.get('at_output') == '1']
    event_decode = [b for b in probe['B'] if b.get('context') == 'decode' and b.get('at_output') != '1']
    output_m = [m for m in probe['M'] if m.get('output_object', NULL) != NULL]
    event_m = [m for m in probe['M'] if m.get('output_object', NULL) == NULL]
    full = [p for p in probe['P'] if p.get('full') == '1']
    out = {'counts': {k: len(v) for k, v in probe.items()}, 'prepare_builds': len(prepare),
           'decode_builds': len(decode), 'output_lookups': len(output_m), 'full_prepares': len(full),
           'timers': timers,
           'event_lookups': {'count': len(event_m), 'hits': sum(m.get('hit') == '1' for m in event_m),
                             'rebuilds': len(event_decode),
                             'rebuild_s': sum(num(b, 'total_s') for b in event_decode),
                             'probe_s': sum(num(m, 'probe_s') for m in event_m)}}
    if prepare:
        b = prepare[0]
        parts = {k: num(b, k + '_s') for k in ('setup', 'edge', 'corners', 'union', 'hash')}
        parts['build_rest'] = num(b, 'total_s') - sum(parts.values())
        out['build'] = dict(parts, total=num(b, 'total_s'), probe=num(b, 'probe_s'), edges=int(b.get('edges', 0)),
                            steps=int(b.get('steps', 0)), protected=int(b.get('protected', 0)),
                            corners_count=int(b.get('corners', 0)), content=b.get('content'),
                            identity=b.get('identity'), object=b.get('object'))
        out['edge_split'] = split_saving(blocks(b, 'edge_blocks'))
    if probe['W']:
        w = probe['W'][0]
        out['policy'] = {k: num(w, k + '_s') for k in ('total', 'build', 'coverage', 'copy')}
        out['policy'].update({k: w.get(k) for k in ('object', 'content', 'deadline', 'recorded', 'memo_has_object',
                                                    'work', 'coverage_faces')})
    if probe['E']:
        e = probe['E'][0]
        parts = {k: num(e, k + '_s') for k in ('copy', 'resolve', 'normalize', 'faces', 'features')}
        parts['rest'] = num(e, 'total_s') - sum(parts.values())
        out['entity'] = dict(parts, total=num(e, 'total_s'), traces=int(e.get('traces', 0)),
                             chains=int(e.get('chains', 0)), faces_count=int(e.get('faces', 0)))
        out['trace_split'] = split_saving(blocks(e, 'trace_blocks'))
        out['face_split'] = split_saving(blocks(e, 'face_blocks'))
    if full:
        out['prepare_total'] = num(full[0], 'total_s')
        if 'policy' in out and 'entity' in out:
            out['prepare_rest'] = out['prepare_total'] - out['policy']['total'] - out['entity']['total']
    if output_m:
        out['memo'] = output_m[0]
    if probe['O']:
        out['output'] = probe['O'][0]
    if decode:
        out['decode_build'] = {'total': num(decode[0], 'total_s'), 'edge': num(decode[0], 'edge_s'),
                               'content': decode[0].get('content'), 'identity': decode[0].get('identity'),
                               'object': decode[0].get('object')}
    return out


def p1_answers(r0):
    """The P1 answers on rank 0 (the mesh output runs there)."""
    w, m, o = r0.get('policy', {}), r0.get('memo', {}), r0.get('output', {})
    answers = {
        'event_policy_recorded': w.get('recorded') == '1' and w.get('memo_has_object') == '1',
        'deadline_set_in_preparation': w.get('deadline'),
        'event_authority_alive_at_output': o.get('registered') == '1' and o.get('object') == w.get('object')
                                           and m.get('output_object_alive', '0') != '0',
        'output_authority_is_event_authority': o.get('object') == w.get('object'),
        'output_authority_memo_entries': m.get('output_object_entries'),
        'memo_hit_at_output': m.get('hit'),
        'reread_content_equals_event_content': bool(m) and m.get('content') == w.get('content'),
        'other_owners_with_equal_content': m.get('other_equal_content'),
        'content_matches_angle_roles_env': m.get('content_matches'),
        'rebuilt_equals_cached_bytes': m.get('rebuilt_eq_cached'),
        'rebuilt_equals_persisted_bytes': m.get('rebuilt_eq_persisted'),
        'persisted_equals_cached_bytes': m.get('persisted_eq_cached'),
        'output_rebuild_s_probe': r0.get('decode_build', {}).get('total'),
        'output_rebuild_s_lookup_branch': num(m, 'build_s') if m else None,
        'output_mobility_policy_timer_s': r0['timers']['output'].get('mobility_policy'),
        'output_validate_s': num(o, 'validate_s') if o else None,
        'output_encode_s': num(o, 'encode_s') if o else None,
        'rebuilt_identity_equals_event_identity': r0.get('decode_build', {}).get('identity')
                                                  == r0.get('build', {}).get('identity'),
    }
    answers['p1_reuse_possible'] = bool(
        answers['event_policy_recorded'] and answers['event_authority_alive_at_output']
        and answers['reread_content_equals_event_content'] and m.get('content_matches', '0') != '0'
        and m.get('rebuilt_eq_cached', '0') != '0' and m.get('rebuilt_eq_persisted') == '1')
    return answers


def analyse_run(label, case, reference):
    run = {'present': case.is_dir(), 'label': label}
    if not run['present']:
        return run
    mesh = case / 'frozen_geometry_accepted.su2'
    run['mesh_sha256'] = sha(mesh) if mesh.is_file() else None
    result = case / 'construction_result.json'
    run['result'] = json.loads(result.read_text()) if result.is_file() else None
    launch = case / 'launch.json'
    run['extra_env'] = json.loads(launch.read_text()).get('extra_env') if launch.is_file() else None
    sidecar = case / 'pp1_output.su2.native_ref'
    run['sidecar_header'] = sidecar.open().readline().strip() if sidecar.is_file() else None
    run['sidecar_sha256'] = sha(sidecar) if sidecar.is_file() else None
    run['ranks'] = {}
    for rank in range(RANKS):
        timers = stream(case, rank)
        ref = stream(reference, rank)
        entry = analyse_rank(read_probe(case, rank), timers)
        entry['H'], entry['H_reference'] = timers['H'], ref['H']
        run['ranks'][rank] = entry
    if label in PROBE:
        run['p1'] = p1_answers(run['ranks'][0])
    return run


def checks_for(label, run, expected=TODAY):
    if not run['present']:
        return {}
    c = {f'{label} accepted': bool(run['result'] and run['result'].get('accepted')),
         f'{label} mesh = ST1': run['mesh_sha256'] == expected,
         f'{label} env': run['extra_env'] == ENV[label]}
    for rank, r in run['ranks'].items():
        c[f'{label} r{rank} hand-over H = ST1'] = r['H'] is not None and r['H'] == r['H_reference']
    if label not in PROBE:
        return c
    c[f'{label} sidecar version 9'] = run['sidecar_header'] == 'SU2_NATIVE_REFERENCE_3D 9'
    for rank, r in run['ranks'].items():
        n = r['counts']
        c[f'{label} r{rank} one prepare B, W, E, full P'] = (
            r['prepare_builds'] == 1 and n['W'] == 1 and n['E'] == 1 and r['full_prepares'] == 1)
        if rank == 0:
            missed = r['output_lookups'] == 1 and r['memo'].get('hit') == '0'
            c[f'{label} r0 one O and one output M'] = n['O'] == 1 and r['output_lookups'] == 1
            c[f'{label} r0 output B when output M missed'] = r['decode_builds'] == (1 if missed else 0)
        else:
            c[f'{label} r{rank} no O, output M or output B'] = (
                n['O'] == 0 and r['output_lookups'] == 0 and r['decode_builds'] == 0)
    return c


def f3(x):
    return '-' if x is None or (isinstance(x, float) and math.isnan(x)) else f'{x:8.3f}'


def report(runs, checks):
    lines = ['PP1 results (print-only probe; plan PP1_PLAN.txt)', '']
    for label, run in runs.items():
        if not run['present']:
            lines.append(f'{label}: absent')
            continue
        res = run['result'] or {}
        lines.append(f"{label}: accepted={res.get('accepted')} seconds={res.get('seconds')} "
                     f"mesh={(run['mesh_sha256'] or '-')[:12]} env={run['extra_env']} sidecar={run['sidecar_header']}")
        if label not in PROBE:
            continue
        lines += ['', 'P1 (rank 0, mesh output of the event):']
        lines += [f'  {k:42s} {v}' for k, v in run['p1'].items()]
        lines += ['', 'P2 mobility_policy split (seconds; timer = remesh preparation exclusive at construction_entry):',
                  '  rank  timer   build  setup   edge corners  union   hash b_rest   cover   copy p_rest | '
                  'edges   steps prot | 6-split largest saving']
        for rank, r in run['ranks'].items():
            b, w, s = r.get('build', {}), r.get('policy', {}), r.get('edge_split', {})
            lines.append(
                f"  {rank:4d} {f3(r['timers']['prep'].get('mobility_policy'))} {f3(b.get('total'))}"
                f" {f3(b.get('setup'))} {f3(b.get('edge'))} {f3(b.get('corners'))} {f3(b.get('union'))}"
                f" {f3(b.get('hash'))} {f3(b.get('build_rest'))} {f3(w.get('coverage'))} {f3(w.get('copy'))}"
                f" {f3(r.get('prepare_rest'))} | {b.get('edges', '-')} {b.get('steps', '-')} {b.get('protected', '-')}"
                f" | {f3(s.get('largest_group_s'))} {f3(s.get('saving_s'))}")
        lines += ['', 'P2 geometry_preparation split (seconds):',
                  '  rank  timer   total   copy resolve normal  faces feature   rest | traces chains faces | '
                  'trace 6-split saving | face 6-split saving']
        for rank, r in run['ranks'].items():
            e, t, f = r.get('entity', {}), r.get('trace_split', {}), r.get('face_split', {})
            lines.append(
                f"  {rank:4d} {f3(r['timers']['prep'].get('geometry_preparation'))} {f3(e.get('total'))}"
                f" {f3(e.get('copy'))} {f3(e.get('resolve'))} {f3(e.get('normalize'))} {f3(e.get('faces'))}"
                f" {f3(e.get('features'))} {f3(e.get('rest'))} | {e.get('traces', '-')} {e.get('chains', '-')}"
                f" {e.get('faces_count', '-')} | {f3(t.get('saving_s'))} | {f3(f.get('saving_s'))}")
        lines += ['', 'Event-time memo lookups (FromPayload / Rebind; output_object 0):',
                  '  rank lookups hits rebuilds rebuild_s  probe_s']
        for rank, r in run['ranks'].items():
            e = r['event_lookups']
            lines.append(f"  {rank:4d} {e['count']:7d} {e['hits']:4d} {e['rebuilds']:8d} {f3(e['rebuild_s'])}"
                         f" {f3(e['probe_s'])}")
        savings = [r.get('edge_split', {}).get('saving_s', math.nan) for r in run['ranks'].values()]
        lines += ['', f'  edge-loop 6-split saving, smallest over ranks (the slowest-rank gain bound, before the '
                      f'gather): {f3(min(savings) if savings else None)}']
    lines += ['', 'Checks:'] + [f"  {'ok  ' if v else 'FAIL'} {k}" for k, v in checks.items()]
    return '\n'.join(lines) + '\n'


def main(argv=None):
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--require', action='append', default=[])
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--root', default=str(HERE), help='folder of the run_<label> folders')
    args = parser.parse_args(argv)
    if args.self_check:
        return self_check()
    root = Path(args.root)
    runs, checks = {}, {}
    for label in LABELS:
        run = analyse_run(label, root / f'run_{label}', SURF1A / 'run_ST1')
        runs[label] = run
        checks.update(checks_for(label, run))
        if label in args.require and not run['present']:
            checks[f'{label} present'] = False
    passed = all(checks.values()) and bool(checks)
    text = report(runs, checks)
    (root / 'results.txt').write_text(text)
    (root / 'results.json').write_text(json.dumps({'passed': passed, 'checks': checks, 'runs': runs}, indent=1,
                                                  sort_keys=True, default=str) + '\n')
    print(text)
    return 0 if passed else 1


def self_check():
    """Synthetic run: six ranks with stamped streams (a timer row split by an mpirun prefix in the middle); PP1 rows
    with known parts; the P1 answers, the P2 splits and the checks must come out as written below."""
    stamp = 'Mon Dec  7 03:10:11 2026<stdout>:'
    edge_blocks = ','.join(['1.0'] * 20 + ['2.0'] * 4)  # 28 s; groups of 4: 4,4,4,4,4,8 -> saving 20
    flat = ','.join(['0.5'] * BLOCKS)                     # 12 s; groups of 2 s -> saving 10
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        case, ref = root / 'run_GT1', root / 'run_ST1'
        for c in (case, ref):
            for rank in range(RANKS):
                (c / 'rank_output' / '1' / f'rank.{rank}').mkdir(parents=True)
        (case / 'frozen_geometry_accepted.su2').write_text('mesh\n')
        (case / 'construction_result.json').write_text('{"accepted": true, "seconds": 1.0, "final_cells": 10}\n')
        (case / 'launch.json').write_text('{"extra_env": {"SU2_NATIVE_PP1": "1"}}\n')
        (case / 'pp1_output.su2.native_ref').write_text('SU2_NATIVE_REFERENCE_3D 9\n3 1\n')
        for rank in range(RANKS):
            rows = [
                f'PP1_B rank={rank} seq=1 context=prepare at_output=0 object=00000000000000aa content=c0ffee '
                f'identity=1d '
                f'edges=73000 protected=674 corners=2 steps=500000 total_s=30 setup_s=0.5 edge_s=28 corners_s=0.25 '
                f'union_s=0.5 hash_s=0.25 probe_s=0.03 edge_blocks={edge_blocks}',
                f'PP1_W rank={rank} seq=2 object=00000000000000aa content=c0ffee deadline=0 recorded=1 '
                f'memo_has_object=1 work=181938600 coverage_faces=0 total_s=31 build_s=30 coverage_s=0.5 copy_s=0.5',
                f'PP1_E rank={rank} seq=3 traces=73000 chains=674 faces=48954 total_s=13 copy_s=0.5 resolve_s=6 '
                f'normalize_s=3 faces_s=2 features_s=1 trace_blocks={flat} face_blocks={flat}',
                f'PP1_P rank={rank} seq=4 full=1 total_s=45',
                f'PP1_P rank={rank} seq=5 full=0 total_s=0.001',
                f'PP1_M rank={rank} seq=9 object=00000000000000aa content=c0ffee hit=1 output_object={NULL} '
                f'output_object_alive=0 build_s=0 total_s=0.01 probe_s=0.01',
                f'PP1_M rank={rank} seq=10 object=00000000000000cc content=c0ffee hit=0 output_object={NULL} '
                f'build_s=2 total_s=2.1 probe_s=0.01',
                f'PP1_B rank={rank} seq=11 context=decode at_output=0 object=00000000000000cc content=c0ffee '
                f'identity=1d total_s=2.0 edge_s=1.5']
            if rank == 0:
                rows += [
                    'PP1_B rank=0 seq=6 context=decode at_output=1 object=00000000000000bb content=c0ffee identity=1d '
                    'edges=73000 '
                    f'protected=674 corners=2 steps=500000 total_s=17 setup_s=0.5 edge_s=16 corners_s=0.2 union_s=0.2 '
                    f'hash_s=0.1 probe_s=0.03 edge_blocks={flat}',
                    'PP1_M rank=0 seq=7 object=00000000000000bb content=c0ffee hit=0 deadline=0 time_exhausted=0 '
                    'work_exhausted=0 owners_alive=1 owners_expired=0 entries=1 owner_found=0 other_equal_content=1 '
                    'content_matches=1 output_object=00000000000000aa output_object_alive=1 output_object_entries=1 '
                    'persisted_eq_cached=1 compared=1 rebuilt_eq_cached=1 rebuilt_eq_persisted=1 build_s=17.1 '
                    'total_s=17.3 probe_s=0.1',
                    'PP1_O rank=0 seq=8 object=00000000000000aa registered=1 registered_content=c0ffee encode_s=3 '
                    'validate_s=22 total_s=25']
            (case / f'pp1_r{rank}.txt').write_text('\n'.join(rows) + '\n')
            timer = (f'NATIVE3D_TIMER root=remesh boundary=construction_entry rank={rank} phase=preparation '
                     f'operation=mobility_policy calls=3 inclusive_call_seconds=60 exclusive_seconds=32.5')
            lines = [f'{stamp}{timer[:40]}{stamp}{timer[40:]}',  # a prefix in the middle of a timer row
                     f'{stamp}NATIVE3D_TIMER root=remesh boundary=construction_entry rank={rank} phase=preparation '
                     f'operation=geometry_preparation calls=1 inclusive_call_seconds=13.5 exclusive_seconds=13.5',
                     f'{stamp}NATIVE3D_TIMER root=remesh boundary=final rank={rank} phase=preparation '
                     f'operation=mobility_policy calls=3 inclusive_call_seconds=99 exclusive_seconds=99',
                     f'{stamp}NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 x=1']
            if rank == 0:
                lines.append(f'{stamp}NATIVE3D_TIMER root=mesh_output boundary=final rank=0 phase=output '
                             f'operation=mobility_policy calls=1 inclusive_call_seconds=17.2 exclusive_seconds=17.2')
            (case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text('\n'.join(lines) + '\n')
            (ref / 'rank_output' / '1' / f'rank.{rank}' / 'stdout').write_text(
                f'NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction geometry_bad=2 x=1\n')
        run = analyse_run('GT1', case, ref)
        r0, r3 = run['ranks'][0], run['ranks'][3]
        assert r0['timers']['prep'] == {'mobility_policy': 32.5, 'geometry_preparation': 13.5}, r0['timers']
        assert r0['timers']['output'] == {'mobility_policy': 17.2}
        b = r0['build']
        assert (b['edge'], b['edges'], b['steps']) == (28.0, 73000, 500000)
        assert abs(b['build_rest'] - 0.5) < 1e-12, b
        assert r0['edge_split'] == {'loop_s': 28.0, 'largest_group_s': 8.0, 'saving_s': 20.0}, r0['edge_split']
        assert r3['trace_split'] == {'loop_s': 12.0, 'largest_group_s': 2.0, 'saving_s': 10.0}
        assert abs(r0['entity']['rest'] - 0.5) < 1e-12 and r0['entity']['chains'] == 674
        assert abs(r0['prepare_rest'] - 1.0) < 1e-12, r0['prepare_rest']
        p1 = run['p1']
        assert p1['event_policy_recorded'] and p1['event_authority_alive_at_output'], p1
        assert p1['reread_content_equals_event_content'] and p1['p1_reuse_possible'], p1
        assert p1['output_rebuild_s_probe'] == 17.0 and p1['output_mobility_policy_timer_s'] == 17.2
        assert p1['rebuilt_identity_equals_event_identity']
        assert r3['event_lookups'] == {'count': 2, 'hits': 1, 'rebuilds': 1, 'rebuild_s': 2.0, 'probe_s': 0.02}, \
            r3['event_lookups']
        assert r0['output_lookups'] == 1 and r0['decode_builds'] == 1
        checks = checks_for('GT1', run, expected=sha(case / 'frozen_geometry_accepted.su2'))
        assert all(checks.values()), [k for k, v in checks.items() if not v]
        assert len(checks) == 3 + 6 + 1 + 6 + 2 + 5, len(checks)
        # A memo miss without a decode B row, a missing W row and a content mismatch must fail / answer no.
        text = (case / 'pp1_r0.txt').read_text().replace('content=c0ffee hit=0', 'content=beef hit=0')
        text = '\n'.join(l for l in text.splitlines() if not l.startswith('PP1_B rank=0 seq=6')) + '\n'
        (case / 'pp1_r0.txt').write_text(text)
        (case / 'pp1_r2.txt').write_text('\n'.join(l for l in (case / 'pp1_r2.txt').read_text().splitlines()
                                                   if not l.startswith('PP1_W')) + '\n')
        run = analyse_run('GT1', case, ref)
        assert not run['p1']['reread_content_equals_event_content'] and not run['p1']['p1_reuse_possible']
        checks = checks_for('GT1', run, expected=sha(case / 'frozen_geometry_accepted.su2'))
        failed = sorted(k for k, v in checks.items() if not v)
        assert failed == ['GT1 r0 output B when output M missed', 'GT1 r2 one prepare B, W, E, full P'], failed
        text = report({'GT1': run}, checks)
        assert 'P1 (rank 0' in text and 'edge-loop 6-split saving' in text
    print('analyse_pp1.py self-check: ok')
    return 0


if __name__ == '__main__':
    sys.exit(main())
