from apices import load,pairs,norm
from pathlib import Path
import numpy as np
import cad
from center import center as kernel
from slide import bounds
from itertools import product
t,a,s,p,tr,v,c=load(Path("crm6"),1)
x=a[:,2:5]
q=pairs(t)
i,j,b,d=q.T
w=np.argmin(s[:,1]/a[:,12])
h=norm(x[b]-x[d])/norm(x[i]-x[j])
hinge=q[np.argmin(np.where((b==w)|(d==w),h,np.inf))]
assert __debug__
def distance(x,y):
    # To a triangle either perpendicular to the interior or to a closed edge.
    a,b,c=y
    n=np.cross(b-a,c-a)
    n=n/norm(n)
    e=np.roll(y,-1,axis=0)-y
    g=x-y
    if np.min(np.cross(e,g)@n)>=0:
        return abs(g[0]@n)
    return min(norm(g-np.clip(np.sum(e*g,axis=1)/np.sum(e*e,axis=1),0.,1.)[:,None]*e))
assert distance(np.array([0.,0.,1.]),np.array([[0.,0.,0.],[1.,0.,0.],[0.,1.,0.]]))==1.
for k in hinge[2:]:
    tag,=[j for j in cad.visible(x[k]) if np.allclose(cad.project(j,x[k])[2][0],p['uv'][k],rtol=0.,atol=1.e-6)]
    G=t[(t==k).any(axis=1)]
    f=np.array([np.roll(z,-list(z).index(k)) for z in G])
    ids=np.searchsorted(v['id'],p['id'][f])
    m=v['metric'][ids].mean(axis=1)
    M=m[:,[0,1,2,1,3,4,2,4,5]].reshape(len(m),3,3)
    print(k,'fans',p['id'][f].tolist())
    rows=c[(c['v']==p['id'][k]).any(axis=1)]
    neighbors=np.searchsorted(v['id'],rows['v'])
    opposite=v['xyz'][neighbors[rows['v']!=p['id'][k]]].reshape(-1,3,3)
    n=cad.project(tag,x[k])[1][0]
    l=kernel(x[f],n,bounds(tag,x[f],.05,opposite))
    for step in (0.,1.,.5,.25):
        Y=x[f].copy()
        P=x[k]
        B=Y[:,1]
        Y[:,0]=cad.project(tag,P+step*l)[0][0]
        if step==0:Y[:,0]=P
        old=[P,*x[f].mean(axis=1),*((B+P)/2)]
        for a1,b1 in product(B,repeat=2):
            k1=Y[0,0]
            m1=np.cross(a1-P,b1-k1)
            if not m1@m1>0:continue
            u=np.cross(k1-P,b1-k1)@m1/(m1@m1)
            nm=np.cross(k1-P,a1-P)@m1/(m1@m1)
            if 0<u<1 and 0<nm<1:old.append(P+u*(a1-P))
        r=np.roll(Y,1,axis=1)-Y
        length=norm(r)
        angle=norm(np.cross(r[:,0],r[:,1]))
        u=r@np.linalg.cholesky(M)
        u/=norm(u)[:,:,None]
        cos=-np.sum(np.roll(u,1,axis=1)*u,axis=2)
        samples=np.vstack((Y.mean(axis=1),(Y[:,1]+Y[:,2])/2,(Y[:,0]+Y[:,1])/2))
        d=norm(cad.project(tag,samples)[0]-samples).reshape(3,-1)
        print(step,'reverse',round(max(min(distance(x1,y) for y in Y) for x1 in old),6),'cos',round(cos.min(),6),'above proxy',np.sum(np.maximum(d.max(axis=0),d[2,[np.flatnonzero(f[:,1]==j)[0] for j in f[:,2]]])>.035),'peak',round(d.max(),6))
cad.gmsh.finalize()
