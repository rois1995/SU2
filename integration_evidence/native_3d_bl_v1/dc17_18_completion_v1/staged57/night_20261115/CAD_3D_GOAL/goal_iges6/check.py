"""Inspect two CRM-HL adaptations and all tetrahedra including the protected layers."""
from pathlib import Path
import csv
import re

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


def grid(name, xyz, expected):
    def entry(key):
        token, value = stream.readline().split("=", 1)
        assert token.strip() == key
        return value.strip()

    def blocks(n, width, dtype):
        for start in range(0, n, 100000):
            size = min(n - start, 100000)
            block = np.loadtxt(islice(stream, size), dtype=dtype, ndmin=2)
            assert block.shape == (size, width)
            yield start, block

    from itertools import islice
    with open(name) as stream:
        assert int(entry("NDIME")) == 3 and int(entry("NELEM")) == expected
        minimum, deviation = np.inf, 0
        for start, r in blocks(expected, 6, np.int64):
            assert (r[:, 0] == 10).all() and (r[:, 5] == start + np.arange(len(r))).all()
            e = r[:, 1:5]
            assert e.min() >= 0 and e.max() < len(xyz)
            v = capcheck.volumes(xyz, e, 3)
            assert np.isfinite(v).all() and v.min() > 0, (start, v.min(), v.argmin())
            minimum = min(minimum, v.min())
        assert int(entry("NPOIN")) == len(xyz)
        for start, r in blocks(len(xyz), 4, float):
            assert (r[:, 3] == start + np.arange(len(r))).all()
            deviation = max(deviation, np.abs(xyz[start:start+len(r)] - r[:, :3]).max())
            assert np.isfinite(r).all()
        assert deviation == 0
        tags = {}
        for _ in range(int(entry("NMARK"))):
            tag = entry("MARKER_TAG")
            assert tag not in tags
            tags[tag] = int(entry("MARKER_ELEMS"))
            for _, r in blocks(tags[tag], 4, np.int64):
                assert (r[:, 0] == 5).all() and r[:, 1:].min() >= 0 and r[:, 1:].max() < len(xyz)
        assert not stream.read().strip()
    print(name, "min volume", minimum, "coordinate difference", deviation, tags)
    return tags


def totals(event, b):
    # Dimension order is level, original/retired/inserted, count/q/J/length/shape/union.
    values = np.zeros((256, 3, 6), dtype=np.int64)
    for rank in range(6):
        path = Path(f"layers-{event}-{rank}.csv")
        if not path.stat().st_size:
            continue
        data = np.loadtxt(path, dtype=np.int64, delimiter=",", ndmin=2)
        assert (np.diff(data[:, 0]) > 0).all() and data[0, 0] > 0
        values[data[:, 0]] += data[:, 1:].reshape(-1, 3, 6)
    before, retired, inserted = values.transpose(1, 0, 2)
    after = before - retired + inserted
    assert (after >= 0).all()
    for part in (before, retired, inserted, after):
        n, q, j, length, shape, bad = part.T
        assert (np.maximum(q, j) <= shape).all() and (shape <= q+j).all()
        assert (np.maximum(shape, length) <= bad).all() and (bad <= np.minimum(n, shape+length)).all()
    got = (before[:, 5].sum(), retired[:, 0].sum(), inserted[:, 0].sum(), after[:, 5].sum(), after[:, 0].sum())
    wanted = tuple(int(b[k]) for k in ("row_bad_before", "row_removed", "row_inserted", "row_bad_after", "bl_tets"))
    print("event", event, "layers", before.sum(0), after.sum(0))
    assert got == wanted and b["row_unmeasured"] == "0", (got, wanted)
    header = "cells,q,J,length,shape,any"
    result = np.column_stack((np.arange(len(before)), before, after))
    np.savetxt(f"distribution-{event}.csv", result[result[:, 1] > 0], delimiter=",", fmt="%d",
               header="k," + ",".join(p+k for p in ("old_", "") for k in header.split(",")), comments="")
    for when in ("before", "after"):
        tables = [Path(f"outer-{when}-{event}-{r}.csv").read_text().splitlines() for r in range(6)]
        a = [t[-1].split(",") for t in tables]
        assert all(r[0] == "total" for r in a)
        count = np.array([r[1:7] for r in a], dtype=np.int64).sum(0)
        limits = np.array([r[7:] for r in a], dtype=float)
        assert np.isfinite(limits).all()
        print("outer", when, count, "worst failures q/J/L", *limits.min(0)[:2], limits[:, 2].max())
    # Recombination is an intermediate checkpoint. Strict acceptance uses the joined coordinates.
    actual=np.zeros((258,6),dtype=np.int64)
    for rank in range(6):
        final=np.loadtxt(f"census-{event}-{rank}.csv",delimiter=",",ndmin=2)
        keys=final[:,0].astype(int)
        assert np.array_equal(keys,np.unique(keys))
        actual[keys]+=final[:,1:7].astype(np.int64)
    assert np.array_equal(actual[:256,0],after[:,0])
    assert np.array_equal(actual[256:].sum(axis=0),count)
    final=actual.sum(axis=0)
    assert tuple(final[[0,4,3,5]])==tuple(int(b[k]) for k in ("final_cells","strict_shape","strict_large","strict_rejected"))
    assert int(b["final_layers"])==got[-1] and int(b["final_layer_rejected"])==actual[:256,5].sum()
    print("bound final",final)
    return final[5],final[0]


