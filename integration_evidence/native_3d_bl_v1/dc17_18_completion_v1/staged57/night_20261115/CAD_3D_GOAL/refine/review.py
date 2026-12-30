"""Independently verify replacements, metric, ownership, orientation and shared topology."""
from band import parent, flags, statistics, boundary, unique_key, measures
from itertools import combinations
from pathlib import Path
import numpy as np
import ctypes
import csv
import time

assert __debug__
data=np.memmap('band.bin',mode='r',dtype=parent)
source=np.memmap('source.bin',mode='r',dtype='<u8')
assert len(data)==len(source)
start=time.monotonic()
lib=ctypes.CDLL('../rows.so')
import sys
assert sys.argv[1:] in ([],["control"])
if sys.argv[1:]: lib.improve=lib.control
lib.improve.argtypes=[ctypes.c_void_p,ctypes.c_uint64]
lib.improve.restype=ctypes.c_int
assert lib.improve(data.ctypes.data,len(data))==0
print("solver seconds",time.monotonic()-start)
knots=np.fromfile('knots.bin',dtype=[('id','<u8'),('edges','<u8',2),('t','<f8')])
child=np.fromfile('new.bin',dtype='<u8').reshape(-1,6)
assert len(knots) and len(child)
assert (knots['id']>=2**63).all() and (knots['edges'][:,0]<knots['edges'][:,1]).all()
assert ((knots['t']>0)&(knots['t']<1)).all()
assert np.all(child[:,0]<len(data)) and np.all(child[1:,0]>=child[:-1,0])
base=child[:,0].astype(int)
retired=np.unique(base)
seams=child[:,1:5]
added=seams>=2**63
assert np.array_equal(np.unique(seams[added]),knots['id'])
assert np.all(data['layer'][retired]!=1)
old_boundary=boundary(data['v'][retired])
new_boundary=boundary(seams)
assert all(np.array_equal(a,b) for a,b in zip(old_boundary,new_boundary)),'Incomplete edge star'
print('oriented cavity faces',len(old_boundary[0]))
bl,outer,limits,count=np.loadtxt('baseline.txt',dtype=np.int64)
ext=data['layer'][base]==0
before=data['owner'][retired[data['layer'][retired]==0]]
counts=count+np.bincount(data['owner'][base[ext]].astype(int),minlength=6)-np.bincount(before.astype(int),minlength=6)
assert np.all(counts<=limits)
print('exterior per rank',counts,'limits',limits)
def euclidean(x):
    norm=lambda z:np.linalg.norm(z,axis=1)
    longest=np.maximum.reduce([norm(x[:,i]-x[:,j]) for i,j in combinations(range(4),2)])
    area=np.maximum.reduce([norm(np.cross(x[:,i]-x[:,k],x[:,j]-x[:,k])) for i,j,k in combinations(range(4),3)])
    return np.linalg.det(x[:,1:]-x[:,:1])/(longest*area)

results=[]
volumes=[]
for i in range(0,len(child),30000):
    block=slice(i,i+30000)
    p=data[base[block]]
    ids=seams[block]
    u,v=np.nonzero(added[block])
    mid=knots[unique_key(knots['id'],ids[u,v])]
    ends=np.repeat(ids[:,:,None],2,axis=2)
    ends[u,v]=mid['edges']
    match=ends[:,:,:,None]==p['v'][:,None,None,:]
    assert np.all(match.sum(axis=-1)==1)
    local=match.argmax(axis=-1)
    a,b=np.sort(local[u,v],axis=1).T
    for bit,(i0,i1) in enumerate(combinations(range(4),2)):
        indices=u[(a==i0)&(b==i1)]
        assert np.all((p['fixed'][indices]&(1<<bit))==0)
        assert np.all((p['terminal'][indices]&((1<<i0)|(1<<i1)))!=0)
    weights=np.zeros(ids.shape)
    weights[u,v]=mid['t']
    def mixed(f):
        l,r=p[f][np.arange(len(p))[:,None,None],local].transpose(2,0,1,3)
        return l*(1-weights[:,:,None])+r*weights[:,:,None]
    x=mixed('x')
    vol=np.linalg.det(x[:,1:]-x[:,:1])
    assert np.all(vol>0)
    volumes.append(vol)
    result=measures(x,mixed('m'))
    assert np.array_equal(flags(result),child[block,5])
    use=ext[block]
    if np.any(use):
        assert np.all(euclidean(x[use])>=np.minimum(1/(50*5),euclidean(p['x'][use]))-1.e-13)
    results.append(result)
results=np.concatenate(results)
pieces=np.searchsorted(base,retired)
p=data[retired]
parentvol=np.linalg.det(p["x"][:,1:]-p["x"][:,:1])
relative=np.abs(np.add.reduceat(np.concatenate(volumes),pieces)/parentvol-1)
assert np.isfinite(relative).all()
print("largest relative determinant sum residual",relative.max())
original=measures(p['x'],p['m'])
assert np.array_equal(flags(original),p['flags'])
assert np.all(np.add.reduceat((child[:,5]!=0).astype(int),pieces)<=(p['flags']!=0))
for i,limit in enumerate([.2,.05,1.8]):
    sign=1 if i==2 else -1
    old=np.maximum(limit*sign,original[:,i]*sign)
    trial=np.maximum.reduceat(results[:,i]*sign,pieces)
    assert np.all(trial<=old+1.e-11*np.maximum(1.,np.abs(old)))

def account(name,baseline,a,b):
    prev=statistics(p['flags'][a])
    new=statistics(child[:,5][b])
    final=baseline-prev+new
    assert np.all(new[1:]<=prev[1:])
    print('FINAL',name,'before',*baseline,'retired',*prev,'added',*new,'after',*final)
    return final
protected=account("BL",bl,p['layer']!=0,~ext)
outside=account("H8",outer,p['layer']==0,ext)
assert protected[5]+outside[5]<bl[5]+outer[5]
assert counts.sum()==outside[0]
rows=[]
for k in range(int(data['layer'].max())+1):
    cut=p['layer']==k
    ins=data['layer'][base]==k
    rows.append([k,*statistics(p['flags'][cut]),*statistics(child[:,5][ins])])
with open("changes.csv","w") as f:
    fields=['count','q','J','shape','length','any']
    csv.writer(f,lineterminator='\n').writerows([['k']+['old_'+i for i in fields]+fields,*rows])
print("VERIFIED",len(retired),"parents",len(child),"children")
