"""LEPP1 offline predictor (LEPP1_PLAN.md section 8). Read-only. One process, single thread; run with nice 19:
    nice -n 19 python3 -I -B predict_lepp.py > predict.txt   (-B: no bytecode file in N/BORDER1)

Data: the BORDER1 probe P0 dumps of the closure pass (N/BORDER1/run_P0_<target>_1): the live cells of all six ranks
(b1p0_cells_r*), every long edge (metric length > LongEdge = 1.8) with its HEAD reason (b1p0_edges_r*), the bad cells
with the dry-ladder reach flags (b1p0_badcells_r*), and the stage-0 shift rows (load bound). The cell and claim helpers
are imported from N/BORDER1/analyse_b1p0.py (Mesh, simulate, shift_bounds), unchanged.

Exactness. The metric length of every edge longer than 1.8 is in the dump; every other edge is shorter than every long
edge. So "the longer ring edges of a long edge" is exact on the probe mesh. New edges made by a split are not
measured (no tensors in the dump); the walk therefore follows only OLD edges (section 8.2 of the plan).

Walk (plan 3.1). For a long edge e that is not a surface edge:
  - x is a surface edge                    -> terminal 'surface' (a surface split, no spoke rule in HEAD);
  - ring(x) holds a cell of the shell of an unresolved surface edge f (f long, on a physical face)
                                           -> next = the longest such f (surface first), terminal 'surface';
  - else next = the longest edge longer than x among the ring edges of x
      variant R (Rivara): all six edges of every ring cell; variant S (spoke set): only the edges x0-r and x1-r;
  - no such edge                           -> terminal 'interior'.
  Lengths rise strictly along a walk, so every walk ends (asserted).
Support of a walk = the ring cells of its edges. Upper bound of the LEPP tree support = the closure of edges longer
than L(e) that are linked through ring cells (plan 3.3).

Outcomes (per left interior long edge, i.e. HEAD reason refused / blocked / border):
  P (pessimistic): terminal interior; the support is gathered by the claim simulation when it spans ranks.
  Pc (calibrated): P without the walks whose terminal a measured run refused: a terminal in the D1 set (D1 split
     none of its unblocked edges) or a terminal that HEAD evaluated and refused.
  O (optimistic): P, plus terminal surface (the surface split is assumed to pass).
Calibration (plan 8.3): the same walk predicts the HEAD and the D1 outcomes, which are measured:
  HEAD: a left edge whose ring is local, not blocked by the HEAD rule and terminal would have been split -> expect 0;
  D1:   an edge blocked by HEAD, not in a protected shell, local and terminal would have been split -> D1 measured 0
        splits done of 487 unblocked (cyl).
Go rule of the predictor: plan section 8.4 (printed at the end). Rev 2 (after the first run, before any decision):
the calibration is measured against the D1 set itself (rev 1 divided by all left edges, a weak denominator), and the
gain is judged on Pc. Both changes make the rule stricter."""
from collections import Counter, defaultdict
import gzip
import importlib.util
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
SPEC = importlib.util.spec_from_file_location('b1p0', NIGHT / 'BORDER1' / 'analyse_b1p0.py')
B1P0 = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(B1P0)

TARGETS = ('today', 'cyl')
FINAL_CELLS = {'today': 371184, 'cyl': 545931}          # PORT1A reference meshes (d1_chain.log, variant 0)
BAD_CELLS = {'today': 66, 'cyl': 1156}                   # GQC_P2 hand-over bad cells
# NEAR_STUDY section 2: original chord edges whose surface split fails on validity (estimate).
NEAR_INVALID = {'today': {(4191, 8321)},
                'cyl': {(4227, 7988), (4250, 18299), (4271, 18126), (4298, 24057), (18120, 18126), (18371, 18372),
                        (18394, 18395)}}
GROWTH_LIMIT = 0.05      # cells at most 1.05 x (user target)
REACH_SHARE = 0.5        # go: reach >= half of the bad cells (the Design 1 value of PROPOSAL_STUDY, 578 on cyl)


