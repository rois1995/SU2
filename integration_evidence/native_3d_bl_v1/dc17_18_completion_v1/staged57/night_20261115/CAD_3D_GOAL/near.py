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
