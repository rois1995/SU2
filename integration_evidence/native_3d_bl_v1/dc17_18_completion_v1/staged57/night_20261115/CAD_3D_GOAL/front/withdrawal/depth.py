"""Map the shorter and longer CRM-HL columns to incident wall panels, using the signed paired replay."""
from pathlib import Path
import csv
import subprocess
import numpy as np
import sys

assert __debug__
root=Path(sys.argv[1])
out=Path(sys.argv[2])
subprocess.run(['sha256sum','--quiet','-c','trace.sha256'],cwd=root,check=True)
base=root/'crm-control'
trial=root/'crm-trial'
for name in ['markers','triangles','panels']:
    assert (base/(name+'.csv')).read_bytes()==(trial/(name+'.csv')).read_bytes()
markers=[line.split(',')[0] for line in (base/'markers.csv').read_text().splitlines()]
columns=np.loadtxt(root/'columns.csv',delimiter=',',skiprows=1)
assert len(columns)==83190 and np.isfinite(columns).all()
faces=np.loadtxt(base/'triangles.csv',delimiter=',',dtype=int)
panel=np.loadtxt(base/'panels.csv',dtype=int)
assert faces.shape==(len(panel),3) and np.min(faces)>=0 and np.max(faces)<len(columns)
p=columns[:,2:5]
cap=columns[:,12]
a,b,c=p[faces].transpose(1,0,2)
area=np.linalg.norm(np.cross(b-a,c-a),axis=1)*.5
weight=np.stack([np.bincount(faces.ravel(),np.repeat(area*(panel==i)/3,3),minlength=len(columns)) for i in range(len(markers))],axis=1)
assert np.all(weight.sum(1)>0) and np.isclose(weight.sum(),area.sum())
old,new=[np.loadtxt(d/'stopping-1.csv',delimiter=',',skiprows=1) for d in (base,trial)]
assert old.shape==new.shape==(len(columns),3) and np.array_equal(old[:,2],new[:,2])
delta=new[:,1]-old[:,1]
regions={}
def components(selected):
    parents={v:v for v in np.flatnonzero(selected)}
    def root(v):
        while parents[v]!=v:
            v=parents[v]
        return v
    for face in faces[selected[faces].sum(axis=1)>1]:
        ids=sorted({root(v) for v in face if selected[v]})
        for v in ids[1:]:
            parents[v]=ids[0]
    return {i:root(i) for i in parents}

with (out/'area.csv').open('w') as f:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow(['kind','marker','count','area','delta_volume','min_before','min_after','min_delta','max_delta','components','largest'])
    for label,selected in [('shorter',delta<0),('longer',delta>0),('below50',new[:,1]<cap*.5),('new_below50',(new[:,1]<cap*.5)&(old[:,1]>=cap*.5))]:
        joined=components(selected)
        if label in ('shorter','longer'):regions.update(joined)
        for mk,w in [('total',weight.sum(1)),*zip(markers,weight.T)]:
            v=np.flatnonzero(selected & (w>0))
            if not len(v):continue
            groups,size=np.unique([joined[i] for i in v],return_counts=True)
            writer.writerow([label,mk,len(v),w[v].sum(),w[v]@delta[v],min(old[v,1]/cap[v]),min(new[v,1]/cap[v]),
                             min(delta[v]),max(delta[v]),len(groups),max(size)])
with (out/'changed.csv').open('w') as f:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow(['column','component','x','y','z','markers','before','after','old_T','new_T','cap','area','delta_volume'])
    for i in sorted(regions,key=delta.__getitem__):
        names='+'.join(markers[j] for j in np.flatnonzero(weight[i]))
        w=weight[i].sum()
        writer.writerow([i,regions[i],*p[i],names,int(old[i,0]),int(new[i,0]),old[i,1],new[i,1],cap[i],w,w*delta[i]])
assert len(regions)==188 and np.sum(delta<0)==33
assert np.isclose(weight.sum(1)@delta,926.8384375166561-512.2847843249651)
print('CRM-HL checked',len(regions),'changed;',np.sum((old[:,0]==1)&(new[:,0]!=1)),'new early stops')
