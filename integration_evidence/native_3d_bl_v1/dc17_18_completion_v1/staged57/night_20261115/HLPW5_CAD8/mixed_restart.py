"""P1.2 with the ordinary driver. The first adapted CFD solve is split after one iteration."""
import csv
import hashlib
import os
from pathlib import Path
import subprocess
import sys

import numpy as np
import capcheck
from m6_check import rows, checkpoint

root = Path.cwd()
solver = Path(sys.argv[1]).resolve(strict=True)
assert __debug__ and solver.is_file()
original = dict(r.split("= ",1) for r in Path("mix-exact.cfg").read_text().splitlines() if r)
assert original["ITER"]=="5" and original["ADAP_FLOW_ITER"]=="2"
assert original["ADAP_HAUSD"]=="0.005" and original["ADAP_NATIVE_RANKS"]=="2"
assert Path(original["ADAP_CAD_FILE"]).is_file()
# A separate single-rank control removes MPI cuts. Keep the two-rank acceptance comparison intact.
nranks = int(sys.argv[2]) if len(sys.argv) > 2 else 2
assert nranks in (1, 2)
original["ADAP_NATIVE_RANKS"] = str(nranks)
names = ["mesh_out_adap_00001.su2"+suffix for suffix in ("",".native_ref",".native_bl_base")]


def run(mode,**changes):
    folder = root/mode
    folder.mkdir()
    cfg = dict(original,VOLUME_OUTPUT_PRECISION="DOUBLE",ADAP_NATIVE_JOB_MEMORY_LIMIT="19073")
    cfg.update(changes)
    if mode=="isolated":
        for name in names:
            (folder/name.replace(names[0],"input.su2")).symlink_to(root/"prefix"/name)
        assert not any((folder/name).exists() for name in names)
        (folder/"seed.dat").symlink_to(root/"prefix"/"restart_flow_adap_00001.dat")
    else:
        (folder/"mesh.su2").symlink_to(root/"mesh.su2")
    (folder/"run.cfg").write_text("".join(f"{k}= {v}\n" for k,v in cfg.items()))
    print("RUN",mode,"iterations",cfg["ITER"],cfg["ADAP_FLOW_ITER"],flush=True)
    with (folder/"run.log").open("x") as log:
        proc = subprocess.run(["mpirun","--bind-to","none","--mca","btl","self,vader,tcp",
                               "-np",str(nranks),str(solver),"run.cfg"],cwd=folder,stdout=log,stderr=subprocess.STDOUT)
    (folder/"status").write_text(str(proc.returncode)+"\n")
    if proc.returncode:
        raise RuntimeError(f"{mode} solver rc={proc.returncode}")
    return folder


def field(folder,i):
    xyz,flow,dtype = capcheck.read_restart(folder/f"restart_flow_adap_{i:05}.dat")
    p,values,prec = capcheck.read_vtu(folder/f"flow_adap_{i:05}.vtu")
    assert prec==dtype=="Float64" and np.array_equal(xyz,p)
    U = np.column_stack([flow[k] for k in "Density Momentum_x Momentum_y Momentum_z Energy".split()])
    M = np.column_stack([values["Metric_"+k] for k in "XX XY XZ YY YZ ZZ".split()])
    assert np.isfinite(U).all() and np.isfinite(M).all()
    assert np.min(U[:,0])>0 and np.min(U[:,4]-0.5*(U[:,1:4]**2).sum(axis=1)/U[:,0])>0
    return xyz,U,M


