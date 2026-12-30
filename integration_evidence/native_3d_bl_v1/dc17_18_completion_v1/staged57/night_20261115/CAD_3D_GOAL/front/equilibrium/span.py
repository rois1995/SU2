"""Measure the actual links between descendants of two wall endpoints."""
import csv
from pathlib import Path
import sys
import numpy as np
from limit import obstruction,p1
from regions import a,b,dtype
from stars import sidecar
assert __debug__

def wall(columns,base):
    c=np.genfromtxt(columns,delimiter=',',names=True)
    _,v,_=sidecar(base)
    ids=c['wall'].astype('u8')
    at=np.searchsorted(v['id'],ids)
    x=np.column_stack([c[j] for j in 'xyz'])
    assert np.array_equal(v['id'][at],c['wall']) and np.array_equal(v['xyz'][at],x)
    m=v['metric'][at][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
    h=c['h0']
    depth=np.minimum(c['target_T'],h*(c['growth']**c['layers']-1)/(c['growth']-1))
    first=h*c['miter']
    delta=first+(depth-h)*np.minimum(c['miter'],2.85)
    top=x+delta[:,None]*np.column_stack([c['d'+j] for j in 'xyz'])
    return c,ids,x,m,top,depth

def length(x,u,v):
    return p1(*[np.sqrt(x@t@x) for t in (u,v)])

def strict(ids,links,x,pass_id):
    # A missing edge in these records has no length violation in any incident.
    order=np.argsort(ids)
    def row(y):
        i=order[np.searchsorted(ids[order],y)]
        assert np.array_equal(ids[i],y)
        return i
    parent=len(ids)
    key=links[:,0]*parent+links[:,1]
    assert np.all(np.diff(key)>0)
    worst=np.full(len(links),1.8)
    for r in range(6):
        d=np.fromfile(f'failed-{pass_id}-{r}.bin',dtype)
        t=(1<<a)|(1<<b)
        cell,j=np.where(((d['skin'][:,None]&t)==t)&(d['L']>1.8))
        i,k=a[j],b[j]
        p,q=[row(d['v'][cell,col]) for col in (i,k)]
        assert np.array_equal(x[p],d['p'][cell,i]) and np.array_equal(x[q],d['p'][cell,k])
        query=np.minimum(p,q)*parent+np.maximum(p,q)
        ix=np.minimum(np.searchsorted(key,query),len(key)-1)
        hit=key[ix]==query
        np.maximum.at(worst,ix[hit],d['L'][cell,j][hit])
    return worst

def match(path,control,source,wall_edges,bridges,ends,out):
    c,ids,x,m,top,depth=source
    _,keys,xyz,metric,fixed,_=control
    history={int(id):i for i,id in enumerate(keys)}
    by_position={tuple(point):i for i,point in enumerate(x)}
    assert len(history)==len(keys) and len(by_position)==len(x)
    n=len(x)
    def key(i,j):return min(i,j)*n+max(i,j)
    fields=['a','b','lower_bound','reference_L','reference_chord','single_span','status','current_a','current_b',
            'identical_tensor','single_current_L','links']
    for i in (1,2):fields.extend(f'{name}_{i}' for name in ['span','reference_tensor_L','current_tensor_L','strict_over_L'])
    with Path(out+'.csv').open('w',newline='') as stream:
        w=csv.writer(stream,lineterminator='\n')
        w.writerow(fields)
        for u,v,lower,reference in np.loadtxt(path,skiprows=1,delimiter=',',ndmin=2)[:,[0,1,-2,-1]]:
            a,b=history[int(u)],history[int(v)]
            dx=fixed[b]-fixed[a]
            assert abs(length(dx,metric[a],metric[b])-reference)<1.e-6
            record=[int(u),int(v),lower,reference,np.linalg.norm(xyz[b]-xyz[a]),np.linalg.norm(dx)]
            i,j=[by_position.get(tuple(xyz[h])) for h in (a,b)]
            if i is None or j is None:status='changed_point'
            elif key(i,j) not in wall_edges:status='changed_edge'
            elif key(i,j) not in bridges:status='no_direct_link'
            else:
                status='matched'
                active=bridges[key(i,j)]
                record.extend([status,int(ids[i]),int(ids[j]),int(np.array_equal(metric[[a,b]],m[[i,j]])),
                               length(top[i]-top[j],m[i],m[j]),len(active)])
                for pos,full in ends:
                    rays=[pos[p]-pos[q] for r,p,q in active]
                    excess=max(full[r] for r,p,q in active)
                    record.extend([max(np.linalg.norm(d) for d in rays),
                                   max(length(d,metric[a],metric[b]) for d in rays),
                                   max(length(d,m[i],m[j]) for d in rays),excess if excess>1.8 else ''])
            if status!='matched':record.append(status)
            w.writerow(record+['']*(len(fields)-len(record)))
    with Path(out+'.csv').open() as stream:rows=list(csv.DictReader(stream))
    same=[r for r in rows if r['status']=='matched']
    print(out,'selected',len(rows),'matched',len(same),'same tensor',sum(int(r['identical_tensor']) for r in same))
    for label in ('reference_L','single_current_L','reference_tensor_L_1','current_tensor_L_1','strict_over_L_1',
                  'reference_tensor_L_2','current_tensor_L_2','strict_over_L_2'):
        vals=[float(r[label] or 1.8) for r in same]
        print(label,'long',sum(x>1.8 for x in vals),'max censored at 1.8 for strict',max(vals,default=None))
    return rows

def analyze(case,event):
    root=Path('../..')
    trial=wall(Path('columns.csv'),root/case/('prebl-'+event+'.bin'))
    c,ids,x,m,top,depth=trial
    assert np.allclose(depth,np.loadtxt('stopping-1.csv',skiprows=1,delimiter=',')[:,1],rtol=1.e-12,atol=0.)
    tri=np.loadtxt('triangles.csv',delimiter=',',dtype=int)
    a,b,c0=x[tri].transpose(1,0,2)
    nf=np.cross(b-a,c0-a)
    nf/=np.linalg.norm(nf,axis=1)[:,None]
    u,v,_=obstruction('current',c,tri,m,nf)
    n=len(x)
    wall_edges=set(u*n+v)
    snap=np.stack([np.loadtxt(f'terminal-{j}.csv',delimiter=',') for j in (1,2)])
    assert np.array_equal(snap[0,:,:2],snap[1,:,:2]) and np.isfinite(snap).all()
    front,src=snap[0,:,:2].astype(int).T
    assert np.array_equal(snap[0,:,:2],np.stack([front,src],axis=1)) and src.min()>=0 and src.max()<n
    facets=np.loadtxt('front.csv',delimiter=',',dtype=int)
    order=np.argsort(front)
    ix=order[np.searchsorted(front[order],facets)]
    assert np.array_equal(front[ix],facets) and np.array_equal(np.unique(ix),np.arange(len(front)))
    pairs=np.column_stack([ix.ravel(),np.roll(ix,-1,axis=1).ravel()])
    edges=np.unique(np.sort(pairs,axis=1),axis=0)
    assert (edges[:,0]<edges[:,1]).all()
    ends=[(s[:,2:],strict(front,edges,s[:,2:],i)) for i,s in enumerate(snap,1)]
    bridges={}
    for r,(p,q) in enumerate(edges):
        lo,hi=sorted((src[p],src[q]))
        if lo!=hi:bridges.setdefault(lo*n+hi,[]).append((r,p,q))
    print('front',len(front),'links',len(edges),'within one column',sum(src[edges[:,0]]==src[edges[:,1]]))
    if Path('forced-current.csv').read_text().count('\n')>1:
        match('forced-current.csv',trial,trial,wall_edges,bridges,ends,'actual')
    if case=='goal_crm3':
        old=wall(root/'goal_integral2/columns.csv',root/'goal_traceends2/prebl.bin')
        result=match('../reference.csv',old,trial,wall_edges,bridges,ends,'historical')
        assert len(result)==602

def controls():
    import os
    from tempfile import TemporaryDirectory
    assert abs(length(np.array([1.,0.,0.]),np.eye(3),4*np.eye(3))-14/9)<1.e-14
    root=Path.cwd()
    with TemporaryDirectory() as work:
        os.chdir(work)
        ids=np.array([81,64,76])
        x=np.array([[0.,0,0],[1.,0,0],[1.,1,0]])
        cells=np.zeros(1,dtype=dtype)
        cells['skin']=7
        cells['v'][0,:3]=ids
        cells['p'][0,:3]=x
        cells['L'][0,:3]=[1.9,12.,3.2]
        for r in range(6):cells[:int(r==4)].tofile(f'failed-1-{r}.bin')
        # 0-2 is a chord joining two interface vertices, absent from its triangulation.
        links=np.array([[0,1],[1,2]])
        sizes=strict(ids,links,x,1)
        assert np.array_equal(sizes,[1.9,3.2])
        points=np.array([[0.,0,0],[1.,0,0],[0.,3,0],[0.,0,2]])
        keys=np.array([3,5,7,9])
        base=(None,keys,points,np.repeat(np.eye(3)[None],4,axis=0),points,None)
        current=points.copy()
        current[3,2]=2.01
        trial=(None,keys,current,base[3],current,None)
        Path('control').write_text('a,b,lower,L\n3,5,0,1\n3,7,0,3\n3,9,0,2\n5,7,0,3.1622776601683795\n')
        rows=match('control',base,trial,{1,2},{1:[(0,0,1),(1,1,2)]},[(x,sizes)]*2,'result')
        assert [r['status'] for r in rows]==['matched','no_direct_link','changed_point','changed_edge']
        assert rows[0]['links']=='2' and float(rows[0]['strict_over_L_1'])==3.2
        os.chdir(root)

if __name__=='__main__':
    if sys.argv[1:]==['--check']:controls()
    else:analyze(*sys.argv[1:])
