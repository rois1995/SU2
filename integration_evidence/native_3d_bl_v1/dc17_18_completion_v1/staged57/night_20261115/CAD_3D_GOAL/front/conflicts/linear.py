"""Find the common admissible height increment on all tangent planes of the saved 690174 neighborhood."""
from variants import linearize
from analyze import *
from scipy.optimize import linprog
from scipy.sparse import hstack
from warnings import catch_warnings,filterwarnings
q=np.load('result.npy')
assert sha256(Path('result.npy').read_bytes()).hexdigest()=='07067fe2421008b69a6a3b7f6a8fd503da9e6da44ec8e24178d0d8897140b1fe'
free=core&(weights>0)
bl=minimum==0
s=weights[t]
scale=np.where(s>0,s,np.inf).min(axis=1)
i,j=np.triu_indices(4,1)
p=q[t]
length=mag(p[:,i]-p[:,j]).max(axis=1)
faces=(np.arange(4)[:,None]+np.arange(1,4))%4
normals=np.cross(p[:,faces[:,1]]-p[:,faces[:,0]],p[:,faces[:,2]]-p[:,faces[:,0]])
areas=mag(normals).max(axis=1)
H=np.where(bl,np.minimum(length,scale),length)
unit=H*areas
A,y,r=linearize(q,unit,free)
y=y/unit
assert y.min()>0.
active=(y<1.e-6)&bl
for comp in groups(np.flatnonzero(active),free):
    print('set',len(comp),'min',y[comp].min(),'min norm',np.sqrt(A[comp].power(2).sum(axis=1).min()))
for v in np.argsort(np.where(bl,y,np.inf))[:3]:
    print('worst',v,t[v],y[v],'step',s[v],'length',length[v],'axis',axes[t[v]],'moving',free[t[v]],'p',p[v])
f=np.r_[np.zeros(A.shape[1]),-1.]
a=hstack([-A,bl[:,None].astype(float)])
for radius in (.01,.1,1.):
    with catch_warnings():
        filterwarnings('ignore',message='Unrecognized options detected')
        sol=linprog(f,a,y,bounds=[(-radius,radius)]*(len(f)-1)+[(0.,1.)],method='highs',
          options={'threads':1,'primal_feasibility_tolerance':1.e-10,'dual_feasibility_tolerance':1.e-10})
    assert sol.success,sol
    active=np.flatnonzero(sol.ineqlin.marginals<-1.e-8)
    print('radius',radius,'fraction of step',-sol.fun,'active',len(active),'max violation',np.max(a@sol.x-y))
    order=np.argsort(sol.ineqlin.marginals)[:5]
    print('critical',list(zip(order.tolist(),sol.ineqlin.marginals[order].tolist())))
