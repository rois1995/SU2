"""Check the row match and compare the preserved outputs of the two CAD restart experiments."""
from pathlib import Path
import numpy as np
import capcheck


def payloads(folder):
    lines = (Path(__file__).parent / "channel" / folder / "outputs.sha256").read_text().splitlines()
    result = {name: h for h, name in (line.split() for line in lines)}
    assert len(result) == len(lines)
    return result


old = payloads("continuous2")
new = payloads("mixresume")
assert len(old) == 22 and len(new) == 26 and old.items() <= new.items()
print("previous outputs unchanged", len(old), "new files", sorted(new.keys() - old.keys()))
a, b = Path("continuous"), Path("isolated")
x, f, d = capcheck.read_restart(a / "restart_flow_adap_00001.dat")
y, g, e = capcheck.read_restart(b / "restart_flow_adap_00000.dat")
u, m, h = capcheck.read_vtu(a / "flow_adap_00001.vtu")
v, n, i = capcheck.read_vtu(b / "flow_adap_00000.vtu")
assert d == e == h == i == "Float64" and x.shape == y.shape == (417, 3)
assert np.array_equal(x, u) and np.array_equal(y, v)
distances = np.linalg.norm(x[:, None] - y, axis=2)
assert np.array_equal(distances.argmin(axis=1), np.arange(len(x)))
assert np.all(np.sort(distances)[:, 1] > distances.diagonal())
print("runner-up minimum", np.sort(distances)[:, 1].min())
print("coordinate differences", np.count_nonzero(x != y), "maximum", abs(x-y).max())
for group, left, right in [("Density Momentum_x Momentum_y Momentum_z Energy", f, g),
                           ("Metric_XX Metric_XY Metric_XZ Metric_YY Metric_YZ Metric_ZZ", m, n)]:
    for key in group.split():
        assert np.array_equal(left[key], right[key])
        print(key, "exact", len(left[key]))