def key(a, b):
    return (a, b) if a < b else (b, a)


def cell_edges(cell):
    return [key(cell[i], cell[j]) for i in range(4) for j in range(i + 1, 4)]


class Probe:
    """The probe-time mesh of one target with its long edges."""

    def __init__(self, target):
        self.target = target
        self.case = NIGHT / 'BORDER1' / f'run_P0_{target}_1'
        self.mesh = B1P0.Mesh(self.case)
        self.around = {p: set(cells) for p, cells in self.mesh.around.items()}
        self.long = {}            # edge -> metric length
        self.why = {}             # edge -> HEAD reason (first rank that lists it)
        self.spoke = {}           # edge -> spoke flag of the HEAD probe (refused rows)
        for r in B1P0.RANKS:
            path = self.case / f'b1p0_edges_r{r}.txt.gz'
            for line in gzip.open(path, 'rt'):
                a = line.split()
                e = key(int(a[0]), int(a[1]))
                self.long.setdefault(e, float(a[2]))
                self.why.setdefault(e, a[3])
                if a[3] == 'refused':
                    self.spoke[e] = a[4] == '1'
        self._ring, self._surface = {}, {}
        self.physical = [e for e in self.long if self.is_surface(e)]
        self.unresolved = {p for e in self.physical for p in e}
        self.shell_owner = defaultdict(list)   # cell -> unresolved surface edges whose shell holds it
        for f in self.physical:
            for c in self.ring(f):
                self.shell_owner[c].append(f)
        self.bad = []
        for r in B1P0.RANKS:
            for line in open(self.case / f'b1p0_badcells_r{r}.txt'):
                a = line.split()
                self.bad.append((tuple(int(x) for x in a[:4]), a[9] == '1' or a[10] == '1'))

    # ---- mesh queries -------------------------------------------------------------------------------------------
    def ring(self, e):
        if e not in self._ring:
            self._ring[e] = self.around.get(e[0], set()) & self.around.get(e[1], set())
        return self._ring[e]

    def is_surface(self, e):
        """e lies on a physical face: a face (e0, e1, x) used by exactly one cell of the union mesh."""
        if e not in self._surface:
            found = False
            for c in self.ring(e):
                for x in self.mesh.keys[c]:
                    if x in e:
                        continue
                    if len(self.ring(e) & self.around[x]) == 1:
                        found = True
                        break
                if found:
                    break
            self._surface[e] = found
        return self._surface[e]

    def ranks(self, cells):
        return {self.mesh.rank[c] for c in cells}

    def head_blocked(self, e):
        return any(p in self.unresolved for c in self.ring(e) for p in self.mesh.keys[c])

    def protected(self, e):
        return sorted({f for c in self.ring(e) for f in self.shell_owner.get(c, ()) if f != e},
                      key=lambda f: (-self.long[f], f))

    def longer(self, e, variant):
        """The longest listed edge longer than e among the ring edges of e (variant R: all; S: spoke set)."""
        best, length = None, self.long[e]
        for c in self.ring(e):
            for f in cell_edges(self.mesh.keys[c]):
                if f == e or f not in self.long or not self.long[f] > length:
                    continue
                if variant == 'S' and not (set(f) & set(e)):
                    continue        # a rim edge r_i-r_j: it gives no spoke of the split
                if best is None or (self.long[f], f) > (self.long[best], best):
                    best = f
        return best

    # ---- the LEPP1 walk ----------------------------------------------------------------------------------------
    def walk(self, e, variant, shells=True):
        path, x = [e], e
        while True:
            if self.is_surface(x):
                return 'surface', path
            if shells:
                guard = self.protected(x)
                if guard:
                    path.append(guard[0])
                    return 'surface', path
            n = self.longer(x, variant)
            if n is None:
                return 'interior', path
            assert self.long[n] > self.long[x] and n not in path, 'walk must rise strictly'
            path.append(n)
            x = n

    def support(self, path):
        cells = set()
        for x in path:
            cells |= self.ring(x)
        return cells

    def closure(self, e):
        """Edges longer than L(e) linked to e through ring cells (upper bound of the LEPP tree), and their cells."""
        threshold, edges, todo, cells = self.long[e], {e}, [e], set()
        while todo:
            x = todo.pop()
            for c in self.ring(x):
                cells.add(c)
                for f in cell_edges(self.mesh.keys[c]):
                    if f in self.long and self.long[f] > threshold and f not in edges:
                        edges.add(f)
                        todo.append(f)
        return edges, cells


