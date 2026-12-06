"""GQC probes P1 and P2: analysis of the replays GQC/run_today and GQC/run_cyl (apply_gqc.py, gqc_chain.sh).

P1 table (geometry at the hand-over). For each census-bad face (GQC_P1 rows, core stage 0, seed census = the hand-over;
later rows = faces first bad after the hand-over), the core history of the same face key (gqc_core_faces_r*.txt, the
latest pass of stage 0 that made the face) gives the cause class:
  far_accepted      the commit's own whole-face check failed and the patch kept the face under the far rule (QC1 2.3c)
  failed_check      the commit's own check failed without the far rule (should not happen; listed if it does)
  made_unchecked    made by an operation without a whole-face check (split, cap, other), or no check of this key
                    belongs to the commit (no check in the pass, wrong caller, or more than GAP events before it)
  query_mismatch    the core's check passed and the core query still passes now: the census query disagrees
                    (sub-cause: affine_term > limit; census_inputs = the direct Magnitude on the census inputs exceeds;
                    census_path = only the census's own value exceeds, i.e. certificate / coordinate-binding path)
  state_changed     the core's check passed at the commit but the same core query now exceeds its limit
  kept              no core commit made this face in stage 0 (input face of the stage or an earlier stage's face)
  twin_failed       the direct queries threw or could not run (twin status not ok)
Magnitudes: census error / limit, the core's bound / limit at the commit, the core query / limit now.
P2 (border). Stage-0 GQC_P2 rows (core-bad cells after the closure pass): histogram of the hop distance to the nearest
cell with a rank-border point (0..4, 5 = farther), share with a physical face, share with a border feature (own point,
or a star with a border point = the PORT1 ladder's ineligible rule), and the same for the survivors (ids in the
engine's first quality census of stage 0, gqc_engine_bad_r*_s0.txt) and for the cells the engine did not list.
Decision note: which lever GQC has (geometry query mismatch, the border, both, neither), with the rule printed.
Mesh identity is checked too (the probe is print-only): today 3ef2a8ae6d40, cyl a885a3a89b2b.
Usage: analyse_gqc.py [--runs <folder with run_today, run_cyl>]"""
from argparse import ArgumentParser
import collections
import gzip
import hashlib
import json
import math
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
REFERENCE = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}
STAMP = re.compile(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:')
OPS = {0: 'none', 1: 'split', 2: 'collapse', 3: 'patch_optimizer', 4: 'patch_flip', 5: 'patch_move', 6: 'cap',
       7: 'other'}
SITES = {0: 'none', 1: 'collapse', 2: 'patch'}
CHECKED_OPS = {2: 1, 3: 2, 4: 2, 5: 2}  # operation -> the WithinTolerance caller of its own trial
GAP = 256          # a check belongs to the commit when at most GAP checks/births of the rank lie between them
SHARE = 0.5        # decision shares
CHECK_FIELDS = ('ok', 'bound', 'allowed', 'qualified', 'site', 'far_rule', 'stage', 'pass', 'facet', 'seq')


def read_text(path):
    if path.suffix == '.gz':
        return gzip.open(path, 'rt').read()
    return path.read_text(errors='replace')


def number(text):
    try:
        return float(text)
    except ValueError:
        return math.nan


def rank_lines(case):
    for rank_dir in sorted((case / 'rank_output/1').glob('rank.*')):
        rank = int(rank_dir.name.split('.')[1])
        for line in STAMP.sub('', (rank_dir / 'stdout').read_text(errors='replace')).splitlines():
            yield rank, line


def fields(text):
    return dict(re.findall(r'(\w+)=(\S+)', text))


def check(values):
    row = dict(zip(CHECK_FIELDS, values))
    for key in ('bound', 'allowed'):
        row[key] = number(row[key])
    for key in ('ok', 'qualified', 'site', 'far_rule', 'stage', 'pass', 'facet', 'seq'):
        row[key] = int(row[key])
    return row


def core_history(case):
    """face key -> [record], one record per (rank, stage, pass) dump row."""
    history = collections.defaultdict(list)
    for path in sorted(case.glob('gqc_core_faces_r*.txt*')):
        rank = int(re.search(r'_r(\d+)\.txt', path.name).group(1))
        for line in read_text(path).splitlines():
            cols = line.split()
            if len(cols) != 31:
                continue
            key = tuple(int(c) for c in cols[2:5])
            history[key].append({
                'rank': rank, 'stage': int(cols[0]), 'pass': int(cols[1]), 'checks': int(cols[5]),
                'fails': int(cols[6]), 'birth_op': int(cols[7]), 'birth_stage': int(cols[8]),
                'birth_pass': int(cols[9]), 'birth_seq': int(cols[10]), 'at_birth': check(cols[11:21]),
                'last': check(cols[21:31])})
    return history


def classify(row, history):
    """The cause class of one census-bad face row, with a short note."""
    key = tuple(sorted(int(row[k]) for k in ('a', 'b', 'c')))
    stage = int(row['stage'])
    error, allowed = number(row['error']), number(row['allowed'])
    records = [r for r in history.get(key, []) if r['stage'] == stage]
    born = sorted((r for r in records if r['birth_op'] != 0), key=lambda r: (r['pass'], r['birth_seq']))
    if not born:
        earlier = [r for r in history.get(key, []) if r['birth_op'] != 0 and r['stage'] < stage]
        return 'kept', 'made in an earlier stage' if earlier else f'no core commit (checks in stage: {len(records)})', None
    birth = born[-1]
    op, at = birth['birth_op'], birth['at_birth']
    gap = birth['birth_seq'] - at['seq'] if at['seq'] else None
    belongs = op in CHECKED_OPS and at['seq'] != 0 and at['site'] == CHECKED_OPS[op] and gap is not None and gap <= GAP
    note = f"{OPS.get(op, op)} pass {birth['birth_pass']} rank {birth['rank']}"
    if not belongs:
        why = 'no whole-face check in its operation' if op not in CHECKED_OPS else \
            f"no matching check (seq gap {gap}, site {SITES.get(at['site'], at['site'])})"
        return 'made_unchecked', f'{note}: {why}', birth
    core_ratio = at['bound'] / at['allowed'] if at['allowed'] else math.nan
    if at['ok'] == 0:
        cls = 'far_accepted' if at['far_rule'] == 1 else 'failed_check'
        return cls, f'{note}: core bound/limit at the commit {core_ratio:.4g}', birth
    if row.get('twin') != 'ok':
        return 'twin_failed', f"{note}: twin {row.get('twin')}", birth
    core_now, core_allowed = number(row['core_cls']), number(row['core_allowed'])
    if core_now < 0 or math.isnan(core_now):
        return 'twin_failed', f'{note}: core query threw now', birth
    if core_now > core_allowed:
        return 'state_changed', (f'{note}: core bound/limit at the commit {core_ratio:.4g}, now '
                                 f'{core_now / core_allowed:.4g}'), birth
    affine, census_mag = number(row.get('affine_term', 'nan')), number(row['census_mag'])
    if affine > allowed:
        sub = 'affine_term'
    elif census_mag > allowed:
        sub = 'census_inputs'
    else:
        sub = 'census_path'
    tolerance_note = '' if core_allowed == allowed else f', limits differ (core {core_allowed:.4g}, census {allowed:.4g})'
    return 'query_mismatch', (f'{note}: {sub}; census {error / allowed:.4g} x limit, census Magnitude direct '
                              f'{census_mag / allowed:.4g}, core now {core_now / core_allowed:.4g}{tolerance_note}'), birth


def histogram(values, size=6):
    counts = [0] * size
    for v in values:
        counts[min(int(v), size - 1)] += 1
    return counts


def share(part, whole):
    return f'{part}/{whole} ({part / whole:.0%})' if whole else f'{part}/0'


def p1(target, case, history, lines):
    rows = [dict(fields(line.split('GQC_P1 ', 1)[1]), rank=rank) for rank, line in lines if 'GQC_P1 ' in line]
    handover = [r for r in rows if r['stage'] == '0' and r['seed'] == '1']
    later = [r for r in rows if not (r['stage'] == '0' and r['seed'] == '1')]
    stage_rows = {}
    for rank, line in lines:
        if 'NATIVE3D_STAGE ' in line and 'stage=length_collapse_exit' in line and rank not in stage_rows:
            stage_rows[rank] = int(fields(line).get('geometry_bad', 0))
    far_faces = 0
    for rank, line in lines:
        if 'NATIVE3D_LOCAL_PATCH ' in line and 'far_faces=' in line:
            far_faces += int(fields(line)['far_faces'])
    print(f'  P1: hand-over (stage 0, seed census) bad faces {len(handover)} in '
          f'{len({(r["rank"], r["cell"]) for r in handover})} cells; engine geometry_bad at length_collapse_exit '
          f'{sum(stage_rows.values())} cells {dict(sorted(stage_rows.items()))}; core NATIVE3D_LOCAL_PATCH far_faces '
          f'(all stages) {far_faces}; faces first bad later {len(later)} '
          f'(seed=0 or later stages; first 5 cells: {[r["cell"] for r in later[:5]]})')
    classes = collections.Counter()
    print(f'  {"rank":>4} {"cell":>10} {"face":>32} {"err/lim":>9} {"class":>15}  note')
    for r in sorted(handover, key=lambda r: (r['rank'], int(r['cell']))):
        cls, note, _ = classify(r, history)
        classes[cls] += 1
        face = f"{r['a']},{r['b']},{r['c']}"
        ratio = number(r['error']) / number(r['allowed'])
        extra = (f" pos={r.get('same_position', '?')} dims={r.get('dims', '?')} cert={r.get('cert_hit', '-')}/"
                 f"{r.get('cert_core_hit', '-')} reader={r.get('reader')}")
        print(f'  {r["rank"]:>4} {r["cell"]:>10} {face:>32} {ratio:>9.4g} {cls:>15}  {note}{extra}')
    by_cell = collections.defaultdict(set)
    for r in handover:
        by_cell[(r['rank'], r['cell'])].add(classify(r, history)[0])
    print(f'  P1 classes by face: {dict(classes)}; by cell: '
          f'{dict(collections.Counter("+".join(sorted(v)) for v in by_cell.values()))}')
    return classes, len(handover)


def p2(target, case, lines):
    rows = [fields(line.split('GQC_P2 ', 1)[1]) for _, line in lines if 'GQC_P2 ' in line]
    sums = [fields(line.split('GQC_P2_SUM ', 1)[1]) for _, line in lines if 'GQC_P2_SUM ' in line]
    stage0 = [r for r in rows if r['stage'] == '0']
    engine = set()
    for path in case.glob('gqc_engine_bad_r*_s0.txt'):
        engine.update(line.split()[0] for line in path.read_text().splitlines() if line.strip())
    errors = [s for s in sums if 'error' in s]
    print(f'  P2: stage-0 core-bad cells {len(stage0)} (all stages {len(rows)}); P2_SUM rows {len(sums)}, errors '
          f'{len(errors)}; border cells (stage 0) {sum(int(s.get("border_cells", 0)) for s in sums if s["stage"] == "0")}'
          f'; engine q/J-bad at the first stage-0 quality census {len(engine)}')

    def describe(label, group):
        n = len(group)
        if not n:
            print(f'    {label}: none')
            return
        hist = histogram(int(r['distance']) for r in group)
        star = sum(int(r['star_border']) > 0 for r in group)
        own = sum(int(r['own_border']) > 0 for r in group)
        mean_star = sum(int(r['star_border']) for r in group) / n
        print(f'    {label}: n={n} distance 0..4,>4 = {hist}; touches border {share(hist[0], n)}; '
              f'physical face {share(sum(r["surface_face"] == "1" for r in group), n)}; surface point '
              f'{share(sum(r["surface_point"] == "1" for r in group), n)}; a feature star with a border point '
              f'{share(star, n)} (mean {mean_star:.1f} of 14); a feature with its own border point {share(own, n)}; '
              f'oversized stars {sum(int(r["oversize"]) for r in group)}')
    describe('all core-bad', stage0)
    survivors = [r for r in stage0 if r['cell'] in engine]
    describe('survivors (in the engine census)', survivors)
    describe('not in the engine census', [r for r in stage0 if r['cell'] not in engine])
    print(f'    engine q/J-bad cells that are not stage-0 core-bad cells: {len(engine - {r["cell"] for r in stage0})}')
    return stage0


def summary(target, case):
    mesh = hashlib.sha256((case / 'frozen_geometry_accepted.su2').read_bytes()).hexdigest()[:12]
    result = json.loads((case / 'construction_result.json').read_text())
    print(f'==== {target}: mesh={mesh} (reference {REFERENCE[target]}, '
          f'{"equal" if mesh == REFERENCE[target] else "DIFFERS"}) accepted={result.get("accepted")} '
          f'cells={result.get("final_cells")} seconds={result.get("seconds")}')
    lines = list(rank_lines(case))
    history = core_history(case)
    print(f'  core face history: {sum(len(v) for v in history.values())} rows, {len(history)} face keys')
    classes, faces = p1(target, case, history, lines)
    stage0 = p2(target, case, lines)
    return mesh == REFERENCE[target], classes, faces, stage0


def decide(target, classes, faces, stage0):
    query = classes['query_mismatch'] + classes['state_changed']
    own = classes['far_accepted'] + classes['made_unchecked'] + classes['failed_check']
    if not faces:
        geometry = 'no hand-over geometry debt'
    elif query >= SHARE * faces:
        geometry = f'geometry QUERY MISMATCH ({share(query, faces)} of the hand-over faces passed the core check)'
    elif own >= SHARE * faces:
        geometry = (f'NOT a query mismatch: the core keeps faces it knows to be out (far rule) or never checks '
                    f'({share(own, faces)})')
    else:
        geometry = f'mixed geometry causes {dict(classes)}'
    n = len(stage0)
    star = sum(int(r['star_border']) > 0 for r in stage0)
    border = n and star >= SHARE * n
    print(f'  {target}: geometry: {geometry}; border: {share(star, n)} of the stage-0 core-bad cells have a feature '
          f'star with a border point -> {"border IS a lever" if border else "border is not the main lever"}')
    return query >= SHARE * faces if faces else False, own >= SHARE * faces if faces else False, bool(border)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--runs', default=str(HERE))
    runs = Path(parser.parse_args().runs)
    same, decisions = {}, {}
    for target in ('today', 'cyl'):
        case = runs / f'run_{target}'
        if not case.is_dir():
            print(f'==== {target}: {case} missing')
            same[target] = False
            continue
        same[target], classes, faces, stage0 = summary(target, case)
        decisions[target] = (classes, faces, stage0)
    print('==== GQC decision note (rule: a cause counts as the lever when it covers >= 50 % of the hand-over bad faces '
          'or of the stage-0 core-bad cells)')
    if not all(same.values()):
        print('NO DECISION: a replay is missing or its mesh differs from the reference; the probe rows are not valid.')
        return
    votes = {t: decide(t, *decisions[t]) for t in decisions}
    query, own, border = votes['today']
    if query and border:
        lever = 'BOTH: the geometry query mismatch and the border'
    elif query:
        lever = 'the geometry query mismatch (GQC part a: certify with the census query)'
    elif border:
        lever = 'the BORDER (GQC part b: the star-closure pull); geometry: see the classes'
    else:
        lever = 'neither alone; see the classes'
    if own:
        lever += ('; the geometry debt is the core\'s own acceptance (far rule / unchecked operations): part a must '
                  'check those faces with the census query before the hand-over, not only align the queries')
    print(f'GQC lever (today, the GQC target): {lever}')
    print(f'cyl (report): query={votes.get("cyl", (None,) * 3)[0]} own={votes.get("cyl", (None,) * 3)[1]} '
          f'border={votes.get("cyl", (None,) * 3)[2]}')


if __name__ == '__main__':
    main()
