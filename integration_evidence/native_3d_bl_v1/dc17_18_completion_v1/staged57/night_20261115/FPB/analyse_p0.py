"""FPB P0 analysis (FPB_PLAN.md rev 3, section 6). Read-only on the run folders N/FPB/run_p0_*.

Run labels (p0_chain.sh): p0_b<block>a<attempt>_<target>_<role>, role c1 / k<K> / k<K> / c2 (control, two candidates,
control), target today or cyl. Controls use the build-697 test driver; candidates the FPB P0 driver with
SU2_NATIVE_FPB_CHUNK=K.

Per run (MPI prefixes removed inside lines with the inherited parser of PORT1A/compare_rows_strict.py):
  reverse      maximum over ranks of NATIVE3D_FINAL_PROOF reverse_seconds (stderr of each rank);
  proof        shared / entities / reference_facets / own_roots of each rank;
  certs        the rank-0 NATIVE3D_FINAL_CERT lines (text from the tag on, normalized);
  mesh         sha256 of frozen_geometry_accepted.su2;
  records      NATIVE3D_GEOMETRY_CERTIFICATES records= / bytes= per rank (stdout);
  memory       per rank process_peak_rss, job_peak_rss, native_bound (bare NATIVE3D row) and native_peak_bytes
               (NATIVE3D_STORAGE stage=exit); job receipt = sum of the process peaks <= 19073 MiB and equal to the
               reported job_peak_rss (rank 0 prints the bare row of every rank); modeled receipt =
               native_peak_bytes <= native_bound on each rank;
  coverage     minimum NATIVE3D_TIMER_SUMMARY coverage of each rank (gate: >= 0.95 on every rank);
  fallback     FPB_P0 rows (candidates): number of ranks on the fast path and on the fallback path;
  rule81       integer fields after the anchor that differ from the first control, are not in the `move` table of
               rule81_inventory.py and do not also differ between the two controls (run noise, reported); plan step
               7: a field outside fails the candidate (an approximation of `compare_rows_strict.py --learn`).
  elections    election_calls of the last NATIVE3D_STAGE stage=exit row; candidate minus control per rank (a
               fallback event adds 1, FALLBACK_DELTA of rule81_inventory.py).
Go rule (plan rev 3, P0): today reverse <= 23.7 s; cyl reverse <= min(AC1 19.8023 s, both adjacent controls);
candidates identical to their controls (mesh = reference, certs, proof fields, records, bytes), complete records
(records = surface faces, shared = 1, no fallback), memory receipts, coverage; a block counts only when its controls
are comparable (within 5 % of each other; today also within 5 % of PS1); one K must pass both targets.

Usage:
  analyse_p0.py self-check            checks the parser on PORT1A/run_PS1 and PORT1/run_A_cyl_1 (exit 0 / 1)
  analyse_p0.py target B A T          block B attempt A target T: 0 usable, 3 controls not comparable,
                                      4 identity or harness failure (a control or candidate differs or failed)
  analyse_p0.py decide B              0 a K passes both targets in block B (printed), 10 none passes both,
                                      4 a target of block B has no usable attempt
  analyse_p0.py report                writes p0_result.json and prints a summary (exit 0)
"""
import hashlib
import json
from pathlib import Path
import re
import runpy
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
STRICT = runpy.run_path(str(NIGHT / 'PORT1A/compare_rows_strict.py'), run_name='fpb_p0_strict')
RULE81 = runpy.run_path(str(HERE / 'rule81_inventory.py'), run_name='fpb_p0_rule81')
PARSER, CLOCK = STRICT['PARSER'], STRICT['CLOCK_FIELDS']
MIB = 1 << 20
JOB_LIMIT = 19073 * MIB
TODAY_LIMIT = 23.7
PS1 = NIGHT / 'PORT1A/run_PS1'
AC1 = NIGHT / 'PORT1/run_A_cyl_1'
PS1_REVERSE = 39.45
AC1_REVERSE = 19.8023
REFERENCE_MESH = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}
LABEL = re.compile(r'run_p0_b(\d+)a(\d+)_(today|cyl)_(c1|c2|k\d+)$')
FIELD = re.compile(r'(\w+)=(\S+)')
INTEGER = re.compile(r'[-+]?\d+')