def validate(folder,steps,sources):
    text = (folder/"run.log").read_text()
    n = len(sources)
    assert "Exit Success" in text and "param_refresh_warning" not in text
    assert text.count("transferred solution.")==text.count(f"Distributed conservative transfer on {nranks} rank(s)")==n
    assert text.count("NATIVE3D_LOCAL_BL param_refresh_ok")==n
    with (folder/"history.csv").open() as stream:
        header,*history = csv.reader(stream,skipinitialspace=True)
    hist = np.array(history,float)
    assert len(hist)==sum(steps) and np.isfinite(hist).all()
    for i,it in enumerate(steps):
        ids = hist[hist[:,header.index("Adap_Cycle")]==i,header.index("Inner_Iter")]
        assert np.array_equal(ids,np.arange(it)),(folder,i,ids)
    layers = rows(text,"NATIVE3D_LOCAL_BL stage=")
    certs = rows(text,"CAD3E_HAUSDORFF_CERT verdict=")
    runs = rows(text,"NATIVE3D rank=")
    # mpirun may append a complete summary to an unfinished line from the other rank.
    summary = "NATIVE3D_TIMER_SUMMARY root=remesh boundary=final "
    times = rows(text.replace(summary, "\n"+summary), summary)
    assert len(layers)==len(certs)==n and len(runs)==len(times)==nranks*n
    for i,(b,c,source) in enumerate(zip(layers,certs,sources),1):
        assert c["verdict"]=="PASSED" and c["faces_cov"]=="6/6" and float(c["tol"])==.005
        assert all(int(c[k])==0 for k in ["m2s_fail","s2m_fail","m2s_unproven","s2m_unproven","failed_proj"])
        assert b["base_source"]==source and int(b["strip_reextrude"])==int(source!="fresh")
        assert b["h9_passed"]=="1" and int(b["h9_failed"])==0 and int(b["layers"])>1
        span = slice(nranks*(i-1), nranks*i)
        ranks,clocks = runs[span],times[span]
        assert all({r["rank"] for r in group}==set(map(str,range(nranks))) for group in (ranks,clocks))
        peak = sum(int(t["process_peak_rss"]) for t in ranks)
        wall = max(float(r["total"]) for r in ranks)
        coverage = min(float(t["coverage"]) for t in clocks)
        assert peak<=19073*2**20 and wall<=5400 and coverage>=.95
        assert all(int(r["job_peak_rss"])==peak and r["complete"]=="1" for r in ranks)
        assert all(t["fixedstorage"]=="4120" for t in clocks)
        name = folder/f"mesh_out_adap_{i:05}.su2"
        assert Path(str(name)+".native_ref").stat().st_size>0
        checkpoint(str(name),b)
        grid = capcheck.read_su2(name)
        assert set(grid.M)=={"lower","upper","floor","side0","side1","inlet","outlet"}
        vol = capcheck.volumes(grid.P,grid.E,3)
        assert vol.min()>0 and abs(vol.sum()-2.75)<1.e-10
        assert all(int(r["final"])==len(vol) for r in ranks)
        xyz,_,_ = field(folder,i)
        assert xyz.shape==grid.P.shape and np.max(np.abs(xyz-grid.P))<1.e-12
        print("EVENT",folder.name,i,source,"steps",steps[i],"peak",peak,"native",wall,
              "coverage",coverage,"points",len(xyz),"cells",len(vol),"min_volume",vol.min(),
              "layers",b["layers"],"H9",b["h9_faces"],"CAD",c["verdict"],flush=True)


def same(a,b):
    return hashlib.sha256(a.read_bytes()).digest()==hashlib.sha256(b.read_bytes()).digest()


def check(folder,steps,sources):
    if not (root/folder).is_dir():
        changes = {"continuous":dict(ADAP_SUBITER="(2)"),"prefix":dict(ADAP_FLOW_ITER="1"),
                   "isolated":dict(ITER="1",RESTART_SOL="YES",READ_BINARY_RESTART="YES",
                                   MESH_FILENAME="input.su2",SOLUTION_FILENAME="seed")}
        run(folder,**changes[folder])
    assert (root/folder/"status").read_text().strip()=="0"
    validate(root/folder,steps,sources)
    return root/folder


continuous = check("continuous",[5,2,2],["fresh","memory"])
prefix = check("prefix",[5,1],["fresh"])
for name in names:
    assert same(continuous/name,prefix/name),("different first adaptation",name)
isolated = check("isolated",[1,2],["disk"])
equal = True
for key,x,y in zip(["xyz","conservative","metric"],field(continuous,1),field(isolated,0)):
    assert x.shape==y.shape
    print("EVENT2_INPUT",key,"maxdiff",np.max(abs(x-y)),"mismatches",np.count_nonzero(x!=y))
    equal &= np.array_equal(x,y)
for name in names+["restart_flow_adap_00001.dat"]:
    identical = same(continuous/name.replace("00001","00002"),isolated/name)
    print("EVENT2_OUTPUT",name,"byte_identical",identical)
    equal &= identical
print("IDENTITY",equal)
assert equal
