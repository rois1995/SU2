"""Insert a graded line in a two-panel terminal strip and reconstruct its coupled exterior star."""
from pathlib import Path
from itertools import permutations
from collections import Counter,defaultdict
import csv,subprocess,sys
import numpy as np
from advance import boundary,quality,cost,counts,require,Ineligible,plus,zero
from obstructions import exact,passes
from trials import no_loss,names
from bridges import select
from stars_at_end import load,bit
assert __debug__

def divide(cell,a,b,p):
    assert a in cell and b in cell
    return [tuple(p if i==v else i for i in cell) for v in (a,b)]

def stages(a,b,m,n,lo,hi):
    levels=np.arange(m,n-1)
    def distance(w):
        return np.cumsum(min(2.85,w[20])*w[10]*np.power(w[21],levels))
    length=np.dot(hi-lo,b[17:20])
    u,v=distance(a),distance(b)
    for i in np.flatnonzero(length>v):
        r=u[i]/(u[i]+length-v[i])
        z=(1.-r)*u[:i+1]+r*v[:i+1]
        assert abs(z[-1]-r*length)<1.e-12*length
        t=np.r_[0.,z/z[-1]]
        assert (np.diff(t)>0.).all()
        yield m+1+i,r,t

def sweep(p,q,order):
    # A remains fixed. Order B and C as on the original exterior side of the panel.
    face=list(p)
    for j in order:
        if p[j]==q[j]:continue
        for tri in ((0,1,3),(1,2,3)):
            if j in tri:yield tuple(face[k] for k in tri)+(q[j],)
        face[j]=q[j]

def plans(bottom,top,bc):
    for order in permutations((1,2,3)):
        if bc is not None and (order.index(2)<order.index(3))!=bc:continue
        shared=order.index(1)<order.index(2) if bottom[1]!=top[1] and bottom[2]!=top[2] else False
        yield shared,tuple(sweep(bottom,top,order))

def slab(records,A,pivot,other,panels,k):
    t=list(panels[records[0]['panel']])
    a,b=t.index(pivot),t.index(other)
    c=3-a-b
    ids=defaultdict(dict)
    field={}
    for s in records:
        require(all(s['corner']<3),'strip')
        for v,j,l,M in zip(s['v'],s['corner'],s['station'],s['tensor']):
            ids[int(j)][int(l)]=int(v)
            field[int(v)]=M
    require(len(ids)==3 and list(ids[a].values())==[A],'apex')
    def edge(j):
        z=sorted(ids[j])
        require(len(z)==1 or z==[k-1,k],'station')
        return ids[j][z[0]],ids[j][z[-1]]
    B,C=edge(b),edge(c)
    require(len(records)==(B[1]!=B[0])+(C[1]!=C[0]),'missing')
    before=None
    if len(records)==2:
        def joined(i,j):return any(i in row['v'] and j in row['v'] for row in records)
        before=joined(B[1],C[0])
        require(before!=joined(C[1],B[0]),'diagonal')
    return B,C,before,field,(b==(a+1)%3)