def strip(raw):
    return PARSER.N4.strip_mpi_prefixes(raw)


def tagged(path, tag):
    """The normalized text from `tag` on, for each line of a stderr stream that carries the tag."""
    out = []
    if not path.exists():
        return out
    for raw in path.open(errors='replace'):
        line = strip(raw).rstrip()
        at = line.find(tag + ' ')
        if at >= 0:
            out.append(line[at:])
    return out


def fields(text):
    return dict(FIELD.findall(text))


def rank_paths(case, rank, name):
    return case / 'rank_output/1' / f'rank.{rank}' / name


def stdout_rows(case):
    return {rank: STRICT['parse_stream'](path, rank) for rank, path in STRICT['rank_streams'](case).items()}


def load(case):
    """Every measured value of one run folder (see the module text)."""
    case = Path(case)
    launch = json.loads((case / 'launch.json').read_text()) if (case / 'launch.json').exists() else {}
    mesh_path = case / 'frozen_geometry_accepted.su2'
    run = {'case': str(case), 'returncode': launch.get('returncode'), 'driver_sha256': launch.get('driver_sha256'),
           'mesh': hashlib.sha256(mesh_path.read_bytes()).hexdigest()[:12] if mesh_path.exists() else None,
           'extra_env': launch.get('extra_env', {})}
    run['complete'] = run['returncode'] == 0 and run['mesh'] is not None
    if not run['complete']:
        return run
    proof, fast, fallback = {}, 0, 0
    for rank in range(6):
        rows = [fields(t) for t in tagged(rank_paths(case, rank, 'stderr'), 'NATIVE3D_FINAL_PROOF')]
        proof[rank] = rows
        for row in (fields(t) for t in tagged(rank_paths(case, rank, 'stderr'), 'FPB_P0')):
            fast += row.get('path') == 'fast'
            fallback += row.get('path') == 'fallback'
    reverse = [float(r['reverse_seconds']) for rows in proof.values() for r in rows if 'reverse_seconds' in r]
    run['reverse'] = max(reverse) if reverse else None
    run['reverse_by_rank'] = {rank: max((float(r['reverse_seconds']) for r in rows), default=None)
                              for rank, rows in proof.items()}
    run['proof'] = {rank: [{k: r.get(k) for k in ('shared', 'entities', 'reference_facets', 'own_roots')}
                           for r in rows] for rank, rows in proof.items()}
    run['certs'] = tagged(rank_paths(case, 0, 'stderr'), 'NATIVE3D_FINAL_CERT')
    run['fast'], run['fallback'] = fast, fallback
    streams = stdout_rows(case)
    run['records'], run['memory'], run['coverage'], run['surface_faces'] = {}, {}, {}, {}
    # Rank 0 prints the bare NATIVE3D row of every rank (field rank=); the last one of each rank is the job exit.
    bare_by_rank = {}
    for rows in streams.values():
        for r in rows:
            if r['tag'] == 'NATIVE3D' and 'rank' in r['fields']:
                bare_by_rank[int(r['fields']['rank'])] = r['fields']
    for rank, rows in streams.items():
        cert = [r['fields'] for r in rows if r['tag'] == 'NATIVE3D_GEOMETRY_CERTIFICATES']
        run['records'][rank] = [(c.get('records'), c.get('bytes')) for c in cert]
        storage = [r['fields'] for r in rows if r['tag'] == 'NATIVE3D_STORAGE' and r['fields'].get('stage') == 'exit']
        last = bare_by_rank.get(rank, {})
        run['memory'][rank] = {'process_peak_rss': int(last.get('process_peak_rss', 0)),
                               'job_peak_rss': int(last.get('job_peak_rss', 0)),
                               'native_bound': int(last.get('native_bound', 0)),
                               'native_peak_bytes': max((int(s.get('native_peak_bytes', 0)) for s in storage),
                                                        default=0)}
        run['surface_faces'][rank] = last.get('final_proof_surface_faces')
        cover = [float(r['fields']['coverage']) for r in rows
                 if r['tag'] == 'NATIVE3D_TIMER_SUMMARY' and 'coverage' in r['fields']]
        run['coverage'][rank] = min(cover) if cover else None
    peaks = [m['process_peak_rss'] for m in run['memory'].values()]
    run['job_sum'] = sum(peaks)
    run['job_reported'] = {m['job_peak_rss'] for m in run['memory'].values()}
    run['memory_ok'] = (0 < run['job_sum'] <= JOB_LIMIT and run['job_reported'] == {run['job_sum']} and
                        all(0 < m['native_peak_bytes'] <= m['native_bound'] for m in run['memory'].values()))
    run['coverage_ok'] = all(c is not None and c >= 0.95 for c in run['coverage'].values())
    # Collective counts at the last stage exit (a fallback adds one election per event: FALLBACK_DELTA).
    run['elections'] = {rank: [r['fields'].get('election_calls') for r in rows
                               if r['tag'] == 'NATIVE3D_STAGE' and r['fields'].get('stage') == 'exit'][-1:]
                        for rank, rows in streams.items()}
    return run


