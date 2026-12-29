"""Compare exactly the donor coefficients, metrics, samples and solver history."""
from pathlib import Path
import numpy as np
import filecmp

assert __debug__
a,b=Path("baseline"),Path("candidate")
def group(d):
    stats=np.stack([np.loadtxt(d/("donor-%d.txt"%i)) for i in range(6)])
    peaks=np.array([int((d/("peak-%d.kib"%i)).read_text()) for i in range(6)])
    assert stats.shape==(6,8) and np.isfinite(stats).all() and (stats[:,:4]>0).all()
    assert (peaks>0).all() and peaks.sum()<=19073*1024
    print(d,"sum of peaks, RSS before/after MiB",peaks.sum()/1024,*(stats[:,2:4].sum(axis=0)/1024))
    print(d,"iterations and residuals",stats[:,4:].tolist())
    assert np.all(stats[:,4:6]>0)
    return stats

left,right=group(a),group(b)
assert np.array_equal(left[:,[0,1,4,5,6,7]],right[:,[0,1,4,5,6,7]])
assert filecmp.cmp(a/"history.csv",b/"history.csv",shallow=False)
assert len((a/"history.csv").read_text().splitlines())==2
owned=[]
samples=[]
prior=[]
for rank in range(6):
    for stem,width in (("state",16),("height",4)):
        name="%s-%d.bin"%(stem,rank)
        data=np.fromfile(a/name).reshape(-1,width)
        assert np.isfinite(data).all()
        if not filecmp.cmp(a/name,b/name,shallow=False):
            other=np.fromfile(b/name).reshape(-1,width)
            i,j=np.argwhere(data!=other)[0]
            raise ValueError((name,int(i),int(j),data[i,j],other[i,j]))
        if width==16:
            n,m=map(int,left[rank,:2])
            assert len(data)==n
            owned.append(data[:m,0])
        else:
            samples.append(data)
            prior.append(np.loadtxt("../goal_traceends2/height-%d.csv"%rank,delimiter=",",skiprows=1).reshape(-1,4))
assert np.array_equal(np.sort(np.concatenate(owned)),np.arange(219472))
def ordered(parts):
    data=np.vstack(parts)
    return data[np.lexsort(data[:,::-1].T)]
u,v=ordered(samples),ordered(prior)
assert 0<len(u) and np.all((u[:,3]>=.0005)&(u[:,3]<=.02))
print("identical solutions and fields across 219472 owners plus halos, samples",len(u),
      "h0 range",u[:,3].min(),u[:,3].max())
print("689905 sample count and matched coordinates",len(v),np.array_equal(u[:,:3],v[:,:3]))
if np.array_equal(u[:,:3],v[:,:3]):
    print("different heights from 689905 and maximum difference",sum(u[:,3]!=v[:,3]),abs(u[:,3]-v[:,3]).max())
print("difference in resident memory before remesh MiB",(left[:,3]-right[:,3]).sum()/1024)
assert right[:,3].sum()<left[:,3].sum()