def prepare(incident,col,panels,faces,pivot,other):
    A,D=map(int,col[[pivot,other],1])
    m,n=map(int,col[[pivot,other],13])
    require(n>m+1 and m>1 and len(faces)==2,'gap')
    active=(incident['k']>m)&np.isin(incident['panel'],faces)
    groups=defaultdict(list)
    for row in incident[active]:groups[int(row['k']),int(row['panel'])].append(row)
    data=[]
    heads={}
    for k in range(m+1,max(int(col[panels[f],13].max()) for f in faces)+1):
        layer=[]
        for f in faces:
            if k>col[panels[f],13].max():continue
            rec=groups.pop((k,f),[])
            require(rec,'missing')
            B,C,bc,field,ccw=slab(rec,A,pivot,other,panels,k)
            for s,i in zip((k-1,k),B):
                require(heads.setdefault(s,i)==i,'mismatch')
            layer.append((B,C,bc,field,ccw))
        data.append(layer)
    require(not groups and heads[n]==D and len(set(heads.values()))==n-m+1,'seam')
    E=heads[m]
    lower=(incident['k']==m)&(incident['v']==E).any(axis=1)
    upper=(incident['k']==0)&(incident['v']==D).any(axis=1)
    rows=incident[active|lower|upper]
    require(lower.any() and upper.any() and not rows['trace'].any(),'boundary')
    x={int(v):p for s in rows for v,p in zip(s['v'],s['p'])}
    original=boundary([tuple(map(int,t)) for t in rows['v']])
    require(original,'orientation')
    def evaluate(j,r,t):
        pos=(1.-r)*x[A]+r*((1.-t[:,None])*x[E]+t[:,None]*x[D])
        rail={m+i:-i-1 for i in range(len(t))}
        xtrial={**x,**{v:pos[k-m] for k,v in rail.items()}}
        cells=[]
        tensors=[]
        def push(cell,field):
            cells.append(cell)
            tensors.append([field[i] for i in cell])
            return len(cells)-1
        for mask,b,h in ((upper,D,j),(lower,E,m)):
            for s in incident[mask]:
                field=dict(zip(map(int,s['v']),s['tensor']))
                field[rail[h]]=(1.-r)*field[A]+r*field[b]
                for z in divide(tuple(map(int,s['v'])),A,b,rail[h]):push(z,field)
        outer=2*int(upper.sum())
        chosen=list(range(len(cells)))
        layers=[]
        for k,layer in enumerate(data,m+1):
            P=rail[min(k-1,j)],rail[min(k,j)]
            pairs=[]
            for B,C,bc,orig,ccw in layer:
                field=orig.copy()
                for v,w in zip(P,B):
                    if v not in field:field[v]=(1.-r)*field[A]+r*field[w]
                options=defaultdict(set)
                unique={}
                for shared,tets in plans((A,P[0],B[0],C[0]),(A,P[1],B[1],C[1]),bc):
                    ids=[]
                    for z in tets:
                        if not ccw:z=(z[0],z[2],z[1],z[3])
                        if z not in unique:unique[z]=push(z,field)
                        ids.append(unique[z])
                    options[shared].add(tuple(ids))
                pairs.append(options)
            layers.append(pairs)
        stats=quality(np.asarray([[xtrial[i] for i in t] for t in cells]),np.asarray(tensors))
        require((stats[chosen,0]>0).all(),'end')
        penalty=[cost(*row) for row in stats]
        for pair in layers:
            valid=[]
            for side in set.intersection(*(set(p) for p in pair)):
                total=zero
                ids=[]
                for p in pair:
                    possible=[]
                    for seq in p[side]:
                        score=zero
                        for i in seq:
                            if penalty[i] is None:break
                            score=plus(score,penalty[i])
                        else:possible.append((score,seq))
                    if not possible:break
                    score,seq=min(possible)
                    total=plus(total,score)
                    ids.extend(seq)
                else:valid.append((total,ids))
            require(valid,'inversion')
            chosen.extend(min(valid)[1])
        new=[cells[i] for i in chosen]
        require(boundary(new)==original,'surface')
        xyz=exact(xtrial)
        assert all(passes(xyz,z) for z in new)
        return counts(stats[chosen[outer:]]),counts(stats[:outer])
    return rows,stages(col[pivot],col[other],m,n,x[E],x[D]),evaluate

def test():
    a=np.ones(22)
    a[21]=1.2
    length=sum(1.2**k for k in range(2,7))
    a[17:20]=[0.,0.,1.]
    for j,r,t in stages(a,a,2,7,np.zeros(3),np.array([.1,.2,length])):
        assert len(t)==j-1 and np.allclose(np.diff(t)*length*r,1.2**np.arange(2,j))
    assert j==6
    pos=exact({0:[0,0,0],1:[.5,0,0],2:[1,0,0],3:[0,1,0],4:[.5,0,1],5:[1,0,1],6:[0,1,1]})
    for _,cells in plans((0,1,2,3),(0,4,5,6),None):
        assert len(cells)==5 and all(passes(pos,c) for c in cells)
        a,b,c,d=cells[0]
        assert not passes(pos,(b,a,c,d))
    assert len(divide((0,2,3,4),0,2,1))==2

