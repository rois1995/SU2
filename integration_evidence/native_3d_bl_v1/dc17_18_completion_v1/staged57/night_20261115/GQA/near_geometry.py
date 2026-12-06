"""NEAR_STUDY.txt, part 2 (read-only, existing data only). For the hand-over geometry-bad faces (GQC_P1 rows of
GQC/run_<target>, mesh identical to GQA/run_0_<target>_1) this script:
  - recovers each new point from the face centroid printed in GQC_P1 (x, y, z = centroid) when the other two points
    are known (original points from m6.su2, or points recovered before);
  - for each face: error / limit, its smallest altitude / resolution (rule 2 unit, resolution = 0.7 * 1e-4);
  - for each 'pair edge' (an original WING3D edge kept by both faces of a pair): the split point p is estimated as
    the chord midpoint moved by s = the larger census error of the two faces along the outward normal (into the
    fluid; the model bulges out of a convex wing). Then
      near: the smallest altitude of the four children (a, p, c), (p, b, c) for the two current third points c,
            in units of the resolution (rule 2 refuses below 1);
      validity: the largest move along n that keeps every child of every ring tet positive, from the ORIGINAL ring
            of the edge in m6.su2 with each wing third point replaced by the recovered current point; and the
            ring's smallest wall height (distance of a non-surface ring point from the chord line's face plane).
Estimates: p's true place, the core's current volume ring (later core volume edits are not known).
Usage: near_geometry.py <GQC folder>"""
import math, re, sys
from collections import defaultdict
from pathlib import Path

