"""Follow the original low-coverage hinges through a wall ID replacement."""
from pathlib import Path
import csv
import sys
import numpy as np
from apices import pairs,norm
from stars import normals_angle
assert __debug__

def angles(x,quads):
    a,b,c,d=x[quads.T]
    r,s=np.cross(b-a,c-a),np.cross(a-b,d-b)
    assert np.all(norm(r)>0) and np.all(norm(s)>0)
    return np.degrees(np.arctan2(norm(np.cross(r,s)),(r*s).sum(axis=1)))

def read(path,name):
    source=path/('goal_iges6' if name.startswith('m6') else 'goal_crm6')
    trial=path/'goal_motion13'/(name+'-trial')
    event=name[-1]
    mapping={}
    attempts={}
    for rank in range(6):
        with (trial/f'motion-{rank}.csv').open() as f:
            for row in csv.DictReader(f):
                u=int(row['vertex'])
                attempts.setdefault(u,[]).append((int(row['refusal']),int(row['line'])))
                if int(row['refusal'])==0:
                    assert u not in mapping
                    mapping[u]=int(row['next'])
    def load(p,f):
        return np.loadtxt(p/f,delimiter=',',skiprows=1)
    original=load(source,f'columns-{event}.csv')
    replacement=load(trial,'columns.csv')
    ids=original[:,0].astype(int)
    target=np.array([mapping.get(u,u) for u in ids])
    order=np.argsort(replacement[:,0])
    slots=order[np.searchsorted(replacement[order,0],target)]
    assert np.array_equal(replacement[slots,0],target) and len(np.unique(slots))==len(ids)==len(order)
    tri=np.loadtxt(source/f'triangles-{event}.csv',dtype=int,delimiter=',')
    def panels(t):return np.sort(t.view([('a',int),('b',int),('c',int)]),axis=0)
    def orient(t):return np.ascontiguousarray(t[np.arange(len(t))[:,None],(np.argmin(t,axis=1)[:,None]+np.arange(3))%3])
    actual=np.argsort(slots)[np.loadtxt(trial/'triangles.csv',dtype=int,delimiter=',')]
    assert np.array_equal(panels(orient(tri)),panels(orient(actual)))
    q=pairs(tri)
    u,v,i,j=q.T
    rows=[]
    for mode,c,s in [('previous',original,load(source,f'stopping-{event}.csv')),
                     ('trial',replacement[slots],load(trial,'stopping-1.csv')[slots])]:
        x=c[:,2:5]
        ratio=norm(x[i]-x[j])/norm(x[u]-x[v])
        depth=s[:,1]/c[:,12]
        angle=angles(x,q)
        assert np.all((0<depth)&(depth<=1.000000000001))
        short=depth<.5
        a=np.unique(q[ratio<.1,2:])
        print(name,mode,'early',sum(s[:,0]>1),'below half',sum(short),'close pairs',sum(ratio<.1),
              'short on pair',sum(short[a]),'minimum',ids[depth.argmin()],depth.min())
        rows.append((mode,x,ratio,depth,angle,c[:,13],s[:,0]))
    for key in sorted(set(r[3].argmin() for r in rows)):
        index=np.argmin(np.where((i==key)|(j==key),rows[0][2],np.inf))
        assert key in q[index,2:]
        print('hinge',ids[q[index]].tolist(),'at original vertex',ids[key])
        for apex in q[index,2:]:
            print('change',ids[apex],target[apex],attempts.get(ids[apex],[]))
        for mode,x,ratio,depth,angle,k,reason in rows:
            assert abs(angle[index]-normals_angle(*x[q[index]]))<1.e-10
            yield [name,int(ids[key]),mode,*ids[q[index]],angle[index],ratio[index],depth[key],int(k[key]),int(reason[key])]
if __name__=='__main__':
    with open(sys.argv[2],'w') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow('case,vertex,mode,a,b,c,d,angle,ratio,depth,level,reason'.split(','))
        for name in sys.argv[3:]:out.writerows(read(Path(sys.argv[1]),name))
