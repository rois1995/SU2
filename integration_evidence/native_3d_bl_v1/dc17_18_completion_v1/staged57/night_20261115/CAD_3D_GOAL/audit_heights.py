"""Reconstruct local heights and audit every H9 face in the actual six-owner tetrahedra."""
from pathlib import Path
from itertools import combinations
import filecmp
import re
import sys
import numpy as np
from stars import sidecar
from cad9.check_h8 import growth, exterior

assert __debug__


def stats(label, x):
    assert np.isfinite(x).all()
    print(label, "min p5 median p95 max sum", *np.percentile(x,[0,5,50,95,100]), np.sum(x))


def check_heights(c,xyz,faces,path):
    h = c["h0"]
    floor = c["nominal"]
    assert np.all(floor==1e-6) and np.all(c["growth"]==1.2)
    assert np.all((floor<=h)&(h<=5e-5))
    rows = np.log(1+(c["growth"]-1)*c["target_T"]/h)/np.log(c["growth"])
    np.testing.assert_allclose(rows,c["pred_actual"],rtol=2e-15,atol=2e-15)
    for k in ["h0","pred_fixed","pred_sampled","pred_actual","layers"]:
        stats(k,c[k])
    print("different prediction with field", np.count_nonzero(c["pred_fixed"]!=c["pred_sampled"]),
          "changed with altitude",np.count_nonzero(c["pred_sampled"]!=c["pred_actual"]),
          "stopped before floor(rows)",np.sum(c["layers"]<np.floor(rows)))
    if path.name=="fixed":
        assert np.array_equal(floor,h) and np.all(c["altitude"]==-1)
        return
    source = np.loadtxt(path/"source.csv",skiprows=1,delimiter=",")
    assert np.isfinite(source).all() and np.all((source[:,3]>=1e-6)&(source[:,3]<=5e-5))
    neighbors = [set() for _ in xyz]
    for tri in faces:
        for i,j in combinations(tri,2):
            neighbors[i].add(j)
            neighbors[j].add(i)
    order = [sorted(n) for n in neighbors]
    lengths = [np.linalg.norm(xyz[nb]-xyz[v],axis=1) for v,nb in enumerate(order)]
    assert min(map(min,lengths))>1.e-12
    # Exhaustive nearest-sample check. Keep voxel traversal order on exact ties.
    sample = np.zeros(len(xyz))
    dist = np.zeros(len(xyz))
    width = max(1e-4,max(map(max,lengths)))
    voxels = np.floor(source[:,:3]/width)
    for v,p in enumerate(xyz):
        a,b,d = (source[:,:3]-p).T
        r = a*a+b*b+d*d
        i = r.argmin()
        dist[v] = r[i]**.5
        tied = np.flatnonzero(r==r[i])
        if len(tied)>1:
            i = min(tied,key=lambda k:tuple(voxels[k]))
        sample[v] = source[i,3]
    assert dist.max()<width
    stats("sample distances",dist)
    print("source points",len(source),"new positions",np.count_nonzero(dist>0))
    raw = np.clip(sample,floor,np.minimum(5e-5,np.maximum(floor,.20*np.array(list(map(min,lengths))))))
    median = np.array([sorted(raw[[v]+nb])[(1+len(nb))//2] for v,nb in enumerate(order)])
    for name,start in [("h0_no_altitude",median),("h0",np.minimum(median,np.maximum(floor,.35*c["altitude"])))]:
        result = start.copy()
        for it in range(32):
            prior = result.copy()
            for u,nb in enumerate(order):
                for v,l in zip(nb,lengths[u]):
                    allowed = min(result[u]+.05*l,1.14*result[u])
                    if allowed<result[v]*(1-1e-6):
                        result[v]=max(floor[v],allowed)
            if np.array_equal(prior,result):
                break
        np.testing.assert_allclose(result,c[name],rtol=2e-14,atol=0)
        print(name,"sweeps",it+1,"changed by gradation",np.sum(result!=start))
    a,b = np.vstack([faces[:,[i,(i+1)%3]] for i in range(3)]).T
    hi,lo = np.maximum(h[a],h[b]),np.minimum(h[a],h[b])
    length = np.linalg.norm(xyz[a]-xyz[b],axis=1)
    print("edge ratio",max(hi/lo),"slope",max((hi-lo)/length),"mesh cap after smoothing",sum(h>.20*np.array(list(map(min,lengths)))))
    assert np.all(hi*(1-1e-6)<=np.minimum(1.14*lo,lo+.05*length))
    assert np.all(h<=np.maximum(floor,.35*c["altitude"]))


def check_mesh(c,xyz,top,faces,path):
    nw,nodes,cells = sidecar(path/"after_h9.bin")
    assert len(faces)==nw and np.unique(c["wall"]).size==len(xyz)
    ids = c["wall"].astype("u8")
    index = np.searchsorted(nodes["id"],ids)
    assert np.array_equal(nodes["id"][index],ids) and np.array_equal(nodes["xyz"][index],xyz)
    fi = np.searchsorted(nodes["id"],c["front"])
    assert np.array_equal(nodes["id"][fi],c["front"])
    # The boundary refresh rebinds the open symmetry rim after the extrusion observer.
    edges = np.sort(np.vstack([faces[:,[i,(i+1)%3]] for i in range(3)]),axis=1)
    pairs, incidence = np.unique(edges,axis=0,return_counts=True)
    assert np.all((incidence==1)|(incidence==2))
    rim = np.unique(pairs[incidence==1])
    shift = np.linalg.norm(nodes["xyz"][fi]-top,axis=1)
    moved = np.flatnonzero((nodes["xyz"][fi]!=top).any(axis=1))
    print("front rim",len(rim),"rebound",len(moved),"max shift",shift.max())
    assert np.isin(moved,rim).all() and shift.max()<=1.e-4
    assert "NATIVE3D_LOCAL_BL param_refresh_ok" in (path/"run.log").read_text()
    by_key = {tuple(sorted(face)):k for k,face in enumerate(ids[faces])}
    assert len(by_key)==len(faces)
    ratios = np.full(nw,np.nan)
    candidate = cells[np.count_nonzero(np.isin(cells["v"],ids),axis=1)>=3]
    for tet in candidate:
        vertices = tet["v"]
        for k in range(4):
            tri = tuple(sorted(vertices[i] for i in range(4) if k!=i))
            f = by_key.get(tri)
            if f is None:
                continue
            assert np.isnan(ratios[f]) and (tet["mask"] & (1<<k))
            p,q,r = xyz[faces[f]]
            normal = np.cross(q-p,r-p)
            apex = nodes["xyz"][np.searchsorted(nodes["id"],vertices[k])]
            ratios[f] = abs(np.dot(apex-p,normal))/np.linalg.norm(normal)/c["h0"][faces[f]].mean()
    stats("H9 ratios",ratios)
    assert np.all(np.abs(ratios-1)<=.1)
    sizes = {}
    for r in range(6):
        for line in (path/f"sizes-{r}.csv").read_text().splitlines():
            key,size = line.split(",")
            assert sizes.setdefault(int(key),float(size))==float(size)
    front = np.array([sizes[i] for i in c["front"]])
    last = c["h0"]*np.power(c["growth"],c["layers"]-1)
    assert np.all(front<=np.maximum(5e-4,2*last)*(1+1e-14))
    stats("transition size",front)
    print("transition minimum active",sum(last<=2.5e-4),"reduced by gradation",sum(front<np.maximum(5e-4,2*last)*(1-1e-14)))
    return len(cells)


def audit(root, old, disk, mode):
    history = []
    path = root/mode
    print(mode)
    log = (path/"stages.log").read_text()
    assert f"HEIGHT_ENTRY variable={int(mode!='fixed')} existing={int(mode=='second')}" in log
    assert "h9_passed=1" in log and "h9_failed=0" in log
    bl = dict(re.findall(r"(\w+)=([\d.e+-]+)",log))
    if mode=="second":
        assert "BL15C_C2 " in log and "base_source=disk" in log
        rows = re.findall(r"REPLAY_INPUT rank=(\d+) owned=(\d+) xyz=0 fields=0",log)
        assert sorted(int(k) for k,n in rows)==list(range(6)) and sum(int(n) for k,n in rows)==381068
        ref = dict(re.findall(r"(\w+)=([\d.e+-]+)",(disk/"stages.log").read_text()))
        for key in "wing_pts_after layers bl_tets exact_bl_pts h8_splits h8_collapses h8_swaps h8_moves h9_faces proj_p1 proj_fb proj_col".split():
            if bl[key]!=ref[key]:
                history.append((mode,key,ref[key],bl[key]))
    else:
        assert "CAD4A_PREBL_LOADED " in log
    peak = []
    summary = {}
    elapsed = []
    for line in (path/"run.log").read_text().splitlines():
        if line.startswith("NATIVE3D rank="):
            row = dict(re.findall(r"(\w+)=([\d.e+-]+)",line))
            summary[int(row["rank"])]=int(row["process_peak_rss"])
            peak.append(int(row["job_peak_rss"]))
            elapsed.append(float(row["total"]))
    assert len(peak)==6 and set(summary)==set(range(6)) and all(x==sum(summary.values()) for x in peak)
    print("reported peak bytes",peak[0],"observed at H9",bl["peak"],"rank max seconds",max(elapsed))
    assert peak[0]<=19073*(1<<20) and max(elapsed)<=5400
    c = np.genfromtxt(path/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    xyz = np.column_stack([c[k] for k in "xyz"])
    top = np.column_stack([c["top_"+k] for k in "xyz"])
    faces = np.loadtxt(path/"triangles.csv",dtype=int,delimiter=",")
    assert len(c)==int(bl["wing_pts_after"]) and len(faces)==int(bl["h9_faces"]) and faces.min()==0 and faces.max()==len(c)-1
    assert int(c["layers"].sum())+len(c)==int(bl["exact_bl_pts"])
    check_heights(c,xyz,faces,path)
    count = check_mesh(c,xyz,top,faces,path)
    growth((path/"growth.txt").read_text().splitlines(),len(c),int(bl["layers"]),int(bl["exact_bl_pts"]))
    ext = exterior(path/f"exterior-{r}.txt" for r in range(6))
    assert count==ext["final"]+int(bl["bl_tets"])
    if mode=="equivalent":
        for name in ["after_h9.bin","growth.txt","triangles.csv"]+[f"{label}-{r}.{suffix}" for label,suffix in (("sizes","csv"),("exterior","txt")) for r in range(6)]:
            assert filecmp.cmp(root/"fixed"/name,path/name,shallow=False), name
    if mode=="field":
        ref = np.loadtxt(old/"front-xyz.txt")
        assert np.array_equal(ref[:,0],c["front"]) and np.array_equal(ref[:,1:4],top)
        for name in ["growth.txt"]+[f"exterior-{i}.txt" for i in range(6)]:
            if not filecmp.cmp(old/name,path/name,shallow=False):
                a, b = (f.read_text().splitlines() for f in (old/name,path/name))
                history.append((mode,name,next((x,y) for x,y in zip(a,b) if x!=y)))
    print("checked",len(c),"columns",len(faces),"H9 faces",count,"tetrahedra")

    return history


if __name__ == "__main__":
    args = list(map(Path, sys.argv[1:]))
    history = [row for mode in ("fixed","equivalent","field","second") for row in audit(*args,mode)]
    print("Completed height checks. Comparing against previous binaries.")
    for row in history:
        print("Historical mismatch",*row)
    assert not history, "Historical identity failed"
