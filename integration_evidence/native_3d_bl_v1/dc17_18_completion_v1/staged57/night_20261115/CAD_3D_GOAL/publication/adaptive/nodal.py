"""Measure saved SU2 fields on the support of failed cells and adjacent nodes."""
import csv
import hashlib
import os
from pathlib import Path
import re
import struct
import sys
import numpy as np
from scipy.spatial import cKDTree

assert __debug__
root=Path(sys.argv[1]).resolve()
event=int(sys.argv[2])
output=Path.cwd()/f'{root.name}-{event}-nodal.csv'
os.chdir(root)
sys.path.insert(0,str(root))

def signed(name,manifest='results.sha256'):
    path=Path(name)
    h=hashlib.sha256()
    with path.open('rb') as f:
        for buf in iter(lambda:f.read(2**20),b''):
            h.update(buf)
    assert h.hexdigest()+'  '+name in Path(manifest).read_text().splitlines(),name
    return path

for name in ['capcheck.py','regions.py','results.sha256','checks.sha256']:
    signed(name,'receipt.list')
from capcheck import read_vtu,volumes
from regions import read,near_diagonal
for rank in range(6):
    for key,ext in [('failed','bin'),('census','csv'),('outer-after','csv')]:
        path=signed(f'{key}-{event}-{rank}.{ext}')
        alias='outer-after-1' if key=='outer-after' else key
        assert path.samefile(f'quality-{event}/{alias}-{rank}.{ext}')
signed(f"quality-{event}/analysis.sha256","checks.sha256")
os.chdir(f'quality-{event}')
d,_,_=read()
os.chdir(root)

def volume(path):
    xyz,fields,precision=read_vtu(path)
    assert precision=='Float64'
    data=path.read_bytes()
    end=data.index(b'<AppendedData')
    start=data.index(b'_',end)+1
    tag,=re.findall(rb'<DataArray type="Int32" Name="connectivity" [^>]+offset="(\d+)"',data[:end])
    offset=start+int(tag)
    ne=int(re.search(rb'NumberOfCells="(\d+)"',data[:end])[1])
    assert struct.unpack_from('<Q',data,offset)==(16*ne,)
    cells=np.frombuffer(data,'<i4',count=4*ne,offset=offset+8).reshape(-1,4)
    assert cells.min()==0 and cells.max()==len(xyz)-1
    size=np.zeros(len(xyz))
    for block in np.array_split(cells,1+len(cells)//200000):
        v=np.abs(volumes(xyz,block,3))
        assert np.all(v>0)
        size+=np.bincount(block.ravel(),np.repeat(v/4,4),minlength=len(xyz))
    assert np.all(size>0)
    # Match the protected and exterior vertex IDs before compacting to the VTK ordering.
    ids,first,where=np.unique(d['v'].ravel(),return_index=True,return_inverse=True)
    pos=d['p'].reshape(-1,3)
    distance,nodes=cKDTree(xyz).query(pos[first])
    assert distance.max()==0 and len(np.unique(nodes))==len(ids), (distance.max(),len(ids))
    mapped=nodes[where].reshape(-1,4)
    assert np.array_equal(xyz[mapped],d['p'])
    assert np.allclose(np.abs(volumes(xyz,mapped,3)),d['vol'],atol=0,rtol=1.e-7)
    values={'dual_volume':size,'Mach':fields['Mach']}
    for field in ['Density','Energy','Nu_Tilde']:
        x=np.abs(fields['Residual_'+field])
        assert x.max()>0
        values[field]=x
        values[field+'_per_volume']=x/size
    return cells,mapped,values

def surface(path):
    labels=next(csv.reader(path.open()))
    names=['x','y','z','Y_Plus','Pressure_Coefficient']+['Skin_Friction_Coefficient_'+v for v in 'xyz']
    data=np.loadtxt(path,skiprows=1,usecols=[labels.index(k) for k in names],delimiter=',')
    points=np.loadtxt(signed(f'columns-{event}.csv'),skiprows=1,usecols=[2,3,4],delimiter=',')
    panels=np.loadtxt(signed(f'triangles-{event}.csv'),delimiter=',',dtype=int)
    dist,index=cKDTree(data[:,:3]).query(points)
    assert np.array_equal(np.sort(index),np.arange(len(data))) and dist.max()<1.e-9,dist.max()
    assert np.array_equal(np.unique(panels),np.arange(len(data)))
    values={'y_plus':data[index,3],'abs_Cp':np.abs(data[index,4]),'Cf':np.linalg.norm(data[index,5:8],axis=1)}
    print('wall nodes',len(data),'maximum CSV distance',dist.max())
    assert d['panel'].max()<len(panels)
    return panels,panels[d['panel']],values

def group(rows,selected,n):
    yes=np.zeros(n,bool)
    yes[rows[selected]]=True
    return yes

def stats(label,rows,cells,values,w):
    n=len(next(iter(values.values())))
    assert all(len(v)==n and np.isfinite(v).all() for v in values.values())
    r=np.minimum(d['q']/.2,d['J']/.05)
    length=d['L'].max(axis=1)
    all_bad=group(rows,np.ones(len(d),bool),n)
    soft=near_diagonal(d)
    hard=group(rows,~soft,n)
    groups={'strict':all_bad,'mild_diag_only':all_bad&~hard}
    masks={'shape_lt25':r<.25,'shape_25_90':(r>=.25)&(r<.9),'shape_90_100':(r>=.9)&(r<1),
           'L_only_le19':(r>=1)&(length<=1.9),'L_only_gt19':(r>=1)&(length>1.9),'L_gt4':length>4,
           'BL1':d['k']==1,'BL21+':d['k']>20,'partial':d['partial']!=0,'BLend':(d['k']>0)&(d['skin']!=0),
           'transition':(d['k']==0)&(d['skin']!=0),'exterior':(d['k']==0)&(d['skin']==0)}
    groups.update((k,group(rows,m,n)) for k,m in masks.items())
    print(label,n,'affected',all_bad.sum(),'other',(~all_bad).sum())
    assert np.array_equal(groups['strict'],np.logical_or.reduce([groups[k] for k in list(masks)[:5]]))
    assert not (groups['mild_diag_only']&hard).any()
    for name,hit in groups.items():
        around=group(cells,hit[cells].any(axis=1),n)&~hit
        for scope,m in [('support',hit),('adjacent',around),('adjacent_clear',around&~all_bad)]:
            if not m.any():continue
            for key,x in values.items():
                sample=x[m]
                w.writerow([label,event,name,scope,n,len(sample),key,*np.percentile(sample,[50,95,99,100]),
                            np.linalg.norm(sample)/np.sqrt(len(sample)),np.linalg.norm(sample)/np.linalg.norm(x) if x.any() else 0])

with output.open('w') as stream:
    writer=csv.writer(stream,lineterminator='\n')
    writer.writerow('support event group sample total nodes field p50 p95 p99 max rms norm_fraction'.split())
    if f'flow_adap_{event:05}.vtu' in Path('results.sha256').read_text():
        cells,rows,values=volume(signed(f'flow_adap_{event:05}.vtu'))
        stats('volume',rows,cells,values,writer)
    else:
        d=d[d['k']!=0]
        cells,rows,values=surface(signed(f'surface_adap_{event:05}.csv'))
        stats('parent_wall',rows,cells,values,writer)

from foot import study
study(event,d,signed,output.with_name(f'{root.name}-{event}-foot.csv'))
