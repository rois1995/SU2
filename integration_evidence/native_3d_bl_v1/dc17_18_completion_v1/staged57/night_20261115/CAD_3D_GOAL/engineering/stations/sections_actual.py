from stars_at_end import neighbour
import csv,sys
from pathlib import Path
import numpy as np
def thickness(path,e):
 d=np.concatenate([np.fromfile(path/f'neighbours-{e}-{r}.bin',neighbour) for r in range(6)])
 d=d[(d['corner']<3).all(axis=1)]
 col=np.loadtxt(path/f'columns-{e}.csv',delimiter=',',skiprows=1)
 tri=np.loadtxt(path/f'triangles-{e}.csv',delimiter=',',dtype=int)
 panels=set()
 for r in csv.DictReader(open(sys.argv[3])):
    if float(r['local_J'])<.05 or float(r['local_q'])<.2:panels.add((int(r['panel']),int(r['k'])))
 for f,k in sorted(panels):
    w=d[(d['panel']==f)&(d['k']==k)]
    c=col[tri[f]]
    pts={(j,lev):p for r in w for j,lev,p in zip(r['corner'],r['station'],r['p'])}
    if not all((j,z) in pts for j in range(3) for z in (k-1,k)):continue
    print('panel',f,'layer',k,'nominal frame',w['normal'][0])
    low,high=(np.array([pts[j,z] for j in range(3)]) for z in (k-1,k))
    for label,s in [('wall',c[:,2:5]),('low',low),('mid',.5*(low+high)),('top',high)]:
       n=np.cross(s[1]-s[0],s[2]-s[0])
       area=np.linalg.norm(n)
       n/=area
       shift=(high-low)@n
       print(label,'area %.3g'%area,'cos',(c[:,17:20]@n).round(3),'ratio',np.round(shift/np.linalg.norm(high-low,axis=1),3))
if __name__=='__main__':thickness(Path(sys.argv[1]),int(sys.argv[2]))