def rule81_outside(candidate, control):
    """Non-clock fields after the anchor that differ from the control and are not in the `move` table (report)."""
    move = {kind: set(names) for kind, names in RULE81['MOVE'].items()}
    outside = set()
    cand, ctl = stdout_rows(Path(candidate['case'])), stdout_rows(Path(control['case']))
    for rank in cand:
        def after(rows):
            anchor = next((i for i, r in enumerate(rows)
                           if r['tag'] == 'NATIVE3D_TIMER' and r['fields'].get('boundary') == 'exit'), len(rows))
            timers, other = {}, []
            for r in rows[anchor:]:
                if r['tag'] == 'NATIVE3D_TIMER':
                    f = r['fields']
                    timers[(f.get('boundary'), f.get('phase'), f.get('operation'))] = r
                else:
                    other.append(r)
            return timers, other
        t_new, o_new = after(cand[rank])
        t_old, o_old = after(ctl[rank])
        if [r['tag'] for r in o_new] != [r['tag'] for r in o_old]:
            outside.add(f'rank{rank}: row sequence after the anchor differs')
        pairs = list(zip(o_old, o_new))
        for key in t_old.keys() | t_new.keys():
            empty = {'tag': 'NATIVE3D_TIMER', 'fields': {'phase': key[1], 'operation': key[2], 'calls': '0'}}
            pairs.append((t_old.get(key, empty), t_new.get(key, empty)))
        for old, new in pairs:
            if old['tag'] != new['tag']:
                continue
            kind = RULE81['kind'](new if new['fields'].get('phase') or new['tag'] != 'NATIVE3D_TIMER' else old)
            for name in old['fields'].keys() | new['fields'].keys():
                a, b = old['fields'].get(name), new['fields'].get(name)
                # Integer rows only (rule 8.1): clock, rate and other non-integer values are not part of the allowance.
                if f"{old['tag']}.{name}" in CLOCK or not all(v is None or INTEGER.fullmatch(v) for v in (a, b)):
                    continue
                if old['fields'].get(name) != new['fields'].get(name) and name not in move.get(kind, ()):
                    outside.add(f'{kind}.{name}')
    return sorted(outside)


def runs():
    found = {}
    for case in sorted(HERE.glob('run_p0_*')):
        m = LABEL.match(case.name)
        if m:
            block, attempt, target, role = int(m.group(1)), int(m.group(2)), m.group(3), m.group(4)
            found.setdefault((block, attempt, target), {})[role] = case
    return found


