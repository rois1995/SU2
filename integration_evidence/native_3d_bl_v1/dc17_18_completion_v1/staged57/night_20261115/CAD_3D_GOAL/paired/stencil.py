"""Cross-check zero shear against the actual no-slip stencil of the donor."""
from hashlib import sha256
from pathlib import Path
import sys
import numpy as np

assert __debug__
root=Path(__file__).resolve().parents[1]
case=root/'goal_crm2'
sys.path.insert(0,str(case))
from capcheck import read_su2

def signed(folder,file,table):
    path=folder/file
    key=sha256(path.read_bytes()).hexdigest()
    assert key+'  '+file in (case/table).read_text().splitlines()
    return path

path=signed(root/'checkpoints'/case.name,'HLPW5_TC1_Adapt.su2','inputs.sha256')
surface=signed(case,'surface_adap_00000.csv','results.sha256')
fields=surface.open().readline().strip().replace('"','').split(',')
names=['PointID','x','y','z','Y_Plus']+['Skin_Friction_Coefficient_'+k for k in 'xyz']
data=np.loadtxt(surface,delimiter=',',skiprows=1,usecols=[fields.index(f) for f in names])
assert np.isfinite(data).all()
mesh=read_su2(path)
ids=data[:,0].astype(int)
assert len(np.unique(ids))==len(ids) and np.array_equal(ids,data[:,0])
cfg=signed(case,'run.cfg','pin.sha256').read_text().splitlines()
def get(key):
    s,=(r.split('=',1)[1] for r in cfg if r.startswith(key+'='))
    return s.strip()
markers=[m.strip() for m in get('MARKER_MONITORING').strip('()').split(',')]
assert markers==[m.strip() for m in get('MARKER_HEATFLUX').strip('()').split(',')[::2]]
assert np.array_equal(np.unique(np.vstack([mesh.M[m] for m in markers])),np.sort(ids))
z=np.all(data[:,5:]==0,axis=1)
assert z.sum()==26 and np.array_equal(z,data[:,4]==0)
nodes=ids[z]
err=np.max(np.abs(mesh.P[nodes]-data[z,1:4]))
print('zero shear and zero y+ points',len(nodes),'maximum coordinate difference',err)
assert err<1.e-9
wall=np.zeros(len(mesh.P),bool)
wall[ids]=True
zero=np.zeros_like(wall)
zero[nodes]=True
touch=mesh.E[zero[mesh.E].any(axis=1)]
external=np.zeros_like(wall)
external[mesh.E[~wall[mesh.E].all(axis=1)]]=True
print('no incident off-wall neighbor',np.sum(~external[nodes]),'of',len(nodes),
      'all wall vertices with this stencil',np.sum(wall&~external))
print('incident tetrahedra',len(touch),'with all corners on no-slip walls',np.sum(wall[touch].all(axis=1)))
ratio=0.
for key in markers:
    tri=mesh.M[key]
    hits=zero[tri].sum(axis=1)
    if not hits.any(): continue
    xyz=mesh.P[tri]
    normal=np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0])
    area=.5*np.linalg.norm(normal,axis=1)
    share=area.dot(hits)/3
    ratio+=share/float(get('REF_AREA'))
    print(key,'points',np.sum(zero[np.unique(tri)]),'triangles',np.count_nonzero(hits),
          'incident area',area[hits>0].sum(),'nodal share',share,'of',area.sum())
print('nodal area share over reference area',ratio,'half weight for neutral projection',ratio/2)
