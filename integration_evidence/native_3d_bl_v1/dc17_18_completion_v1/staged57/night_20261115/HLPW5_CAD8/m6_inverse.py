"""Locate the inverse witnesses independently on the original and hypothetical M6 walls."""
import re
from collections import Counter
from pathlib import Path
import numpy as np


def distances(triangles, point):
    a, b, c = triangles.transpose(1, 0, 2)
    normal = np.cross(b - a, c - a)
    length = np.linalg.norm(normal, axis=1)
    assert length.min() > 0
    normal /= length[:, None]
    dot = lambda u, v: np.einsum("ij,ij->i", u, v)
    inside = np.ones_like(length, dtype=bool)
    edge_distances = []
    for u, v in ((a, b), (b, c), (c, a)):
        e, r = v - u, point - u
        inside &= dot(normal, np.cross(e, r)) >= 0
        t = np.clip(dot(e, r) / dot(e, e), 0, 1)
        edge_distances.append(np.linalg.norm(r - t[:, None] * e, axis=1))
    return np.where(inside, abs(dot(normal, point - a)), np.min(edge_distances, axis=0))


raw = np.loadtxt("wall.csv", delimiter=",", skiprows=1)
old = raw[:, 4:13].reshape(-1, 3, 3)
new = np.loadtxt("changed.dat").reshape(-1, 3, 3)
assert old.shape == new.shape == (15833, 3, 3)
ids = {tuple(p): int(vid) for t, row in zip(old, raw) for p, vid in zip(t, row[1:4])}
pattern = r"^inverse face=(\d+) d=(\S+) tol=(\S+) p=(.*)$"
found = re.findall(pattern, Path("cert.log").read_text(), re.M)
failures = Counter((int(f), float(d), p) for f, d, tol, p in found if float(d) > float(tol))
assert sum(failures.values()) == 5
for (face, d, coords), multiplicity in failures.items():
    point = np.fromstring(coords, sep=",")
    before, after = distances(old, point), distances(new, point)
    assert abs(after.min() - d) < 1e-14
    print("face", face, "repeats", multiplicity, "point", coords, "mm", before.min()*1000, "->", d*1000)
    for i in np.where(after <= d + 1e-14)[0]:
        print("nearest", i, [ids[tuple(x)] for x in new[i]], "was", raw[i,1:4].astype(int).tolist())
