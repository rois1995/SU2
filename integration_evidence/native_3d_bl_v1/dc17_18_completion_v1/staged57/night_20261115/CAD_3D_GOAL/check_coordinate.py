"""Measure both sides of the actual first M6 event from the frozen snapshots, before transfer."""
from pathlib import Path
import hashlib
import re
import numpy as np
from stars import sidecar
from cad9.check_h8 import growth, exterior
from audit_heights import check_heights, check_mesh
from volume import audit

assert __debug__
path = Path("first")
log = (path/"run.log").read_text()


def read_tag(tag):
    line, = [l for l in log.splitlines() if l.startswith(tag)]
    print(line)
    return dict(re.findall(r"(\w+)=([^\s]+)",line))


assert "HEIGHT_ENTRY variable=1 existing=0" in log and "CAD4A_PREBL_SAVED ok=1" in log
assert "Mesh replaced in " not in log and "CAD4A_PREBL_LOADED " not in log
bl = read_tag("NATIVE3D_LOCAL_BL stage=")
cert = read_tag("CAD3E_HAUSDORFF_CERT ")
assert bl["h9_passed"]=="1" and bl["h9_failed"]=="0" and bl["h9_faces"]==cert["m2s_tris"]
assert float(cert["tol"])==1.e-4 and cert["faces_cov"]=="8/8"
if cert["passed"]=="1":
    assert cert["verdict"]=="PASSED" and "Stopped at the recorded projection and CAD audit." in log
    assert float(cert["m2s_max"])<=1.e-4 and float(cert["s2m_sampled_max"])<=1.e-4
    assert all(int(cert[key])==0 for key in ["m2s_fail","s2m_fail","m2s_unproven","s2m_unproven","occt_exc","depth_exh","failed_proj"])
else:
    assert cert["verdict"]!="PASSED"
    print("FAILED geometry")
records = [dict(re.findall(r"(\w+)=([^\s]+)",line)) for line in log.splitlines() if line.startswith("NATIVE3D rank=")]
assert sorted(int(r["rank"]) for r in records)==list(range(6))
peak = sum(int(r["process_peak_rss"]) for r in records)
elapsed = list(float(r["total"]) for r in records)
print("Peak sum bytes",peak,"elapsed max and sum",max(elapsed),sum(elapsed))
assert all(int(r["job_peak_rss"])==peak for r in records) and peak<=19073*(1<<20) and max(elapsed)<=5400

c = np.genfromtxt(path/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
xyz = np.column_stack([c[k] for k in "xyz"])
top = np.column_stack([c["top_"+k] for k in "xyz"])
tri = np.loadtxt(path/"triangles.csv",dtype=int,delimiter=",")
assert len(c)==int(bl["wing_pts_after"]) and len(tri)==int(bl["h9_faces"])
assert tri.min()==0 and tri.max()==len(c)-1 and int(c["layers"].sum())+len(c)==int(bl["exact_bl_pts"])
check_heights(c,xyz,tri,path)
count = check_mesh(c,xyz,top,tri,path)
growth((path/"growth.txt").read_text().splitlines(),len(c),int(bl["layers"]),int(bl["exact_bl_pts"]))
ext = exterior(path/f"exterior-{r}.txt" for r in range(6))
assert count==ext["final"]+int(bl["bl_tets"])
print("Post H9 points and cells",len(sidecar(path/"after_h9.bin")[1]),count)
expected = np.zeros(6,dtype=int)
for r in range(6):
    for line in (path/f"exterior-{r}.txt").read_text().splitlines():
        if line.startswith("exterior before "):
            size,q,j,s,l,b = map(int,line.split()[3:9])
            expected += [size,q,j,s,l,s+l-b]
assert np.array_equal(audit(path/"front-outer.bin"),expected)
nw,base,original = sidecar(path/"prebl.bin")
_,nodes,cells = sidecar(path/"front-protected.bin")
_,exterior,outer = sidecar(path/"front-outer.bin")
assert nw==len(tri) and len(outer)==len(original) and len(cells)==int(bl["bl_tets"])
assert np.array_equal(np.loadtxt(path/"front-wall.txt",dtype="u8"),c["front"][tri])
contact = np.unique(np.sort(c["front"][tri],axis=1),axis=0)
assert len(contact)==nw
for points,part in ((nodes,cells),(exterior,outer)):
    front = np.searchsorted(points["id"],c["front"])
    assert np.array_equal(points["id"][front],c["front"])
    assert np.array_equal(points["xyz"][front],top)
    incident = np.isin(part["v"],c["front"]).sum(axis=1)
    tet = part["v"][incident>=3]
    rows = np.concatenate([tet[:,np.arange(4)!=k] for k in range(4)])
    face,multiplicity = np.unique(np.sort(rows[np.isin(rows,c["front"]).all(axis=1)],axis=1),axis=0,return_counts=True)
    assert multiplicity.max()<=2 and np.array_equal(face[multiplicity==1],contact)
skin = np.searchsorted(exterior["id"],c["front"])
inner = np.searchsorted(nodes["id"],c["front"])
assert np.array_equal(exterior["metric"][skin],nodes["metric"][inner])
print("Two-sided interface faces",len(contact),"nodes",len(skin))

# Reuse the exact subdivision enumeration of 689559 on this mesh with its own accounting.
code = Path("plan_layers.py").read_bytes()
assert hashlib.sha256(code).hexdigest()=="a40e51dcebfcb51328970bc8da2b78a68c3041f9d985bf1d350005896a06d38c"
code = code.decode()
part = code[code.index("x = np.column_stack"):code.index("_,exterior,_ =")]
part += code[code.index("transition = exterior"):code.index("assert added==")]
part += "assert end.min()>=1 and added>=0 and 3*added+end[tri].sum()==len(cells)\n"
part += code[code.index('assert np.array_equal(nodes["id"][:n]'):code.index("assert tuple(control)")]
part += "assert control[0]==0 and control[4]==added and summary[0,4]==added\n"
part += code[code.index('print("ID, shared and independent"'):]
assert part.count("len(pairs)==24308")==1
part = part.replace("len(pairs)==24308","count.sum()==3*len(tri)")
from itertools import permutations
from stars import vol6
from volume import measures
exec(compile(part,"plan_layers_actual.py","exec"))
if summary[0,1] or expected[-1]:
    print("Unresolved quality on saved H7 band or layers",expected[-1],summary[0,1])
