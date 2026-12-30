"""Verify the six-rank M6 run, isolated final CFD, and isolated event two."""
from pathlib import Path
import csv
import filecmp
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
        assert set(group) == set(cycles)
        for i in cycles:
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


def adaptation(text, replay):
    count = 1 if replay else 2
    check_history((1,) if replay else range(3))
    assert text.count("transferred solution.") == text.count("Mesh replaced in ") == count
    assert text.count("Distributed conservative transfer on 6 rank(s)") == count
    assert text.count("States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;") == count
    assert text.count("NATIVE3D_LOCAL_BL param_refresh_ok") == count and "param_refresh_warning" not in text
    bl = rows(text, "NATIVE3D_LOCAL_BL stage=")
    remesh = rows(text, "NATIVE3D rank=")
    # MPI can insert a full timing record in another rank's long detail line.
    summary = "NATIVE3D_TIMER_SUMMARY root=remesh boundary=final "
    times = rows(text.replace(summary, "\n"+summary), summary)
    assert len(bl) == count and len(remesh) == len(times) == 6 * count
    snapshots = remesh + rows(text, "NATIVE3D_STAGE ")
    observed = sum(max(int(t["process_peak_rss"]) for t in snapshots if t.get("rank") == str(i)
                       and "process_peak_rss" in t) for i in range(6))
    print("sum of rank peaks at logged stage boundaries MiB", observed/2**20)
    assert observed <= 73728 * 2**20
    for event, b in enumerate(bl, 1):
        begin = 6 * (event - 1)
        ranks, timers = remesh[begin:begin+6], times[begin:begin+6]
        assert all(sorted(int(t["rank"]) for t in group) == list(range(6)) for group in (ranks, timers))
        peak = sum(int(t["process_peak_rss"]) for t in ranks)
        assert all(t["complete"] == "1" and int(t["job_peak_rss"]) == peak for t in ranks)
        wall = max(float(t["total"]) for t in ranks)
        coverage = min(float(t["coverage"]) for t in timers)
        print("event", event, "native seconds", wall, "native sum of peaks MiB", peak/2**20, "coverage", coverage)
        assert peak <= 73728 * 2**20 and wall <= 5400 and coverage >= .95
        assert all(t["fixedstorage"] == "4120" for t in timers)
        assert b["h9_passed"] == "1" and b["h9_failed"] == "0" and int(b["h9_faces"]) > 0
        assert int(b["strip_reextrude"]) == int(replay or event == 2) and int(b["layers"]) > 1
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


def compare_event_two(text, expected_points=345071, expected_faces=19166):
    inputs = rows(text, "REPLAY_INPUT ")
    assert sorted(int(r["rank"]) for r in inputs) == list(range(6))
    assert sum(int(r["owned"]) for r in inputs) == expected_points
    assert all(float(r["xyz"]) == float(r["fields"]) == 0 for r in inputs)
    print("verified exact xyz and six solution fields on all owned input points")
    before = Path("../run.log").read_text().split("Cycle 1 of 2:")[1]
    for log, source in ((before, "memory"), (text, "disk")):
        b = rows(log, "NATIVE3D_LOCAL_BL stage=")[0]
        assert b["base_source"] == source
        initial = {}
        # A long MPI line can contain the next rank's record before the newline.
        pattern = r"NATIVE3D_LOCAL_SURFACE rank=(\d+) stage=0 pass=1 applicable=1 faces_in=(\d+)"
        for rank, faces in re.findall(pattern, log):
            initial.setdefault(int(rank), int(faces))
        assert sum(initial.values()) == expected_faces
        print(source, "first surface input by rank", [initial[i] for i in range(6)], "sum", sum(initial.values()))
        print(source, "BL projection / H8", {k: v for k, v in b.items() if k.startswith(("proj_", "h8_"))})
        row = rows(log, "NATIVE3D_LOCAL_SURFACE_STATE rank=")[-1]
        print(source, "before BL", *(key+"="+row[key] for key in ("faces", "points", "traces")))
    same_files = True
    for name in ("adapted_mesh_adap_00001.su2", "adapted_mesh_adap_00001.su2.native_ref",
                 "adapted_mesh_adap_00001.su2.native_bl_base", "restart_flow_adap_00001.dat"):
        equal = filecmp.cmp(name, "../"+name.replace("00001", "00002"), shallow=False)
        print(name, "equal bytes", equal)
        same_files &= equal
    # Newly allocated IDs can differ with partition. Compare bindings by physical point.
    def bindings(name):
        path = Path(name + ".native_bl_base")
        _, nodes, cells = sidecar(path)
        points, _ = atlas(path, nodes, cells)
        labels = {tuple(p["xyz"]): (p["dim"], p["feature"], p["version"], *p["uv"]) for p in points}
        assert len(labels) == len(points)
        return labels

    memory = bindings("../adapted_mesh_adap_00002.su2")
    disk = bindings("adapted_mesh_adap_00001.su2")
    same = memory.keys() & disk.keys()
    print("shared boundary xyz", len(same), "memory only", len(memory)-len(same), "disk only", len(disk)-len(same))
    print("on shared xyz, different dimension", sum(memory[p][0] != disk[p][0] for p in same),
          "different binding", sum(memory[p] != disk[p] for p in same))
    for p in sorted(p for p in same if memory[p] != disk[p])[:5]:
        print("binding difference", p, memory[p], disk[p])
    return same_files


def isolated():
    check_history(False)
    before = state(Path("restart.dat"))
    after = state(Path("restart_flow.dat"))
    assert np.array_equal(before[:, :3], after[:, :3])
    diff = np.abs(after[:, 3:] - before[:, 3:]).max(axis=0)
    assert max(diff[:5]) > 0
    print("coordinates identical, maximum field changes", diff)


if __name__ == "__main__":
    assert __debug__ and sys.argv[1:] in (["continuous"], ["isolated"], ["replay"])
    text = Path("run.log").read_text(errors="replace")
    assert "Exit Success (SU2_CFD)" in text
    if sys.argv[1] == "isolated":
        isolated()
    else:
        replay = sys.argv[1] == "replay"
        adaptation(text, replay)
        if replay:
            assert compare_event_two(text), "NativeMapped event-two files differ"

if __name__ == "__main__" and sys.argv[1] != "isolated":
    certs = rows(text, "CAD3E_HAUSDORFF_CERT ")
    assert len(certs) == (1 if replay else 2)
    for c in certs:
        covered, total = map(int, c["faces_cov"].split("/"))
        print("CAD", c["verdict"], c["faces_cov"], c["m2s_max"], c["s2m_sampled_max"])
        assert covered == total > 0 and c["verdict"] == "PASSED" and c["passed"] == "1"
        assert all(c[k] == "0" for k in ("m2s_unproven", "s2m_unproven", "m2s_fail", "s2m_fail"))
    layers = rows(text, "NATIVE3D_LOCAL_BL stage=")
    for row in layers:
        print("BL rejected before and after, unmeasured", row["row_bad_before"], row["row_bad_after"], row["row_unmeasured"])
    assert all(r["row_bad_after"] == r["row_unmeasured"] == "0" for r in layers), "BL quality gate"
    print("Exterior quality needs separate proof")
