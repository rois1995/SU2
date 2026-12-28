"""Independent exact checks on the two small wall cavities. Run from this directory."""
from collections import Counter
from fractions import Fraction
from itertools import combinations
from pathlib import Path


def sub(x,y):
    return tuple(a-b for a,b in zip(x,y))


def cross(x,y):
    a,b,c = x
    d,e,f = y
    return b*f-c*e, c*d-a*f, a*e-b*d


def dot(x,y):
    return sum(a*b for a,b in zip(x,y))


def parity(t):
    return (-1)**sum(a>b for a,b in combinations(t,2))


def faces(t):
    for i in range(4):
        face = t[:i]+t[i+1:]
        yield face if i%2 else face[::-1]


def verify(tag):
    root = Path("aftplans/independent")
    with (root/(tag+".dat")).open() as stream:
        def line():
            return tuple(map(int,next(stream).split()))
        n,m,count = line()
        xyz = {}
        for _ in range(n):
            v,*p = next(stream).split()
            xyz[int(v)] = tuple(Fraction(float.fromhex(x)) for x in p)
        previous = [line() for _ in range(m)]
        targets = [[line() for _ in range(line()[0])] for _ in range(count)]
        assert not stream.read().strip()
    assert len(xyz)==n and len(targets)=={"306766":80,"142130":16}[tag]
    scale = max(x.denominator for p in xyz.values() for x in p)
    pts = {v:tuple(int(x*scale) for x in p) for v,p in xyz.items()}
    assert all(x*scale==i for v in xyz for x,i in zip(xyz[v],pts[v]))

    def det(t):
        a,b,c,d = (pts[v] for v in t)
        return dot(cross(sub(b,a),sub(c,a)),sub(d,a))

    def proper(e,f):
        if set(e)&set(f) or det(f+e[:1])*det(f+e[1:])>=0:
            return False
        sides = [det(e+(a,b)) for a,b in zip(f,f[1:]+f[:1])]
        return min(sides)>0 or max(sides)<0

    weights = {}
    for row in (root/(tag+".separator")).read_text().splitlines():
        a,b,c,w = map(int,row.split())
        assert a<b<c and (a,b,c) not in weights and {a,b,c}<=xyz.keys()
        weights[a,b,c] = w

    def value(shell):
        return sum(parity(f)*weights.get(tuple(sorted(f)),0) for f in shell)
    assert all(det(t)>0 for t in previous)
    uses = Counter(tuple(sorted(f)) for t in previous for f in faces(t))
    original = [f for t in previous for f in faces(t) if uses[tuple(sorted(f))]==1]
    assert sum(value(faces(t)) for t in previous)==value(original)
    assert value(original)>=0
    positive = 0
    for t in combinations(sorted(pts),4):
        volume = det(t)
        if volume:
            positive += 1
            assert volume*value(faces(t))>=0
    assert all(value(s)<0 for s in targets)
    print(tag,"separator OK control",value(original),"positive cells",positive,
          "rejected shells",count,"max score",max(map(value,targets)))

    # The independent opposite-vertex rule may start at a different vertex.
    def canonical(t):
        return min(t,t[1:]+t[:1],t[2:]+t[:2])
    targets = [[canonical(t) for t in s] for s in targets]
    common = set.intersection(*(set(s) for s in targets)) & set(map(canonical,original))
    assert len(common)=={"306766":40,"142130":20}[tag]
    assert all(not proper(e,f) for t in original for e in combinations(t,2) for f in original)
    changed = set.union(*(set(s) for s in targets))-common
    cuts = {}
    for t in sorted(changed):
        for f in sorted(common):
            for segment,plane in [(t,f),(f,t)]:
                for edge in combinations(segment,2):
                    if proper(edge,plane):
                        cuts.setdefault(t,set()).add((f,edge))
    hit = Counter()
    for s in targets:
        assert len({tuple(sorted(t)) for t in s})==len(s)
        assert all(v in pts for t in s for v in t)
        hit.update({f for t in s for f,e in cuts.get(t,())})
    print(tag,"proper crossing",sum(any(t in cuts for t in s) for s in targets),
          "of",count,"most frequent fixed faces",hit.most_common(4))
    if hit:
        f,frequency = hit.most_common(1)[0]
        print(tag,"wall, fixed, segment",min((t,g,e) for t in cuts for g,e in cuts[t] if g==f))

    # Check the earlier single-point exclusion from its four original oriented triangles.
    rows = []
    for row in Path("aftplans/kernel2.log").read_text().splitlines():
        fields = row.split()
        if fields[:2]==["DUAL",tag]:
            face = tuple(map(int,fields[2:5]))
            w = Fraction(fields[5])
            assert canonical(face) in common and w>=0
            a,b,c = map(xyz.get,face)
            norm = cross(sub(b,a),sub(c,a))
            rows.append((tuple(w*i for i in norm),w*dot(norm,a)))
    assert len(rows)==4 and all(sum(v)==0 for v in zip(*(n for n,b in rows)))
    assert sum(b for n,b in rows)>0
    print(tag,"empty common kernel OK")


if __name__=="__main__":
    for tag in ("306766","142130"):
        verify(tag)