def analyse(target, out):
    probe = Probe(target)
    p = probe
    reasons = Counter(p.why.values())
    out.append(f'==== {target}: cells {len(p.mesh.keys)}, long edges {len(p.long)} {dict(reasons)}, '
               f'surface long edges {len(p.physical)}, unresolved points {len(p.unresolved)}, '
               f'protected shell cells {len(p.shell_owner)}')
    result = dict(target=target, left=0)
    if not p.long:
        out.append('  no long edge at the closure pass: LEPP1 has no work; the mesh must stay identical (go: today '
                   'byte-identical to variant 0).')
        result.update(P=0, O=0, reachP=None, calib_ok=True, claims_ok=True, growth_ok=True, empty=True)
        return result
    # Self-check of the reconstruction against the HEAD labels.
    check = Counter()
    for e, why in p.why.items():
        label = ('physical' if p.is_surface(e) else 'border' if len(p.ranks(p.ring(e))) > 1
                 else 'blocked' if p.head_blocked(e) else 'refused')
        check[(why, label)] += 1
    agree = sum(n for (a, b), n in check.items() if a == b)
    out.append(f'  check: HEAD reason vs offline label agree {agree} of {len(p.why)} {dict(check)}')
    # M1 cross-check: a spoke refusal needs a longer edge among x0-r / x1-r (constant metric); count the exceptions.
    spoke_ref = [e for e, s in p.spoke.items() if s]
    no_spoke_set = sum(1 for e in spoke_ref if p.longer(e, 'S') is None)
    no_ring = sum(1 for e in spoke_ref if p.longer(e, 'R') is None)
    out.append(f'  spoke-refused edges {len(spoke_ref)}: without a longer ring edge {no_ring}, without a longer '
               f'spoke-set edge (x0-r, x1-r) {no_spoke_set}')
    left = [e for e, why in p.why.items() if why in ('refused', 'blocked', 'border')]
    result['left'] = len(left)
    bound = B1P0.shift_bounds(p.case)
    rows = {}
    for variant in ('R', 'S'):
        out.append(f'  -- walk variant {variant} ({"all ring edges" if variant == "R" else "spoke set x0-r, x1-r"})')
        # Calibration against the measured HEAD and D1 outcomes (direct split of the edge itself, no chain, no claim).
        head_pred = sum(1 for e in left if len(p.ranks(p.ring(e))) == 1 and not p.head_blocked(e)
                        and p.longer(e, variant) is None)
        d1_set = [e for e in left if p.why[e] == 'blocked' and len(p.ranks(p.ring(e))) == 1 and not p.protected(e)]
        d1_pred = sum(1 for e in d1_set if p.longer(e, variant) is None)
        out.append(f'  calibration: HEAD direct splits predicted {head_pred} of {len(left)} left (measured 0); '
                   f'D1 unblocked set {len(d1_set)}, direct splits predicted {d1_pred} (cyl measured 0 of 487)')
        walks = {e: p.walk(e, variant) for e in left}
        term = Counter()
        lengths = Counter()
        for e, (kind, path) in walks.items():
            multi = len(p.ranks(p.support(path))) > 1
            term[(p.why[e], kind, 'claim' if multi else 'local')] += 1
            lengths[min(len(path) - 1, 6)] += 1
        out.append('  walk outcome (HEAD reason, terminal, support): ' +
                   '; '.join(f'{a}/{b}/{c} {n}' for (a, b, c), n in sorted(term.items())))
        out.append(f'  walk length (edges after e, 6 = 6 or more): {dict(sorted(lengths.items()))}')
        terminals = Counter(path[-1] for kind, path in walks.values() if kind == 'surface')
        near = NEAR_INVALID[target]
        out.append(f'  surface terminals: {len(terminals)} distinct edges, reached by {sum(terminals.values())} walks; '
                   f'of them NEAR validity-refused chord edges {sum(1 for t in terminals if t in near)} '
                   f'(walks {sum(n for t, n in terminals.items() if t in near)}); HEAD reason of the terminals '
                   f'{dict(Counter(p.why.get(t, "not long") for t in terminals))}')
        # Claim simulation for the walks that span ranks (P and O sets separately).
        sets = {}
        refused_terms = {e for e in d1_set} | {e for e in left if p.why[e] == 'refused'}
        failed = Counter(path[-1] for kind, path in walks.values() if kind == 'interior' and path[-1] in refused_terms)
        out.append(f'  interior terminals that a measured run refused: {len(failed)} distinct, ending {sum(failed.values())} '
                   f'walks; with an end on a surface point '
                   f'{sum(1 for t in failed if any(p.is_surface(f) for c in p.around[t[0]] | p.around[t[1]] for f in cell_edges(p.mesh.keys[c]) if set(f) & set(t)))}')
        for mode in ('P', 'Pc', 'O'):
            ok_kinds = ('interior', 'surface') if mode == 'O' else ('interior',)
            chosen = [e for e, (kind, path) in walks.items()
                      if kind in ok_kinds and not (mode == 'Pc' and path[-1] in refused_terms)]
            items = [('lepp', sorted({q for x in walks[e][1] for q in x}), e) for e in chosen
                     if len(p.ranks(p.support(walks[e][1]))) > 1]
            sim = B1P0.simulate(p.mesh, items, bound) if items else dict(items=0, gathered=0, gathered_flags=[],
                                                                          labels=[], moved=0, received={},
                                                                          largest_cluster=0, over={}, three_rank=0)
            lost = {lab for lab, flag in zip(sim['labels'], sim['gathered_flags']) if not flag}
            done = [e for e in chosen if e not in lost]
            sets[mode] = done
            out.append(f'  {mode}: splittable {len(done)} of {len(left)} left (claim items {sim["items"]}, gathered '
                       f'{sim["gathered"]}, cells moved {sim["moved"]}, received {sim["received"]}, largest cluster '
                       f'{sim["largest_cluster"]}, anchors on >= 3 ranks {sim["three_rank"]}, over the load bound '
                       f'{sim["over"] or "none"})')
            rows[(variant, mode, 'claim')] = sim
        # Bad cells reached: P0b reach, or an own long edge splittable.
        for mode in ('P', 'Pc', 'O'):
            done = set(sets[mode])
            reach_any = sum(1 for cell, reached in p.bad if reached or any(f in done for f in cell_edges(cell)))
            own_long = [(cell, reached) for cell, reached in p.bad if any(f in p.long for f in cell_edges(cell))]
            reach_all = sum(1 for cell, reached in own_long
                            if all(f in done for f in cell_edges(cell) if f in p.long and not p.is_surface(f)))
            out.append(f'  {mode}: bad cells reached (P0b or an own long edge splittable) {reach_any} of {len(p.bad)} '
                       f'(P0b alone {sum(r for _, r in p.bad)}); cells with own long edges {len(own_long)}, all own '
                       f'interior long edges splittable {reach_all}')
            rows[(variant, mode, 'reach')] = reach_any
            # Growth: the path splits (lower bound) and the closure (upper bound of the old edges to split).
            path_edges, closure_cells, closure_edges = set(), set(), set()
            for e in done:
                path_edges.update(walks[e][1])
                edges, cells = p.closure(e)
                closure_edges |= edges
                closure_cells |= cells
            low = sum(len(p.ring(x)) for x in path_edges)
            high = sum(len(p.ring(x)) for x in closure_edges)
            out.append(f'  {mode}: growth: path edges {len(path_edges)} -> about +{low} cells '
                       f'({low / FINAL_CELLS[target]:.3%} of the final cells); closure edges {len(closure_edges)} -> '
                       f'about +{high} cells ({high / FINAL_CELLS[target]:.3%}); closure support {len(closure_cells)} cells, '
                       f'largest single closure {max((len(p.closure(e)[1]) for e in done), default=0)} cells')
            rows[(variant, mode, 'growth')] = (low, high)
        rows[(variant, 'calib')] = (head_pred, d1_pred, len(left), len(d1_set))
        rows[(variant, 'Pc')] = len(sets['Pc'])
        rows[(variant, 'P')] = len(sets['P'])
        rows[(variant, 'O')] = len(sets['O'])
    result.update(rows=rows, empty=False)
    return result


