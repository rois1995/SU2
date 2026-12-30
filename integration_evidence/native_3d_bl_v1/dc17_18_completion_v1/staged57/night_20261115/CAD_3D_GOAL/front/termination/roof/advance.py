"""One terminal cavity. Keep all old wall, radial and outer points."""
from collections import defaultdict, Counter
from itertools import permutations
import numpy as np
from volume import measures
from contour import ratios
assert __debug__

# Slots P, B, C, Q follow the orientation of A, B, C. P and Q start
# together at A and eventually meet B and C respectively.
diagonals=(((0,1,2),(0,2,3)),((0,1,3),(1,2,3)))
orders=tuple(permutations(range(4)))

def sweep(lower,upper,diagonal,order):
    ids=list(lower)
    for j in order:
        if ids[j]==upper[j]:continue
        for tri in diagonals[diagonal]:
            if j not in tri:continue
            t=tuple(ids[i] for i in tri)+(upper[j],)
            if len(set(t))==4:yield t
        ids[j]=upper[j]

def outward(cell,center,rails,order,birth):
    """Match the terminal triangle strips by advancing the three arms from A."""
    p=cell.index(center)
    t=list(cell)
    moves=[]
    for j,v in enumerate(cell):
        if v not in rails:continue
        chain=rails[v]
        t[j]=chain[0]
        moves.extend((birth[w],order(v),j,w) for w in chain[1:])
    yield tuple(t)
    for k,key,j,w in sorted(moves):
        extra=t.copy()
        extra[p]=t[j]
        extra[j]=w
        yield tuple(extra)
        t[j]=w
    assert tuple(t)==cell

def boundary(cells):
    """Signed surface. Reject even cancelling overlaps of more than two faces."""
    surface={}
    for t in cells:
        assert len(set(t))==4
        for i in range(4):
            tri=t[:i]+t[i+1:]
            key=tuple(sorted(tri))
            sign=(-1)**(i+sum(tri[j]>tri[l] for j,l in ((0,1),(0,2),(1,2))))
            if key in surface:
                if surface[key]!=-sign:return None
                surface[key]=0
            else:
                surface[key]=sign
    return {f:s for f,s in surface.items() if s}

def quality(x,M):
    """Diagnostic screen on stored doubles. Uncertain orientations stay out."""
    a,b,c=(x[:,i]-x[:,0] for i in (1,2,3))
    det=(a*np.cross(b,c)).sum(axis=1)
    mag=(abs(a)*(abs(b[:,[1,2,0]]*c[:,[2,0,1]])+abs(b[:,[2,0,1]]*c[:,[1,2,0]]))).sum(axis=1)
    valid=det>16*np.finfo(float).eps*mag
    result=np.zeros((len(x),3))
    if valid.any():result[valid]=measures(x[valid],M[valid])
    return result

def counts(values):
    q,j,L=values.T
    shape=(q<.2)|(j<.05)
    return (len(values),int(np.sum((q<.05)|(j<.0125))),int(np.sum(L>4)),int(shape.sum()),
            int(np.sum(L>1.8)),int(np.sum(shape|(L>1.8))),q.min(),j.min(),L.max())

def cost(q,j,L):
    if not q:return None
    return (int(q<.05 or j<.0125),int(L>4),int(q<.2 or j<.05),int(L>1.8),
            int(q<.2 or j<.05 or L>1.8),max(0,L-1.8)**2+max(0,1-q/.2)**2+max(0,1-j/.05)**2)

zero=(0,)*6
def plus(x,y):
    return tuple(a+b for a,b in zip(x,y))

def best_panels(tables):
    """Choose one shared side diagonal per outgoing ray, checking all panels."""
    # A panel touches at most two rays. Close the ring around A and forget
    # a diagonal once both incident panels have used it.
    todo=Counter(v for B,C,_ in tables for v in (B,C))
    assert all(n<=2 for n in todo.values())
    states={(): (zero,())}
    for B,C,choices in tables:
        todo[B]-=1
        todo[C]-=1
        nxt={}
        for mask,(score,cells) in states.items():
            prior=dict(mask)
            for (p,q),(penalty,ids) in choices.items():
                if prior.get(B,p)!=p or prior.get(C,q)!=q:continue
                ends={**prior,B:p,C:q}
                out=tuple(sorted((b,s) for b,s in ends.items() if todo[b]))
                value=(plus(score,penalty),cells+ids)
                if out not in nxt or value<nxt[out]:nxt[out]=value
        if not nxt:return None
        states=nxt
    return states[()]

