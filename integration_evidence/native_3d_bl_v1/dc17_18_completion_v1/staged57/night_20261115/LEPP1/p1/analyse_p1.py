"""LEPP1 probe P1 analysis (N/LEPP1/LEPP1_PLAN.md section 9). Reads run_P1_today_1 and run_P1_cyl_1 of this folder and
writes results.txt here. Read-only for everything else.

Rows: NATIVE3D_LEPP1_P1 (kind split / left / surface) and NATIVE3D_LEPP1_P1_SUM of every rank (CNativeLocalCore3DLEPP1P1.inc).
One record per (call, edge): a census row (left / surface) wins over a split row of the same edge; a border edge seen by
two ranks keeps the row with the larger local ring.
Placements: H = HEAD point + component average; M = metric midpoint + linear tensor; G = HEAD point + A#B.
A placement PASSES when its spoke test and its exact positivity both pass.
Classes: wall (one end on the surface, not a surface edge), interior, surface (a surface edge; its H point is the model
point of Place, its reason is the dry SplitSurface reason).
A REFUSAL is a record whose H placement does not pass. A TERMINAL refusal is a volume refusal (wall or interior) with a
closed local ring and no a-r / b-r edge longer than L (term_spoke = 1).
GO RULE for LEPP1 rev 2 (coordinator order): on cyl, M passes at least half of the terminal refusals (all closure calls
together). Not evaluated when cyl has no terminal refusal. A capped run (dropped > 0) gives lower-bound counts; the row
says so.
Usage: analyse_p1.py"""
from collections import Counter, defaultdict
import hashlib
import importlib.util
import json
from pathlib import Path
import statistics

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parents[1]
SPEC = importlib.util.spec_from_file_location('port1_analyse', NIGHT / 'PORT1' / 'analyse.py')
PORT1 = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PORT1)

TARGETS = ('today', 'cyl')
REF = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}   # PORT1A reference meshes
GO_SHARE = 0.5


def flag(row, key):
    return row.get(key) == '1'


def passes(row, p):
    return flag(row, f'{p}_spoke') and flag(row, f'{p}_pos')


def read(case):
    records, sums = {}, []
    for rank in range(PORT1.RANKS):
        for line in PORT1.rank_lines(case, rank):
            if 'NATIVE3D_LEPP1_P1_SUM ' in line:
                sums.append(dict(PORT1.fields(line), rank=str(rank)))
                continue
            if 'NATIVE3D_LEPP1_P1 ' not in line:
                continue
            row = PORT1.fields(line)
            if not all(k in row for k in ('call', 'kind', 'a', 'b', 'G_pos')):
                continue   # a row cut by the output prefix
            row['rank'] = str(rank)
            a, b = sorted((int(row['a']), int(row['b'])))
            key = (row['call'], a, b)
            old = records.get(key)
            census = row['kind'] != 'split'
            if old is None or (census and old['kind'] == 'split') or (
                    census == (old['kind'] != 'split') and int(row['ring']) > int(old['ring'])):
                records[key] = row
    return records, sums


def share(n, d):
    return f'{n}/{d} ({n / d:.1%})' if d else f'{n}/0'


