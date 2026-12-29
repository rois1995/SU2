"""Verify the saved pass boundary, including the complete metric and partition."""
import hashlib
import sys
from pathlib import Path
import struct
import numpy as np
from stars import sidecar, vol6


def verify(path,expected_ranks=6):
    faces, nodes, cells = sidecar(path)
    with path.open("rb") as f:
        _, version, ranks, wall, nv, nc, nbytes = struct.unpack("<QIIQQQQ", f.read(48))
        assert (version, ranks, wall, nv, nc) == (2, expected_ranks, faces, len(nodes), len(cells)) and nbytes > 0
        f.seek(48 + (nv+nc)*80)
        payload = hashlib.sha256(f.read(nbytes)).hexdigest()
    for data in (nodes, cells):
        assert np.all(data["id"][1:] > data["id"][:-1])
    assert np.all(cells["sensor"] == 1) and np.all(np.isfinite(nodes["xyz"]))
    owners = np.bincount(cells["owner"], minlength=expected_ranks)
    assert owners.min() > 0
    print(path, "vertices", nv, "cells", nc, "wall", wall, "owners", owners.tolist(),
          "surface_state", nbytes, "sha256", payload)
    for begin in range(0, nv, 50000):
        a,b,c,d,e,g = nodes["metric"][begin:begin+50000].T
        matrix = np.stack((a,b,c,b,d,e,c,e,g), axis=-1).reshape(-1,3,3)
        assert np.isfinite(matrix).all()
        np.linalg.cholesky(matrix)
    least = float("inf")
    fallback = 0
    seen = np.zeros(nv, dtype=bool)
    for begin in range(0, nc, 50000):
        rows = cells[begin:begin+50000]
        ids = rows["v"]
        idx = np.searchsorted(nodes["id"], ids)
        assert np.array_equal(nodes["id"][idx], ids)
        seen[idx] = True
        x = nodes["xyz"][idx]
        a,b,c = (x[:,k]-x[:,0] for k in (1,2,3))
        v = (a*np.cross(b,c)).sum(axis=1)
        scale = np.abs(a)*(np.abs(b[:,[1,2,0]]*c[:,[2,0,1]])+np.abs(b[:,[2,0,1]]*c[:,[1,2,0]]))
        assert np.isfinite(v).all() and np.isfinite(scale).all()
        for i in np.flatnonzero(v <= 1e-12*scale.sum(axis=1)):
            v[i] = float(vol6(*x[i]))
            fallback += 1
        assert np.all(v > 0), (path, rows["id"][np.argmin(v)], v.min())
        least = min(least, v.min())
    assert np.all(seen)
    print(path, "minimum_volume", least/6, "exact_rechecks", fallback)
    return nc, wall, payload


if __name__ == "__main__":
    assert __debug__
    before = verify(Path("input.bin"))
    assert before[:2] == (1224216, 77264)
    if sys.argv[1:] == ["--prebl"]:
        left, right = Path("before_focus.bin"), Path("after_focus.bin")
        previous = verify(left)
        assert previous[2] != before[2] and previous == verify(right)
        _, a, x = sidecar(left)
        _, b, y = sidecar(right)
        assert np.array_equal(a,b)
        for field in ("id", "v", "facets", "mask", "sensor"):
            assert np.array_equal(x[field],y[field]), field
        print("Only ownership may change at focus. Migrated", np.count_nonzero(x["owner"] != y["owner"]))
        final = verify(Path("prebl.bin"))
        with open("prebl.csv") as f:
            assert sum(1 for _ in f)-1 == final[1]
        sys.exit(0)
    assert not sys.argv[1:]
    after = verify(Path("after1.bin"))
    assert after[2] != before[2]
    print("Both checkpoints readable and internally consistent. No acceptance or restart inferred.")
