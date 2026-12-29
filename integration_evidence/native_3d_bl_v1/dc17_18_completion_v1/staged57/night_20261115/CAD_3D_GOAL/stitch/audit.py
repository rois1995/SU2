"""Reconstruct the applied patch independently from the original node and tetrahedron IDs."""
from itertools import combinations
from pathlib import Path
import ctypes
import csv
import numpy as np
from volume import measures

assert __debug__
reserved=1<<62

def flags(m):
    return (m[:,0]<.2).astype(int)+2*(m[:,1]<.05)+4*(m[:,2]>1.8)

def statistics(f):
    return np.array([len(f),np.count_nonzero(f&1),np.count_nonzero(f&2),np.count_nonzero(f&3),np.count_nonzero(f>=4),np.count_nonzero(f)],dtype=int)

def lengths(x,m,i,j):
    d=x[:,i]-x[:,j]
    a,b=(np.sqrt(np.einsum("ni,nij,nj->n",d,m[:,k],d)) for k in (i,j))
    maximum=np.maximum(a,b)
    r=np.minimum(a,b)/maximum
    return maximum*(2./3.)*(1+r+r*r)/(1+r)

def boundary(tets):
    # Positive oriented 4-tuples induce alternating signs on faces. Disallow excess incidences.
    p=np.asarray([[1,2,3],[0,3,2],[0,1,3],[0,2,1]])
    faces=tets[:,p].reshape(-1,3)
    a,b,c=faces.T
    assert np.all((a!=b)&(a!=c)&(b!=c))
    sign=(a>b)^(a>c)^(b>c)
    keys=np.ascontiguousarray(np.sort(faces,axis=1),dtype='<u8').view('V24').ravel()
    order=np.argsort(keys)
    keys=keys[order]
    sign=sign[order]
    repeat=keys[1:]==keys[:-1]
    assert not np.any(repeat[1:]&repeat[:-1])
    assert np.all(sign[1:][repeat]!=sign[:-1][repeat])
    exterior=~(np.r_[False,repeat]|np.r_[repeat,False])
    return keys[exterior],sign[exterior]

def points_at(ids,keys):
    i=np.searchsorted(ids,keys)
    assert np.array_equal(ids[i],keys)
    return i

def unique_key(row,key):
    assert np.all(row[1:]>row[:-1])
    return points_at(row,key)

