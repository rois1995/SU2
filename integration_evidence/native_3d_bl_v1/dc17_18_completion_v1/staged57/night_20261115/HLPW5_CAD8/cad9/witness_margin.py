import numpy as np
mesh=np.loadtxt('../control2/m6free/witness/changed.dat')[1066].reshape(3,3)
z=np.fromfile('witness-triangles.dat',dtype='int64').reshape(-1,10)
print('proxies',len(z))
assert len(z)>10000
f=z.astype(float)/2**38
p=f[:,:9].reshape(-1,3,3)
ix=np.where(((p.min(axis=1)<=mesh.max(axis=0)+.00011)&(p.max(axis=1)>=mesh.min(axis=0)-.00011)).all(axis=1))[0]
print('in box',len(ix))
a,b,c=p[ix].transpose(1,0,2); x=b-a;y=c-a
det=np.cross(x,y); nn=det/(np.linalg.norm(det,axis=1)[:,None])
w0=np.array([.69805734,1.19768523,-.00885844]);q0=np.linalg.lstsq((mesh[1:]-mesh[0]).T,w0-mesh[0],rcond=None)[0];print('weights',q0)
axis=np.meshgrid(*(np.linspace(-.01,.01,301)+h for h in q0)); ab=np.array(axis).reshape(2,-1).T; ab=ab[(ab.min(axis=1)>=0)&(ab.sum(axis=1)<=1)];t=mesh[0]+ab@(mesh[1:]-mesh[0]);f0=(p[ix].min(axis=1)<=t.max(axis=0)+.00011)&(p[ix].max(axis=1)>=t.min(axis=0)-.00011);ix=ix[f0.all(axis=1)];print('band',len(ix))
a,b,c=p[ix].transpose(1,0,2); x=b-a;y=c-a;det=np.cross(x,y); nn=det/(np.linalg.norm(det,axis=1)[:,None])

def dot(u,v): return (u*v).sum(axis=-1)
m=-1
for start in range(0,len(t),128):
 q=t[start:start+128,None,:]
 def edge(i,j):
  v=j-i
  return np.linalg.norm(q-i-np.clip(dot(q-i,v)/dot(v,v),0,1)[:,:,None]*v,axis=2)
 d=np.minimum.reduce([edge(a,b),edge(b,c),edge(c,a)])
 mask=(dot(np.cross(x,q-a),nn)>=0)&(dot(np.cross(c-b,q-b),nn)>=0)&(dot(np.cross(a-c,q-c),nn)>=0)
 d[mask]=np.abs(dot(q-a,nn))[mask]
 cost=d+f[ix,9]
 i=np.argmax(cost.min(axis=1)); best=cost[i].min()
 if best>m: m=best; w=q[i,0]; dist=d[i].copy()
print('max_grid_cost_mm',m*1000,'point',w)
for j in np.argsort(dist+f[ix,9])[:5]:
 print('dist_mm',dist[j]*1000,'net_charge_mm',f[ix[j],9]*1000,'yminmax',p[ix[j],:,1].min(),p[ix[j],:,1].max())
