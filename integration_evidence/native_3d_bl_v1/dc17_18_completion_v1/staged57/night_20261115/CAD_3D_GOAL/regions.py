"""Group the unchanged HLPW5 certificate witnesses by support, triangle and connected wall region."""
from collections import Counter, defaultdict
import csv
import hashlib
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import numpy as np

h = Path(__file__).resolve().parent.parent / "HLPW5_CAD8"
sys.path.insert(0,str(h))
from stars import sidecar

base, trace, out = map(Path, sys.argv[1:])
assert __debug__
markers = ["Fuselage","WingLower","WingUpper","WingTEIB","WingTEOB","WingTip"]
tols = np.array([.05,.02,.02,.005,.005,.01])
out.mkdir(exist_ok=True)
manifests=[(trace,"results.sha256")]
if base!=trace:
    manifests.append((base,"outputs.sha256"))
for path,manifest in manifests:
    with (path/manifest).open() as f:
        for line in f:
            digest, name = line.split()
            with (path/name).open("rb") as stream:
                sha=hashlib.sha256()
                for block in iter(lambda: stream.read(1<<20),b""):
                    sha.update(block)
            assert sha.hexdigest()==digest, name


def rank_data(family):
    lines=[]
    for rank in range(6):
        with (trace/f"{family}-{rank}.csv").open() as stream:
            for row in csv.reader(stream):
                assert int(row[0])%6==rank
                lines.append(row)
    data=np.array(lines,dtype=float)
    return data[np.argsort(data[:,0],kind="stable")]


def coords(path, name):
    n, nodes, cells=sidecar(base/name)
    table=np.loadtxt(path,skiprows=1,delimiter=",")
    assert len(table)==n and np.array_equal(table[:,0],np.arange(n))
    ids=table[:,1:4].astype(np.uint64)
    idx=np.searchsorted(nodes["id"],ids)
    xyz=table[:,4:13].reshape(-1,3,3)
    assert np.array_equal(nodes["id"][idx],ids) and np.array_equal(nodes["xyz"][idx],xyz)
    m=table[:,13].astype(int)
    assert m.min()>=0 and np.array_equal(table[:,14],tols[m])
    return cells,ids,xyz,m


def quantile(x):
    return "/".join("%.5g"%v for v in np.percentile(x,[50,95,100]))


def chord_scale():
    _,ids,x,m=coords(trace/"initial.csv","input.bin")
    data=rank_data("coarse")
    assert np.array_equal(data[:,0],np.arange(len(ids)))
    print("Initial midpoint error in units of local HAUSD. Counts include both incident faces.")
    for j,marker in enumerate(markers):
        error=data[m==j,5]/tols[j]
        print(marker, len(error), "p50/p95/max",quantile(error), "above 16/4/1",*(sum(error>k) for k in (16,4,1)))


if base!=trace:
    chord_scale()
cells,ids,xyz,m=coords(base/"prebl.csv","prebl.bin")
forward=rank_data("witness")
reverse=rank_data("inverse")
summary=re.search(r"^PREBL_HAUSDORFF_CERT verdict=(\w+) (.*)$",(base/"run.log").read_text(),re.M)
assert summary[1]=="VIOLATED"
fields=dict(re.findall(r"(\w+)=([\d.e+-]+)",summary[2]))
assert len(np.unique(forward[:,0]))==len(forward)==int(fields["m2s_fail"])
assert len(reverse)==int(fields["s2m_fail"])
assert forward[:,3].max()==float(fields["m2s_max"])
# cad_to_mesh_max includes ref_deflection, while the violation list contains measured samples only.
if (trace/"measure.log").exists():
    replay=re.search(r"^coarse=0 triangles=(\d+) m2s=(\d+) max=([\d.e+-]+) s2m=(\d+) max=([\d.e+-]+) missing=(\d+) open_m=(\d+) open_s=(\d+) exhausted=(\d+)",(trace/"measure.log").read_text(),re.M)
    assert [float(v) for v in replay.groups()]==[len(xyz),len(forward),forward[:,3].max(),len(reverse),
           float(fields["s2m_max"]),0,int(fields["m2s_unproven"]),int(fields["s2m_unproven"]),int(fields["depth_exh"])]