def analyse(target, out):
    case = HERE / f'run_P1_{target}_1'
    if not case.exists():
        out.append(f'==== {target}: MISSING {case.name}')
        return None
    mesh_file = case / 'frozen_geometry_accepted.su2'
    mesh = hashlib.sha256(mesh_file.read_bytes()).hexdigest()[:12] if mesh_file.exists() else 'none'
    launch = json.loads((case / 'launch.json').read_text())
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    records, sums = read(case)
    dropped = sum(int(s.get('dropped', 0)) for s in sums)
    printed = sum(int(s.get('printed', 0)) for s in sums)
    out.append(f'==== {target}: rc={launch.get("returncode")} accepted={result.get("accepted")} seconds='
               f'{result.get("seconds")} mesh={mesh} (reference {REF[target]}, '
               f'{"equal" if mesh == REF[target] else "DIFFERENT"})')
    out.append(f'  SUM rows {len(sums)}: ' + '; '.join(
        f'r{s["rank"]} call {s.get("call")} left {s.get("left")} surface {s.get("surface")} split {s.get("split")}'
        for s in sums) + f'; printed {printed}, dropped {dropped}{" -> counts are LOWER BOUNDS" if dropped else ""}')
    out.append(f'  records (one per call and edge): {len(records)}; by kind '
               f'{dict(Counter(r["kind"] for r in records.values()))}; by class '
               f'{dict(Counter(r["cls"] for r in records.values()))}; by call '
               f'{dict(sorted(Counter(r["call"] for r in records.values()).items()))}')
    # Refusals by class: pass fractions of H / M / G (H fails by definition, reported for the spoke/positivity split).
    groups = defaultdict(list)
    for r in records.values():
        if passes(r, 'H'):
            groups[(r['cls'], 'H passes')].append(r)
            continue
        groups[(r['cls'], 'refusal')].append(r)
        if r['cls'] != 'surface' and flag(r, 'closed') and flag(r, 'term_spoke'):
            groups[('terminal', r['cls'])].append(r)
    for cls in ('wall', 'interior', 'surface'):
        rows = groups[(cls, 'refusal')]
        ok = groups[(cls, 'H passes')]
        if not rows and not ok:
            continue
        out.append(f'  class {cls}: H passes {len(ok)}; refusals {len(rows)} (H spoke fails '
                   f'{sum(not flag(r, "H_spoke") for r in rows)}, H positivity fails '
                   f'{sum(not flag(r, "H_pos") for r in rows)}); of the refusals: M passes '
                   f'{share(sum(passes(r, "M") for r in rows), len(rows))}, G passes '
                   f'{share(sum(passes(r, "G") for r in rows), len(rows))}, M or G '
                   f'{share(sum(passes(r, "M") or passes(r, "G") for r in rows), len(rows))}')
        if rows:
            worst = Counter((r.get('worst_surf', '-'), r.get('worst_unres', '-'), r.get('worst_border', '-'))
                            for r in rows if r.get('worst') != 'half')
            out.append(f'    worst rim point of H (surface, unresolved, border): {dict(worst)}; worst is a half: '
                       f'{sum(r.get("worst") == "half" for r in rows)}')
            ratios = sorted(float(r['H_ratio']) for r in rows)
            mt = sorted(float(r['M_t']) for r in rows)
            out.append(f'    H max new edge / L p10/p50/p90 {ratios[len(ratios) // 10]:.3f}/{statistics.median(ratios):.3f}/'
                       f'{ratios[9 * len(ratios) // 10]:.3f}; metric-midpoint parameter t p10/p50/p90 '
                       f'{mt[len(mt) // 10]:.3f}/{statistics.median(mt):.3f}/{mt[9 * len(mt) // 10]:.3f}')
            out.append(f'    terminal (term_spoke) {sum(flag(r, "term_spoke") for r in rows)}, terminal over the whole '
                       f'ring {sum(flag(r, "term_ring") for r in rows)}, closed {sum(flag(r, "closed") for r in rows)}, '
                       f'ring holds an unresolved point {sum(flag(r, "unres") for r in rows)}, HEAD reason '
                       f'{dict(Counter(r["reason"] for r in rows))}')
    surface = [r for r in records.values() if r['cls'] == 'surface']
    if surface:
        out.append(f'  surface edges: dry SplitSurface reason {dict(Counter(r["reason"] for r in surface))}')
    terminal = groups[('terminal', 'wall')] + groups[('terminal', 'interior')]
    m_pass = sum(passes(r, 'M') for r in terminal)
    out.append(f'  TERMINAL refusals {len(terminal)} (wall {len(groups[("terminal", "wall")])}, interior '
               f'{len(groups[("terminal", "interior")])}): M passes {share(m_pass, len(terminal))}, G passes '
               f'{share(sum(passes(r, "G") for r in terminal), len(terminal))}; M spoke passes '
               f'{sum(flag(r, "M_spoke") for r in terminal)}, M positivity passes {sum(flag(r, "M_pos") for r in terminal)}')
    return dict(target=target, mesh_ok=mesh == REF[target], terminal=len(terminal), m_pass=m_pass, dropped=dropped)


def main():
    out = ['LEPP1 probe P1 results (analyse_p1.py). Placements: H = HEAD point + average, M = metric midpoint + linear '
           'tensor, G = HEAD point + A#B; pass = spoke test and exact positivity.']
    results = {t: analyse(t, out) for t in TARGETS}
    out.append('==== go rule (LEPP1 rev 2): on cyl the metric midpoint M passes at least half of the terminal refusals')
    meshes = all(r and r['mesh_ok'] for r in results.values())
    out.append(f'  print-only check: both meshes equal the PORT1A references -> {"yes" if meshes else "NO"}')
    cyl = results.get('cyl')
    if not cyl or not cyl['terminal']:
        out.append('GO (LEPP1 rev 2, metric midpoint): NOT EVALUATED (no cyl run or no terminal refusal)')
    else:
        met = 2 * cyl['m_pass'] >= cyl['terminal'] and meshes
        out.append(f'GO (LEPP1 rev 2, metric midpoint): {"MET" if met else "NOT MET"} (M passes {cyl["m_pass"]} of '
                   f'{cyl["terminal"]} terminal refusals{"; capped, lower bounds" if cyl["dropped"] else ""})')
    (HERE / 'results.txt').write_text('\n'.join(out) + '\n')
    print('\n'.join(out))


if __name__ == '__main__':
    main()