def classify(k,faces,x,m,step,slot,metrics,plain,columns,tri,end,target):
    # Each excessive tetrahedron counts once, by its actual longest edge. Other columns below may overlap.
    ids=np.flatnonzero(metrics[:,2]>1.8)
    kind=np.zeros(len(faces),np.uint16)
    if not ids.size:
        return kind
    fact=metrics[ids,2]
    xp,mp=x[ids],m[ids]
    edges=np.array(list(combinations(range(4),2)))
    pair=np.column_stack([lengths(xp,mp,i,j) for i,j in edges])
    assert np.array_equal(fact,pair.max(axis=1)) or np.allclose(fact,pair.max(axis=1),rtol=1.e-13,atol=0.)
    i,j=edges[np.argmax(pair,axis=1)].T
    u,v=slot[ids,i],slot[ids,j]
    lu,lv=step[ids,i],step[ids,j]
    special=(u==3)|(v==3)
    # 1 axial, 2 same station, 3 one-step diagonal, 4 multi-step bridge, 5 H9 auxiliary.
    cls=np.select([special,u==v,lu==lv,np.abs(lu-lv)>1],[5,1,2,4],default=3).astype(np.uint16)
    f=tri[faces[ids]]
    u=f[np.arange(len(ids)),np.minimum(2,u)]
    v=f[np.arange(len(ids)),np.minimum(2,v)]
    a,b=columns[u],columns[v]
    delta=a[:,:3]-b[:,:3]
    def wall_length(t):
        values=t[:,9:][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
        return np.sqrt(np.einsum('ni,nij,nj->n',delta,values,delta))
    la,lb=wall_length(a),wall_length(b)
    hi=np.maximum(la,lb)
    r=np.divide(np.minimum(la,lb),hi,out=np.zeros_like(hi),where=hi>0)
    surface=hi*(2./3.)*(1+r+r*r)/(1+r)
    # Remove relative ray rotation only. Keep both scalar displacements, row fields and curvature constraints fixed.
    def parallel(left,right):
        height_l=np.linalg.norm(xp[np.arange(len(i)),i]-a[:,:3],axis=1)
        height_r=np.linalg.norm(xp[np.arange(len(i)),j]-b[:,:3],axis=1)
        endpoints=np.stack((a[:,:3]+left*height_l[:,None],b[:,:3]+right*height_r[:,None]),axis=1)
        tensors=np.stack((mp[np.arange(len(i)),i],mp[np.arange(len(i)),j]),axis=1)
        return lengths(endpoints,tensors,0,1)
    collinear=np.maximum(parallel(a[:,3:6],a[:,3:6]),parallel(b[:,3:6],b[:,3:6]))
    regular=(cls==3)
    budget=np.sqrt(1.8**2-1.)
    bits=[(plain[ids,2]<=1.8), np.any(end[f]<k,axis=1), np.any(end[f]<target[f],axis=1),
          regular&(surface>budget)&(surface<=1.8),regular&(surface>1.8),
          (~special)&(u!=v)&(collinear<=1.8), np.any(end[f]==k,axis=1)]
    for bit,mask in enumerate(bits,3):
        cls|=mask.astype(np.uint16)<<bit
    kind[ids]=cls
    return kind

class Check:
    def __init__(self):
        self.lib=ctypes.CDLL('../rows.so')
        self.lib.score.restype=ctypes.c_int
        self.lib.score.argtypes=[ctypes.c_int]*4+[ctypes.c_void_p]*8
        self.nextpoint=self.nextcell=reserved+1
        self.recent=[]
        self.totals=[]
        self.rank_crossings=0
        self.repaired=0
        self.minimum=1.
        self.maximum=1.

    def add(self,k,actual,faces,slots,x,base,metric,measured,plain,levels,end,target,nodes,tri,columns):
        n=len(faces)
        native=np.empty((n,6))
        arrays=[np.ascontiguousarray(v,dtype=d) for v,d in zip(
                (columns,tri,faces,slots,x,base,actual['v'],native),('d','i','i','i','d','d','<u8','d'))]
        assert [a.shape for a in arrays]==[(len(columns),15),(len(tri),3),(n,),(n,4),(n,4,3),(n,4,6),(n,4),(n,6)]
        assert faces.min()>=0 and faces.max()<len(tri) and slots.min()>=0 and slots.max()<=3
        assert np.all(actual['id']<reserved) and nodes['id'].max()<reserved
        assert self.lib.score(n,len(columns),len(tri),k,*(a.ctypes.data for a in arrays))==0
        assert np.isfinite(native).all()
        before=flags(measured)
        assert np.array_equal(flags(native[:,3:]),before)
        if k==1:
            self.wall=levels[:,0].copy()
            self.step=np.full(len(nodes),-1,dtype=np.int32)
            ii,jj=np.nonzero(np.arange(levels.shape[1])<=end[:,None])
            self.step[levels[ii,jj]]=jj
            self.owner=np.full(len(tri),-1,dtype=int)
        steps=self.step[points_at(nodes['id'],actual['v'])]
        assert np.array_equal(steps==-1,slots==3)
        owners=actual['owner'].astype(int)
        assert np.all((owners>=0)&(owners<6))
        previous=self.owner[faces]
        assert np.all((previous==-1)|(previous==owners))
        self.owner[faces]=owners
        assert np.array_equal(self.owner[faces],owners)
        kind=classify(k,faces,x,metric,steps,slots,measured,plain,columns,tri,end,target)
        self.recent.append((actual,faces,metric,before,kind))
        if k%2==0:
            self.pair(k,tri,columns,nodes)
            self.recent.clear()
        elif k==max(end):
            self.record(k,before,kind,np.zeros(n,dtype=bool),np.empty(0,dtype=int))
        return np.column_stack((native[:,0]<.2,native[:,1]<.05,native[:,2]>1.8))

    def record(self,k,old,kind,touched,new):
        after=statistics(old[~touched])+statistics(new)
        def detail(tag):
            core=tag&7
            rows=[np.count_nonzero(core==i) for i in range(1,6)]
            rows.extend(np.count_nonzero(tag&(1<<i)) for i in range(3,10))
            return rows
        assert sum(detail(kind)[:5])==(old>=4).sum()
        assert sum(detail(kind[~touched])[:5])+(new>=4).sum()==after[4]
        self.totals.append([k,*statistics(old),*after,touched.sum(),len(new),(new!=0).sum(),(new>=4).sum(),
                            *detail(kind),*detail(kind[~touched])])

    def pair(self,k,tri,columns,nodes):
        points=np.fromfile('points-%d.bin'%k,dtype='<u8').reshape(-1,3)
        output=np.fromfile('cells-%d.bin'%k,dtype='<u8').reshape(-1,8)
        for field,start in ((points,self.nextpoint),(output,self.nextcell)):
            assert np.array_equal(field[:,0],np.arange(start,start+len(field),dtype='<u8'))
        self.nextpoint+=len(points)
        self.nextcell+=len(output)
        if not len(output):
            assert not len(points)
            for s,(actual,f,m,b,t) in enumerate(self.recent):
                self.record(k-1+s,b,t,np.zeros(len(b),dtype=bool),np.empty(0,dtype=int))
            return
        assert len(np.unique(np.sort(points[:,1:],axis=1),axis=0))==len(points)
        assert np.all(self.step[unique_key(nodes['id'],points[:,1:])]==k-1)
        assert np.all((output[:,2]==k-1)|(output[:,2]==k))
        cuts=[]
        for s,(actual,f,m,b,t) in enumerate(self.recent):
            layer=k-1+s
            child=output[output[:,2]==layer]
            panels=np.unique(child[:,1]).astype(int)
            assert np.array_equal(panels,np.unique(output[:,1]))
            assert np.all((panels>=0)&(panels<len(tri)))
            edit=np.zeros(len(tri),dtype=bool)
            edit[panels]=True
            touched=edit[f]
            assert np.all(np.bincount(f[touched],minlength=len(tri))[panels]==3)
            cuts.append(actual['v'][touched])
            gids=child[:,3:7]
            extra=gids>=reserved
            ends=np.repeat(gids[:,:,None],2,axis=2)
            ends[extra]=points[unique_key(points[:,0],gids[extra]),1:]
            # Index by (panel, global ID) to retain both side-dependent tensors of a sharp crease.
            def compound(panel,node):
                pairs=np.empty(node.shape+(2,),dtype='<u8')
                pairs[...,0]=np.asarray(panel).reshape((-1,)+(1,)*(node.ndim-1))
                pairs[...,1]=node
                return pairs.view('V16').ravel()
            oldkey=compound(f[touched],actual['v'][touched])
            newkey=compound(child[:,1],ends)
            order=oldkey.argsort()
            index=order[points_at(oldkey[order],newkey)]
            row=m[touched].reshape(-1,3,3)[index].reshape(-1,4,2,3,3).mean(axis=2)
            xp=nodes['xyz'][unique_key(nodes['id'],ends)].mean(axis=2)
            result=measures(xp,row.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]])
            new=flags(result)
            assert np.array_equal(new,child[:,7])
            self.record(layer,b,t,touched,new)
            if layer==1:
                base=tri[child[:,1]]
                surface=np.all(ends[:,:3,0]==nodes['id'][self.wall[base]],axis=1)
                assert np.array_equal(child[surface,1],panels)
                tet=xp[surface]
                area=np.cross(tet[:,1]-tet[:,0],tet[:,2]-tet[:,0])
                ratio=np.einsum("ni,ni->n",area,tet[:,3]-tet[:,0])/np.linalg.norm(area,axis=1)
                ratio/=columns[tri[panels],7].mean(axis=1)
                assert np.all((ratio>=.9)&(ratio<=1.08))
                self.minimum=min(self.minimum,ratio.min())
                self.maximum=max(self.maximum,ratio.max())
            owners=self.owner[child[:,1]]
            hitpoint=unique_key(points[:,0],gids[extra])
            incident=np.unique(np.column_stack((hitpoint,np.repeat(child[:,1].astype(int),extra.sum(axis=1)))),axis=0)
            assert np.all(np.bincount(incident[:,0],minlength=len(points))==2)
            if s==0:
                across=self.owner[incident[:,1]].reshape(-1,2)
                self.rank_crossings+=np.count_nonzero(across[:,0]!=across[:,1])
            assert np.all(owners>=0)
        old_surface=boundary(np.vstack(cuts))
        new_surface=boundary(output[:,3:7])
        assert all(np.array_equal(a,b) for a,b in zip(old_surface,new_surface)),"Open or reversed cavity face"
        self.repaired+=len(output)
        print("PATCH",k,"original",sum(map(len,cuts)),"replacements",len(output),"boundary",len(old_surface[0]),flush=True)

    def save(self,expected):
        counts=['cells','q','J','shape','length','any']
        causes=['axial','level','diagonal','bridge','aux','interface','past_end','shortened','reserve','wall_long','parallel','at_end']
        header=['k']+['old_'+key for key in counts]+counts+['retired','new','new_bad','new_long']
        header+=['original_'+key for key in causes]+['kept_'+key for key in causes]
        assert all(len(row)==len(header) for row in self.totals)
        with open("effect.csv","w") as file:
            csv.writer(file,lineterminator='\n').writerows([header,*self.totals])
        total=np.sum(self.totals,axis=0)
        assert np.array_equal(total[1:7],expected)
        assert self.repaired==self.nextcell-reserved-1==total[14]
        print("HEIGHT min max",self.minimum,self.maximum)
        print("ADDED points, shared between owners",self.nextpoint-reserved-1,self.rank_crossings)
        for name,value in zip(header[1:],total[1:]):
            print("TOTAL",name,int(value))
        assert np.all(total[8:13]<=total[2:7]) and total[12]<total[6]
