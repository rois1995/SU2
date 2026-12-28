"""Verify the frozen baseline sample set before comparing the two possible edge parameters."""
from hashlib import sha256
from pathlib import Path


def load(directory, name):
    lines = Path(directory, name).read_bytes()
    assert f"{sha256(lines).hexdigest()}  {name}" in Path(directory, 'outputs.sha256').read_text().splitlines()
    result = {}
    for line in lines.decode().splitlines():
        if line.startswith("unit_mm="):
            unit = line.split()[0].split("=")[1]
            rows = result[unit] = []
        if line.startswith("edge="):
            rows.append(dict(field.split("=") for field in line.split()))
        if line.startswith("skipped="):
            assert "degenerate=1" in line
    return result


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with checks enabled")
    for name in ["iges.log", "step.log"]:
        before, after = load("two", name), load("match", name)
        assert before.keys() == after.keys() and len(before) == 2
        for unit, rows in after.items():
            n = 30 if name == "iges.log" else 288
            assert len(rows) == len(before[unit]) == n
            for old, new in zip(before[unit], rows):
                assert all(old[k] == new[k] for k in old)
                assert 0 <= float(new["p2c_mm"]) <= float(new["delta_mm"]) + 1e-14
                assert 0 <= float(new["c2p_mm"]) <= float(new["delta_mm"]) + 1e-14
            moved = [max(float(r["p2c_mm"]), float(r["c2p_mm"])) for r in rows]
            worst = rows[moved.index(max(moved))]
            still = sum(d > float(r["edge_tol_mm"]) for d, r in zip(moved, rows))
            print(name, unit, "uses", n, "above_edge", sum(int(r["outside"]) for r in rows),
                  "after_location", still, "upper_mm", max(moved), "at", worst["edge"], worst["face"])
            if unit == "1":
                continue
            for r in rows:
                if int(r["edge"]) in ({5, 6, 7, 17, 18, 19} if n == 30 else {51, 52, 55, 75, 138, 142}):
                    print(r["edge"], r["face"], r["delta_mm"], r["c2p_mm"], r["p2c_mm"])
