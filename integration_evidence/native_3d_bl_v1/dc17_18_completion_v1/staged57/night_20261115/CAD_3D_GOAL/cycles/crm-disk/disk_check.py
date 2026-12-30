"""Separate CRM-HL disk/memory identity from accuracy of the reproduced mesh."""
import csv
from pathlib import Path
from check import check_history, rows, state, checkpoint
import numpy as np
import filecmp


def physical(path, cycle):
    with path.open() as stream:
        header, *data = csv.reader(stream, skipinitialspace=True)
    records = np.array(data, dtype=float)
    values = records[records[:,header.index("Adap_Cycle")] == cycle]
    # Keep duplicate field names and all residuals, linear solves and aerodynamic outputs.
    start = header.index("Adap_Iter")+1
    assert len(values)==1 and len(header)>start and np.isfinite(values).all()
    return header[start:], values[:,start:]


def verify():
    assert __debug__
    source = Path("../run.log").read_text(errors="replace")
    text = Path("run.log").read_text(errors="replace")
    initial = state("restart_flow.dat")
    ranks = rows(text, "REPLAY_INPUT ")
    assert sorted(int(r["rank"]) for r in ranks)==list(range(6))
    assert sum(int(r["owned"]) for r in ranks)==len(initial)
    assert all(float(r["xyz"])==float(r["fields"])==0 for r in ranks)
    heights = rows(text, "WALL_INPUT ")
    assert sorted(int(r["rank"]) for r in heights)==list(range(6))
    for r in heights:
        assert int(r["samples"])*32 == Path("height-2-"+r["rank"]+".bin").stat().st_size
    print("verified exact xyz and six fields", len(initial), "samples", sum(int(r["samples"]) for r in heights))
    assert "Exit Success (SU2_CFD)" in text
    assert text.count("transferred solution.") == text.count("Mesh replaced in ") == 1
    assert text.count("Distributed conservative transfer on 6 rank(s)") == 1
    assert text.count("States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;") == 1
    assert text.count("NATIVE3D_LOCAL_BL param_refresh_ok")==1 and "param_refresh_warning" not in text
    disk, = rows(text,"NATIVE3D_LOCAL_BL stage=")
    _, memory = rows(source,"NATIVE3D_LOCAL_BL stage=")
    assert disk["base_source"] == "disk" and memory["base_source"] == "memory"
    assert disk["strip_reextrude"] == disk["h9_passed"] == "1"
    assert disk["h9_failed"] == disk["row_unmeasured"] == "0"
    cert, = rows(text,"CAD3E_HAUSDORFF_CERT ")
    assert cert["verdict"]=="PASSED" and cert["passed"]=="1" and cert["faces_cov"]=="27/27"
    assert all(int(cert[key])==0 for key in ("m2s_fail","s2m_fail","m2s_unproven","s2m_unproven"))
    def get(label):
        items = rows(text.replace(label,"\n"+label),label)
        assert sorted(int(i["rank"]) for i in items)==list(range(6))
        return items
    native = get("NATIVE3D rank=")
    timers = get("NATIVE3D_TIMER_SUMMARY root=remesh boundary=final ")
    peak = sum(int(t["process_peak_rss"]) for t in native)
    assert all(t["complete"]=="1" and int(t["job_peak_rss"])==peak for t in native)
    assert peak <= 196608*2**20 and max(float(t["total"]) for t in native)<=5400
    assert all(t["fixedstorage"]=="4120" and float(t["coverage"])>=.95 for t in timers)
    same = True
    for name in ("adapted_mesh_adap_00001.su2", "adapted_mesh_adap_00001.su2.native_ref",
                 "adapted_mesh_adap_00001.su2.native_bl_base", "restart_flow_adap_00001.dat"):
        equal = filecmp.cmp(name, "../"+name.replace("00001","00002"), shallow=False)
        print(name, "equal bytes", equal)
        same &= equal
    for key in ("h9_faces","layers","bl_tets","row_points","row_removed","row_inserted","row_bad_before","row_bad_after",
                "h8_splits","h8_collapses","h8_swaps","h8_moves","proj_p1","proj_fb","proj_col"):
        if disk[key] != memory[key]:
            print("different", key, disk[key], memory[key])
            same = False
    print("layer rejections in the reproduced event", disk["row_bad_after"])
    checkpoint("adapted_mesh_adap_00001.su2",disk)
    state("restart_flow_adap_00001.dat")
    check_history([1])
    fields, a = physical(Path("../history.csv"), 2)
    other, b = physical(Path("history.csv"), 1)
    assert fields==other
    print("physical fields",len(fields),"differences",[(fields[j],a[0,j],b[0,j]) for j in np.flatnonzero(a[0]!=b[0])])
    assert np.array_equal(a,b) and same


if __name__=="__main__":
    verify()
