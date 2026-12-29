"""Oriented normal of the original cubic authority at a vertex retained by a chord split."""
import csv
import sys
from pathlib import Path
import numpy as np
from bindings import authority, data, point

assert __debug__
directory, stars, *alternative = map(Path, sys.argv[1:])
assert len(alternative) <= 1
base, original, _ = data(directory / "input.bin")
points, faces, sheets = data(directory / "prebl.bin")
reference = directory
if alternative:
    reference, = alternative
    candidate, surface, sheets = data(reference / "prepared.bin")
    assert np.array_equal(candidate, base) and np.array_equal(surface, original)
    with (reference / 'run.log').open() as stream:
        counts = {}
        for line in stream:
            fields = line.split()
            if not fields or fields[0] not in ("LOST", "ADDED"):
                continue
            u, v = map(int, fields[1:])
            sides = original[(original[:, :3] == u).any(axis=1) & (original[:, :3] == v).any(axis=1), 3]
            assert len(sides) == 2
            counts[fields[0]] = 1 + counts.get(fields[0], 0)
            print("protection", fields[0], u, v, "facets", *sides)
    print("changed", counts)
samples = {}
for path in sorted(directory.glob("witness-*.csv")):
    with path.open() as stream:
        for record in csv.reader(stream):
            samples[int(record[0])] = np.array(record[10:13], dtype=float)
with stars.open() as stream:
    edges = list(csv.DictReader(stream))
focus = [int(edge[key]) for edge in edges for key in ("a", "b")]
facets, nets = authority(reference, set(original[np.isin(original[:, :3], focus).any(axis=1), 3]))
sheet = dict(sheets)


def incidence(vertex, facet):
    if point(points, vertex)["version"] == 100:
        return
    row = point(points, vertex)
    assert row["dim"] == 0 and row["feature"] == vertex
    for side in original[(original[:, :3] == vertex).any(axis=1), 3]:
        if sheet[side] != sheet[facet]:
            continue
        i = facets[side].index(vertex)
        j, k = ((3, 8), (5, 4), (7, 6))[i]
        net = nets[side]
        assert np.array_equal(net[i], row["xyz"])
        normal = np.cross(net[j] - net[i], net[k] - net[i])
        yield normal / np.linalg.norm(normal)


def signed(triangle, normal):
    a, b, c = triangle
    n = np.cross(b - a, c - a)
    return (n @ normal) / np.linalg.norm(n)


accepted = True
for edge in edges:
    a, b = int(edge["a"]), int(edge["b"])
    q = samples[int(edge["tri"])]
    m = (point(points, a)["xyz"] + point(points, b)["xyz"]) / 2
    assert abs(np.linalg.norm(q - m) - float(edge["error"])) < 1e-10
    parents = faces[((faces[:, :3] == a).any(axis=1)) & ((faces[:, :3] == b).any(axis=1))]
    assert len(parents) == 2
    for x, y, z, facet in parents:
        ids = [x, y, z]
        corners = np.array([point(points, i)["xyz"] for i in ids])
        for v in ids:
            normals = list(incidence(v, facet))
            if not normals:
                continue
            old = max(signed(corners, n) for n in normals)
            assert old > 0
            for replace in (a, b):
                if v == replace:
                    continue
                moved = corners.copy()
                moved[ids.index(replace)] = q
                new = max(signed(moved, n) for n in normals)
                accepted &= new > 0
                print(a, b, 'facet', facet, 'retains', v, 'replaces', replace, 'old', round(old, 6), 'new', round(new, 6))
if alternative and not accepted:
    raise SystemExit("Unresolved original corner")
