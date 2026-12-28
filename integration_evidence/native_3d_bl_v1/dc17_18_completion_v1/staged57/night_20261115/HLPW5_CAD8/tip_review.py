"""Audit trace splits on the 13 retained cells and distinguish a cap from a new neighbour."""
import json
from itertools import combinations
from pathlib import Path
import runpy
import sys
import numpy as np
import m6_region as mesh

assert __debug__
sys.argv = ["../tip_rim.py", "../aftplans/five/observed.csv", "../tip_active/proposals.txt", "check"]
audit = runpy.run_path(sys.argv[0])
data = json.loads(Path("../tip_active/cells.json").read_text())
mesh.point = {int(i): np.array(x) for i, x in data["points"].items()}
assert len(data["stars"]) == 13
for tag, (old, extended, sides) in sorted(audit["regions"].items()):
    a, b = sides[0]
    new = -tag
    assert len(extended) == len(old)+1 and set(extended)-set(old) == {new}
    mesh.point[new] = np.array(audit["xyz"][new])
    assert all(np.array_equal(mesh.point[i], audit["xyz"][i]) for i in (a, b))
    parents, children, heights = [], [], []
    for u, v, cid, ids, mask in data["stars"]:
        if (u, v) != (a, b):
            continue
        parents.append(tuple(ids))
        assert mesh.signed(tuple(ids)) > 0
        for end in (a, b):
            tet = tuple(new if i == end else i for i in ids)
            assert mesh.signed(tet) > 0
            children.append(tet)
            for i, node in enumerate(ids):
                if node != a and node != b and (mask >> i) & 1:
                    p, q, r = (mesh.point[x] for x in tet if x != node)
                    heights.append(np.linalg.norm(np.cross(q-p, r-p)) /
                                   max(np.linalg.norm(x-y) for x, y in combinations((p, q, r), 2)))
    assert len(heights) == 4 and len(children) == 2*len(parents)
    print("screen", tag, "children", len(children), "required_ratio", mesh.prebl_floor(parents),
          "min_ratio", min(map(mesh.shape, children)), "min_altitude_in", min(heights))
    # The cap (a, b, new) uses both halves but leaves the original edge inside.
    # Exclude it for this incidence test. Always report it independently.
    counts = []
    for side in sides:
        for i in set(extended) - set(side):
            tri = tuple(v for v in extended if v in side or v == i)
            assert all((tri, f) in audit["values"] for f in range(6, 33))
        options = [(face, t, dot, dist) for (t, face), (valid, dot, dist) in audit["values"].items()
                   if valid and set(side) <= set(t) <= set(extended) and dist <= .01]
        screened = [(f, t, n) for f, t, n, d in options if n < -.05 or n > .05]
        cap = {a, b, new}
        plain = [(f, t, n) for f, t, n in screened if set(t) != cap]
        counts.append(len(plain))
        print("incidence", side, "cap", [(f, n) for f, t, n in screened if set(t) == cap],
              "other", plain)
    assert counts[0] == 0 and min(counts[1:]) == 0
