"""Recover the WING3D triangles in the M6 angular construction comparison."""
from pathlib import Path
import csv
import hashlib
import sys
import numpy as np
from stars import sidecar

path = Path(sys.argv[1])
expected = {
    "16eb64fb08ce73d2d81ef151a705de31829ec2f4de44144fb650a757dc6d3eca": (13556, 7097),
    "d811b0a24011dbb20cec14a5453869d6f0904eb17a06c5a0640559d460818639": (15833, 8214),
}
faces, vertices = expected[hashlib.sha256(path.read_bytes()).hexdigest()]
nw, nodes, cells = sidecar(path)
ci, k = np.where((cells["mask"][:, None] >> np.arange(4)) & 1)
tri = cells["v"][ci[:, None], (k[:, None] + np.arange(1, 4)) % 4]
index = np.searchsorted(nodes["id"], tri)
assert (nodes["id"][index] == tri).all()
xyz = nodes["xyz"][index]
# The checkpoint lacks marker names. The compact wing is separated from the sphere and symmetry plane.
extent = np.abs(xyz).max(axis=(1, 2))
height = np.abs(xyz[:, :, 1]).max(axis=1)
on_plane = height < 5e-12
assert (on_plane | (height > (2e-4 if faces == 13556 else 1.68e-4))).all()
wing = (extent < 2) & ~on_plane
assert wing.sum() == nw == faces and np.unique(tri[wing]).size == vertices
assert extent[wing].max() < 1.22
far = np.linalg.norm(xyz[~on_plane & ~wing], axis=2)
assert np.abs(far - 100).max() < 1e-10
if faces == 13556:
    assert len(tri) == 19056 and len(far) == 2060
else:
    assert on_plane.sum() == 3395
print("plane", on_plane.sum(), height[on_plane].max(), "far", len(far), "wing min y_max", height[wing].min())
print("wall", nw, "physical", len(tri), "vertices", len(nodes), "tets", len(cells))
with Path("wall.csv").open("x", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow("tri v0 v1 v2 x0 y0 z0 x1 y1 z1 x2 y2 z2 spec hausd".split())
    for i, (face, points) in enumerate(zip(tri[wing], xyz[wing])):
        writer.writerow([i, *face.tolist(), *points.ravel().tolist(), 0, 1e-4])

if len(sys.argv) > 2:
    # Evaluate only each winning midpoint, independent of proposal order and other samples.
    accepted = []
    with Path(sys.argv[2]).open() as stream:
        for row in csv.DictReader(stream):
            ids = np.asarray([row["a"], row["b"]], dtype=np.uint64)
            a, b = nodes[np.searchsorted(nodes["id"], ids)]
            assert (a["id"], b["id"]) == tuple(ids)
            length = np.linalg.norm(a["xyz"] - b["xyz"])
            limit = max(.7e-4, .5 * length * np.tan(np.deg2rad(10.) / 4))
            err = float(row["error"])
            assert err > 1e-4
            if not accepted:
                print("worst", *ids, "length", length, "limit10", limit, "distance", err)
            accepted.append(err <= limit)
    print("midpoints within 10-degree allowance", sum(accepted), "of", len(accepted))
