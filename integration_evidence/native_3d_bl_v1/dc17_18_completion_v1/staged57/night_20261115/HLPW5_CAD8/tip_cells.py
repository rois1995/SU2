"""Extract only fixed coordinates and topology of the three pre-BL volume stars for offline review."""
from pathlib import Path
import json
import numpy as np
from stars import sidecar

nw, nodes, cells = sidecar(Path("../aftplans/prebl.bin"))
assert (nw, len(cells)) == (394194, 3020898)
stars = []
points = {}
for line in Path("proposals.txt").read_text().splitlines():
    a, b = map(int, line.split()[:2])
    ids = np.nonzero((cells["v"] == a).any(axis=1) & (cells["v"] == b).any(axis=1))[0]
    for c in cells[ids]:
        v = list(map(int, c["v"]))
        stars.append([a, b, int(c["id"]), v, int(c["mask"])])
        for i in v:
            p = nodes[np.searchsorted(nodes["id"], i)]
            assert int(p["id"]) == i
            points[i] = p["xyz"].tolist()
assert len(stars) == len({row[2] for row in stars}) == 13
with open("cells.json", "x") as out:
    json.dump(dict(stars=stars, points=points), out, indent=2)
    out.write("\n")
