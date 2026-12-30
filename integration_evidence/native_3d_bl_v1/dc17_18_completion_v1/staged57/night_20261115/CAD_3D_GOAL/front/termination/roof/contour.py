"""Station contours on one straight terminal edge. Endpoints retain their depth and metric."""
import numpy as np
assert __debug__

def offset(w,depth):
    first=np.minimum(w[:,10],depth)
    return first*w[:,20]+(depth-first)*np.minimum(w[:,20],2.85)

def at(w,k):
    log=np.log(w[:,21])
    return offset(w,w[:,10]*np.expm1(k*log)/np.expm1(log))

def ratios(left,right,bottom,top):
    # The two signed distances to the prescribed station interpolate linearly.
    # Extrapolate the prescribed law at the stopped site only as a coordinate.
    m,n=left[:,13].astype(int),right[:,13].astype(int)
    steps=n-m
    assert (steps>=2).all() and (m>=1).all() and (n<=48).all()
    assert (left[:,21]>1.).all() and (right[:,21]>1.).all()
    d,e=offset(left,bottom),offset(right,top)
    count=int(steps.max())
    cuts=np.ones((len(m),count+1))
    cuts[:,0]=0.
    for i in range(1,count):
        use=steps>i
        k=m[use]+i
        u=at(left[use],k)-d[use]
        v=e[use]-at(right[use],k)
        assert np.all(u>0.) and np.all(v>0.)
        cuts[use,i]=u/(u+v)
    assert np.array_equal(np.diff(cuts)>0,np.arange(count)[None,:]<steps[:,None])
    return cuts

def bounds(cuts,length):
    # Necessary conditions for P1 tensors: even a vanishing metric at an endpoint
    # leaves fraction f^(3/2) of the integrated length on its adjacent segment.
    gaps=np.diff(cuts)
    n=(gaps>0.).sum(axis=1)
    first=gaps[:,0]
    last=gaps[np.arange(len(n)),n-1]
    lower=length*np.maximum(1./n,np.maximum(first,last)**1.5)
    upper=length*np.minimum(1.,1.5*gaps.max(axis=1))
    assert np.all(lower<=upper*(1.+1.e-14))
    return lower,upper

def length(x,y):
    # Integral of the norm in a linearly interpolated tensor for unit interval.
    return (2./3.)*(x+y-x*y/(x+y))

def lengths(cuts,a,b):
    # Squared norms along the uncut chord in the frozen endpoint tensors.
    assert np.all(a>0) and np.all(b>0)
    value=np.sqrt(a[:,None]*(1.-cuts)+b[:,None]*cuts)
    piece=np.diff(cuts)*length(value[:,:-1],value[:,1:])
    total=length(np.sqrt(a),np.sqrt(b))
    assert np.allclose(piece.sum(axis=1),total,rtol=2.e-14,atol=0.)
    lo,hi=bounds(cuts,total)
    maximum=piece.max(axis=1)
    assert np.all(maximum>=lo*(1.-2.e-14)) and np.all(maximum<=hi*(1.+2.e-14))
    return maximum

def check():
    a=np.ones((3,22))
    b=a.copy()
    a[:,13]=[2,3,7]
    b[:,13]=[4,6,16]
    a[:,21]=[1.2,1.3,1.08]
    b[:,21]=[1.2,1.1,1.22]
    a[:,10]=[1.,2.,.001]
    b[:,10]=[1.,.5,.006]
    a[1,20]=3.1
    bottom=at(a,a[:,13])
    bottom[1]=7.
    top=at(b,b[:,13])
    top[2]-=.001
    cuts=ratios(a,b,bottom,top)
    assert np.isclose(cuts[0,1],1./2.2)
    assert np.isclose(lengths(cuts,np.ones(3),np.ones(3))[0],1.2/2.2)
    for r in np.logspace(-16,16,33):
        lengths(cuts,np.full(3,r),np.ones(3))
    # Equal growth and h0: the final interval approaches (g-1)/g as the gap grows.
    a[0,13]=7
    b[0,13]=26
    c=ratios(a[:1],b[:1],at(a[:1],7),at(b[:1],26))
    assert bounds(c,np.array([52.]))[0][0]>1.8
if __name__=='__main__':check()
