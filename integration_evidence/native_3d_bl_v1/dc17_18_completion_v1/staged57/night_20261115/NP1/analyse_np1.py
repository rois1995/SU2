"""NP1 analysis: reads run_<label>/rank_output/1/rank.<r>/stdout of the NP1 replays (GT1 today sensor, GC1 cyl sensor,
GT0 control) and writes results.txt / results.json. Rows: NATIVE3D_NP1_CORE (A a), NATIVE3D_NP1_PROOF and _PROOF_ALL
(A b-d), NATIVE3D_NP1_GEOM at=core_end / at=proof per bucket (B a-b, cumulative from the process start), and the
reference timer rows (phase construction / final_proof, operation geometry_bound / certification, boundary=exit).
Exit 0 only when GT1 is accepted with mesh 3ef2a8ae6d40, ran with SU2_NATIVE_NP1=1, and every rank printed the CORE,
PROOF, PROOF_ALL and both GEOM row sets with no dropped proof row and no face without a key."""
import hashlib
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXPECTED = {'GT1': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9',
            'GT0': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9',
            'GC1': 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'}
ROW = re.compile(r'(NATIVE3D_NP1_[A-Z_]+|NATIVE3D_TIMER) (.*)$')
# mpirun --timestamp-output inserts its prefix also inside a long row written in several chunks; remove it anywhere.
STAMP = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} [ 0-9][0-9] [0-9]{2}:[0-9]{2}:[0-9]{2} [0-9]{4}<std(?:out|err)>:')


def pairs(text):
    out = {}
    for word in text.split():
        if '=' in word:
            key, value = word.split('=', 1)
            try:
                out[key] = int(value)
            except ValueError:
                try:
                    out[key] = float(value)
                except ValueError:
                    out[key] = value
    return out


def read_rank(path):
    rows = {'core': [], 'proof': None, 'proof_all': None, 'geom': {}, 'timer': {}}
    for line in STAMP.sub('', path.read_text(errors='replace')).splitlines():
        m = ROW.search(line)
        if not m:
            continue
        kind, data = m.group(1), pairs(m.group(2))
        if kind == 'NATIVE3D_NP1_CORE':
            rows['core'].append(data)
        elif kind == 'NATIVE3D_NP1_PROOF':
            rows['proof'] = data
        elif kind == 'NATIVE3D_NP1_PROOF_ALL':
            rows['proof_all'] = data
        elif kind == 'NATIVE3D_NP1_GEOM':
            rows['geom'][(data['at'], data['bucket'])] = data
        elif kind == 'NATIVE3D_TIMER' and data.get('boundary') == 'exit' and data.get('root') == 'remesh':
            rows['timer'][(data['phase'], data['operation'])] = data
    return rows


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def analyse(label):
    run = HERE / f'run_{label}'
    if not run.is_dir():
        return None
    result = json.loads((run / 'construction_result.json').read_text()) if (run / 'construction_result.json').exists() else {}
    launch = json.loads((run / 'launch.json').read_text())
    mesh = run / 'frozen_geometry_accepted.su2'
    ranks = {}
    for stdout in sorted((run / 'rank_output/1').glob('rank.*/stdout')):
        ranks[int(stdout.parent.name.split('.')[1])] = read_rank(stdout)
    return {'label': label, 'result': result, 'mesh_sha256': sha(mesh) if mesh.exists() else None,
            'extra_env': launch.get('extra_env'), 'ranks': ranks}


def f(x, digits=2):
    return f'{x:.{digits}f}' if isinstance(x, float) else str(x)


