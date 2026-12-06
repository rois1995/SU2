"""SURF1 probe P0 analysis (N/SURF1/SURF1_PLAN.md section 7). Reads run_P0_today_1 and run_P0_cyl_1 of this folder and
writes results.txt here. Read-only for everything else.

Rows: NATIVE3D_SURF1_P0 (one per long surface edge and call) and NATIVE3D_SURF1_P0_SUM of every rank
(CNativeLocalCore3DSURF1P0.inc). One record per (call, edge); an edge seen by two ranks keeps the row with the larger
local ring (as LEPP1 P1). The LEPP1 P1 dry SplitSurface reason of the same edge (run_P1_cyl_1, same input mesh) is
joined by the point ids, for the cross check of rung A.
Rungs: A = HEAD split + surface progress; B = 2-2 flip of the edge; C = side flip of a thin parent + split; D = 2-3
swaps of the blocking inner faces + split (design 2). 'full' = the accepted rung adds no long surface edge.
GO RULE (SURF1 rev 1, coordinator order), on cyl, all closure calls together:
  (a) design 1 (rungs A, B, C) accepts at least half of the long surface edges -> design 1; else, if rungs A-D accept at
      least half -> designs 1 + 2; else NO-GO;
  (b) the bad cells that a split chain reaches after the chosen design (reach_d1, or reach_all for designs 1 + 2;
      optimistic: a new long surface edge is resolved by a later sweep) are at least 50 % of all bad cells, and more
      than before (reach_before). reach_cons (new long surface edges stay unresolved) is reported beside it.
  Both meshes must equal the PORT1A references (print-only check).
A capped run (dropped > 0) gives lower-bound edge counts; the SUM counts are complete.
Usage: analyse_s1p.py"""
from collections import Counter
import hashlib
import importlib.util
import json
from math import ceil
from pathlib import Path

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parents[1]
SPEC = importlib.util.spec_from_file_location('port1_analyse', NIGHT / 'PORT1' / 'analyse.py')
PORT1 = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PORT1)

TARGETS = ('today', 'cyl')
REF = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}   # PORT1A reference meshes
P1_CASE = NIGHT / 'LEPP1' / 'p1' / 'run_P1_cyl_1'
SUM_KEYS = ('long_surface', 'a_pass', 'a_near', 'a_validity', 'a_outward', 'a_other', 'b_ok', 'c_ok', 'd_ok', 'rung_A',
            'rung_B', 'rung_C', 'rung_D', 'rung_none', 'full', 'floor', 'unres_before', 'unres_d1', 'unres_all',
            'unres_cons', 'bad', 'bad_nolong', 'blocked_before', 'reach_before', 'reach_d1', 'reach_all', 'reach_cons',
            'walks', 'walk_surface', 'walk_interior_ok', 'walk_border', 'printed', 'dropped')


def share(n, d):
    return f'{n}/{d} ({n / d:.1%})' if d else f'{n}/0'


def read(case):
    records, sums, errors = {}, [], []
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(case, rank):
            if 'NATIVE3D_SURF1_P0_ERROR ' in line:
                errors.append(f'r{rank}: {line[line.find("NATIVE3D_"):]}')
                continue
            if 'NATIVE3D_SURF1_P0_SUM ' in line:
                sums.append(dict(PORT1.fields(line), rank=str(rank)))
                continue
            if 'NATIVE3D_SURF1_P0 ' not in line:
                continue
            row = PORT1.fields(line)
            if not all(k in row for k in ('call', 'a', 'b', 'ring', 'rung', 'full')):
                continue   # a row cut by the output prefix
            row['rank'] = str(rank)
            a, b = sorted((int(row['a']), int(row['b'])))
            key = (row['call'], a, b)
            old = records.get(key)
            if old is None or int(row['ring']) > int(old['ring']):
                records[key] = row
    return records, sums, errors


def p1_reasons():
    """The LEPP1 P1 dry SplitSurface reason of each surface edge on cyl, keyed by the sorted point ids."""
    reasons = {}
    if not P1_CASE.exists():
        return reasons
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(P1_CASE, rank):
            if 'NATIVE3D_LEPP1_P1 ' not in line:
                continue
            row = PORT1.fields(line)
            if row.get('cls') != 'surface' or 'a' not in row or 'b' not in row:
                continue
            reasons[tuple(sorted((int(row['a']), int(row['b']))))] = row.get('reason', '?')
    return reasons


def total(sums, key):
    return sum(int(s.get(key, 0)) for s in sums if s.get('error') == '0')