def go(results, out):
    """Plan 8.4: the predictor go rule (variant S is the design rule; variant R is reported)."""
    out.append('==== go rule (plan 8.4; design walk = variant S; calibrated set Pc; surface terminals refused)')
    ok = True
    for r in results:
        t = r['target']
        if r['empty']:
            out.append(f'  {t}: no long edge -> LEPP1 inactive; prediction: mesh identical to variant 0. PASS')
            continue
        rows = r['rows']
        head_pred, d1_pred, left, d1_size = rows[('S', 'calib')]
        calib = head_pred <= 0.05 * left and d1_pred <= 0.05 * d1_size
        reachP = rows[('S', 'Pc', 'reach')]
        reachP_raw = rows[('S', 'P', 'reach')]
        reachO = rows[('S', 'O', 'reach')]
        gain = reachP >= REACH_SHARE * BAD_CELLS[t]
        simP = rows[('S', 'Pc', 'claim')]
        claims = (simP['items'] == 0 or 2 * simP['gathered'] >= simP['items']) and not simP['over']
        low, high = rows[('S', 'Pc', 'growth')]
        growth = low <= GROWTH_LIMIT * FINAL_CELLS[t]
        out.append(f'  {t}: (a) calibration: HEAD direct {head_pred} (<= 5 % of {left} left), D1 direct {d1_pred} '
                   f'(<= 5 % of the D1 set {d1_size}; measured 0) -> {"PASS" if calib else "FAIL"}')
        out.append(f'  {t}: (b) reach Pc {reachP} >= {REACH_SHARE * BAD_CELLS[t]:.0f} -> {"PASS" if gain else "FAIL"} '
                   f'(uncalibrated P {reachP_raw}, O {reachO}; splittable Pc {rows[("S", "Pc")]}, P {rows[("S", "P")]}, '
                   f'O {rows[("S", "O")]} of {left})')
        out.append(f'  {t}: (c) claims gathered {simP["gathered"]} of {simP["items"]}, over the bound '
                   f'{simP["over"] or "none"} -> {"PASS" if claims else "FAIL"}')
        out.append(f'  {t}: (d) growth lower bound {low} <= {GROWTH_LIMIT * FINAL_CELLS[t]:.0f} -> '
                   f'{"PASS" if growth else "FAIL"} (closure upper bound {high})')
        ok = ok and calib and gain and claims and growth
    out.append(f'PREDICTOR GO (lab prototype of LEPP1 as planned): {"MET" if ok else "NOT MET"}')
    return ok


def main():
    out = ['LEPP1 offline predictor (predict_lepp.py). Data: N/BORDER1/run_P0_<target>_1 (closure pass, PORT1A meshes).']
    results = [analyse(t, out) for t in TARGETS]
    go(results, out)
    print('\n'.join(out))
    sys.stdout.flush()


if __name__ == '__main__':
    main()