else:
    assert reverse[:,2].max()==float(fields["s2m_sampled_max"])
    assert float(fields["s2m_max"])==float(fields["s2m_sampled_max"])+float(fields["ref_deflection"])
assert 0<reverse[:,2].max()<=float(fields["s2m_max"])
print("Inverse printed maximum, measured maximum, inferred reference deflection",fields["s2m_max"],reverse[:,2].max(),float(fields["s2m_max"])-reverse[:,2].max())
assert reverse[:,6].min()>=0 and reverse[:,6].max()<len(xyz)
print("Reproduced forward/reverse",len(forward),len(reverse),"maxima in",forward[:,3].max(),reverse[:,2].max())
coverage=[]
for rank in range(6):
    rows=np.loadtxt(trace/f"coverage_file-{rank}.csv",delimiter=",",dtype=int,ndmin=2)
    assert np.all(rows[:,0]%6==rank)
    rows[1:,2:]=np.diff(rows[:,2:],axis=0)
    coverage.extend(rows)
coverage=np.array(coverage)
assert len(np.unique(coverage[:,0]))==len(coverage)==int(fields["faces_cov"])
assert np.array_equal(coverage.sum(axis=0)[2:5],[len(reverse),int(fields["depth_exh"]),int(fields["s2m_unproven"])])
np.savetxt(out/"coverage.csv",coverage[np.argsort(coverage[:,0])],delimiter=",",fmt="%d",
           header="support,samples,exceeding,exhausted,unproven,exceptions",comments="")

# Preserve the existing exact child-volume check. Supply its original 13 columns.
with tempfile.TemporaryDirectory() as work:
    tmp=Path(work)
    for i in range(6):
        with (trace/f"witness-{i}.csv").open() as source, (tmp/f"witness-{i}.csv").open("w") as dest:
            for row in csv.reader(source):
                assert len(row)==17
                print(",".join(row[:13]),file=dest)
    result=subprocess.run([sys.executable,str(h/"stars.py"),work,str(base/"prebl.csv"),str(base/"prebl.bin"),
                           str(len(forward))],check=True,text=True,capture_output=True)
    (out/"stars.csv").write_bytes((tmp/"stars.csv").read_bytes())
    print(*result.stdout.splitlines()[-2:],sep="\n")

recorded=defaultdict(Counter)
for hit in re.finditer(r"NATIVE3D_CAD_MA_SEVERE rank=\d+ edge=\((\d+),(\d+)\) fid=(\d+) star=(\d+) err=[^ ]+ tol=[^ ]+ reason=(\w+)",(base/"run.log").read_text()):
    recorded[tuple(sorted(map(int,hit.groups()[:2])))][hit[5]]+=1
stars={}
with (out/"stars.csv").open() as stream:
    for row in csv.DictReader(stream):
        edge=(int(row["a"]),int(row["b"]))
        idx=np.searchsorted(cells["id"],list(map(int,row["cells"].split())))
        assert np.array_equal(cells["id"][idx],list(map(int,row["cells"].split())))
        stars[edge]=(len(set(cells["owner"][idx])),int(row["bad_children"]),float(row["normal_deg"]))
print("Star owners / nonpositive proposed child", sorted(Counter((a,b>0) for a,b,_ in stars.values()).items()))
print("Multi-apex log matches by persistent edge ID",sum(e in recorded for e in stars),"of",len(stars))
u,v,w=xyz.transpose(1,0,2)
normal=np.cross(v-u,w-u)
area=.5*np.linalg.norm(normal,axis=1)
assert np.all(area>0)
normal/=2*area[:,None]
scale=np.linalg.norm(xyz-np.roll(xyz,1,axis=1),axis=2).max(axis=1)
bad=set(map(int,forward[:,0])) | set(map(int,reverse[:,6]))
by_vertex=defaultdict(set)
edges=defaultdict(list)
for i in bad:
    for a,b in zip(ids[i],np.roll(ids[i],1)):
        by_vertex[a].add(i)
        edges[tuple(sorted((a,b)))]=[]
selected=np.flatnonzero(np.isin(ids,list(by_vertex)).sum(axis=1)>=2)
for i in selected:
    for a,b in zip(ids[i],np.roll(ids[i],1)):
        key=tuple(sorted((a,b)))
        if key in edges:
            edges[key].append(i)
