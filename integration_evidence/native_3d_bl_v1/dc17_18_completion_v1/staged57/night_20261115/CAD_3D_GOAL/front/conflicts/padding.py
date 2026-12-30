"""Probe the physical thickness attainable by tangent motion on the archived support."""
from simple import close
from variants import exact
from analyze import *
assert __debug__
q=np.load('result.npy')
assert sha256(Path('result.npy').read_bytes()).hexdigest()=='07067fe2421008b69a6a3b7f6a8fd503da9e6da44ec8e24178d0d8897140b1fe'
start=minimum.copy()
bl=start==0
movable=core&(weights>0)
s=weights[t]
scale=np.where(s>0,s,np.inf).min(axis=1)
assert np.all(mag(axes[t[bl]])[s[bl]>0]>.9999)
i,j=np.triu_indices(4,1)
p=q[t]
length=mag(p[:,i]-p[:,j]).max(axis=1)
minimum[bl]=.004*np.minimum(scale[bl]/length[bl],1.)
print('new target min max',minimum[bl].min(),minimum[bl].max(),'original fixed violating',
      np.sum((evaluate(q,grad=False)<=0)&~movable[t].any(axis=1)))
def report(x):
    y,_,_,ratio=evaluate(x)
    count,value=exact(x)
    p=x[t]
    L=mag(p[:,i]-p[:,j]).max(axis=1)
    h=ratio*L
    print('nonpositive exact',count,'least determinant',value,'violations',np.sum(y<=0),'outer below original',np.sum((ratio<=start)&~bl),
          'min BL h/L',ratio[bl].min(),'min h / moving step',np.min((h/scale)[bl]),'max length change',np.max(L/length))
    return not count and min(y)>0
assert not report(q)
end=close(q,movable,'old',q)
if not report(end):raise SystemExit(2)
np.save('padding.npy',end)
