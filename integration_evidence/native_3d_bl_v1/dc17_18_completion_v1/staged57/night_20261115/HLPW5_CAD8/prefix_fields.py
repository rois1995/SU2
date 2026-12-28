"""Compare the pre-adaptation FP2-P3 restart to two CFDHub captures."""
import hashlib
from pathlib import Path
import json
import struct
import sys
import numpy as np


def read(path):
    data = path.read_bytes()
    magic, n, rows, *_ = struct.unpack_from("=5i", data)
    assert (magic, n, rows) == (535532, 22, 61330)
    names = [data[i:i+33].split(b"\0")[0].decode().strip() for i in range(20, 20+n*33, 33)]
    assert names[15:] == "SENSOR_MACH Metric_XX Metric_XY Metric_XZ Metric_YY Metric_YZ Metric_ZZ".split()
    values = np.frombuffer(data, np.float64, rows*n, offset=20+n*33).reshape(rows, n)
    assert np.isfinite(values).all()
    return names, values, hashlib.sha256(data).hexdigest()


def compare(first, second):
    names, a, pin = first
    other, b, second_pin = second
    assert names == other
    print(pin, second_pin)
    for k, name in enumerate(names):
        ids = np.flatnonzero(a[:, k] != b[:, k])
        if ids.size:
            i = int(ids[0])
            print(name, "different_rows", len(ids), "max_abs", np.max(np.abs(a[:, k]-b[:, k])),
                  "first", i, a[i, k], b[i, k])
    print("numeric_equal", np.array_equal(a,b), "file_equal", pin == second_pin)


here = Path(__file__).resolve().parent
reference = json.loads((here.parent / "FP2_P3/accepted_reference.json").read_text())
ref = Path(reference["prefixes"]["GQ"]["reference_case"])
assert __debug__
a = read(ref / "restart_flow_adap_00000.dat")
b = read(Path(sys.argv[1]))
compare(a, b)
if len(sys.argv) > 2:
    compare(b, read(Path(sys.argv[2])))
