"""PORT1 prototype analysis (PORT1_PLAN.md rev 13, sections 5.2 and 5.3). Reads the runs run_<variant>_<sensor>_<k>
in this folder and writes results.txt: per sensor and variant the counts U, S, E, the core probes, the attribution of
the engine-bad cells, the PORT1 rows, times and mesh hashes; then the go rule of 5.3 (worst case of the repeats)."""
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
RANKS = 6
PREFIX = re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')
SENSORS = ('today', 'cyl')
VARIANTS = ('0', 'A', 'AB', 'ABp', 'B', 'Bp')


def fields(line):
    """The key=value fields of one row (the timestamp prefix is dropped)."""
    start = line.find('NATIVE3D_')
    return dict(re.findall(r'(\S+?)=(\S+)', line[start:])) if start >= 0 else {}


def rank_lines(case, rank):
    path = case / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'
    if not path.exists():
        return []
    # mpirun --timestamp-output can insert its prefix inside a row that was written in two chunks: drop those.
    lines = []
    for line in path.read_text(errors='replace').splitlines():
        head = PREFIX.match(line)
        start = head.end() if head else 0
        lines.append(line[:start] + PREFIX.sub('', line[start:]))
    return lines


def read_pairs(paths):
    pairs = set()
    for path in paths:
        for line in path.read_text().split('\n'):
            if line.strip():
                a, b = line.split()
                pairs.add((int(a), int(b)))
    return pairs


def analyse_run(case):
    r = {'label': case.name}
    launch = json.loads((case / 'launch.json').read_text())
    result_path = case / 'construction_result.json'
    result = json.loads(result_path.read_text()) if result_path.exists() else {}
    streams = [rank_lines(case, k) for k in range(RANKS)]
    complete = all(any('All tests passed' in line for line in lines[-5:]) for lines in streams)
    r['valid'] = launch.get('returncode') == 0 and complete and bool(result.get('accepted'))
    r['native_seconds'] = result.get('seconds')
    mesh = case / 'frozen_geometry_accepted.su2'
    r['mesh'] = hashlib.sha256(mesh.read_bytes()).hexdigest()[:12] if mesh.exists() else None
    U = S = S_pre = 0
    q_bad = j_bad = geometry_bad = 0
    quality_seconds = []
    port1 = defaultdict(int)
    lists = defaultdict(lambda: [0] * 8)
    port1_seconds, cap_hit, focus_sent, port1_focus = 0.0, 0, 0, defaultdict(int)
    for rank, lines in enumerate(streams):
        census = entry = exit_row = None
        last_split = 0
        quality_ops = {}
        for line in lines:
            if 'NATIVE3D_QUALITY_LOCATION' in line and census is None and ' census=0 ' in line:
                census = fields(line)
            elif 'NATIVE3D_STAGE ' in line and ' stage=quality_entry ' in line and entry is None:
                entry = fields(line)
            elif 'NATIVE3D_STAGE ' in line and ' stage=exit ' in line and exit_row is None:
                exit_row = fields(line)
            elif 'NATIVE3D_LENGTH ' in line and ' pass=split ' in line and entry is None:
                last_split = int(fields(line)['split_accepted'])
            elif 'NATIVE3D_TIMER ' in line and ' boundary=exit ' in line and ' phase=quality ' in line:
                f = fields(line)
                quality_ops.setdefault(f['operation'], float(f['exclusive_seconds']))  # first exit boundary only
            elif 'NATIVE3D_LOCAL_PORT1 ' in line:
                f = fields(line)
                for key in ('split_tried', 'split_done', 'left_physical', 'left_border', 'left_blocked',
                            'left_refused', 'spoke', 'positivity', 'split_other', 'seeds', 'zero_debt', 'ineligible',
                            'oversize', 'dropped_full', 'entries', 'deferred_dropped'):
                    port1[key] += int(f.get(key, 0))
                for key in f:
                    if key.startswith(('cand[', 'acc[', 'ref[')):
                        values = [int(v) for v in f[key].split(',')]
                        acc = lists[key.split('[')[0]]
                        for i, v in enumerate(values):
                            acc[i] += v
                cap_hit = max(cap_hit, int(f.get('cap_hit', 0)))
                port1_seconds = max(port1_seconds, float(f.get('seconds', 0)))
            elif 'NATIVE3D_LOCAL_FOCUS ' in line and ' stage=0 ' in line:
                focus_sent += int(fields(line)['sent'])
            elif 'NATIVE3D_LOCAL_PORT1_FOCUS' in line:
                f = fields(line)
                port1_focus['long_marked'] += int(f['long_marked'])
        if census:
            U += int(census['bad_union'])
        if entry:
            q_bad += int(entry['q_bad'])
            j_bad += int(entry['j_bad'])
            geometry_bad += int(entry['geometry_bad'])
        if exit_row:
            S += int(exit_row['length_splits'])
        S_pre += last_split
        quality_seconds.append(sum(quality_ops.values()))
    r.update(U=U, S=S, S_pre=S_pre, q_bad=q_bad, j_bad=j_bad, geometry_bad=geometry_bad,
             quality_seconds=max(quality_seconds) if quality_seconds else None, port1=dict(port1),
             lists={k: v[:4] if k != 'ref' else v for k, v in lists.items()}, cap_hit=cap_hit,
             port1_seconds=port1_seconds, focus_sent=focus_sent, long_marked=port1_focus['long_marked'])
    # Probes: long edges (dedup over ranks), the core snapshot and the engine-bad ids.
    engine_files = sorted(case.glob('port1_engine_long_r*_0.txt'))
    core_files = sorted(case.glob('port1_core_long_r*.txt'))
    r['E'] = len(read_pairs(engine_files)) if len(engine_files) == RANKS else None
    r['core_long'] = len(read_pairs(core_files)) if len(core_files) == RANKS else None
    snapshot, by_centroid = {}, {}
    for path in sorted(case.glob('port1_core_snapshot_r*.txt')):
        for line in path.read_text().split('\n'):
            if not line:
                continue
            id_, flag, owner, x, y, z = line.split()
            snapshot[int(id_)] = (int(flag), int(owner))
            by_centroid[(x, y, z)] = int(id_)
    r['core_debt'] = sum(flag for flag, _ in snapshot.values()) if snapshot else None
    classes, owner_changed, centroid_only = Counter(), 0, 0
    bad_files = sorted(case.glob('port1_engine_bad_r*.txt'))
    for path in bad_files:
        rank = int(re.search(r'_r(\d+)\.txt', path.name).group(1))
        for line in path.read_text().split('\n'):
            if not line:
                continue
            id_, q, j, surface, x, y, z = line.split()
            row = snapshot.get(int(id_))
            if row is None:
                classes['engine_made'] += 1
                centroid_only += (x, y, z) in by_centroid
            else:
                classes['core_bad_survivor' if row[0] else 'core_good_flagged'] += 1
                owner_changed += row[1] != rank
    r['attribution'] = dict(classes) if sum(classes.values()) == U else f'NOT REPORTED (sum {sum(classes.values())} != U {U})'
    r['owner_changed'] = owner_changed
    r['engine_made_centroid_in_snapshot'] = centroid_only
    return r