RES = 0.7e-4
STAMP = re.compile(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:')

def sub(a, b): return (a[0]-b[0], a[1]-b[1], a[2]-b[2])
def add(a, b): return (a[0]+b[0], a[1]+b[1], a[2]+b[2])
def mul(a, s): return (a[0]*s, a[1]*s, a[2]*s)
def dot(a, b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def norm(a): return math.sqrt(dot(a, a))
def unit(a): n = norm(a); return mul(a, 1/n)
def altitude(a, b, c):
    return norm(cross(sub(b, a), sub(c, a))) / max(norm(sub(a, b)), norm(sub(a, c)), norm(sub(b, c)))

def read_mesh(path):
    pts, tets, wing = [], [], []
    with open(path) as f:
        it = iter(f); marker = None
        for line in it:
            s = line.strip()
            if s.startswith('NELEM='):
                for _ in range(int(s.split('=')[1].split()[0])):
                    c = next(it).split()
                    if c[0] == '10': tets.append(tuple(map(int, c[1:5])))
            elif s.startswith('NPOIN='):
                for _ in range(int(s.split('=')[1].split()[0])):
                    c = next(it).split(); pts.append(tuple(map(float, c[:3])))
            elif s.startswith('MARKER_TAG='): marker = s.split('=')[1].strip()
            elif s.startswith('MARKER_ELEMS='):
                for _ in range(int(s.split('=')[1])):
                    c = list(map(int, next(it).split()))[1:]
                    if marker == 'WING3D': wing.append(tuple(c))
    return pts, tets, wing

def p1_rows(case):
    rows = []
    for rank_dir in sorted((case / 'rank_output/1').glob('rank.*')):
        for line in STAMP.sub('', (rank_dir / 'stdout').read_text(errors='replace')).splitlines():
            if 'GQC_P1 ' in line:
                f = dict(re.findall(r'(\w+)=(\S+)', line.split('GQC_P1 ', 1)[1]))
                if f['stage'] == '0' and f['seed'] == '1': rows.append(f)
    return rows

def main():
    gqc = Path(sys.argv[1])
    for target in ('today', 'cyl'):
        case = gqc / f'run_{target}'
        pts, tets, wing = read_mesh(case / 'm6.su2')
        known = {i: p for i, p in enumerate(pts)}
        rows = p1_rows(case)
        for _ in range(5):  # recover new points from centroids
            for r in rows:
                ids = [int(r[k]) for k in 'abc']; unknown = [i for i in ids if i not in known]
                if len(unknown) == 1:
                    c = (float(r['x']), float(r['y']), float(r['z']))
                    others = [known[i] for i in ids if i in known]
                    known[unknown[0]] = sub(sub(mul(c, 3), others[0]), others[1])
        print(f'==== {target}: {len(rows)} hand-over bad faces')
        print('  face                         err/lim  alt/res  dims   (alt = the face\'s own smallest altitude)')
        faces_by_edge = defaultdict(list)
        for r in rows:
            ids = [int(r[k]) for k in 'abc']; ratio = float(r['error']) / float(r['allowed'])
            alt = altitude(*[known[i] for i in ids]) / RES if all(i in known for i in ids) else float('nan')
            print(f"  {','.join(map(str, ids)):28s} {ratio:7.2f} {alt:8.1f}  {r['dims']}")
            old = [i for i, d in zip(ids, map(int, r['dims'].split(','))) if d == 0]
            if len(old) == 2: faces_by_edge[tuple(sorted(old))].append((ids, float(r['error'])))
        ring_of = defaultdict(list)
        for t in tets:
            for i in range(4):
                for j in range(i+1, 4):
                    ring_of[tuple(sorted((t[i], t[j])))].append(t)
        wing_third = defaultdict(list)
        for f in wing:
            for k in range(3):
                e = tuple(sorted((f[k], f[(k+1) % 3]))); wing_third[e].append(f[(k+2) % 3])
        print('  pair edge     len      s(sag)   s/len   near: min child alt/res   validity: max move / s   wall h / s')
        for e, faces in sorted(faces_by_edge.items()):
            if len(faces) != 2 or e not in ring_of: continue
            a, b = e; A, B = known[a], known[b]; M = mul(add(A, B), 0.5)
            ring = ring_of[e]
            others = {v for t in ring for v in t if v not in e}
            # current third points of the two faces (recovered), replacing the original wing third points
            current = [next(i for i in ids if i not in e) for ids, _ in faces]
            original = wing_third[e]
            subst = dict(zip(sorted(original, key=lambda v: min(norm(sub(known[v], known[c])) for c in current)), current)) \
                if len(original) == 2 else {}
            normals = []
            for ids, _ in faces:
                P = [known[i] for i in ids]; normals.append(unit(cross(sub(P[1], P[0]), sub(P[2], P[0]))))
            n = unit(add(normals[0], mul(normals[1], 1 if dot(normals[0], normals[1]) > 0 else -1)))
            inner = [known[v] for v in others if v not in original]
            centroid = mul(tuple(map(sum, zip(*inner))), 1/len(inner))
            if dot(n, sub(centroid, M)) < 0: n = mul(n, -1)  # into the fluid (the ring side)
            s = max(err for _, err in faces); P = add(M, mul(n, s))
            near = min(min(altitude(A, P, known[c]), altitude(P, B, known[c])) for c in current) / RES
            move = float('inf'); wall = float('inf')
            for t in ring:
                t = tuple(subst.get(v, v) for v in t)
                rest = [known[v] for v in t if v not in e]
                for end, other in ((A, B), (B, A)):
                    # child: replace `end` by p; the face (other, rest) stays: p must stay on end's side
                    nu = cross(sub(rest[0], other), sub(rest[1], other)); nu = unit(nu)
                    if dot(nu, sub(end, other)) < 0: nu = mul(nu, -1)
                    margin = dot(nu, sub(M, other))
                    toward = dot(nu, n)
                    if toward < 0: move = min(move, margin / -toward)
                for q in rest:
                    if q not in [known[c] for c in current]:
                        wall = min(wall, abs(dot(n, sub(q, M))))
            print(f'  {a:6d}-{b:<6d} {norm(sub(A, B)):.4f}  {s:.2e}  {s/norm(sub(A, B)):.3f}   {near:10.2f}'
                  f'              {move/s:10.2f}            {wall/s:8.2f}')

if __name__ == '__main__':
    main()