dihedral=defaultdict(float)
for e,adj in edges.items():
    assert 1<=len(adj)<=2
    if len(adj)==2:
        i,j=adj
        angle=np.degrees(np.arccos(np.clip(normal[i]@normal[j],-1,1)))
        for k in adj:
            dihedral[k]=max(dihedral[k],angle)

groups={}
unused=bad.copy()
while unused:
    seed=min(unused)
    todo=[seed]
    while todo:
        i=todo.pop()
        if i not in unused:
            continue
        unused.remove(i)
        groups[i]=seed
        for a in ids[i]:
            todo.extend(by_vertex[a] & unused)

records=[]
for sense,rows in (("M2S",forward),("S2M",reverse)):
    for row in rows:
        prior=bad_child=owners=cad_normal=separation=projection=""
        if sense=="M2S":
            i,face,sample=map(int,row[:3])
            d,t=row[3],tols[m[i]]
            kind="vertex" if row[4]>t else "chord" if row[5]>t else "interior"
            q=row[7:10]
            if 4<=sample<=6:
                e=tuple(sorted((ids[i,sample-4],ids[i,(sample-3)%3])))
                owners,bad_child,_=stars[e]
                prior=" ".join(sorted(recorded[e]))
            projection="face" if row[13]==0 else "edge"
            direction=row[10:13]-q
            assert np.isclose(np.linalg.norm(direction),d,rtol=1e-10,atol=1e-12)
            separation=np.degrees(np.arccos(np.clip(abs(normal[i]@direction)/np.linalg.norm(direction),0,1)))
            if row[13]==0 and np.linalg.norm(row[14:])>.5:
                cad_normal=np.degrees(np.arccos(np.clip(abs(normal[i]@row[14:])/np.linalg.norm(row[14:]),0,1)))
        else:
            face,i=int(row[0]),int(row[6])
            t,d=row[1:3]
            q=row[3:6]
            kind="inverse"
        assert d>t
        records.append([sense,groups[i],i,markers[m[i]],face,kind,d,t,d/t,d/scale[i],area[i],dihedral[i],
                        cad_normal,owners,bad_child,prior,*q,separation,projection])
with (out/"locations.csv").open("w") as stream:
    writer=csv.writer(stream,lineterminator="\n")
    writer.writerow("direction region tri nearest_marker support class inches tol ratio error_over_longest area_in2 max_dihedral_deg normal_axis_deg owners nonpositive_children logged_multi_apex x y z separation_axis_deg projection".split())
    writer.writerows(records)
print("Connected regions",len(set(groups.values())),"unique implicated triangles",len(bad),"area in2",area[sorted(bad)].sum())
with (out/"regions.csv").open("w") as stream:
    writer=csv.writer(stream,lineterminator="\n")
    writer.writerow("direction region nearest_marker support class samples triangles area_in2 max_in ratio_p50_p95_max scale_p50_p95_max max_dihedral_deg max_normal_axis_deg x_min x_max min_abs_y max_abs_y z_min z_max max_separation_axis_deg unique_samples".split())
    by=defaultdict(list)
    for r in records:
        by[(*r[:2],*r[3:6])].append(r)
    for key,rows in sorted(by.items()):
        selected=sorted(set(r[2] for r in rows))
        x,y,z=xyz[selected].reshape(-1,3).T
        writer.writerow([*key,len(rows),len(selected),area[selected].sum(),max(r[6] for r in rows),
                         quantile([r[8] for r in rows]),quantile([r[9] for r in rows]),max(r[11] for r in rows),
                         max((r[12] for r in rows if r[12]!=""),default=""),x.min(),x.max(),abs(y).min(),abs(y).max(),z.min(),z.max(),
                         max((r[-2] for r in rows if r[-2]!=""),default=""),len({tuple(r[16:19]) for r in rows})])
for sense in ("M2S","S2M"):
    for marker in markers:
        rows=[r for r in records if r[0]==sense and r[3]==marker]
        if rows:
            selected=sorted(set(r[2] for r in rows))
            print(sense,marker,dict(Counter(r[5] for r in rows)),"triangles",len(selected),"area",area[selected].sum(),
                  "max_in",max(r[6] for r in rows),"ratio",quantile([r[8] for r in rows]),
                  "max_dihedral",max(r[11] for r in rows),"over_90",sum(dihedral[i]>90 for i in selected))
