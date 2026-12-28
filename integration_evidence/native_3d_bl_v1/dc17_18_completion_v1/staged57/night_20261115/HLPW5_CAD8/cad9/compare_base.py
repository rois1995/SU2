"""Verify every historic byte of the two NativeMapped bases, masking only v2 metadata in memory."""
import hashlib
from pathlib import Path
import struct
import numpy as np
from stars import sidecar

records = [line.split() for line in Path("vs-688918.log").read_text().splitlines()]
assert __debug__ and len(records) == len({row[0] for row in records}) == 8
bases = 0
for name, label, old, new in records:
    if not name.endswith(".native_bl_base"):
        assert old == new and label == "same"
        continue
    path = Path(name)
    data = bytearray(path.read_bytes())
    assert hashlib.sha256(data).hexdigest() == new
    _, nodes, cells = sidecar(path)
    assert struct.unpack_from("<II", data, 8) == (2, 6)
    owners = np.bincount(cells["owner"], minlength=6)
    assert len(owners) == 6 and owners.min() > 0
    struct.pack_into("<II", data, 8, 1, 0)
    legacy = np.frombuffer(data, dtype=cells.dtype, offset=48 + len(nodes)*80, count=len(cells))
    legacy["owner"] = 0
    digest = hashlib.sha256(data).hexdigest()
    print(name, "owner counts", owners, "v1 digest", digest, "identical", digest == old, flush=True)
    assert digest == old
    bases += 1
assert bases == 2
