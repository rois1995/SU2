"""Use the continuous event-one files for the two case-dependent sizes in the M6 replay."""
from pathlib import Path
import struct
import numpy as np
import m6_check as check

assert __debug__
text = Path("run.log").read_text(errors="replace")
assert "Exit Success (SU2_CFD)" in text
check.adaptation(text, True)
assert len(Path("history.csv").read_text().splitlines()) == 501
xyz, fields, precision = check.capcheck.read_restart("restart.dat")
assert precision == "Float64" and np.isfinite(xyz).all()
assert Path("target.bin").stat().st_size == len(xyz) * 16 * 8
path = Path("mesh.su2.native_bl_base")
_, nodes, cells = check.sidecar(path)
points, _ = check.atlas(path, nodes, cells)
with path.open("rb") as stream:
    stream.seek(48 + 80 * (len(nodes) + len(cells)))
    magic, schema, _, _, nv, nf, *_ = struct.unpack("<8Qd", stream.read(72))
    assert magic == 0x4e41544956454138 and schema == 9 and nv == len(points) and nf
assert check.compare_event_two(text, len(xyz), nf), "Event two differs between disk and memory"
