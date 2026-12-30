from pathlib import Path
from collections import Counter, defaultdict
import sys
import numpy as np
from stars_at_end import dtype,neighbour
def breakdown(path,e):
 d=np.concatenate([np.fromfile(path/f'failed-{e}-{r}.bin',dtype) for r in range(6)])
 stars=np.concatenate([np.fromfile(path/f'neighbours-{e}-{r}.bin',neighbour) for r in range(6)])
 severe=(d['q']<.05)|(d['J']<.0125)
 bad=d[severe]
 ids,aa,bb=np.intersect1d(bad['id'],stars['id'],return_indices=True)
 x=stars[bb]
 assert len(ids)==len(bad)
 sites=np.unique(bad['v'])
 wall=set(stars['v'][(stars['station']==0)&(stars['k'][:,None]>0)])
 face=set()
 for j in range(4):
  face.update(stars['v'][(stars['trace']&(1<<j))!=0][:,np.arange(4)!=j].ravel())
 print('worst',len(ids),'vertices',len(sites),'wall',len(wall.intersection(sites)),'physical',len(face.intersection(sites)))
 table=defaultdict(list)
 for r,t in zip(bad[aa],x):
  typ= ('external' if t['k']==0 else 'strip' if r['crease']&128 else 'star' if 3 in t['corner'] else
       'pair' if max(t['corner'])>=6 else 'bridge' if 4 in r['role'] else 'primary')
  table[typ].append((r,t))
 for name,samples in table.items():
  zz=np.array([r for r,t in samples])
  y=np.array([t for r,t in samples])
  worst=zz['q'].argmin()
  print(name,len(zz),'crease',np.sum((zz['crease']&6)!=0),'partial',np.count_nonzero(zz['partial']),
        'on_skin',np.count_nonzero(zz['skin']),'physical',np.count_nonzero(y['trace']),
        'panels',len(set(y['panel'])),'stations',int(y['k'].min()),int(y['k'].max()),
        'qJ',zz[worst]['q'],zz[worst]['J'],'id',y[worst]['id'])
  print('physical vertices',Counter(len(face.intersection(v)) for v in zz['v']))
if __name__=='__main__':breakdown(Path(sys.argv[1]),int(sys.argv[2]))
