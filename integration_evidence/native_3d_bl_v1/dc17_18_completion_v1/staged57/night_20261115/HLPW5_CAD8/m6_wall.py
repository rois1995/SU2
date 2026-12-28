"""Recover the WING3D triangles of 688972 from its SU2BLBAS v1 checkpoint."""
from pathlib import Path
import csv
import hashlib
import sys
import numpy as np
from stars import sidecar

path = Path(sys.argv[1])
assert hashlib.sha256(path.read_bytes()).hexdigest() == "16eb64fb08ce73d2d81ef151a705de31829ec2f4de44144fb650a757dc6d3eca"
nw, nodes, cells = sidecar(path)
ci, k = np.where((cells["mask"][:, None] >> np.arange(4)) & 1)
tri = cells["v"][ci[:, None], (k[:, None] + np.arange(1, 4)) % 4]
index = np.searchsorted(nodes["id"], tri)
assert (nodes["id"][index] == tri).all()
xyz = nodes["xyz"][index]
# The checkpoint lacks marker names. The compact wing is separated from the sphere and symmetry plane.
extent = np.abs(xyz).max(axis=(1, 2))
height = np.abs(xyz[:, :, 1]).max(axis=1)
assert len(tri) == 19056 and ((height < 5e-12) | (height > 2e-4)).all()
wing = (extent < 2) & (height > 2e-4)
assert wing.sum() == nw == 13556 and np.unique(tri[wing]).size == 7097
assert extent[wing].max() < 1.22
far = np.linalg.norm(xyz[(height > 2e-4) & ~wing], axis=2)
assert len(far) == 2060 and np.abs(far - 100).max() < 1e-10
print("wall", nw, "physical", len(tri), "vertices", len(nodes), "tets", len(cells))
with Path("wall.csv").open("x", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow("tri v0 v1 v2 x0 y0 z0 x1 y1 z1 x2 y2 z2 spec hausd".split())
    for i, (face, points) in enumerate(zip(tri[wing], xyz[wing])):
        writer.writerow([i, *face.tolist(), *points.ravel().tolist(), 0, 1e-4])