def run(folder,e,out):
    subprocess.run(['sha256sum','--quiet','-c',f'event-{e}.sha256'],cwd=folder,check=True)
    records,fail=load(folder,e)
    col=np.loadtxt(folder/f'columns-{e}.csv',delimiter=',',skiprows=1)
    panels=np.loadtxt(folder/f'triangles-{e}.csv',delimiter=',',dtype=int)
    sites=defaultdict(list)
    for i,v in enumerate(col[:,1]):sites[int(v)].append(i)
    on=(records['keep'][:,None]&bit)!=0
    star=defaultdict(list)
    for i,j in zip(*np.where(on)):star[int(records['v'][i,j])].append(i)
    i,j,l,h,key,n=select(fail)
    bridges=int(np.count_nonzero(fail["L"][i,j]>4))
    w=csv.writer(out)
    w.writerow(['A','B','L','outcome','m','n','j','r']+
               [side+'_'+name for side in ('old_bl','old_ext','new_bl','new_ext') for name in names])
    todo={}
    by_id={r:k for k,r in enumerate(records['id'])}
    summary=Counter()
    for row,idx,lo,hi in zip(i,j,l,h):
        L=fail['L'][row,idx]
        if L<=4.:continue
        rowid=fail['id'][row]
        s=records[by_id[rowid]]
        assert np.array_equal(fail['v'][row],s['v'])
        A=int(s['v'][lo])
        if max(s['corner'][lo],s['corner'][hi])>=3:
            summary['unsupported']+=1
            continue
        a,b=panels[s['panel'],s['corner'][[lo,hi]]]
        if sites[A]!=[a]:
            summary['not_primary']+=1
            continue
        todo[a,b]=max(L,todo.get((a,b),0.))
    used=set()
    change=Counter()
    for (a,b),L in sorted(todo.items(),key=lambda x:-x[1]):
        A,B=map(int,col[[a,b],1])
        m,n=map(int,col[[a,b],13])
        values=[]
        try:
            faces=np.flatnonzero((panels==a).any(axis=1)&(panels==b).any(axis=1))
            rows,schedule,evaluate=prepare(records[star[A]],col,panels,faces,a,b)
            y=quality(rows['p'],rows['tensor'])
            assert np.all(y[:,0]>0)
            old=counts(y[rows['k']>0]),counts(y[rows['k']==0])
            trials=[]
            reasons=set()
            for j,r,t in schedule:
                try:new=evaluate(j,r,t)
                except Ineligible as err:
                    reasons.add(str(err))
                    continue
                def delta(k):return sum(u[k]-v[k] for u,v in zip(new,old))
                ok=all(no_loss(u,v) for u,v in zip(new,old)) and delta(5)<0
                rank=(not ok,delta(1),delta(2),delta(3),delta(5),max(u[-1] for u in new))
                trials.append((rank,j,r,new))
            if not trials:raise Ineligible('+'.join(sorted(reasons)) or 'no_station')
            rank,j,r,new=min(trials)
            values=[j,r,*old[0],*old[1],*new[0],*new[1]]
            require(not rank[0],'quality')
            require(not used.intersection(rows['id']),'overlap')
            used.update(rows['id'])
            for prev,cur in zip(old,new):
                change.update({s:u-v for s,u,v in zip(names[:6],cur,prev)})
            label='admitted'
        except Ineligible as err:label=str(err)
        summary[label]+=1
        w.writerow([A,B,L,label,m,n]+values+['']*(2+4*len(names)-len(values)))
    print('bridges',bridges,'pairs',len(todo),'outcomes',dict(summary),'net',dict(change))

if __name__=='__main__':
    test()
    for e in (1,2):
        with open(f'lines-{e}.csv','w',newline='') as out:run(Path(sys.argv[1]),e,out)
