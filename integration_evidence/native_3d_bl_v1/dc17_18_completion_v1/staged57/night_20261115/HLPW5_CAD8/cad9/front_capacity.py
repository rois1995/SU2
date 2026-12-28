"""Estimate the minimum size of a conforming subdivision of the captured M6 front and exterior."""
from pathlib import Path
import numpy as np
from stars import sidecar

root = Path("../h8observer2")
_, nodes, cells = sidecar(root/"front-outer.bin")
assert len(cells) == 215411 and np.all(cells["sensor"] == 1)
assert np.all(nodes["id"][1:] > nodes["id"][:-1])
a, b, c, d, e, f = nodes["metric"].T
matrix = np.stack((a,b,c,b,d,e,c,e,f), axis=-1).reshape(-1,3,3)
spectrum = np.linalg.eigvalsh(matrix)
assert np.isfinite(spectrum).all() and np.all(spectrum[:,0] > 0)
scalar = np.maximum(0., spectrum[:,0] - 1e-10*spectrum[:,2])
np.linalg.cholesky(matrix - scalar[:,None,None]*np.eye(3))
length = 1.8
limit = 4*len(cells) + 1000


def measure(label, ids):
    idx = np.searchsorted(nodes["id"], ids)
    assert np.array_equal(nodes["id"][idx], ids)
    xyz = nodes["xyz"][idx]
    ab, ac = xyz[:,1] - xyz[:,0], xyz[:,2] - xyz[:,0]
    normal = np.cross(ab, ac)
    average = scalar[idx].mean(axis=1)
    if ids.shape[1] == 3:
        mass = .5*np.linalg.norm(normal, axis=1)*average
        cap = .5*length**2
    else:
        det = (normal*(xyz[:,3]-xyz[:,0])).sum(axis=1)
        assert np.all(det > 0)
        mass = det*average**1.5/6
        cap = 3*length**3/16
    assert np.all(np.isfinite(mass)) and np.all(mass >= 0)
    count = np.maximum(1, np.ceil((1.-1e-8)*mass/cap))
    print(label, "initial", len(idx), "metric_mass_lower", mass.sum(), "per_child_cap", cap,
          "children_at_least", int(count.sum()), "max_per_parent", int(count.max()))


skin = np.loadtxt(root/"front-wall.txt", dtype=np.uint64)
assert skin.shape == (16128,3)
measure("front", skin)
measure("outside", cells["v"])
print("full_exterior_cell_budget", limit)
