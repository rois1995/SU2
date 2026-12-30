"""Separate damping from working-set changes using the common signed one-ring."""
from variants import *
from inspect import getsource
# Change only the damping term in the active-only control.
source=getsource(close)
assert source.count("if mode=='old':")==1
exec(source.replace("if mode=='old':","if mode=='old':\n            mu=max(np.finfo(float).eps,mu*mu)"))
if __name__=='__main__':
    assert exact(x)[0]==31
    for reference in (x0,x):
        print('trial square active only start scales',reference is x0)
        q=close(x,core&(weights>0),'old',reference)
        left=np.flatnonzero(evaluate(q,grad=False)<=0)
        count,value=exact(q)
        print('result',len(left),'exact negative',count,'least exact signed volume x6',value)
        if not len(left):
            assert not count
            if reference is x:np.save('result.npy',q)
