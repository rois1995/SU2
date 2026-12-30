"""First bit differences and affected fields between the two completed second wall preparations."""
import hashlib
from pathlib import Path
import numpy as np
from stars import sidecar
from supports import atlas

assert __debug__
before=Path('../../goal_crm1/prebl-2.bin')
after=Path('adapted_mesh_adap_00001.su2.native_bl_base')
for p in (before,after):
    sig=hashlib.sha256(p.read_bytes()).hexdigest()
    print(p,sig)
    assert sig+'  '+p.name in (p.parent/'results.sha256').read_text().splitlines()
    if p==before: assert sig=='c2b9d9b9940ce706eb5448106bdc7d210549df5c07c820328543ec95a0b1102e'
w,x,a=sidecar(before)
v,y,b=sidecar(after)
print('walls',w,v,'nodes',len(x),len(y),'cells',len(a),len(b))
assert (w,len(x),len(a))==(v,len(y),len(b))
def compare(r,s):
    for k in r.dtype.names:
        aa,bb=r[k],s[k]
        if aa.dtype.kind=='f':
            bits=(aa.view('u8')!=bb.view('u8'))
        else:
            bits=aa!=bb
        rows=np.flatnonzero(bits.reshape(len(aa),-1).any(axis=1))
        if not len(rows):continue
        i=rows[0]
        print(k,'different rows',len(rows),'first index',i,'id',r['id'][i],s['id'][i])
        print('before',aa[i],'after',bb[i])
        if aa.dtype.kind=='f':
            assert np.isfinite(aa).all() and np.isfinite(bb).all()
            d=np.abs(aa-bb)
            iw=np.argmax(d.reshape(len(aa),-1).max(axis=1))
            print('max absolute',d.max(),'id',r['id'][iw])
np.set_printoptions(precision=17)
compare(x,y)
compare(a,b)
p,q=atlas(before,x,a)[0],atlas(after,y,b)[0]
compare(p,q)
offset=48+80*(len(x)+len(a))
for source in (before,after):
    with source.open('rb') as f:
        f.seek(offset)
        print('parameter payload',hashlib.sha256(f.read()).hexdigest())
