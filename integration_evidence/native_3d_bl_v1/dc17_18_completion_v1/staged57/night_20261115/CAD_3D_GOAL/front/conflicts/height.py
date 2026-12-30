"""Measure physical severity on the local trial without inventing the missing row tensors."""
from analyze import *
from variants import exact
q=np.load('result.npy')
assert sha256(Path('result.npy').read_bytes()).hexdigest()=='07067fe2421008b69a6a3b7f6a8fd503da9e6da44ec8e24178d0d8897140b1fe'
assert exact(q)[0]==0
for mask in [minimum==0,minimum>0]:
    rows=t[mask]
    p=q[rows]
    a,b,c=np.moveaxis(p[:,1:]-p[:,:1],1,0)
    vol=dot(a,np.cross(b,c))
    faces=(np.arange(4)[:,None]+np.arange(1,4))%4
    normals=np.cross(p[:,faces[:,1]]-p[:,faces[:,0]],p[:,faces[:,2]]-p[:,faces[:,0]])
    h=vol/mag(normals).max(axis=1)
    i,j=np.triu_indices(4,1)
    length=mag(p[:,i]-p[:,j]).max(axis=1)
    scaled=h/length
    assert np.min(scaled-minimum[mask])>0.
    print('layer',not minimum[mask][0],len(rows),'min h',h.min(),'min h/L',scaled.min(),'p10',np.quantile(scaled,.10),
          'counts below',[(v,int((scaled<v).sum())) for v in [1.e-9,1.e-6,1.e-3]])
    print('worst',data['rows'][mask][scaled.argmin()],length[scaled.argmin()])
    if (minimum[mask]==0).all():
        s=weights[rows]
        least=np.where(s>0,s,np.inf).min(axis=1)
        assert np.isfinite(least).all() and (mag(axes[rows])[s>0]>.9999).all()
        print('least h per smallest moving normal step',(h/least).min(),'count under 1e-6',np.sum(h/least<1.e-6))
