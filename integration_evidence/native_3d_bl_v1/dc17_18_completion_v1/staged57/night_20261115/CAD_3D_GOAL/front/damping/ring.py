"""Reconstruct the failed one-ring and allow displacements only on its fully witnessed sites."""
from pathlib import Path
from hashlib import sha256
import numpy as np
from projected import apply,ratio,check
assert __debug__
def exact(q,t):
    # All IEEE-754 coordinates of this small patch are dyadic.
    from fractions import Fraction
    rows=q[t]
    answer=[]
    for corners in rows:
        corners=[[Fraction(float(y)) for y in p] for p in corners]
        a,b,c=[[p[i]-corners[0][i] for i in range(3)] for p in corners[1:]]
        answer.append(sum(a[i]*(b[j]*c[k]-b[k]*c[j]) for i,j,k in ((0,1,2),(1,2,0),(2,0,1))))
    return sum(d<=0 for d in answer),float(min(answer))

def local(path):
    assert sha256(path.read_bytes()).hexdigest()=='86b51e8b7d038ce2c52900ddb2b259c15b7e6fefe997e0112b9b5a4a853e46ec'
    d=np.load(path)
    t=d['cells']
    p=d['final']
    minimum=d['minimum']
    core=np.zeros(len(p),bool)
    core[t[d['residual']<=0]]=True
    assert np.sum(d['residual']<=0)==92
    assert core[t].any(axis=1).all()
    def signed(x):
        a,b,c=np.moveaxis(x[t][:,1:]-x[t][:,:1],1,0)
        return ratio(x,t)*np.sign(np.sum(a*np.cross(b,c),axis=1))
    original=signed(p)
    assert np.sum(original<=0)==31 and np.array_equal(original<=minimum,d['residual']<=0)
    x,ok=apply(p,t,d['axes'],d['weights']*core,minimum)
    moved=np.linalg.norm(x-p,axis=1)
    assert not moved[~core|(d['weights']==0)].any()
    error=np.max(abs(np.sum((x-p)*d['axes'],axis=1)))
    assert error<1.e-10
    result=signed(x)
    print('conflict ring sites',len(x),'core',core.sum(),'max displacement',moved.max(),
          'constraint drift',error,'remaining',np.sum(result<=minimum),'inverted',np.sum(result<=0))
    count,value=exact(x,t)
    print('conflict ring exact nonpositive',count,'least signed determinant',value)
    assert ok and np.all(result>minimum) and count==0
    y,ok=apply(x,t,d['axes'],d['weights']*core,minimum)
    assert ok and np.array_equal(y,x)
if __name__=='__main__':
    check()
    local(Path('input.npz'))
