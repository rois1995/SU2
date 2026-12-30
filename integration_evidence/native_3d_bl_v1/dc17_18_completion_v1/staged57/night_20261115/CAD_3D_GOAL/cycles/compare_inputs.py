"""Locate any first-event difference in raw data, owners or the constructed metric."""
import hashlib
from pathlib import Path
import numpy as np
from stars import sidecar

assert __debug__
prior = Path("../goal_traceends2")
for name in ["restart_flow_adap_00000.dat", "initial.native_ref"]:
    a = Path(name).read_bytes()
    print(name, len(a), hashlib.sha256(a).hexdigest())
    assert a == (prior/name).read_bytes()
old, new = prior/"input.bin", Path("input-1.bin")
assert hashlib.sha256(old.read_bytes()).hexdigest() == "f6998368cdfbb1ba05790a5a9601e5f212f52dd5a1afbecf2006e23c55afc4e2"
a, x, s = sidecar(old)
b, y, t = sidecar(new)
assert a == b and len(x) == len(y) and len(s) == len(t)
offset = 48+80*(len(x)+len(s))
with old.open("rb") as f, new.open("rb") as g:
    assert f.read(48) == g.read(48)
    f.seek(offset)
    g.seek(offset)
    assert f.read() == g.read()
print("identical header and authority", a, len(x), len(s))
for left, right in [(x, y), (s, t)]:
    for key in left.dtype.names:
        if key != "metric":
            assert left[key].tobytes() == right[key].tobytes(), key
            print("identical", key)
A, B = x["metric"], y["metric"]
assert np.isfinite(A).all() and np.isfinite(B).all()
diff = A != B
print("different", diff.any(axis=1).sum(), "points", diff.sum(), "entries")
if diff.any():
    i, j = np.argwhere(diff)[0]
    print("first", i, int(x["id"][i]), j, "%.17g %.17g"%(A[i,j],B[i,j]))
    rel = np.linalg.norm((A-B) * [1,2**.5,2**.5,1,2**.5,1], axis=1) / np.linalg.norm(A * [1,2**.5,2**.5,1,2**.5,1], axis=1)
    print("relative Frobenius p50 p99 max", np.quantile(rel, [.5,.99,1]), "worst id", int(x["id"][rel.argmax()]))
    print("max absolute", np.abs(B-A).max(), "components over 1e-12 relative Frobenius per node", (rel>1e-12).sum())