def analyse(target, out):
    case = HERE / f'run_P0_{target}_1'
    if not case.exists():
        out.append(f'==== {target}: MISSING {case.name}')
        return None
    mesh_file = case / 'frozen_geometry_accepted.su2'
    mesh = hashlib.sha256(mesh_file.read_bytes()).hexdigest()[:12] if mesh_file.exists() else 'none'
    launch = json.loads((case / 'launch.json').read_text())
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    records, sums, errors = read(case)
    out.append(f'==== {target}: rc={launch.get("returncode")} accepted={result.get("accepted")} seconds='
               f'{result.get("seconds")} mesh={mesh} (reference {REF[target]}, '
               f'{"equal" if mesh == REF[target] else "DIFFERENT"})')
    seconds = [float(s.get('seconds', 0)) for s in sums]
    out.append(f'  SUM rows {len(sums)} (errors {sum(s.get("error") != "0" for s in sums)}); probe seconds max '
               f'{max(seconds, default=0):.2f} sum {sum(seconds):.2f}')
    for e in errors:
        out.append(f'  ERROR {e}')
    t = {k: total(sums, k) for k in SUM_KEYS}
    out.append('  totals over ranks and calls: ' + ' '.join(f'{k}={v}' for k, v in t.items()))
    out.append(f'  records (one per call and edge): {len(records)}; dropped rows {t["dropped"]}'
               f'{" -> edge counts are LOWER BOUNDS" if t["dropped"] else ""}')
    if records:
        rs = list(records.values())
        out.append(f'  rung A (HEAD split) code {dict(Counter(r.get("A", "?") for r in rs))}; A_progress=1 '
                   f'{sum(r.get("A_progress") == "1" for r in rs)}; A_floor=1 {sum(r.get("A_floor") == "1" for r in rs)}')
        out.append(f'  rung B (flip) {dict(Counter(r.get("B", "?") for r in rs))}')
        out.append(f'  rung C (side flip + split) {dict(Counter(r.get("C", "?") for r in rs))}')
        out.append(f'  rung D (swaps + split) {dict(Counter(r.get("D", "?") for r in rs))}')
        out.append(f'  accepted rung {dict(Counter(r["rung"] for r in rs))}; full {sum(r["full"] == "1" for r in rs)}')
        # The sliver question: the parent faces' own altitude and the child altitude, in units of res.
        thin = [r for r in rs if 'p0_alt' in r]
        if thin:
            own = sum(min(float(r['p0_alt']), float(r['p1_alt'])) < 1 for r in thin)
            child = sum(min(float(r['p0_child']), float(r['p1_child'])) < 1 for r in thin)
            out.append(f'  parents: a parent below res {own}/{len(thin)}; a split child below res {child}/{len(thin)}; '
                       f'the third point of a thin parent projects outside [0,1] on e '
                       f'{sum(any(float(r[f"p{i}_alt"]) < 1 and not 0 <= float(r[f"p{i}_t"]) <= 1 for i in (0, 1)) for r in thin)}')
        if target == 'cyl':
            reasons = p1_reasons()
            if reasons:
                joined = Counter()
                for r in rs:
                    key = tuple(sorted((int(r['a']), int(r['b']))))
                    joined[(reasons.get(key, 'not_in_P1'), r.get('A', '?'), r['rung'])] += 1
                out.append('  join with LEPP1 P1 (P1 reason, P0 rung-A code, accepted rung): ' +
                           ', '.join(f'{k}: {v}' for k, v in sorted(joined.items())))
                missing = len(set(reasons) - {tuple(sorted((int(r['a']), int(r['b'])))) for r in rs})
                out.append(f'  P1 surface edges without a P0 row: {missing} (of {len(reasons)})')
    return dict(target=target, mesh_ok=mesh == REF[target], totals=t, records=len(records),
                errors=len(errors) + sum(s.get('error') != '0' for s in sums))


def main():
    out = ['SURF1 probe P0 results (analyse_s1p.py). Rungs: A HEAD split + surface progress, B flip, C side flip + '
           'split, D swaps + split; reach = bad cells whose longest-edge chain ends in a split that is not blocked.']
    results = {t: analyse(t, out) for t in TARGETS}
    out.append('==== go rule (SURF1 rev 1): on cyl (a) accepted rungs >= half of the long surface edges, (b) reach >= 50 % '
               'of the bad cells and above reach_before')
    meshes = all(r and r['mesh_ok'] for r in results.values())
    errors = sum(r['errors'] for r in results.values() if r)
    out.append(f'  print-only check: both meshes equal the PORT1A references -> {"yes" if meshes else "NO"}; probe '
               f'errors {errors}')
    cyl = results.get('cyl')
    if not cyl or not cyl['totals']['long_surface']:
        out.append('GO (SURF1): NOT EVALUATED (no cyl run, or no long surface edge at the closure pass)')
    else:
        t = cyl['totals']
        n, half = t['long_surface'], ceil(t['long_surface'] / 2)
        d1 = t['rung_A'] + t['rung_B'] + t['rung_C']
        both = d1 + t['rung_D']
        design = '1' if d1 >= half else '1+2' if both >= half else None
        reach = t['reach_d1'] if design == '1' else t['reach_all']
        reach_ok = 2 * reach >= t['bad'] and reach > t['reach_before']
        out.append(f'  (a) long surface edges {n}: design 1 accepts {share(d1, n)}, designs 1+2 accept {share(both, n)} '
                   f'-> {"design " + design if design else "NOT MET"}')
        out.append(f'  (b) bad cells {t["bad"]} (no long edge {t["bad_nolong"]}): reach before {share(t["reach_before"], t["bad"])}, '
                   f'after design {design or "1+2"} {share(reach, t["bad"])}, conservative {share(t["reach_cons"], t["bad"])} '
                   f'-> {"MET" if reach_ok else "NOT MET"}')
        met = design is not None and reach_ok and meshes and not errors
        out.append(f'GO (SURF1): {"MET, design " + design if met else "NOT MET"}')
    (HERE / 'results.txt').write_text('\n'.join(out) + '\n')
    print('\n'.join(out))


if __name__ == '__main__':
    main()
