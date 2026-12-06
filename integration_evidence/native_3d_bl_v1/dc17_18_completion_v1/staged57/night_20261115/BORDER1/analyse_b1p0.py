"""BORDER1 probe P0 analysis (N/BORDER1_STUDY.txt section 7). Reads the run folders run_P0_<target>_1 (today, cyl) of
this folder and writes results.txt here. Read-only for everything else.

P0a  feature classes and bad-cell classes (cross-check with the GQC_P2 numbers of the study, report only).
P0b  dry ladder: per class (S, F) the features evaluated and repaired (first acceptable rung), the rates per rung and
     the refusals; per bad cell: reached by an S feature, only by an F feature, or not.
P0c  long edges by reason; refused splits: spoke test and the ring class of the longest other ring edge.
P0d  offline claim simulation on the dumped cells (owner rank = the file's rank):
     Option 1(b): items = features with an own border point (class O) of bad cells, long edges with a border ring, and
                  spoke-refused long edges whose longest other ring edge has a border ring. Anchors = the item's points
                  (the edge ends and the blocker ends). Support = all cells around the anchors (every rank).
     Option 2:    items = every bad cell with the 2-ring support (all cells around every point of the cells around
                  its four vertices) plus the same edge items.
     Claim rule (study 3(b)): key = (lowest rank holding an anchor, kind, sorted anchor ids); every claimed cell goes
     to the rank of its smallest key; an item is gathered when every cell of its support goes to its key rank.
     Load bound: per rank, cells received <= the largest `received` of its NATIVE3D_LOCAL_SHIFT rows (stage 0) in the
     same run (an operation that the run already admits).
Go rules (study section 7, worst case of the two targets):
  GO-1a: F-only cells >= half of the bad cells that no S feature reaches (a target with every cell reached by S does not
         meet it), AND the F repair rate >= half of the S repair rate (feature level).
  GO-1b: gathered >= half of the Option 1(b) items on every target that has items (at least one target must), and no
         rank above its load bound.
  GO-2:  only when GO-1a fails on its rate condition: Option 2 gathers >= half of the strict-ineligible bad cells
         (a feature of class F or O) on both targets, and no rank above its load bound.
With a candidate cap hit on a rank, the reach counts are lower bounds (the row says so)."""
import gzip
import re
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
TARGETS = ('today', 'cyl')
RANKS = range(6)
REF = {'today': '3ef2a8ae6d40', 'cyl': 'a885a3a89b2b'}
GQC_P2 = {'today': dict(bad=66, star0=6, own0=63), 'cyl': dict(bad=1156, star0=187, own0=1022)}
RUNGS = ('move1', 'move1/2', 'move1/4', 'optimizer')
REASONS = ('proposal', 'screen', 'capacity', 'geometry', 'shape', 'count', 'size', 'measure', 'b3', 'error')


def lines(path):
    for candidate in (path, Path(str(path) + '.gz')):
        if candidate.exists():
            opener = gzip.open if candidate.suffix == '.gz' else open
            with opener(candidate, 'rt') as handle:
                for line in handle:
                    if line.strip():
                        yield line.split()
            return
    raise FileNotFoundError(path)


def fields(text):
    return dict(re.findall(r'(\w+)=(\S+)', text))


def shift_bounds(case):
    bound = {}
    for r in RANKS:
        best = 0
        stdout = case / f'rank_output/1/rank.{r}/stdout'
        if stdout.exists():
            for line in open(stdout, errors='replace'):
                if 'NATIVE3D_LOCAL_SHIFT ' not in line:
                    continue
                d = fields(line.split('NATIVE3D_LOCAL_SHIFT ', 1)[1])
                if d.get('stage', '0') == '0' and 'received' in d:
                    best = max(best, int(d['received']))
        bound[r] = best
    return bound


class Mesh:
    """The dumped cells of all ranks: owner rank, bad flag, and the cells around each point."""

    def __init__(self, case):
        self.keys, self.rank, self.bad = [], [], []
        self.around = defaultdict(list)
        for r in RANKS:
            for row in lines(case / f'b1p0_cells_r{r}.txt'):
                key = tuple(int(x) for x in row[:4])
                index = len(self.keys)
                self.keys.append(key)
                self.rank.append(r)
                self.bad.append(row[4] == '1')
                for p in key:
                    self.around[p].append(index)
        self.index = {key: i for i, key in enumerate(self.keys)}

    def ranks_of(self, point):
        return {self.rank[c] for c in self.around.get(point, ())}

    def support(self, anchors):
        cells = set()
        for p in anchors:
            cells.update(self.around.get(p, ()))
        return cells

    def two_ring(self, key):
        ring_points = set()
        for c in self.support(key):
            ring_points.update(self.keys[c])
        return ring_points


