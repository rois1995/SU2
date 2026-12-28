"""Summarize complete exterior rows and column growth only on an identical M6 stage replay."""
from collections import defaultdict
from pathlib import Path
import filecmp
import math
import re
import sys


def exterior(data):
    summary = defaultdict(list)
    for path in data:
        seen = set()
        for line in path.read_text().splitlines():
            kind, stage, region, *values = line.split()
            assert kind in ("exterior", "first")
            if kind == "first":
                print(path, line)
                continue
            key = (stage, int(region))
            assert key not in seen and len(values) == 12
            seen.add(key)
            n, q, j, either, long, both = map(int, values[:6])
            assert max(q, j) <= either <= q + j
            assert 0 <= both <= min(either, long) and either + long - both <= n
            if n:
                summary[key].append((n, q, j, either, long, both, *map(float, values[6:])))
        assert seen == {(s, i) for s in ("before", "after", "final") for i in range(2)}
    totals = defaultdict(int)
    for (stage, region), rows in sorted(summary.items()):
        n, q, j, either, large, both = (sum(r[i] for r in rows) for i in range(6))
        assert all(math.isfinite(v) for row in rows for v in row)
        minima = [op(rows, key=lambda r: r[i])[i:i+2] for op, i in ((min, 6), (min, 8), (max, 10))]
        print(stage, "skin" if region else "outer", n, "low q", q, "low J", j, "either", either,
              "long", large, "both", both, "extrema (value,id)", minima)
        totals[stage] += n
    assert totals["final"] == totals["after"] > 0 and totals["before"] > 0
    return totals


def growth(lines, vertices, layers, points):
    previous = vertices
    steps = 0
    clipped = 0
    worst = largest = 0.
    smallest = 1e30
    assert len(lines) == layers
    for i, line in enumerate(lines, start=1):
        layer, moved, limited, stopped, rmin, rmax, full, worst_full, wid, delta = line.split()
        assert int(layer) == i and int(moved) + int(stopped) == previous
        previous = int(moved)
        assert 0 <= int(limited) <= previous and previous > 0
        assert all(math.isfinite(float(x)) for x in line.split())
        assert float(rmin) <= float(rmax)
        steps += previous
        clipped += int(limited)
        smallest = min(smallest, float(rmin))
        largest = max(largest, float(rmax))
        worst = max(worst, float(delta))
    assert steps + vertices == points
    print("column steps", steps, "limited", clipped, "normal ratio", smallest, largest,
          "max vector residual / capped step", worst)


def main():
    reference = Path(sys.argv[1])
    log = Path("run.log").read_text()
    assert __debug__ and "Exit Success (SU2_CFD)" in log
    tag, = re.findall(r"^NATIVE3D_LOCAL_BL stage=(.+)$", log, re.M)
    bl = dict(re.findall(r"(\w+)=([^\s]+)", tag))
    assert bl["h9_passed"] == "1" and bl["h9_failed"] == "0" and "CAD3E_HAUSDORFF_CERT verdict=PASSED" in log
    assert "CAD4A_PREBL_LOADED " in log
    for suffix in ("", ".native_ref", ".native_bl_base"):
        name = "adapted_mesh_adap_00001.su2" + suffix
        assert filecmp.cmp(name, reference / name, shallow=False), name
        print("identical", name)
    rows = exterior(Path(f"exterior-{i}.txt") for i in range(6))
    with open("adapted_mesh_adap_00001.su2") as f:
        cells = int(next(l for l in f if l.startswith("NELEM")).split("=")[1].split()[0])
    assert rows["final"] + int(bl["bl_tets"]) == cells, (rows, cells)
    print("all cells accounted for", cells)
    growth(Path("growth.txt").read_text().splitlines(), int(bl["wing_pts_after"]),
           int(bl["layers"]), int(bl["exact_bl_pts"]))


if __name__ == "__main__":
    main()
