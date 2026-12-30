"""Upper bounds for every allowed first-cell apex at a given panel in the existing row model."""
import numpy as np
from atlas import traces


def support(base, actual, faces, field, measured, levels, nodes, tri, columns):
    order,first = np.unique(faces,return_index=True)
    assert np.array_equal(order,np.arange(len(tri)))
    wall = levels[tri,0]
    ids = nodes["id"][wall]
    assert np.array_equal(actual["v"][first,:3],ids)
    x = nodes["xyz"][wall]
    delta = np.roll(x,-1,axis=1)-x
    area = np.linalg.norm(np.cross(delta[:,0],delta[:,1]),axis=1)
    h = columns[tri,7].mean(axis=1)
    wall_metric = field[first,:3]
    change = nodes["metric"][levels[tri,1]]-nodes["metric"][wall]
    top = wall_metric+change[:,:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3,3)
    # Corner, edge midpoint after pairing, or cap. Include choices not available
    # to every panel so an upper bound cannot rule out a feasible existing apex.
    apex = [*top.transpose(1,0,2,3),*((top+np.roll(top,-1,axis=1))*.5).transpose(1,0,2,3),
            wall_metric.mean(axis=1)]
    best = np.zeros((len(first),3))
    radius = np.zeros((len(first),3))
    for other in apex:
        L = np.linalg.cholesky((wall_metric.sum(axis=1)+other)/4)
        edges = delta @ L
        lengths = np.linalg.norm(edges,axis=2)
        A = np.linalg.norm(np.cross(edges[:,0],edges[:,1]),axis=1)
        height = h*area*L[:,0,0]*L[:,1,1]*L[:,2,2]/A
        assert np.isfinite(height).all() and height.min()>0
        S = (lengths**2).sum(axis=1)
        z = np.clip(np.sqrt(2*S/9),.9*height,1.1*height)
        q = 12*np.cbrt(A*z*.5)**2/(4*S/3+3*z*z)
        corner = (lengths*np.roll(lengths,-1,axis=1)).max(axis=1)
        jac = np.sqrt(2)*A/np.maximum(corner,(.9*height)**2)
        best = np.maximum(best,np.column_stack([q,jac,np.minimum(q/.2,jac/.05)]))
        radius = np.maximum(radius,lengths/(.9*height[:,None]))

    # For one prescribed edge a, optimize over the opposite vertex and apex.
    # q^3 <= 24 r^2/(2 r^2+3)^2, r=a/z in the transformed frame.
    t = np.sqrt(.2**3/24.)
    floor = 6*t/(1+np.sqrt(1-24*t*t))
    assert abs(24*floor**2/(2*floor**2+3)**2-.2**3)<1.e-16
    scale = np.minimum(radius,np.sqrt(1.5))
    q_edge = np.cbrt(24*scale**2/(2*scale**2+3)**2)
    raw = measured[first]
    assert (best[:,:2]+2.e-6>=raw[:,:2]).all()
    assert np.all(q_edge.min(axis=1)+2.e-6>=raw[:,0])
    locked = best[:,2]<1-2.e-6
    short = radius<floor*(1-2.e-6)
    assert not np.any(locked & (raw[:,0]>=.2) & (raw[:,1]>=.05))
    protected,corners,_ = traces(base)
    constrained = np.isin(ids,list(corners))
    pairs = np.sort(np.stack((ids,np.roll(ids,-1,axis=1)),axis=2),axis=2)
    fixed = constrained & np.roll(constrained,-1,axis=1)
    on_curve = np.array([tuple(edge) in protected for edge in pairs.reshape(-1,2)]).reshape(fixed.shape)
    print("BASE H9 fixed panels",len(first),"blocked shape",locked.sum(),"q",(best[:,0]<.2-2.e-6).sum(),
          "J",(best[:,1]<.05-2.e-6).sum(),"corners",np.bincount(constrained[locked].sum(axis=1),minlength=4))
    print("BASE short ratio",floor,"affected",short.any(axis=1).sum(),"fixed end pairs",np.unique(pairs[fixed&short],axis=0).shape[0],
          "protected with both ends fixed",np.unique(pairs[short&fixed&on_curve],axis=0).shape[0])
    with open("obstruction.csv","w") as stream:
        stream.write("panel,a,b,x,y,z,length,h0,r_max,ratio_required,q_max,J_max,margin_upper,corner_pair,trace\n")
        for i in np.flatnonzero(locked|short.any(axis=1)):
            j = radius[i].argmin()
            print(i,*pairs[i,j],*x[i].mean(axis=0),np.linalg.norm(delta[i,j]),h[i],radius[i,j],
                  floor/radius[i,j],*best[i],int(fixed[i,j]),int(on_curve[i,j]),sep=",",file=stream)