def simulate(mesh, items, bound):
    """items: list of (kind, anchors, label). Returns the claim result (study 3(b))."""
    rows = []
    missing = 0
    for kind, anchors, label in items:
        ranks = set()
        for p in anchors:
            ranks |= mesh.ranks_of(p)
        if not ranks:
            missing += 1
            continue
        rows.append(((min(ranks), kind, tuple(sorted(anchors))), anchors, label))
    rows.sort(key=lambda row: row[0])
    destination = {}
    supports = []
    for key, anchors, label in rows:
        cells = mesh.support(anchors)
        supports.append(cells)
        for c in cells:
            destination.setdefault(c, key[0])  # the first claim in key order is the smallest key
    gathered = [all(destination[c] == key[0] for c in cells) for (key, _, _), cells in zip(rows, supports)]
    received, sent = Counter(), Counter()
    for c, d in destination.items():
        if d != mesh.rank[c]:
            received[d] += 1
            sent[mesh.rank[c]] += 1
    # Clusters: items that share a support cell (union-find); the size is the number of support cells.
    parent = list(range(len(rows)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    owner = {}
    for i, cells in enumerate(supports):
        for c in cells:
            if c in owner:
                a, b = find(i), find(owner[c])
                if a != b:
                    parent[a] = b
            else:
                owner[c] = i
    cluster_cells = Counter(find(owner[c]) for c in owner)
    over = {r: (received[r], bound[r]) for r in RANKS if received[r] > bound[r]}
    return dict(items=len(rows), missing=missing, gathered=sum(gathered), labels=[row[2] for row in rows],
                gathered_flags=gathered, received=dict(received), sent=dict(sent), moved=sum(received.values()),
                largest_cluster=max(cluster_cells.values(), default=0), over=over,
                three_rank=sum(1 for _, anchors, _ in rows for p in set(anchors) if len(mesh.ranks_of(p)) >= 3))


def analyse(target, out):
    case = HERE / f'run_P0_{target}_1'
    if not case.exists():
        out.append(f'==== {target}: MISSING {case.name}')
        return None
    mesh_file = case / 'frozen_geometry_accepted.su2'
    import hashlib
    mesh_sha = hashlib.sha256(mesh_file.read_bytes()).hexdigest()[:12] if mesh_file.exists() else 'none'
    out.append(f'==== {target}: mesh={mesh_sha} (reference {REF[target]}, {"equal" if mesh_sha == REF[target] else "DIFFERENT"})')
    # Summary rows.
    cap = []
    seconds = []
    cand = {c: [0] * 4 for c in 'SF'}
    acc = {c: [0] * 4 for c in 'SF'}
    ref = {c: Counter() for c in 'SF'}
    for r in RANKS:
        row = next(lines(case / f'b1p0_summary_r{r}.txt'))
        d = fields(' '.join(row))
        cap.append(int(d['cap_hit']))
        seconds.append(float(d['seconds']))
        for c in 'SF':
            cand[c] = [a + int(b) for a, b in zip(cand[c], d[f'cand_{c}'].split(','))]
            acc[c] = [a + int(b) for a, b in zip(acc[c], d[f'acc_{c}'].split(','))]
            for k in REASONS:
                ref[c][k] += int(d[f'ref_{c}_{k}'])
    out.append(f'  probe seconds per rank: {", ".join(f"{s:.1f}" for s in seconds)}; candidate cap hit on ranks: '
               f'{[r for r in RANKS if cap[r]] or "none"}')
    # P0a/P0b: features.
    features = {}
    o_items = []
    for r in RANKS:
        for row in lines(case / f'b1p0_features_r{r}.txt'):
            kind = int(row[0])
            ids = tuple(int(x) for x in row[1:1 + kind])
            cls, evaluated, first = row[4], row[6] == '1', int(row[7])
            features[(r, kind, ids)] = (cls, evaluated, first)
            if cls == 'O':
                o_items.append((kind, ids))
    classes = Counter(v[0] for v in features.values())
    out.append(f'  P0a features (unique per rank) {len(features)}: ' + ', '.join(f'{c} {classes[c]}' for c in 'SFOX'))
    rate = {}
    for c in 'SF':
        evaluated = sum(1 for v in features.values() if v[0] == c and v[1])
        repaired = sum(1 for v in features.values() if v[0] == c and v[1] and v[2] >= 0)
        rate[c] = (repaired / evaluated) if evaluated else None
        out.append(f'  P0b class {c}: evaluated {evaluated} of {classes[c]}, repaired {repaired} '
                   f'(rate {"n/a" if rate[c] is None else f"{rate[c]:.3f}"}); per rung cand/acc: ' +
                   ', '.join(f'{RUNGS[k]} {cand[c][k]}/{acc[c][k]}' for k in range(4)) +
                   '; refusals: ' + ', '.join(f'{k} {ref[c][k]}' for k in REASONS if ref[c][k]))
    # Bad cells.
    bad_rows = []
    for r in RANKS:
        for row in lines(case / f'b1p0_badcells_r{r}.txt'):
            nS, nF, nO, nX = (int(x) for x in row[5:9])
            reach_s, reach_f, all_s, all_f = (row[k] == '1' for k in range(9, 13))
            bad_rows.append(dict(key=tuple(int(x) for x in row[:4]), rank=r, nS=nS, nF=nF, nO=nO, nX=nX,
                                 reach_s=reach_s, reach_f=reach_f, complete=all_s and all_f))
    bad = len(bad_rows)
    star0 = sum(1 for b in bad_rows if b['nF'] == 0 and b['nO'] == 0)
    own0 = sum(1 for b in bad_rows if b['nO'] == 0)
    p2 = GQC_P2[target]
    out.append(f'  P0a bad cells {bad} (GQC_P2 {p2["bad"]}); no border point in any star {star0} ({p2["star0"]}); '
               f'no own border point {own0} ({p2["own0"]})  [report]')
    reach_s = sum(b['reach_s'] for b in bad_rows)
    f_only = sum(b['reach_f'] and not b['reach_s'] for b in bad_rows)
    neither = bad - reach_s - f_only
    incomplete = sum(not b['complete'] for b in bad_rows)
    out.append(f'  P0b bad cells reached: by S {reach_s}, only by F {f_only}, by neither {neither}; '
               f'not fully evaluated (cap) {incomplete}{" -> reach counts are lower bounds" if incomplete else ""}')
    # P0c: edges.
    reasons = Counter()
    spoke = Counter()
    edge_items, spoke_items = {}, {}
    for r in RANKS:
        for row in lines(case / f'b1p0_edges_r{r}.txt'):
            a, b, reason = int(row[0]), int(row[1]), row[3]
            pair = (min(a, b), max(a, b))
            reasons[reason] += 1
            if reason == 'border':
                edge_items[pair] = (a, b)
            if reason == 'refused':
                s, ba, bb, ring, rim = int(row[4]), int(row[5]), int(row[6]), row[8], int(row[9])
                spoke[('spoke' if s else 'no_spoke', ring)] += 1
                spoke['rim_border'] += rim
                if s and ring == 'border':
                    spoke_items[pair] = (a, b, ba, bb)
    out.append('  P0c long edges (per rank rows; a border edge is listed by each rank that holds it): ' +
               ', '.join(f'{k} {v}' for k, v in sorted(reasons.items())))
    out.append('  P0c refused splits: ' + ', '.join(f'{k} {v}' for k, v in sorted(spoke.items(), key=str)))
    # P0d: claim simulations.
    bound = shift_bounds(case)
    mesh = Mesh(case)
    out.append(f'  P0d cells {len(mesh.keys)}; load bound (largest shift received per rank): {bound}')
    o_unique = sorted(set(o_items))
    items1 = [(0, ids, ('O', ids)) for kind, ids in o_unique]
    items1 += [(1, anchors, ('edge', pair)) for pair, anchors in sorted(edge_items.items())]
    items1 += [(2, anchors, ('spoke', pair)) for pair, anchors in sorted(spoke_items.items())]
    one = simulate(mesh, items1, bound)
    by_kind = Counter(label[0] for label in one['labels'])
    got_kind = Counter(label[0] for label, g in zip(one['labels'], one['gathered_flags']) if g)
    out.append(f'  Option 1(b): items {one["items"]} (' + ', '.join(f'{k} {got_kind[k]}/{by_kind[k]}' for k in ('O', 'edge', 'spoke')) +
               f' gathered), gathered {one["gathered"]}, missing anchors {one["missing"]}, anchors on >= 3 ranks '
               f'{one["three_rank"]}, cells moved {one["moved"]}, received {one["received"]}, largest cluster '
               f'{one["largest_cluster"]} cells, over the bound {one["over"] or "none"}')
    strict_inel = {b['key'] for b in bad_rows if b['nF'] + b['nO'] > 0}
    items2 = []
    for i, key in enumerate(mesh.keys):
        if mesh.bad[i]:
            items2.append((0, tuple(sorted(mesh.two_ring(key))), ('cell', key)))
    items2 += [(1, anchors, ('edge', pair)) for pair, anchors in sorted(edge_items.items())]
    items2 += [(2, anchors, ('spoke', pair)) for pair, anchors in sorted(spoke_items.items())]
    two = simulate(mesh, items2, bound)
    got_inel = sum(1 for label, g in zip(two['labels'], two['gathered_flags'])
                   if g and label[0] == 'cell' and label[1] in strict_inel)
    out.append(f'  Option 2: items {two["items"]}, gathered {two["gathered"]}; strict-ineligible bad cells gathered '
               f'{got_inel} of {len(strict_inel)}; cells moved {two["moved"]}, received {two["received"]}, largest '
               f'cluster {two["largest_cluster"]} cells, over the bound {two["over"] or "none"}')
    return dict(bad=bad, reach_s=reach_s, f_only=f_only, rate=rate, one=one, two=two, got_inel=got_inel,
                inel=len(strict_inel), mesh_ok=mesh_sha == REF[target], cap=any(cap))


def main():
    out = ['BORDER1 probe P0 results (analyse_b1p0.py; N/BORDER1_STUDY.txt section 7). Print-only runs.']
    results = {t: analyse(t, out) for t in TARGETS}
    out.append('==== go rules (study section 7; worst case of the two targets)')
    if any(r is None for r in results.values()):
        out.append('GO DECISION: MISSING runs -> no decision')
    elif not all(r['mesh_ok'] for r in results.values()):
        out.append('GO DECISION: a mesh differs from its PORT1A reference -> the probe was not print-only; no decision')
    else:
        reach_ok, rate_ok = True, True
        for t, r in results.items():
            unreached = r['bad'] - r['reach_s']
            c1 = unreached > 0 and r['f_only'] >= 0.5 * unreached
            s, f = r['rate']['S'], r['rate']['F']
            c2 = s is not None and f is not None and (f >= 0.5 * s if s > 0 else f > 0)
            reach_ok &= c1
            rate_ok &= c2
            out.append(f'  {t}: GO-1a reach: F-only {r["f_only"]} vs half of {unreached} unreached by S -> {c1}; '
                       f'rate: F {f} vs half of S {s} -> {c2}{" (cap hit: lower bounds)" if r["cap"] else ""}')
        go1a = reach_ok and rate_ok
        have_items = [t for t, r in results.items() if r['one']['items'] > 0]
        go1b = bool(have_items) and all(
            results[t]['one']['gathered'] >= 0.5 * results[t]['one']['items'] for t in have_items) and all(
            not r['one']['over'] for r in results.values())
        for t, r in results.items():
            out.append(f'  {t}: GO-1b gathered {r["one"]["gathered"]} of {r["one"]["items"]}, over the bound '
                       f'{r["one"]["over"] or "none"}')
        go2 = (not rate_ok) and all(r['inel'] > 0 and r['got_inel'] >= 0.5 * r['inel'] and not r['two']['over']
                                    for r in results.values())
        for t, r in results.items():
            out.append(f'  {t}: GO-2 strict-ineligible gathered {r["got_inel"]} of {r["inel"]}, over the bound '
                       f'{r["two"]["over"] or "none"} (considered only when the GO-1a rate condition fails)')
        out.append(f'GO-1a (Option 1 (a) prototype): {"MET" if go1a else "NOT MET"}')
        out.append(f'GO-1b (Option 1 (b) claim round): {"MET" if go1b else "NOT MET"}')
        out.append(f'GO-2 (Option 2 instead): {"MET" if go2 else "NOT MET"}')
        if not (go1a or go1b or go2):
            out.append('GO DECISION: NO-GO for all; the border is not the lever for the operators (study section 7)')
        else:
            out.append('GO DECISION: ' + ', '.join(n for n, g in (('GO-1a', go1a), ('GO-1b', go1b), ('GO-2', go2)) if g))
    (HERE / 'results.txt').write_text('\n'.join(out) + '\n')
    print('\n'.join(out))


if __name__ == '__main__':
    main()
