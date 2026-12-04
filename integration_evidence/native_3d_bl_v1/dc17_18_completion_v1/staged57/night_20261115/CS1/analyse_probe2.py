"""CS1: analyse the probe-2 rows of a replay (apply_probe2.py). For every row: anisotropy A = sqrt(lmax/lmin) of the mean
tensor, and c = |cos| between the edge (or spoke) and the LONG direction (eigenvector of the smallest eigenvalue).
Groups: accepted collapses (by round, by 'made in this call'), split refusals (half or spoke), long edges at pass end.
Usage: analyse_probe2.py <run dir>."""
import collections
import re
import sys
from pathlib import Path

import numpy as np

case = Path(sys.argv[1])
rows = collections.defaultdict(list)
for r in range(6):
    text = (case / f'rank_output/1/rank.{r}/stderr').read_text(errors='replace')
    text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:', '', text)
    for line in text.splitlines():
        m = re.search(r'(CS1_[A-Z]+) (.*)', line)
        if m:
            d = dict(re.findall(r'(\w+)=(\S+)', m.group(2)))
            d['rank'] = r
            rows[m.group(1)].append(d)


def geometry(group, vec='d'):
    m = np.array([[float(x) for x in d['m'].split(',')] for d in group])
    M = np.empty((len(m), 3, 3))
    for q, (i, j) in enumerate(((0, 0), (0, 1), (0, 2), (1, 1), (1, 2), (2, 2))):
        M[:, i, j] = M[:, j, i] = m[:, q]
    val, vecs = np.linalg.eigh(M)
    A = np.sqrt(val[:, 2] / val[:, 0])
    v = np.array([[float(x) for x in d[vec].split(',')] for d in group])
    v /= np.linalg.norm(v, axis=1)[:, None]
    c = np.abs((v * vecs[:, :, 0]).sum(1))
    return A, c


def q(x):
    return ' '.join(f'{np.quantile(x, f):.3g}' for f in (.1, .5, .9))


print(f'{case.name}: rows', {k: len(v) for k, v in rows.items()})
col = rows['CS1_COLLAPSE']
if col:
    A, c = geometry(col)
    rnd = np.array([int(d['round']) for d in col]); new = np.array([d['new'] != '0,0' for d in col])
    for name, sel in (('round 0', rnd == 0), ('round >= 1', rnd >= 1)):
        if sel.any():
            print(f'  collapses {name} (sampled 1/4): {sel.sum()}; an endpoint made in this call {new[sel].mean():.2f};'
                  f' anisotropy p10/50/90 {q(A[sel])}; |cos(edge, long dir)| p10/50/90 {q(c[sel])};'
                  f' share along long dir (|cos| > 0.8) {np.mean(c[sel] > 0.8):.2f}')
ref = rows['CS1_SPLITREF']
if ref:
    A, c = geometry(ref)
    kind = np.array([int(d['kind']) for d in ref]); ratio = np.array([float(d['worst']) / float(d['len']) for d in ref])
    _, cs = geometry(ref, 's')
    print(f'  split refusals (sampled 1/4): {len(ref)}; by a spoke {np.mean(kind == 1):.2f}; worst/old p10/50/90 {q(ratio)};'
          f' anisotropy {q(A)}; |cos(edge, long dir)| {q(c)}; |cos(spoke, long dir)| (spoke cases) {q(cs[kind == 1]) if (kind == 1).any() else "-"}')
lng = rows['CS1_LONG']
if lng:
    last = collections.defaultdict(int)
    for d in lng:
        last[d['rank']] = max(last[d['rank']], int(d['call']))
    # Passes without length work keep the call number, so one call can print several pass ends: keep each edge once.
    seen, fin = set(), []
    for d in lng:
        key = (d['rank'], d['len'], d['d'])
        if int(d['call']) == last[d['rank']] and key not in seen:
            seen.add(key)
            fin.append(d)
    A, c = geometry(fin)
    f = lambda k: np.array([int(d[k]) for d in fin])
    print(f'  long edges at the last pass end: {len(fin)}; closed ring {f("closed").mean():.2f}, surface {f("surface").mean():.2f},'
          f' border {f("border").mean():.2f}, oversize {f("oversize").mean():.2f}, blocked {f("blocked").mean():.2f};'
          f' length {q(np.array([float(d["len"]) for d in fin]))}; anisotropy {q(A)}; |cos(edge, long dir)| {q(c)}')
