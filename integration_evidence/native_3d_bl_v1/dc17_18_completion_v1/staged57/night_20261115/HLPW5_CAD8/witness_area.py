"""Count whole triangles with measured failures. These areas are not continuous violation sets."""
import csv
import math
from collections import Counter
from itertools import combinations


def read(name, count):
    with open(name) as f:
        rows = list(csv.DictReader(f))
    by_id = {int(row["tri"]): row for row in rows}
    assert len(rows) == len(by_id) == count
    return by_id


def summarize(label, rows, mesh, scale=1):
    values = []
    vertices = set()
    for i, r in rows.items():
        face = mesh[i]
        ids = [r[k] for k in "abc"]
        assert ids == [face[f"v{j}"] for j in range(3)]
        assert face["spec"] == r["marker"] and float(face["hausd"]) == float(r["tol"])
        if r["class"] == "vertex":
            assert 1 <= int(r["sample"]) <= 3
            vertices.add(ids[int(r["sample"])-1])
        a,b,c = [[float(face[f"{k}{j}"]) for k in "xyz"] for j in range(3)]
        u,v = [x-y for x,y in zip(b,a)], [x-y for x,y in zip(c,a)]
        area = 0.5*scale**2*math.hypot(*(u[i-1]*v[i]-v[i-1]*u[i] for i in range(3)))
        assert area > 0 and float(r["distance"]) > float(r["tol"])
        values.append((area,float(r["ratio"])))
    print(label, "n", len(rows), "area", math.fsum(a for a,_ in values),
          "excess", math.fsum(a*(r-1) for a,r in values), "above10", sum(r>10 for a,r in values),
          "unique_vertex_winners",len(vertices), "classes",sorted(Counter(r["class"] for r in rows.values()).items()))


def edge_incidence(rows):
    edges = {}
    for i, row in rows.items():
        vertices = sorted(int(row[k]) for k in "abc")
        assert len(set(vertices)) == 3
        edges[i] = list(combinations(vertices, 2))
    uses = Counter(e for triple in edges.values() for e in triple)
    assert max(uses.values()) <= 2
    adjacent = Counter(sum(uses[e] - 1 for e in triple) for triple in edges.values())
    assert sum(k * n for k, n in adjacent.items()) == 2 * sum(n == 2 for n in uses.values())
    isolated = Counter((rows[i]["marker"], rows[i]["class"]) for i in rows
                       if all(uses[e] == 1 for e in edges[i]))
    assert sum(isolated.values()) == adjacent[0]
    print("failed_edge_neighbours", sorted(adjacent.items()), "isolated", sorted(isolated.items()))


before = read("aftplans/five/observed.csv",405)
after = read("aftplans/five/proposed.csv",405)
witnesses = read("active-witness.csv",405)
retained = {i:r for i,r in witnesses.items() if before[i]==after[i]}
assert len(retained)==352 and set(witnesses)==set(before)==set(after)
summarize("M6_mm2", read("m6-angle-witness.csv",18),read("m6second/observed.csv",18),1000)
summarize("HLPW5_in2", witnesses, before)
summarize("HLPW5_unchanged_in2", retained, after)
for marker in sorted({r["marker"] for r in retained.values()}):
    summarize("unchanged_spec_"+marker,{i:r for i,r in retained.items() if r["marker"]==marker},after)
edge_incidence(retained)
