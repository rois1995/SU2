"""Test whether a proposed closed surface can bound positive tetrahedra, independently of the refill."""
from collections import Counter, defaultdict
from fractions import Fraction
from functools import lru_cache
from itertools import combinations
from pathlib import Path
from rim_verify import cross, dot, faces, sub


def edges(t):
    return tuple(zip(t, t[1:] + t[:1]))


def predicate(p):
    def normal(f):
        a,b,c = map(p.get, f)
        return cross(sub(b,a), sub(c,a))

    def point_in_plane(x,f,n):
        return all(dot(n,cross(sub(p[j],p[i]),sub(p[x],p[i]))) >= 0 for i,j in edges(f))

    def pierces(u,v,f):
        if u in f and v in f:
            return False
        n = normal(f)
        a,b = (dot(n,sub(p[i],p[f[0]])) for i in (u,v))
        if a*b > 0:
            return False
        if a*b < 0:
            s = [dot(sub(p[v],p[u]),cross(sub(p[i],p[u]),sub(p[j],p[u]))) for i,j in edges(f)]
            return min(s) >= 0 or max(s) <= 0
        if any(d == 0 and i not in f and point_in_plane(i,f,n) for i,d in ((u,a),(v,b))):
            return True
        if a or b:
            return False
        def side(i,j,k):
            return dot(n,cross(sub(p[j],p[i]),sub(p[k],p[i])))
        for i,j in edges(f):
            if side(i,j,u)*side(i,j,v) < 0 and side(u,v,i)*side(u,v,j) < 0:
                return True
            if i not in (u,v) and not side(u,v,i) and dot(sub(p[u],p[i]),sub(p[v],p[i])) <= 0:
                return True
        return False

    @lru_cache(None)
    def crossing(f,g):
        return any(pierces(a,b,g) for a,b in edges(f)) or any(pierces(a,b,f) for a,b in edges(g))

    def inward_count(face, shell):
        # Start on this open triangle. Count strictly positive ray parameters on the fluid side.
        origin3 = tuple(map(sum, zip(*(p[i] for i in face))))
        relative = {i:sub(tuple(3*x for x in v),origin3) for i,v in p.items()}
        normals = {other:normal(other) for other in shell}
        for t in range(1, 10*len(shell)+2):
            d = (1,t,t*t)
            if dot(normals[face],d) < 0:
                d = tuple(-x for x in d)
            number = 0
            for other,n in normals.items():
                den = dot(n,d)
                if den == 0:
                    break
                if other == face or dot(n,relative[other[0]])*den <= 0:
                    continue
                signs = [dot(d,cross(relative[i],relative[j])) for i,j in edges(other)]
                if min(signs)<0<max(signs):
                    continue
                if not all(signs):
                    break
                number += 1 if den < 0 else -1
            else:
                return number
        raise ArithmeticError("no transverse ray")
    return normal, crossing, inward_count


def check(tag):
    with (Path("aftplans/independent")/(tag+".dat")).open() as stream:
        def line():
            return tuple(map(int,next(stream).split()))
        n,m,count = line()
        xyz = {}
        for _ in range(n):
            i,*x = next(stream).split()
            xyz[int(i)] = tuple(Fraction(float.fromhex(v)) for v in x)
        old = [line() for _ in range(m)]
        targets = [[line() for _ in range(line()[0])] for _ in range(count)]
        assert not stream.read().strip()
    scale = max(x.denominator for v in xyz.values() for x in v)
    points = {i:tuple(int(x*scale) for x in v) for i,v in xyz.items()}
    assert len(points) == n == len(set(points.values()))
    normal,crossing,inward_count = predicate(points)
    uses = Counter(tuple(sorted(f)) for t in old for f in faces(t))
    original = [f for t in old for f in faces(t) if uses[tuple(sorted(f))] == 1]

    def inspect(shell):
        all_edges = Counter(e for f in shell for e in edges(f))
        assert all(all_edges[j,i] == c for (i,j),c in all_edges.items())
        assert len({tuple(sorted(f)) for f in shell}) == len(shell)
        assert all(any(normal(f)) for f in shell)
        pairs = tuple((f,g) for f,g in combinations(shell,2) if crossing(f,g))
        if pairs:
            return "extra_contact", pairs[0]
        if max(all_edges.values()) > 1:
            return "edge_fan", max(all_edges.values())
        links = defaultdict(dict)
        for f in shell:
            for i,j in edges(f):
                k, = set(f)-{i,j}
                links[i][j] = k
        pinches = []
        for i,link in links.items():
            lengths = []
            while link:
                first = j = min(link)
                length = 0
                while True:
                    j = link.pop(j)
                    length += 1
                    if j == first:
                        break
                lengths.append(length)
            if len(lengths) > 1:
                pinches.append((i,tuple(sorted(lengths))))
        # A vertex touching two sectors may already exist in a positive control.
        # Measure the inward winding of each open face, including both sectors.
        unseen = set(links)
        components = 0
        while unseen:
            stack = [min(unseen)]
            while stack:
                v = stack.pop()
                if v in unseen:
                    unseen.remove(v)
                    stack.extend(w for u,w in all_edges if u == v)
            components += 1
        if components != 1:
            return "components", components
        for f in shell:
            winding = inward_count(f, shell)
            if winding != 1:
                return "bad_winding", (f,winding)
        if pinches:
            return "pinched_vertex", tuple(sorted(pinches))
        return "embedded", len(links)-len(all_edges)//2+len(shell)

    control = inspect(original)
    rows = [inspect(s) for s in targets]
    print(tag,"original",control,"candidates",len(rows),"classes",Counter(x for x,_ in rows))
    for k in sorted(set(x for x,_ in rows)):
        print(tag,k,Counter(y for x,y in rows if x == k).most_common(3))
    assert count == {"306766":80,"142130":16}[tag]


if __name__ == "__main__":
    assert __debug__
    p = dict(enumerate([(0,0,0),(6,0,0),(0,6,0),(0,0,6),(1,1,-1),(1,1,1),(3,0,0),(3,-1,0),(3,7,0),
                        (-1,0,0),(1,1,0),(2,0,0),(-2,-2,0)]))
    _,hit,index = predicate(p)
    t = list(faces((0,1,2,3)))
    assert all(index(f,t)==1 for f in t)
    assert all(index(f[::-1],[g[::-1] for g in t])==0 for f in t)
    assert not any(hit(f,g) for f,g in combinations(t,2))
    for extra in [(4,5,7),(4,6,7),(7,8,9),(0,7,10),(0,11,7)]:
        assert hit((0,1,2),extra)
    assert not hit((0,1,2),(0,9,12)) and not hit((0,1,2),(0,1,7))
    for tag in ("306766","142130"):
        check(tag)