def evaluate(block, attempt, target, cases):
    """The usable / comparable / candidate verdicts of one block attempt of one target."""
    out = {'block': block, 'attempt': attempt, 'target': target, 'candidates': {}}
    controls = [load(cases[r]) for r in ('c1', 'c2') if r in cases]
    out['controls'] = [{k: c.get(k) for k in ('case', 'complete', 'mesh', 'reverse', 'fast', 'fallback')}
                       for c in controls]
    if len(controls) < 2 or not all(c['complete'] for c in controls):
        out['status'], out['reason'] = 'failure', 'a control is missing or failed'
        return out
    c1, c2 = controls
    if not (c1['mesh'] == c2['mesh'] == REFERENCE_MESH[target] and c1['certs'] == c2['certs'] and c1['certs']):
        out['status'], out['reason'] = 'failure', 'controls differ from the reference or from each other'
        return out
    spread = abs(c1['reverse'] - c2['reverse']) / min(c1['reverse'], c2['reverse'])
    comparable = spread <= 0.05
    if target == 'today':
        comparable = comparable and all(abs(c['reverse'] - PS1_REVERSE) / PS1_REVERSE <= 0.05 for c in controls)
    out['control_spread'] = spread
    limit = TODAY_LIMIT if target == 'today' else min(AC1_REVERSE, c1['reverse'], c2['reverse'])
    # Integer fields that differ between the two same-binary controls are run noise (for example job_peak_rss_lower).
    noise = set(rule81_outside(c2, c1))
    out['rule81_control_noise'] = sorted(noise)
    out['limit'] = limit
    identity_failure = False
    for role, case in cases.items():
        if not role.startswith('k'):
            continue
        cand = load(case)
        verdict = {k: cand.get(k) for k in ('case', 'complete', 'mesh', 'reverse', 'reverse_by_rank', 'fast',
                                           'fallback', 'job_sum', 'memory_ok', 'coverage_ok', 'coverage')}
        if not cand['complete']:
            verdict['identity'] = False
            identity_failure = True
            out['candidates'][int(role[1:])] = verdict
            continue
        surface = {str(v) for v in cand['surface_faces'].values()}
        records = {r for rows in cand['records'].values() for r in rows}
        verdict['identity'] = (cand['mesh'] == c1['mesh'] and cand['certs'] == c1['certs'] == c2['certs'] and
                               cand['proof'] == c1['proof'] and cand['records'] == c1['records'])
        verdict['complete_records'] = (len(surface) == 1 and len(records) == 1 and
                                       next(iter(records))[0] == next(iter(surface)) and
                                       all(p.get('shared') == '1' for rows in cand['proof'].values() for p in rows))
        # Two counts of the fallback: the scratch FPB_P0 rows, and the election count at the stage exit (a fallback
        # event adds one election on every rank; the complete path makes the collectives of HEAD).
        verdict['election_delta'] = {rank: [int(a) - int(b) for a, b in zip(cand['elections'][rank],
                                                                           c1['elections'][rank])]
                                     for rank in cand['elections']}
        verdict['no_fallback'] = (cand['fallback'] == 0 and cand['fast'] > 0 and cand['fast'] % 6 == 0 and
                                  all(d == [0] for d in verdict['election_delta'].values()))
        verdict['rule81_outside'] = sorted(set(rule81_outside(cand, c1)) - noise)
        verdict['rule81_ok'] = not verdict['rule81_outside']
        verdict['time_ok'] = cand['reverse'] is not None and cand['reverse'] <= limit
        verdict['pass'] = all(verdict[k] for k in ('identity', 'complete_records', 'no_fallback', 'memory_ok',
                                                   'coverage_ok', 'time_ok', 'rule81_ok'))
        identity_failure = identity_failure or not verdict['identity']
        out['candidates'][int(role[1:])] = verdict
    out['status'] = 'failure' if identity_failure else ('usable' if comparable else 'not_comparable')
    return out


def usable(block, target, found):
    """The last attempt of block B for target T, evaluated."""
    attempts = sorted(a for (b, a, t) in found if b == block and t == target)
    return evaluate(block, attempts[-1], target, found[(block, attempts[-1], target)]) if attempts else None


