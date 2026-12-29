"""Join final pre-BL refusals to independently projected midpoint witnesses, in SI."""
import csv
from pathlib import Path
import sys
import numpy as np
from stars import sidecar

path = Path(sys.argv[1])
nw, nodes, tets = sidecar(path/'prebl.bin')
assert np.all(np.diff(nodes['id'].astype('i8'))>0)
columns = {int(r['wall']): r for r in csv.DictReader(open(path/'columns.csv'))}
def rows(pattern):
    return [r for f in sorted(path.glob(pattern)) for r in csv.reader(f.open()) if r]

witness = np.array(rows('witness-*.csv'), float)
reverse = np.array(rows('inverse-*.csv'), float)
refused = [r for r in rows('residual-2-4-*.csv') if r[0]!='fid' and r[-1]=='14']
norm = np.linalg.norm
seen = set()
for _,fid,_,e,_,_,_,*data in sorted(witness.tolist(),key=lambda r:-r[3]):
    mid, foot = np.array(data[:6]).reshape(2,3)
    if tuple(mid) in seen: continue
    seen.add(tuple(mid))
    candidates = {}
    for r in refused:
        if int(r[0])!=fid: continue
        key = tuple(map(int,r[9:11]))
        i = np.searchsorted(nodes['id'],key)
        if norm(nodes['xyz'][i].mean(0)-mid)<1e-12:
            candidates.setdefault(key,[]).append(r)
    ((edge,faces),) = candidates.items()
    assert len(faces)==2 and abs(norm(mid-foot)-e)<1e-10
    parents = set(int(x) for r in faces for x in r[1:4]) - set(edge)
    star = tets[np.all([np.any(tets['v']==v,axis=1) for v in edge],axis=0)]
    vertices = np.unique(star['v'])
    assert parents.issubset(vertices) and len(parents)==2
    ix = np.searchsorted(nodes['id'],vertices)
    assert np.array_equal(nodes['id'][ix],vertices)
    p = dict(zip(vertices,nodes['xyz'][ix]))
    a,b = (p[v] for v in edge)
    areas = [norm(np.cross(b-a,p[v]-a))/2 for v in parents]
    def height(x,y):
        return norm(np.cross(foot-x,y-x))/max(norm(foot-x),norm(y-x),norm(y-foot))
    alt = min(height(x,p[v]) for v in parents for x in (a,b))
    ten = nodes['metric'][ix][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
    m = ten[np.isin(vertices,edge)].mean(0)
    lengths = {}
    for v,t in zip(vertices,ten):
        z = p[v]-foot
        lo,hi = sorted(np.sqrt([z@m@z,z@t@z]))
        r = lo/hi
        lengths[int(v)] = hi*(2/3)*(1+r+r*r)/(1+r)
    hits = reverse[np.isin(reverse[:,-1],witness[norm(witness[:,7:10]-mid,axis=1)<1e-12,0])]
    print('fid',int(fid),'edge',edge,'parents',sorted(map(int,parents)),'cells',len(star),'owners',np.unique(star['owner']))
    print('area mm2',sum(areas)*1e6,'dihedral',faces[0][7],'length mm',norm(a-b)*1000,
          'error mm',e*1000,'ratio',e/norm(a-b),'min altitude mm',alt*1000)
    print('metric',lengths,'inverse samples',len(hits),'max mm',max(hits[:,2],default=0)*1000)
    print('columns (id, rows, h0 um, displacement mm)',[(int(v),int(c['layers']),float(c['h0'])*1e6,
          norm(np.array([float(c['top_'+d])-float(c[d]) for d in 'xyz']))*1000)
          for v in (*edge,*sorted(parents)) for c in [columns[int(v)]]])
    # Estimate the available portion of a smooth arc from the two ends and its measured sagitta.
    q = np.linspace(.001,.999,999)
    samples = a[None,:]+q[:,None]*(b-a)+(4*q*(1-q))[:,None]*(foot-mid)
    area_ok = np.ones(len(q),bool)
    altitude = np.full(len(q),np.inf)
    for v in parents:
        z = p[v]
        normal = np.cross(b-a,z-a)
        for u,w in [(a,samples),(samples,b)]:
            cn = np.cross(w-u,z-u)
            h = norm(cn,axis=1)/np.maximum.reduce([norm(samples-a,axis=1) if u is a else norm(samples-b,axis=1),
                                                    norm(samples-z,axis=1),np.full(len(q),norm(z-a if u is a else z-b))])
            altitude = np.minimum(h,altitude)
            area_ok &= cn@normal > .05*norm(normal)*norm(cn,axis=1)
    u,v = (ten[vertices==x][0] for x in edge)
    m = u[None,:,:]+q[:,None,None]*(v-u)[None,:,:]
    shortest = np.full(len(q),np.inf)
    for v,t in zip(vertices,ten):
        z = p[v]-samples
        l0 = np.sqrt(np.einsum("ni,nij,nj->n",z,m,z))
        l1 = np.sqrt(np.einsum("ni,ij,nj->n",z,t,z))
        r = np.minimum(l0,l1)/np.maximum(l0,l1)
        shortest = np.minimum(shortest,np.maximum(l0,l1)*(2/3)*(1+r+r*r)/(1+r))
    positive = np.ones(len(q),bool)
    for tet in star['v']:
        for end in edge:
            x = np.broadcast_to(np.array([p[i] for i in tet]),(len(q),4,3)).copy()
            x[:,np.where(tet==end)[0][0]]=samples
            positive &= np.linalg.det(x[:,1:]-x[:,0:1])>0
    def intervals(mask):
        starts,ends = np.where(np.diff(np.r_[False,mask,False]))[0].reshape(-1,2).T
        return [(q[i],q[j-1]) for i,j in zip(starts,ends)]
    valid = (shortest>=.01)&(altitude>=.00007)&area_ok
    safe = valid&positive&(e*np.maximum(q,1-q)**2<=.00007)
    print("screen",edge,"resolution",intervals(valid),"positive",intervals(valid&positive),"sagitta",intervals(safe),"midpoint",positive[499],"maximum altitude mm",altitude.max()*1000)
    u,vv=sorted(parents)
    b0,b1=p[u],p[vv]
    tri = np.cross(b1-b0,a-b0)
    n = np.cross(b-b0,b1-b0)
    h = [norm(np.cross(b1-b0,z-b0))/max(norm(z-b0),norm(z-b1),norm(b0-b1)) for z in [a,b]]
    ds=[np.sqrt((b1-b0)@ten[vertices==v][0]@(b1-b0)) for v in (u,vv)]
    print("alt",edge,np.round(1000*np.array(h),4),"dot",np.dot(tri,n)/norm(tri)/norm(n),"length",norm(b1-b0)*1000,ds,"old diagonal step",norm((b0+b1)*.5-foot)*1000)
