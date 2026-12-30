"""Use the whole support to compare clearance alone with protection of the new angular stations."""
from pathlib import Path
import numpy as np
from hashlib import sha256
assert __debug__

def chords(data,ids,move):
    sites=len(data['xyz'])
    slot=data['slot']
    b=np.flatnonzero(slot>0)
    a=b-1
    assert a.min()>=0 and np.array_equal(slot[b]-1,slot[a])
    for key in ('level','column'):
        v=data[key]
        assert np.array_equal(v[b],v[a])
    keep=move[a]|move[b]
    x=np.stack((a[keep],b[keep]),axis=1)
    local=np.searchsorted(ids,x)
    assert np.array_equal(ids[local],x)
    print('angular chords',len(b),'movable',keep.sum(),'station sites',sites)
    return local.astype(np.int32)

def witness(positions,t,axes,weights,minimum,ids,data):
    pin=Path('input.npz')
    assert sha256(pin.read_bytes()).hexdigest()=='86b51e8b7d038ce2c52900ddb2b259c15b7e6fefe997e0112b9b5a4a853e46ec'
    d=np.load(pin)
    ind=d['indices']
    rows=d['rows']
    assert np.array_equal(t[rows],ind[d['cells']])
    for field,v in [('axes',axes),('weights',weights),('start',positions)]:
        assert np.array_equal(d[field],v[ind]),field
    assert np.array_equal(d['minimum'],minimum[rows])
    vv=d['cells'][699]
    points=ids[ind[vv]]
    for key in ('wall','level','slot'):
        print('active obstruction',key,data[key][points])
    old=d['start'][vv]
    new=d['final'][vv]
    def area(p):
        return np.linalg.norm(np.cross(p[2]-p[0],p[3]-p[0]))
    print('active obstruction row',rows[699],'double area',area(old),area(new))
    return ind,rows

def report(title,p,t,minimum,h,layer,arcs,reference):
    u,v=arcs.T
    sub=reference[v]-reference[u]
    ratio=np.sum((p[v]-p[u])*sub,axis=1)/np.sum(sub*sub,axis=1)
    r=p[t]
    a,b,c=np.moveaxis(r[:,1:]-r[:,:1],1,0)
    vol=np.sum(a*np.cross(b,c),axis=1)
    length=np.zeros(len(r))
    area=np.zeros(len(r))
    for j in range(4):
        for k in range(j):length=np.maximum(length,np.linalg.norm(r[:,j]-r[:,k],axis=1))
        m=np.cross(r[:,(j+1)%4]-r[:,j],r[:,(j+2)%4]-r[:,j])
        area=np.maximum(area,np.linalg.norm(m,axis=1))
    assert np.all(area>0) and np.all(length>0)
    d=vol/area
    bad=d<=minimum*length
    scaled=d[layer]/np.minimum(h[layer],length[layer])
    print(title,'angular projection min',ratio.min(),'reversed',np.sum(ratio<=0),
          'violations',np.sum(bad),'negative',np.sum(vol<=0),
          'min BL h/min(step,length)',scaled.min(),'under 1.e-6',np.sum(scaled<1.e-6))
    return d/length,ratio,length

def compare(apply,reserve,case,data,points,t,ids,axes,step,move,minimum,proposal,support,m,offsets):
    assert np.array_equal(ids[t],proposal[support])
    arcs=chords(data,ids,move)
    ref=points[ids]
    normals=axes[ids]
    scale=step[ids]*move[ids]
    raw=minimum[support]
    rows=np.flatnonzero(support)
    layer=rows<offsets[1]
    assert np.array_equal(layer,raw==0)
    if case==2:witness(ref,t,normals,scale,raw,ids,data)
    h=np.where(scale[t]>0,scale[t],np.inf).min(axis=1)
    assert np.isfinite(h).all() and (h>0).all()
    initial,_,L=report('initial',ref,t,raw,h,layer,arcs,ref)
    # Test the original exterior floor on the shorter local scale in the layer.
    # Only require half the initial clearance if that is smaller.
    guarded=raw.copy()
    floor=.004*np.minimum(1.,h/L)
    guarded[layer]=np.where(initial>0,np.minimum(.5*initial,floor),floor)[layer]
    reconstruction=reserve(ref,t[layer],scale,.004)
    distance=np.max(np.abs(guarded[layer]-reconstruction))
    print("C++ layer clearance reconstruction",distance)
    assert distance<1.e-12
    guarded[layer]=reconstruction
    assert guarded.min()>0 and np.array_equal(raw[~layer],guarded[~layer])
    base,ok=apply(ref,t,normals,scale,raw)
    prior,_,_=report('control',base,t,raw,h,layer,arcs,ref)
    result,solved=apply(ref,t,normals,scale,guarded,arcs)
    final,ratio,_=report('guarded',result,t,guarded,h,layer,arcs,ref)
    assert np.array_equal(result[scale==0],ref[scale==0])
    assert not solved or ((final>=guarded).all() and ratio.min()>=.5)
    # Capture the exact cells and tensors for a downstream quality solve. The exterior field is pre-H8.
    ledger=np.zeros((len(t),2),np.uint8)
    ledger[~layer,0]=np.where(rows[~layer]<offsets[2],2,3)
    ledger[layer]=data['ledger'][rows[layer]]
    field=m[ids[t]]
    field[layer]=data['sensor'][rows[layer]]
    assert field.shape==(len(t),4,6)
    np.savez(f'joint-{case}.npz',start=ref,control=base,joined=result,axes=normals,weights=scale,ids=ids,cells=t,
             raw=raw,guarded=guarded,chords=arcs,ledger=ledger,sensors=field,rows=rows)
    for title,k in zip(('sheet','arc','join','exterior'),range(4)):
        use=ledger[:,0]==k
        print(title,'rows',use.sum(),'control fails',np.sum(prior[use]<=raw[use]),
              'guarded fails',np.sum(final[use]<=guarded[use]))
    return result,solved