def decide(block, found):
    today, cyl = usable(block, 'today', found), usable(block, 'cyl', found)
    if not today or not cyl or today['status'] != 'usable' or cyl['status'] != 'usable':
        return None, today, cyl
    both = [k for k in today['candidates'] if today['candidates'][k]['pass'] and
            k in cyl['candidates'] and cyl['candidates'][k]['pass']]
    if not both:
        return [], today, cyl
    both.sort(key=lambda k: (today['candidates'][k]['reverse'] + cyl['candidates'][k]['reverse'], k))
    return both, today, cyl


def self_check():
    ps1, ac1 = load(PS1), load(AC1)
    checks = {
        'PS1 reverse 39.45 s': ps1['reverse'] is not None and abs(ps1['reverse'] - 39.4529) < 0.01,
        'AC1 reverse 19.8023 s (rank 5, prefix-normalized)': abs(ac1['reverse'] - 19.802342691) < 1e-6,
        'PS1 mesh': ps1['mesh'] == REFERENCE_MESH['today'], 'AC1 mesh': ac1['mesh'] == REFERENCE_MESH['cyl'],
        'four FINAL_CERT rows each': len(ps1['certs']) == 4 and len(ac1['certs']) == 4,
        'proof rows on six ranks': all(len(v) == 1 for v in ps1['proof'].values()),
        'shared=1': all(p['shared'] == '1' for v in ps1['proof'].values() for p in v),
        'coverage >= 0.95': ps1['coverage_ok'] and ac1['coverage_ok'],
        'memory receipts': ps1['memory_ok'] and ac1['memory_ok'],
        'records = surface faces': {r[0] for v in ps1['records'].values() for r in v} ==
                                   {str(v) for v in ps1['surface_faces'].values()},
        'no FPB_P0 rows in build 697': ps1['fast'] == ps1['fallback'] == 0,
    }
    for name, ok in checks.items():
        print(('ok   ' if ok else 'FAIL ') + name)
    return 0 if all(checks.values()) else 1


def main():
    command = sys.argv[1] if len(sys.argv) > 1 else 'report'
    found = runs()
    if command == 'self-check':
        return self_check()
    if command == 'target':
        block, attempt, target = int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
        result = evaluate(block, attempt, target, found.get((block, attempt, target), {}))
        print(json.dumps(result, indent=1, default=str))
        return {'usable': 0, 'not_comparable': 3}.get(result['status'], 4)
    if command == 'decide':
        both, today, cyl = decide(int(sys.argv[2]), found)
        if both is None:
            print('block', sys.argv[2], 'has a target without a usable attempt')
            return 4
        print('K passing both targets (best first):', both or 'none')
        return 0 if both else 10
    blocks = sorted({b for (b, _, _) in found})
    summary = {'blocks': {}, 'choice': None}
    for block in blocks:
        both, today, cyl = decide(block, found)
        summary['blocks'][block] = {'today': today, 'cyl': cyl, 'pass_both': both}
        if both and summary['choice'] is None:
            summary['choice'] = both[0]
    summary['fallback_runs'] = sum(1 for b in summary['blocks'].values() for t in ('today', 'cyl')
                                   if b[t] for c in b[t]['candidates'].values() if c.get('fallback'))
    (HERE / 'p0_result.json').write_text(json.dumps(summary, indent=1, default=str) + '\n')
    for block, b in summary['blocks'].items():
        for target in ('today', 'cyl'):
            t = b[target]
            if not t:
                continue
            controls = ', '.join(f"{c['reverse']:.2f}" for c in t['controls'] if c.get('reverse'))
            print(f"block {block} {target} attempt {t['attempt']} {t['status']} controls {controls} "
                  f"limit {t.get('limit', float('nan')):.4f}")
            for k, c in sorted(t['candidates'].items()):
                print(f"  K={k}: reverse {c.get('reverse')} pass {c.get('pass')} identity {c.get('identity')} "
                      f"fallback {c.get('fallback')} memory {c.get('memory_ok')} coverage {c.get('coverage_ok')} "
                      f"rule81_outside {c.get('rule81_outside')}")
        print(f"block {block}: K passing both {b['pass_both']}")
    print('choice:', summary['choice'], '| candidate runs with a fallback:', summary['fallback_runs'])
    return 0


if __name__ == '__main__':
    sys.exit(main())
