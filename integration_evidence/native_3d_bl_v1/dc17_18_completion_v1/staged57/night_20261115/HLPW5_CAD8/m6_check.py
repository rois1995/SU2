"""Verify the six-rank M6 run and, separately, CFD from the isolated final state."""
from pathlib import Path
import csv
import re
import sys

import capcheck
import numpy as np
from supports import atlas, sidecar


def state(path):
    xyz, fields, precision = capcheck.read_restart(path)
    assert precision == "Float64" and xyz.shape[1] == 3
    names = "Density Momentum_x Momentum_y Momentum_z Energy Nu_Tilde".split()
    data = np.column_stack([xyz, *(fields[name] for name in names)])
    assert len(data) and np.isfinite(data).all()
    rho = data[:, 3]
    assert rho.min() > 0
    internal = data[:, 7] - (data[:, 4:7]**2).sum(axis=1) / (2 * rho)
    assert internal.min() > 0
    print(path, len(data), "min density", rho.min(), "min internal energy density", internal.min())
    return data


def check_history(cycles):
    with open("history.csv") as f:
        header, *rows = csv.reader(f, skipinitialspace=True)
    vals = np.array(rows, dtype=float)
    assert vals.size and np.isfinite(vals).all()
    if cycles:
        group = vals[:, header.index("Adap_Cycle")].astype(int)
        assert set(group) == {0, 1, 2}
        for i in range(3):
            entries = vals[group == i, header.index("Inner_Iter")]
            assert entries[0] == 0 and np.all(np.diff(entries) == 1)
            print("cycle", i, "CFD iterations", len(entries))
    else:
        assert len(rows) == 1


def rows(text, prefix):
    return [dict(re.findall(r"(\w+)=([^ ]+)", line)) for line in text.splitlines() if line.startswith(prefix)]


def checkpoint(name, b):
    path = Path(name + ".native_bl_base")
    nw, nodes, cells = sidecar(path)
    assert nw == int(b["h9_faces"]) and np.isfinite(nodes["metric"]).all()
    print("base", len(nodes), "nodes", len(cells), "cells")
    points, _ = atlas(path, nodes, cells)
    return points


def continuous(text):
    check_history(True)
    assert text.count("transferred solution.") == text.count("Mesh replaced in ") == 2
    assert text.count("Distributed conservative transfer on 6 rank(s)") == 2
    assert text.count("States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;") == 2
    assert text.count("NATIVE3D_LOCAL_BL param_refresh_ok") == 2 and "param_refresh_warning" not in text
    bl = rows(text, "NATIVE3D_LOCAL_BL stage=")
    remesh = rows(text, "NATIVE3D rank=")
    times = rows(text, "NATIVE3D_TIMER_SUMMARY root=remesh boundary=final ")
    assert len(bl) == 2 and len(remesh) == len(times) == 12
    snapshots = remesh + rows(text, "NATIVE3D_STAGE ")
    observed = sum(max(int(t["process_peak_rss"]) for t in snapshots if t.get("rank") == str(i)
                       and "process_peak_rss" in t) for i in range(6))
    print("sum of rank peaks at logged stage boundaries MiB", observed/2**20)
    assert observed <= 19073 * 2**20
    for event, b in enumerate(bl, 1):
        begin = 6 * (event - 1)
        ranks, timers = remesh[begin:begin+6], times[begin:begin+6]
        assert all(sorted(int(t["rank"]) for t in group) == list(range(6)) for group in (ranks, timers))
        peak = sum(int(t["process_peak_rss"]) for t in ranks)
        assert all(t["complete"] == "1" and int(t["job_peak_rss"]) == peak for t in ranks)
        wall = max(float(t["total"]) for t in ranks)
        coverage = min(float(t["coverage"]) for t in timers)
        print("event", event, "native seconds", wall, "native sum of peaks MiB", peak/2**20, "coverage", coverage)
        assert peak <= 19073 * 2**20 and wall <= 5400 and coverage >= .95
        assert all(t["fixedstorage"] == "4120" for t in timers)
        assert b["h9_passed"] == "1" and b["h9_failed"] == "0" and int(b["h9_faces"]) > 0
        assert int(b["strip_reextrude"]) == event - 1 and int(b["layers"]) > 1
        print("BL", b["base_source"], "max layers", b["layers"], "H9 faces", b["h9_faces"])
        mesh = Path(f"adapted_mesh_adap_{event:05}.su2")
        for suffix in (".native_ref", ".native_bl_base"):
            assert Path(str(mesh) + suffix).stat().st_size > 0
        checkpoint(str(mesh), b)
        grid = capcheck.read_su2(mesh)
        assert grid.dim == 3 and np.isfinite(grid.P).all()
        assert all(int(r["final"]) == len(grid.E) for r in ranks)
        assert grid.E.min() >= 0 and grid.E.max() < len(grid.P)
        volumes = capcheck.volumes(grid.P, grid.E, grid.dim)
        assert np.isfinite(volumes).all() and volumes.min() > 0
        xyz = state(Path(f"restart_flow_adap_{event:05}.dat"))[:, :3]
        assert xyz.shape == grid.P.shape
        error = np.abs(xyz - grid.P).max()
        print("event", event, "nodes", len(xyz), "cells", len(volumes), "min volume", volumes.min(), "xyz error", error)
        assert error <= 1e-12
        del grid, volumes


def isolated():
    check_history(False)
    before = state(Path("restart.dat"))
    after = state(Path("restart_flow.dat"))
    assert np.array_equal(before[:, :3], after[:, :3])
    diff = np.abs(after[:, 3:] - before[:, 3:]).max(axis=0)
    assert max(diff[:5]) > 0
    print("coordinates identical, maximum field changes", diff)


if __name__ == "__main__":
    assert __debug__ and sys.argv[1:] in (["continuous"], ["isolated"])
    text = Path("run.log").read_text(errors="replace")
    assert "Exit Success (SU2_CFD)" in text
    if sys.argv[1] == "continuous":
        continuous(text)
    else:
        isolated()
