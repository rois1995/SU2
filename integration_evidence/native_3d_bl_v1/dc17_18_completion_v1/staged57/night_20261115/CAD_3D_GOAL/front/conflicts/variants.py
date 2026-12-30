"""Resolve linearized unilateral constraints without ignoring threatened neighbors."""
from analyze import *
from scipy.sparse import eye
from scipy.sparse.linalg import spsolve
assert __debug__

def linearize(p,scale,free):
    y,_,gradient,r=evaluate(p)
    g=gradient*free[t,None]/scale[:,None,None]
    rows=np.broadcast_to(np.arange(len(t))[:,None,None],g.shape)
    col=t[:,:,None]*3+np.arange(3)
    use=g!=0
    return coo_matrix((g[use],(rows[use],col[use])),shape=(len(t),3*len(p))).tocsr(),y,r

def minimize(A,b,mu):
    # Minimize ||max(b - A step,0)||^2 + mu ||step||^2. The exact minimizer at a fixed
    # active set is a Newton step. Search the whole segment against all inequalities.
    p=np.zeros(A.shape[1])
    residual=b
    active=residual>0
    for it in range(200):
        J=A[active]
        y=spsolve(J@J.T+mu*eye(J.shape[0]),b[active])
        end=J.T@y
        new=b-A@end
        if np.array_equal(new>0,active):return end,it+1
        direction=end-p
        slope=residual-new
        d0=mu*np.dot(p,direction)
        delta=mu*np.dot(direction,direction)
        def derivative(tau):
            return d0+delta*tau-np.dot(slope,np.maximum(0,residual-tau*slope))
        if derivative(0)>=0:return p,it+1
        alpha=1.
        if derivative(1)>0:
            lo,hi=0.,1.
            for k in range(53):
                middle=.5*(lo+hi)
                if derivative(middle)<0:lo=middle
                else: hi=middle
            alpha=.5*(lo+hi)
        p=p+alpha*direction
        residual=b-A@p
        now=residual>0
        if np.array_equal(active,now):return p,it+1
        active=now
    raise AssertionError('no stable linear working set')

def close(current,free,mode,reference=x0):
    y0,margin,g,old_ratio=evaluate(reference)
    scale=np.maximum(margin,mag((g*free[t,None]).reshape(len(t),-1)))
    p=current.copy()
    delta=np.zeros_like(current)
    iterations=0
    for it in range(200):
        A,y,r=linearize(p,scale,free)
        gap=(margin-y)/scale
        residual=np.maximum(gap,0.)
        cost=np.dot(residual,residual)
        if it<6 or it&(it-1)==0 or not (y<=0).any():
            print('nonlinear',it,'linear',iterations,'inverted',np.sum(r<=0),'violations',np.sum(y<=0),
                  'active',np.sum(gap>0),'cost',cost,'worst',gap.max())
        if not (y<=0).any():break
        assert np.all(A.getnnz(axis=1)[y<=0]>0)
        mu=max(np.finfo(float).eps,min(1.,gap.max()))
        if mode=='old':
            active=gap>0
            j=A[active]
            step=j.T@spsolve(j@j.T+mu*eye(j.shape[0]),gap[active])
            n=1
        else:
            if mode.startswith('square'):mu=max(np.finfo(float).eps,mu*mu)
            if mode.endswith('moving'):
                moving=np.zeros(len(free),bool)
                moving[t[gap>0]]=True
                A,y,r=linearize(p,scale,free&moving)
            step,n=minimize(A,gap,mu)
        iterations+=n
        change=projection(step.reshape(-1,3),np.arange(len(x)))
        descent=np.dot(residual,A@step)
        assert descent>0
        alpha=1.
        while True:
            trial=delta+alpha*change
            q=current+trial
            possible=np.maximum(0.,(margin-evaluate(q,grad=False))/scale)
            candidate=np.dot(possible,possible)
            if candidate<cost and candidate<=cost-2.e-4*alpha*descent:break
            if np.array_equal(q,p):raise AssertionError('nonlinear stagnation')
            alpha*=.5
        p=q
        delta=trial
    print('largest change',mag(delta).max(),'sliding error',np.abs(dot(axes,delta)).max())
    assert np.array_equal(current[~free],p[~free])
    assert np.abs(dot(axes,delta)).max()<1.e-10
    return p

def test():
    # The second row is feasible at the origin but blocks the single-row Newton point.
    A=coo_matrix([[1.,0.],[-1.,1.],[2.,0.]]).tocsr()
    b=np.array([2.,-1.,1.])
    mu=.1
    step,it=minimize(A,b,mu)
    assert it>1 and np.linalg.norm(mu*step-A.T@np.maximum(0.,b-A@step))<1.e-12
    assert step[1]>0 and step[0]>.5
    # Finite-difference the normalized tangent derivatives on the saved coordinates.
    ids=np.arange(len(x))
    direction=np.sin(ids[:,None]+np.arange(3))*.031
    A,y,_=linearize(x,np.ones(len(t)),weights>0)
    expected=A@direction.ravel()
    dx=projection(direction,ids)
    tau=1.e-4
    observed=(evaluate(x+tau*dx,grad=False)-evaluate(x-tau*dx,grad=False))/(2*tau)
    error=abs(expected-observed)
    print('piecewise test',step,'numerical gradient',np.median(error),np.percentile(error,99),error.max())
    assert np.percentile(error,99)<1.e-6

def exact(q):
    # All IEEE-754 coordinates of this small patch are dyadic.
    from fractions import Fraction
    rows=q[t]
    answer=[]
    for corners in rows:
        corners=[[Fraction(float(y)) for y in p] for p in corners]
        a,b,c=[[p[i]-corners[0][i] for i in range(3)] for p in corners[1:]]
        answer.append(sum(a[i]*(b[j]*c[k]-b[k]*c[j]) for i,j,k in ((0,1,2),(1,2,0),(2,0,1))))
    return sum(d<=0 for d in answer),float(min(answer))

if __name__=='__main__':
    test()
    assert exact(x)[0]==31
    for mode,reference in [('old',x0),('square',x0),('square_moving',x0),('square_moving',x)]:
        print('trial',mode,'start scales',reference is x0)
        q=close(x,core&(weights>0),mode,reference)
        left=np.flatnonzero(evaluate(q,grad=False)<=0)
        count,value=exact(q)
        print('result',len(left),'exact negative',count,'least exact signed volume x6',value)
        if not len(left):assert not count
        if mode=='square_moving' and reference is x:
            if len(left):raise SystemExit(2)
            np.save('result.npy',q)