def runs():
    table = defaultdict(list)
    for case in sorted(HERE.glob('run_*')):
        m = re.fullmatch(r'run_(\w+?)_(today|cyl)_(\d+)', case.name)
        if m and (case / 'launch.json').exists() and 'returncode' in json.loads((case / 'launch.json').read_text()):
            table[(m.group(1), m.group(2))].append(analyse_run(case))
    return table


def pair_ok(rows):
    return len(rows) >= 2 and all(r['valid'] for r in rows) and len({r['mesh'] for r in rows}) == 1 and \
        len({r['U'] for r in rows}) == 1


def worst(rows, key):
    return max(r[key] for r in rows)


def best(rows, key):
    return min(r[key] for r in rows)


def decide(table, out):
    """Section 5.3 with the worst case of the repeats: the higher candidate count against the lower comparator count."""
    def have(v):
        return all(pair_ok(table.get((v, s), [])) for s in SENSORS)

    def base(v, c='0'):
        return all(worst(table[(v, s)], x) <= best(table[(c, s)], x) for s in SENSORS for x in ('U', 'S', 'E'))

    def strict_SE(v):
        return all(worst(table[(v, 'today')], x) < best(table[('0', 'today')], x) for x in ('S', 'E'))

    def half_U(v):
        return 2 * worst(table[(v, 'today')], 'U') <= best(table[('0', 'today')], 'U')

    lines = []
    if not have('0'):
        lines.append('QC1 pairs incomplete or not repeatable: no decision.')
        out.extend(lines)
        return
    a_ok = have('A') and base('A') and strict_SE('A')
    lines.append(f'A only: pairs={have("A")} base={have("A") and base("A")} strict S,E today={have("A") and strict_SE("A")} -> {"PASS" if a_ok else "fail"}')
    topo_fine = sum(r['lists'].get('acc', [0] * 4)[2] + r['lists'].get('acc', [0] * 4)[3]
                    for s in SENSORS for r in table.get(('AB', s), []))
    cap = any(r['cap_hit'] for s in SENSORS for r in table.get(('AB', s), []))
    exact = 'ABp' if (topo_fine == 0 or cap) and have('ABp') else 'AB'
    lines.append(f'A+B: topology+fine commits over all AB runs = {topo_fine}, cap hit = {cap}; exact variant = {exact}'
                 + ('' if exact == 'ABp' or topo_fine else ' (ABp pairs still needed)'))
    ab_U = False
    if have(exact):
        ab_base, ab_se, ab_half = base(exact), strict_SE(exact), half_U(exact)
        adds = True
        if a_ok:
            adds = worst(table[(exact, 'today')], 'U') < best(table[('A', 'today')], 'U') and \
                worst(table[(exact, 'cyl')], 'U') <= best(table[('A', 'cyl')], 'U')
        ab_U = ab_half and adds
        ab_ok = ab_base and ab_se and ab_half and adds
        lines.append(f'{exact}: base={ab_base} strict S,E today={ab_se} U today <= half QC1={ab_half} '
                     f'B adds value over A={adds if a_ok else "n/a (A fails)"} -> {"PASS" if ab_ok else "fail"}')
        if ab_ok:
            lines.append(f'DECISION (5.3 step 1): stage {exact} (one item).')
            out.extend(lines)
            return
    if a_ok:
        lines.append('DECISION (5.3 step 2): stage A only (its own item, same gates).')
        out.extend(lines)
        return
    b = 'Bp' if exact == 'ABp' else 'B'
    if ab_U:
        if have(b):
            b_ok = base(b) and half_U(b)
            lines.append(f'{b}: base={base(b)} U today <= half QC1={half_U(b)} -> {"PASS" if b_ok else "fail"}')
            lines.append(f'DECISION (5.3 step 3): {"stage " + b + " only" if b_ok else "close the item (5.3 step 4)"}.')
        else:
            lines.append(f'5.3 step 3 applies: run the {b} pairs on both sensors.')
    else:
        lines.append('DECISION (5.3 step 4): A+B did not meet its U rules -> report and close the item.')
    out.extend(lines)


