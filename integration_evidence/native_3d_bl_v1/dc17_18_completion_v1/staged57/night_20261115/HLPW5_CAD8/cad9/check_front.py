"""Reconcile open face incidence with the exact top of the protected columns."""
from collections import Counter
from itertools import combinations
import math
from pathlib import Path


def edges(faces):
    return {edge for face in faces for edge in combinations(face, 2)}


def stage_data(stage, wall):
    faces = Counter()
    physical, lengths = set(), {}
    paths = sorted(Path.cwd().glob(f"front-{stage}-*.txt"))
    assert [f.name for f in paths] == [f"front-{stage}-{r}.txt" for r in range(6)]
    for path in paths:
        local = set()
        with path.open() as f:
            for line in f:
                op, *row = line.split()
                if op == "f":
                    tri = tuple(sorted(map(int, row)))
                    assert len(set(tri)) == 3 and tri not in local
                    local.add(tri)
                else:
                    assert op == "e" and len(row) == 4 and row[-1] in ("0", "1")
                    key = tuple(sorted(map(int, row[:2])))
                    value = float(row[2])
                    assert key[0] != key[1] and value > 0 and math.isfinite(value)
                    assert math.isclose(lengths.setdefault(key, value), value, rel_tol=1e-12), (key, lengths[key], value)
                    if int(row[3]):
                        physical.add(key)
        faces.update(local)
    assert set(faces.values()) <= {1, 2}
    single = {face for face, count in faces.items() if count == 1}
    assert single == wall, (len(wall), len(single), len(single-wall), len(wall-single))
    shared = {face for face, count in faces.items() if count == 2}
    border = edges(single)
    mpi = edges(shared) - border
    assert (border | mpi) <= lengths.keys()
    return shared, lengths, dict(skin=border, mpi=mpi, physical=physical-border-mpi,
                                 other=lengths.keys()-border-mpi-physical)


def integral(a, b):
    # Integral of the square root of the P1 scalar on the chord.
    hi, lo = max(a, b), min(a, b)
    if not hi:
        return 0.0
    r = lo / hi
    return hi * (2 / 3) * (1 + r + r * r) / (1 + r)


def lower_bounds(skin, lengths):
    points, normals, sizes = {}, {}, {}
    for row in Path("front-xyz.txt").read_text().splitlines():
        vid, *s = row.split()
        v = int(vid)
        assert v not in points and len(s) == 6
        points[v], normals[v] = tuple(map(float, s[:3])), tuple(map(float, s[3:]))
        assert math.isclose(sum(x*x for x in normals[v]), 1.0, rel_tol=1e-10)
    for rank in range(6):
        for row in Path(f"front-size-{rank}.txt").read_text().splitlines():
            vid, h = row.split()
            assert sizes.setdefault(int(vid), float(h)) == float(h) > 0
    assert points.keys() == sizes.keys() == {i for e in skin for i in e}
    isotropic, normal = {}, {}
    for i, j in skin:
        delta = [y-x for x, y in zip(points[i], points[j])]
        d = math.sqrt(sum(x*x for x in delta))
        li = integral(d/sizes[i], d/sizes[j])
        ln = integral(*(abs(sum(x*y for x, y in zip(delta, normals[k])))/sizes[k] for k in (i, j)))
        assert ln <= li * (1 + 1e-10) and li <= lengths[i, j] * (1 + 1e-10)
        isotropic[i, j] = li
        normal[i, j] = ln
    for name, lower in (("isotropic", isotropic), ("normal_component", normal)):
        key = max(lower, key=lower.get)
        print(name, "skin lower bound exceeds 1.8", sum(L > 1.8 for L in lower.values()),
              "worst", key, lower[key], "actual", lengths[key], "sizes", sizes[key[0]], sizes[key[1]])


def main():
    rows = Path("front-wall.txt").read_text().splitlines()
    wall = {tuple(sorted(map(int, row.split()))) for row in rows}
    assert len(wall) == len(rows) and wall and all(len(set(t)) == 3 for t in wall)
    previous = None
    for stage, name in enumerate(("pushed", "bounded", "remeshed")):
        shared, lengths, groups = stage_data(stage, wall)
        print(name, "skin_faces", len(wall), "partition_faces", len(shared))
        if previous is not None:
            common, prior = previous
            assert shared == common
            for key in groups["skin"] | groups["mpi"]:
                if stage == 2:
                    assert math.isclose(prior[key], lengths[key], rel_tol=1e-12), (key, prior[key], lengths[key])
        for kind, keys in groups.items():
            failed = {k for k in keys if lengths[k] > 1.8}
            if kind in ("skin", "mpi"):
                print("  total", kind, len(keys))
            if not failed:
                print("  long", kind, 0)
                continue
            worst = max(failed, key=lambda k: (lengths[k], k))
            print("  long", kind, len(failed), "worst", worst, lengths[worst], end="")
            if stage == 1 and kind in ("skin", "mpi"):
                print(" newly_long", sum(prior[k] <= 1.8 for k in failed), "worst_before", prior[worst], end="")
            print()
        print("  long total", sum(x > 1.8 for x in lengths.values()))
        if stage == 1:
            lower_bounds(groups["skin"], lengths)
        previous = shared, lengths


if __name__ == "__main__":
    assert __debug__
    assert edges({(1, 3, 5), (1, 2, 3)}) == {(1, 3), (3, 5), (1, 5), (1, 2), (2, 3)}
    main()
