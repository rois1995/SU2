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
assert Path("donor.native_target").stat().st_size > len(xyz)*6*8
path = Path("mesh.su2.native_bl_base")
_, nodes, cells = check.sidecar(path)
points, _ = check.atlas(path, nodes, cells)
with path.open("rb") as stream:
    stream.seek(48 + 80 * (len(nodes) + len(cells)))
    magic, schema, _, _, nv, nf, *_ = struct.unpack("<8Qd", stream.read(72))
    assert magic == 0x4e41544956454138 and schema == 9 and nv == len(points) and nf
assert check.compare_event_two(text, len(xyz), nf), "Event two differs between disk and memory"
cert, = check.rows(text, "CAD3E_HAUSDORFF_CERT ")
assert cert["verdict"] == "PASSED" and cert["faces_cov"] == "8/8"
assert all(cert[k] == "0" for k in ("m2s_fail", "s2m_fail", "m2s_unproven", "s2m_unproven"))
row, = check.rows(text, "NATIVE3D_LOCAL_BL stage=")
other = check.rows(Path("../run.log").read_text(), "NATIVE3D_LOCAL_BL stage=")[1]
for key in ("h9_faces", "h9_failed", "layers", "bl_tets", "row_points", "row_removed", "row_inserted",
            "row_bad_before", "row_bad_after", "row_unmeasured"):
    assert row[key] == other[key], key
print("Disk agrees with memory, layer quality failures", row["row_bad_after"], "unmeasured", row["row_unmeasured"])
