"""Measure non-local coupling on the existing M6 wall redistribution."""
from pathlib import Path
import numpy as np
assert __debug__
before,after=[np.loadtxt(name+".csv",delimiter=",") for name in ("control","current")]
with open("plan.dat","rb") as f:
    nv,nt,ne=map(int,f.readline().split())
    raw=np.fromfile(f,dtype=float,sep=" ")
assert nv==len(before) and len(raw)==25*nv+5*nt+2*ne
initial=raw[25*nv:25*nv+5*nt].reshape(nt,5)[:,:3].astype(int)
current=np.loadtxt("triangles.csv",delimiter=",",usecols=(0,1,2),dtype=int)
keep=after[:,0].astype(int)
assert np.array_equal(before[keep,1],after[:,1])
def entries(table):
    return set(map(tuple,np.sort(table,axis=1)))
touched=np.zeros(nv,dtype=bool)
touched[np.asarray(list(entries(initial)^entries(current)))]=True
touched[keep]|=(before[keep,2:5]!=after[:,2:5]).any(axis=1)
changed=np.linalg.norm(before[keep,7:10]-after[:,7:10],axis=1)
angle=np.rad2deg(2.*np.arcsin(np.minimum(1.,.5*changed)))
print("convex, concave sites",*(np.bincount(c[:,19].astype(int),minlength=3)[1:].tolist() for c in (before,after)))
for depth in range(8):
    safe=~touched[keep]
    if not safe.any(): break
    j=np.where(safe,angle,-1.).argmax()
    print("beyond graph distance",depth,int(safe.sum()),"directions changed",sum(safe&(changed>0)),
          "median and worst deg",np.median(angle[safe]),angle[j],"wall",int(after[j,1]))
    touched[initial[touched[initial].any(axis=1)]]=True
print("old concave vertices",before[before[:,19]==2,1:5])