def main():
    table = runs()
    out = ['PORT1 prototype results (analyse.py). U = summed bad_union at the first stage-0 quality_entry census;',
           'S = summed terminal length_splits of the stage-0 engine invocation (S_pre = up to the census);',
           'E = deduplicated engine-measure long edges at the pre-split hand-over; core_long = core-measure long edges',
           'at the pass-6 exit (not comparable with E). Attribution: core_bad_survivor / core_good_flagged / engine_made.', '']
    for sensor in SENSORS:
        out.append(f'==== sensor {sensor} ====')
        for variant in VARIANTS:
            for r in table.get((variant, sensor), []):
                p = r['port1']
                out.append(f"{r['label']}: valid={r['valid']} mesh={r['mesh']} U={r['U']} S={r['S']} S_pre={r['S_pre']} "
                           f"E={r['E']} core_debt={r['core_debt']} core_long={r['core_long']} q_bad={r['q_bad']} "
                           f"j_bad={r['j_bad']} geometry_bad={r['geometry_bad']} quality_s={r['quality_seconds']:.1f} "
                           f"native_s={r['native_seconds']:.1f}")
                out.append(f"    attribution={r['attribution']} owner_changed={r['owner_changed']} "
                           f"engine_made_with_snapshot_centroid={r['engine_made_centroid_in_snapshot']}")
                out.append(f"    focus_sent(all rounds)={r['focus_sent']} long_marked={r['long_marked']}")
                if p:
                    out.append(f"    partA: split_tried={p['split_tried']} split_done={p['split_done']} "
                               f"left_physical={p['left_physical']} left_border={p['left_border']} "
                               f"left_blocked={p['left_blocked']} left_refused={p['left_refused']} spoke={p['spoke']} "
                               f"positivity={p['positivity']} other={p['split_other']}")
                    out.append(f"    ladder: seeds={p['seeds']} zero_debt={p['zero_debt']} ineligible={p['ineligible']} "
                               f"oversize={p['oversize']} dropped_full={p['dropped_full']} entries_left={p['entries']} "
                               f"deferred_dropped={p['deferred_dropped']} cand[move,opt,topo,fine]={r['lists'].get('cand')} "
                               f"acc={r['lists'].get('acc')} ref[geometry,shape,count,size,measure,capacity,screen,"
                               f"proposal]={r['lists'].get('ref')} cap_hit={r['cap_hit']} seconds_max={r['port1_seconds']:.2f}")
            rows = table.get((variant, sensor), [])
            if rows:
                out.append(f"  {variant}/{sensor}: pair_ok={pair_ok(rows)} worst U={worst(rows, 'U')} S={worst(rows, 'S')} "
                           f"E={worst(rows, 'E')}")
        out.append('')
    out.append('==== 5.3 go rule (worst case of repeats) ====')
    decide(table, out)
    text = '\n'.join(out) + '\n'
    (HERE / 'results.txt').write_text(text)
    sys.stdout.write(text)


if __name__ == '__main__':
    main()