def verify():
    text = Path("run.log").read_text(errors="replace")
    layers = rows(text, "NATIVE3D_LOCAL_BL stage=")
    sizes, bad = [], []
    for i, b in enumerate(layers, 1):
        reject, cells = totals(i, b)
        sizes.append(cells)
        bad.append(reject)
    print("all rejected BL and exterior per event", bad)
    assert len(layers) == 2 and "Exit Success (SU2_CFD)" in text
    check_history(range(3))
    assert text.count("transferred solution.") == text.count("Mesh replaced in ") == 2
    assert text.count("Distributed conservative transfer on 6 rank(s)") == 2
    assert text.count("States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;") == 2
    assert text.count("NATIVE3D_LOCAL_BL param_refresh_ok") == 2 and "param_refresh_warning" not in text
    certs = rows(text, "CAD3E_HAUSDORFF_CERT ")
    assert len(certs) == 2
    def records(key):
        return rows(text.replace(key, "\n"+key), key)
    remesh = records("NATIVE3D rank=")
    times = records("NATIVE3D_TIMER_SUMMARY root=remesh boundary=final ")
    assert len(remesh) == len(times) == 12
    for i, (b, c) in enumerate(zip(layers, certs), 1):
        assert c["verdict"] == "PASSED" and c["passed"] == "1" and c["faces_cov"] == "27/27"
        assert all(c[k] == "0" for k in ("m2s_unproven", "s2m_unproven", "m2s_fail", "s2m_fail"))
        assert b["h9_passed"] == "1" and b["h9_failed"] == "0" and int(b["h9_faces"]) > 0
        assert b["base_source"] == ("fresh" if i == 1 else "memory")
        assert int(b["strip_reextrude"]) == i-1 and int(b["layers"]) > 1
        ranks, timers = (arr[6*(i-1):6*i] for arr in (remesh, times))
        assert all(sorted(int(t["rank"]) for t in group) == list(range(6)) for group in (ranks, timers))
        peak = sum(int(t["process_peak_rss"]) for t in ranks)
        assert all(t["complete"] == "1" and int(t["job_peak_rss"]) == peak and int(t["final"]) == sizes[i-1]
                   for t in ranks)
        wall = max(float(t["total"]) for t in ranks)
        coverage = min(float(t["coverage"]) for t in timers)
        print("event", i, "native seconds", wall, "native sum of peaks MiB", peak/2**20, "coverage", coverage)
        assert peak <= 196608 * 2**20 and wall <= 5400 and coverage >= .95
        assert all(t["fixedstorage"] == "4120" for t in timers)
        name = f"adapted_mesh_adap_{i:05}.su2"
        assert Path(name + ".native_ref").stat().st_size > 0
        checkpoint(name, b)
        xyz = state(Path(f"restart_flow_adap_{i:05}.dat"))[:, :3]
        tags = grid(name, xyz, sizes[i-1])
        assert sum(tags.values()) - tags["Farfield"] - tags["Symmetry"] == int(b["h9_faces"])
    assert not any(bad), "BL or exterior quality gate"


if __name__ == "__main__":
    assert __debug__
    verify()