def choices(layers,scores):
    """Keep the internal diagonal continuous between successive sections."""
    by_side={}
    for diag in range(2):
        paths={(p,q):(zero,()) for p in (False,True) for q in (False,True)}
        for step in layers:
            nxt={}
            for (d,p,q),plans in step.items():
                if d!=diag or (p,q) not in paths:continue
                previous,used=paths[p,q]
                best=None
                for plan in plans:
                    score=zero
                    for t in plan:
                        if scores[t] is None:break
                        score=plus(score,scores[t])
                    else:
                        value=score,plan
                        if best is None or value<best:best=value
                if best is not None:nxt[p,q]=plus(previous,best[0]),used+best[1]
            paths=nxt
            if not paths:break
        for side,value in paths.items():
            if side not in by_side or value<by_side[side]:by_side[side]=value
    return by_side

class Ineligible(Exception):
    pass

def require(test,reason):
    if not test:raise Ineligible(reason)

class Cavity:
    def __init__(self,rows,pivot,col,stop,faces,panels,oldmeasures,levels=None):
        self.A=int(col[pivot,1])
        self.m=int(col[pivot,13])
        m,A=self.m,self.A
        outgoing={int(v) for f in faces for v in panels[f] if v!=pivot}
        heads={v:int(col[v,1]) for v in outgoing}
        ends={v:int(col[v,13]) for v in outgoing}
        if levels is None:levels=tuple(range(m+1,max(ends.values())))
        require(levels and m<min(levels) and max(levels)<max(ends.values()),'no_span')
        start=min(levels)
        movable=sorted(v for v in outgoing if ends[v]>start)
        require(movable,'no_span')
        require(m>=1 and min(ends.values())>=1,'unadvanced')
        require(len(set(heads.values())|{A})==len(heads)+1,'fused')
        affected={f for f in faces if any(int(v) in movable for v in panels[f])}
        bl=(rows['k']>=start)&np.isin(rows['panel'],list(affected))
        outer=(rows['k']==0)&np.isin(rows['v'],[heads[v] for v in movable]).any(axis=1)
        require(outer.any(),'no_exterior')
        require(not np.any(rows['trace'][bl|outer]),'physical')
        require(np.all(rows['corner'][bl]<3),'strip_or_swap')
        require(not np.any(rows['corner'][rows['k']>=start]>=128),'strip')
        self.rows=rows[bl|outer]
        self.outer=rows[outer]
        self.orig=counts(oldmeasures[bl]),counts(oldmeasures[outer])
        self.base=boundary([tuple(map(int,t)) for t in self.rows['v']])
        assert self.base
        self.x={}
        for r in self.rows:
            for j,vid in enumerate(r['v']):
                self.x[int(vid)]=r['p'][j]
        self.rails={}
        self.birth={}
        self.fraction={}
        require(set(heads[v] for v in movable)<=set(map(int,self.outer['v'].ravel())),'broken_skin')
        cuts=ratios(col[[pivot]*len(movable)],col[movable],stop[[pivot]*len(movable),1],stop[movable,1])
        add=-1
        for v,frac in zip(movable,cuts):
            head=heads[v]
            chain=[]
            self.birth[head]=ends[v]
            for k in levels:
                if k>=ends[v]:continue
                t=frac[k-m]
                self.birth[add]=k
                self.fraction[add]=float(t)
                self.x[add]=self.x[A]+t*(self.x[head]-self.x[A])
                chain.append(add)
                add-=1
            self.rails[head]=chain+[head]
        def rail(v,k):
            if ends[v]<=k:return heads[v]
            if k<start:return A
            return next(w for w in reversed(self.rails[heads[v]]) if self.birth[w]<=k)

        layers=defaultdict(list)
        for r in rows[bl]:
            layers[int(r['panel']),int(r['k'])].append(r)
        self.ring=[]
        lateral=Counter()
        for f in sorted(affected):
            t=list(map(int,panels[f]))
            j=t.index(pivot)
            i,l=(j+1)%3,(j+2)%3
            b,c=t[i],t[l]
            steps=[]
            terminal={}
            for k in range(max(ends[b],ends[c]),start-1,-1):
                group=layers.pop((f,k),[])
                require(len(group)==int(k<=ends[b])+int(k<=ends[c]),'slab_size')
                local={(int(w),int(z)):(int(v),M) for r in group
                       for w,z,v,M in zip(r['corner'],r['station'],r['v'],r['tensor'])}
                require((j,m) in local and local[j,m][0]==A,'column_id')
                ma=local[j,m][1]
                field={A:ma}
                def side(v,o):
                    n=ends[v]
                    require((o,min(k-1,n)) in local and (o,min(k,n)) in local,'levels')
                    a0,M0=local[o,min(k-1,n)]
                    a1,M1=local[o,min(k,n)]
                    if k>=n:require(a1==heads[v],'changed_end')
                    if k==n:terminal[v]=M1-M0
                    if k<n:require(np.array_equal(M0,M1),'varying_tensor')
                    field[a0],field[a1]=M0,M1
                    h0,h1=rail(v,k-1),rail(v,k)
                    for w in (h0,h1):
                        if w<0:
                            field[w]=ma+self.fraction[w]*(M0+terminal[v]-ma)
                    return (a0,a1),(h0,h1)
                B,P=side(b,i)
                C,Q=side(c,l)
                old=[tuple(map(int,r['v'])) for r in group]
                before=None
                if len(old)==2:
                    before=any(B[1] in r and C[0] in r for r in old)
                    require(before!=any(C[1] in r and B[0] in r for r in old),'opposite_side')
                u,v=zip(P,B,C,Q)
                steps.append((u,v,before,field))
            self.ring.append((heads[b],heads[c],steps))
            lateral.update((heads[b],heads[c]))
        require(not layers and all(lateral[v]==2 for v in self.rails),'open_ring')

    def test(self,reverse=False):
        order=lambda v:-v if reverse else v
        cells=[]
        tensors=[]
        def push(t,field):
            cells.append(t)
            tensors.append([field[i] for i in t])
        for r in self.outer:
            t=tuple(map(int,r['v']))
            field=dict(zip(t,r['tensor']))
            for v in t:
                for w in self.rails.get(v,())[:-1]:
                    field[w]=field[self.A]+self.fraction[w]*(field[v]-field[self.A])
            for new in outward(t,self.A,self.rails,order,self.birth):push(new,field)
        nout=len(cells)
        packed=[]
        for B,C,steps in self.ring:
            stack=[]
            for lower,upper,bc,field in steps:
                options=defaultdict(set)
                unique={}
                for move in orders:
                    if (move.index(0)<move.index(3))!=(order(B)<order(C)):continue
                    if bc is not None and (move.index(1)<move.index(2))!=bc:continue
                    first=move.index(0)<move.index(1)
                    last=move.index(3)<move.index(2)
                    for diag in range(2):
                        ids=[]
                        for t in sweep(lower,upper,diag,move):
                            if t not in unique:
                                unique[t]=len(cells)
                                push(t,field)
                            ids.append(unique[t])
                        if ids:options[diag,first,last].add(tuple(ids))
                stack.append(options)
            packed.append((B,C,stack))
        pos=np.asarray([[self.x[i] for i in t] for t in cells])
        values=quality(pos,np.asarray(tensors))
        require((values[:nout,0]>0).all(),'exterior_sign')
        scores=[cost(*row) for row in values]
        result=best_panels([(b,c,choices(stack,scores)) for b,c,stack in packed])
        require(result is not None,'section_sign')
        _,indices=result
        proposal=cells[:nout]+[cells[j] for j in indices]
        require(boundary(proposal)==self.base,'contour')
        return counts(values[list(indices)]),counts(values[:nout])
