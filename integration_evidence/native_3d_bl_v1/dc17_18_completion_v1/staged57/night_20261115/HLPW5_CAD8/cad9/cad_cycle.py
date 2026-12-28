"""Run in the M6 CAD directory with the original M6 checkers on PYTHONPATH."""
from pathlib import Path
import re
import sys

import numpy as np
from m6_check import adaptation, capcheck, check_history, checkpoint, compare_event_two, rows, state


def geometry(log, expected):
    bl = rows(log, "NATIVE3D_LOCAL_BL stage=")
    reports = rows(log, "CAD3E_HAUSDORFF_CERT ")
    assert len(bl) == len(reports) == expected
    for b, c in zip(bl, reports):
        assert c["passed"] == "1" and c["verdict"] == "PASSED" and c["faces_cov"] == "8/8"
        assert b["h9_passed"] == "1" and b["h9_failed"] == "0" and int(b["layers"]) > 1
        assert int(c["m2s_tris"]) == int(b["h9_faces"]) > 0 and int(c["s2m_samples"]) > 0
        assert all(int(c[key]) == 0 for key in ("m2s_fail", "s2m_fail", "failed_proj", "occt_exc",
                                                "m2s_unproven", "s2m_unproven", "depth_exh"))
        assert float(c["tol"]) == 1e-4 and all(0 <= float(c[k]) <= 1e-4 for k in ("m2s_max", "s2m_sampled_max"))
        if any(int(c[k]) for k in ("initial_open_mesh", "initial_open_cad", "initial_depth_exh")):
            assert int(c["continuous_tiles"]) > 0
        print("base", b["base_source"], "wall", c["m2s_tris"], "sampled m", c["m2s_max"],
              c["s2m_sampled_max"], "continuous tiles", c["continuous_tiles"])
    snapshots = rows(log, "NATIVE3D rank=") + rows(log, "NATIVE3D_STAGE ")
    peak = sum(max(int(r["process_peak_rss"]) for r in snapshots
                   if r.get("rank") == str(i) and "process_peak_rss" in r) for i in range(6))
    print("sampled rank peaks combined MiB", peak / 2**20)
    assert peak <= 16384 * 2**20
    deltas = re.findall(r"^\s*(?:Density|Momentum-[xyz]|Energy|Nu_Tilde):\s+(\S+)$", log, re.M)
    changes = np.array(deltas, dtype=float).reshape(expected, 6)
    assert np.isfinite(changes).all()
    print("relative changes, density, momentum xyz, energy and Nu_Tilde", changes)
    return bl


def first_only(log):
    # A rejected second event can leave a complete first solution and restart.
    end = log.index("transferred solution.") + len("transferred solution.")
    first = log[:end]
    assert first.count("Mesh replaced in ") == first.count("NATIVE3D_LOCAL_BL param_refresh_ok") == 1
    assert "States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;" in first
    check_history((0, 1))
    b, = geometry(first, 1)
    assert b["base_source"] == "fresh" and b["strip_reextrude"] == "0"
    mesh = Path("adapted_mesh_adap_00001.su2")
    checkpoint(str(mesh), b)
    grid = capcheck.read_su2(mesh)
    volumes = capcheck.volumes(grid.P, grid.E, grid.dim)
    assert np.isfinite(volumes).all() and volumes.min() > 0
    xyz = state(Path("restart_flow_adap_00001.dat"))[:, :3]
    assert np.array_equal(grid.P, xyz)
    print("first only, nodes", len(xyz), "cells", len(volumes), "min volume", volumes.min())


if __name__ == "__main__":
    assert __debug__ and sys.argv[1:] in (["first"], ["continuous"], ["replay"])
    log = Path("run.log").read_text(errors="replace")
    if sys.argv[1] == "first":
        first_only(log)
    else:
        replay = sys.argv[1] == "replay"
        assert "Exit Success (SU2_CFD)" in log
        bl = geometry(log, 1 if replay else 2)
        assert [b["base_source"] for b in bl] == (["disk"] if replay else ["fresh", "memory"])
        adaptation(log, replay)
        if replay:
            points, _, _ = capcheck.read_restart(Path("restart.dat"))
            parent = Path("../run.log").read_text().split("Cycle 1 of 2:")[0]
            faces = int(rows(parent, "NATIVE3D_LOCAL_SURFACE_STATE rank=")[-1]["faces"])
            assert compare_event_two(log, len(points), faces), "event-two files differ"
