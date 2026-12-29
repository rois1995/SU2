"""Can an existing monotone path be placed on the actual curve with its current tetrahedra?"""
from pathlib import Path
import numpy as np
from stars import sidecar,vol6
from volume import measures,report

assert __debug__
def read(path):
    return np.loadtxt(path,skiprows=1,delimiter=",")

data=read("profile.csv")
profile=data[data[:,0]==70]
assert len(profile)==4097 and np.all(profile[:,1:3]==[6,17])
sharp=np.abs(profile[:,10]) < np.cos(np.deg2rad(15.))
intervals=np.flatnonzero(np.diff(np.r_[False,sharp,False])).reshape(-1,2)
assert len(intervals)==2
for name,source in (("prepared","goal_curve1/input.bin"),("rim","goal_rim1/result.bin"),("surface","goal_surface2/prebl.bin")):
    pts=read(name+"-points.csv")
    pts=pts[pts[:,0].argsort()]
    faces=read(name+"-faces.csv").astype(int)
    a=np.searchsorted(pts[:,0],faces[:,:3])
    assert np.array_equal(pts[a,0],faces[:,:3])
    x=pts[:,1:4]
    b,c=np.roll(a,1,axis=1),np.roll(a,2,axis=1)
    u,v=x[b]-x[a],x[c]-x[a]
    altitude=np.full(len(pts),np.inf)
    np.minimum.at(altitude,a,np.linalg.norm(np.cross(u,v),axis=2)/np.linalg.norm(u-v,axis=2))
    t,d=pts[:,8:10].T
    edges=np.unique(np.sort(np.column_stack((a.ravel(),b.ravel())),axis=1),axis=0)
    # No move of fixed features, including traces whose endpoints are on CAD sheets.
    ok=(pts[:,7]==70)&(pts[:,4]==2)
    ok[np.unique(a[(faces[:,4:7]+faces[:,7:10])>0])]=False
    ok[np.unique(c[(faces[:,4:7]+faces[:,7:10])>0])]=False
    predecessors={}
    for i,j in edges[ok[edges].all(axis=1)]:
        if t[i]>t[j]: i,j=j,i
        if t[i]<t[j]: predecessors.setdefault(j,[]).append(i)
    path=[]
    for lo,hi in intervals:
        # Endpoints are the closest unconstrained vertices. Test the best bottleneck for these anchors only.
        first,last=[np.where(ok,np.linalg.norm(x-profile[k,6:9],axis=1),np.inf).argmin() for k in (lo,hi-1)]
        cost={first:(d[first]/altitude[first],d[first]**2,-1)}
        for j in np.argsort(t):
            if t[j]<=t[first] or t[j]>t[last]: continue
            best=min(((max(cost[i][0],d[j]/altitude[j]),cost[i][1]+d[j]**2,i)
                      for i in predecessors.get(j,()) if i in cost),default=None)
            if best: cost[j]=best
        if last not in cost:
            print(name,lo,"no path",first,last)
            continue
        chain=[]
        while last!=-1:
            chain.append(last)
            last=cost[last][2]
        chain=np.array(chain[::-1])
        assert np.all(np.diff(t[chain])>0) and chain[0]==first
        path.extend(chain)
        s=profile[lo:hi,5]
        exact=profile[lo:hi,6:9]
        line=np.column_stack([np.interp(s,t[chain],pts[chain,j]) for j in (10,11,12)])
        internal=(s>=t[chain[0]])&(s<=t[chain[-1]])
        error=np.linalg.norm(line-exact,axis=1)[internal]
        print(name,lo,"path",len(chain),"move",np.percentile(d[chain],[50,95,100]),
              "max ratio",max(d[chain]/altitude[chain]),"covered",sum(internal),"sampled residual",max(error),
              "unresolved",sum(error>.05))
        np.savetxt(name+"-"+str(lo)+".csv",np.c_[pts[chain],altitude[chain]],delimiter=",",fmt="%.17g")
    if not path: continue
    ids=pts[path,0].astype("u8")
    assert len(set(ids))==len(ids)
    _,nodes,cells=sidecar(Path("..")/source)
    block=cells[np.isin(cells["v"],ids).any(axis=1)]
    ii=np.searchsorted(nodes["id"],block["v"])
    assert np.array_equal(nodes["id"][ii],block["v"])
    old=nodes["xyz"][ii]
    y=nodes["xyz"].copy()
    vi=np.searchsorted(nodes["id"],ids)
    assert np.array_equal(y[vi],x[path])
    y[vi]=pts[path,10:13]
    new=y[ii]
    det=np.linalg.det(new[:,1:]-new[:,:1])
    inverted=[int(block["id"][i]) for i in np.flatnonzero(det<=0) if vol6(*new[i])<=0]
    print(name,"exact nonpositive",len(inverted),inverted[:4],"of",len(block))
    good=det>0
    for stage,coords in (("before",old),("after",new)):
        report(name+" comparable "+stage,measures(coords[good],nodes["metric"][ii[good]]),block["id"][good])