def report(run, lines, checks):
    label, ranks = run['label'], run['ranks']
    lines.append(f"== {label}: accepted={run['result'].get('accepted')} seconds={f(run['result'].get('seconds', 0.0), 1)} "
                 f"mesh={str(run['mesh_sha256'])[:12]} env={run['extra_env']}")
    probe = run['extra_env'] == {'SU2_NATIVE_NP1': '1'}
    if label in EXPECTED:
        checks.append((f'{label} accepted', bool(run['result'].get('accepted'))))
        checks.append((f'{label} mesh = {EXPECTED[label][:12]}', run['mesh_sha256'] == EXPECTED[label]))
    if not probe:
        return {}
    ok_rows = all(r['core'] and r['proof'] and r['proof_all'] and len(r['geom']) == 10 for r in ranks.values())
    checks.append((f'{label} NP1 rows on every rank ({len(ranks)} ranks)', ok_rows and len(ranks) > 0))
    if not ok_rows:
        return {}
    checks.append((f'{label} no dropped proof row, every face has a key',
                   all(r['proof']['dropped'] == 0 and r['proof']['no_key'] == 0 for r in ranks.values())))
    out = {'per_rank': {}}
    lines.append('A(a) core step-C records after FinishCore (last CORE row of each rank):')
    lines.append('  rank stage eligible records      bytes record_B pushes distinct conflicts missing dup_hash')
    for r, x in sorted(ranks.items()):
        c = x['core'][-1]
        lines.append(f"  {r:4d} {c['stage']:5d} {c['eligible']:8d} {c['records']:7d} {c['bytes']:10d} {c['record_bytes']:8d} "
                     f"{c['pushes']:6d} {c['distinct_pushed']:8d} {c['push_conflicts']:9d} {c['missing_bits']:7d} "
                     f"{c['duplicate_hashes']:8d}")
    all_row = next(iter(ranks.values()))['proof_all']
    lines.append(f"  all ranks: core records {all_row['core_records_all']}, distinct keys {all_row['distinct_keys']}, "
                 f"keys on several ranks {all_row['keys_on_several_ranks']}, bit conflicts {all_row['keys_bit_conflict']}")
    lines.append('A(b) final-proof faces (owned state faces) held by a step-C record:')
    lines.append('  rank faces skipped computed | held_any held_owner nonowner_only | canon_any canon_owner canon_only')
    tot = {}
    for r, x in sorted(ranks.items()):
        p = x['proof']
        for k in ('faces', 'skipped', 'computed', 'held_any', 'held_owner', 'held_nonowner_only', 'canon_held_any',
                  'canon_held_owner', 'canon_only', 'd_equal', 'd_diff', 'd_over_limit', 'd_core_lower',
                  'd_core_higher', 'd_core_missing', 'd_multi_holder', 'd_multi_conflict'):
            tot[k] = tot.get(k, 0) + p[k]
        lines.append(f"  {r:4d} {p['faces']:5d} {p['skipped']:7d} {p['computed']:8d} | {p['held_any']:8d} "
                     f"{p['held_owner']:10d} {p['held_nonowner_only']:13d} | {p['canon_held_any']:9d} "
                     f"{p['canon_held_owner']:11d} {p['canon_only']:10d}")
    lines.append(f"   all {tot['faces']:5d} {tot['skipped']:7d} {tot['computed']:8d} | {tot['held_any']:8d} "
                 f"{tot['held_owner']:10d} {tot['held_nonowner_only']:13d} | {tot['canon_held_any']:9d} "
                 f"{tot['canon_held_owner']:11d} {tot['canon_only']:10d}")
    lines.append('A(c) proof seconds per rank (face_s = sum of the computed bounds; function_s = whole reverse loop):')
    lines.append('  rank function_s face_s held_any_s held_owner_s nonowner_only_s notheld_any_s notheld_owner_s | '
                 'timer final_proof certification / geometry_bound')
    worst = {'function': 0, 'free_any': 0, 'free_owner': 0}
    for r, x in sorted(ranks.items()):
        p = x['proof']
        cert = x['timer'].get(('final_proof', 'certification'), {}).get('inclusive_call_seconds', float('nan'))
        gb = x['timer'].get(('final_proof', 'geometry_bound'), {}).get('inclusive_call_seconds', float('nan'))
        free_any = p['function_s'] - p['held_any_s']
        free_owner = p['function_s'] - p['held_owner_s']
        worst = {'function': max(worst['function'], p['function_s']), 'free_any': max(worst['free_any'], free_any),
                 'free_owner': max(worst['free_owner'], free_owner)}
        out['per_rank'][r] = {'function_s': p['function_s'], 'free_any_s': free_any, 'free_owner_s': free_owner}
        lines.append(f"  {r:4d} {p['function_s']:10.2f} {p['face_s']:6.2f} {p['held_any_s']:10.2f} {p['held_owner_s']:12.2f} "
                     f"{p['held_nonowner_only_s']:15.2f} {p['notheld_any_s']:13.2f} {p['notheld_owner_s']:15.2f} | "
                     f"{cert:.2f} / {gb:.2f}")
    lines.append(f"  max over ranks: reverse loop now {worst['function']:.2f} s; if held faces (any rank) were free "
                 f"{worst['free_any']:.2f} s; if only owner-held faces were free {worst['free_owner']:.2f} s")
    lines.append('A(d) held (any rank) computed faces: core step-C bound bits vs the proof bound bits:')
    lines.append(f"  equal {tot['d_equal']}, different {tot['d_diff']} (core lower {tot['d_core_lower']}, core higher "
                 f"{tot['d_core_higher']}), proof over limit {tot['d_over_limit']}, core bits missing "
                 f"{tot['d_core_missing']}; held on several ranks {tot['d_multi_holder']} (bit conflict "
                 f"{tot['d_multi_conflict']})")
    for r, x in sorted(ranks.items()):
        p = x['proof']
        lines.append(f"  rank {r}: equal {p['d_equal']} ({p['d_equal_s']:.2f} s), diff {p['d_diff']} ({p['d_diff_s']:.2f} s; "
                     f"core lower {p['d_core_lower']}, higher {p['d_core_higher']}), over {p['d_over_limit']} "
                     f"({p['d_over_s']:.2f} s), missing {p['d_core_missing']}")
    out['A_totals'] = tot
    out['A_worst'] = worst

    def geom(x, at, bucket):
        return x['geom'].get((at, bucket), {})
    lines.append('B(a) scope-witness builds in the collapse-bound WithinTolerance calls (bucket collapse_bound, at=proof):')
    lines.append('  rank   wt_s wt_calls | scope_s builds | close_s (in->out tris) | union_ctor_s tree_s planes_s '
                 'fpr_s vpg_s pr_ctor_s pr_valid_s pr_convex_s pr_nonconvex_s | groups accepted invalid trimmed '
                 'pr_comp convex_work nonconvex_runs nonconvex_pairs')
    for r, x in sorted(ranks.items()):
        g = geom(x, 'proof', 'collapse_bound')
        lines.append(f"  {r:4d} {g['wt_s']:6.2f} {g['wt_calls']:8d} | {g['scope_build_s']:7.2f} {g['scope_builds']:6d} | "
                     f"{g['close_s']:6.2f} ({g['close_in']}->{g['close_out']}) | {g['union_ctor_s']:6.2f} {g['tree_s']:6.2f} "
                     f"{g['build_planes_s']:6.2f} {g['fpr_ctor_s']:6.2f} {g['vpg_s']:6.2f} {g['pr_ctor_s']:6.2f} "
                     f"{g['pr_validate_s']:6.2f} {g['pr_convex_s']:6.2f} {g['pr_nonconvex_s']:6.2f} | "
                     f"{g['plane_groups']} {g['plane_accepted']} {g['plane_invalid']} {g['plane_trimmed']} "
                     f"{g['pr_components']} {g['pr_convex_work']} {g['pr_nonconvex_runs']} {g['pr_nonconvex_pairs']}")
    lines.append('B(b) traversal in the collapse-bound calls (bucket collapse_bound, at=proof):')
    lines.append('  rank trav_s travs nodes | upper_s upper_calls | seed_up_s seed_dist_s | cand_up_s cand_dist_s '
                 'cand_results | plane_s plane_calls | dist_lb_s dist_lb_calls | tdist_upper tdist_dist | memo_calls '
                 'distinct repeat% overflow | witness_rest_s')
    for r, x in sorted(ranks.items()):
        g = geom(x, 'proof', 'collapse_bound')
        repeat = 100.0 * (1 - g['memo_distinct'] / g['memo_calls']) if g['memo_calls'] else 0.0
        rest = g['upper_s'] - g['seed_upper_s'] - g['cand_upper_s'] - g['plane_bound_s']
        lines.append(f"  {r:4d} {g['traversal_s']:6.2f} {g['traversals']:5d} {g['nodes']:8d} | {g['upper_s']:6.2f} "
                     f"{g['upper_calls']:9d} | {g['seed_upper_s']:6.2f} {g['seed_distance_s']:6.2f} | "
                     f"{g['cand_upper_s']:6.2f} {g['cand_distance_s']:6.2f} {g['cand_results']:11d} | "
                     f"{g['plane_bound_s']:6.2f} {g['plane_bound_calls']:8d} | {g['distance_lb_s']:6.2f} "
                     f"{g['distance_lb_calls']:7d} | {g['tdist_upper']:10d} {g['tdist_distance']:10d} | "
                     f"{g['memo_calls']:10d} {g['memo_distinct']:10d} {repeat:5.1f} {g['memo_overflow']} | {rest:6.2f}")
    lines.append('B other buckets (at=proof): wt / scope / traversal / upper seconds and counts:')
    for bucket in ('patch_bound', 'proof', 'other', 'construct_outside_scope'):
        for r, x in sorted(ranks.items()):
            g = geom(x, 'proof', bucket)
            repeat = 100.0 * (1 - g['memo_distinct'] / g['memo_calls']) if g['memo_calls'] else 0.0
            lines.append(f"  {bucket:24s} rank {r}: wt {g['wt_s']:.2f}/{g['wt_calls']} proof_face {g['proof_face_s']:.2f}/"
                         f"{g['proof_faces']} scope {g['scope_build_s']:.2f}/{g['scope_builds']} close {g['close_s']:.2f} "
                         f"tree {g['tree_s']:.2f}/{g['trees']} planes {g['build_planes_s']:.2f}/{g['build_planes_calls']} "
                         f"pr {g['pr_ctor_s']:.2f}/{g['pr_calls']} (convex {g['pr_convex_s']:.2f}, nonconvex "
                         f"{g['pr_nonconvex_s']:.2f}) traversal {g['traversal_s']:.2f}/{g['traversals']} upper "
                         f"{g['upper_s']:.2f}/{g['upper_calls']} seed {g['seed_upper_s'] + g['seed_distance_s']:.2f} cand "
                         f"{g['cand_upper_s'] + g['cand_distance_s']:.2f} plane {g['plane_bound_s']:.2f} dist_lb "
                         f"{g['distance_lb_s']:.2f} memo {g['memo_calls']}/{g['memo_distinct']} ({repeat:.1f} % repeat)")
    lines.append('Reference timer rows (boundary=exit): construction geometry_bound inclusive / exclusive; final_proof '
                 'geometry_bound inclusive:')
    for r, x in sorted(ranks.items()):
        c = x['timer'].get(('construction', 'geometry_bound'), {})
        p = x['timer'].get(('final_proof', 'geometry_bound'), {})
        lines.append(f"  rank {r}: construction {c.get('inclusive_call_seconds', float('nan')):.2f} / "
                     f"{c.get('exclusive_seconds', float('nan')):.2f} ({c.get('calls')} calls); final_proof "
                     f"{p.get('inclusive_call_seconds', float('nan')):.2f} ({p.get('calls')} calls)")
    out['geom'] = {r: {f'{at}|{b}': v for (at, b), v in x['geom'].items()} for r, x in ranks.items()}
    out['proof_rows'] = {r: x['proof'] for r, x in ranks.items()}
    out['core_rows'] = {r: x['core'] for r, x in ranks.items()}
    return out


def main():
    lines, checks, data = [], [], {}
    for label in ('GT1', 'GC1', 'GT0'):
        run = analyse(label)
        if run is None:
            if label == 'GT1':
                checks.append(('GT1 run exists', False))
            continue
        data[label] = {'result': run['result'], 'mesh_sha256': run['mesh_sha256'], 'extra_env': run['extra_env'],
                       **report(run, lines, checks)}
        lines.append('')
    lines.append('Checks:')
    for name, ok in checks:
        lines.append(f"  {'ok  ' if ok else 'FAIL'} {name}")
    passed = bool(checks) and all(ok for _, ok in checks)
    lines.append(f"NP1 analysis {'PASSED' if passed else 'FAILED'}")
    (HERE / 'results.txt').write_text('\n'.join(lines) + '\n')
    (HERE / 'results.json').write_text(json.dumps({'passed': passed, 'checks': checks, 'runs': data}, indent=1,
                                                  default=str) + '\n')
    print('\n'.join(lines))
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
