"""Compose both sides of the actual H8 front, including every replacement from 690022."""
import sys
import os
from pathlib import Path
import numpy as np
from itertools import combinations

sys.path.insert(0,os.getcwd())
from stars import sidecar
from volume import measures

assert __debug__
parent=np.dtype([('v','<u8',4),('x','<f8',(4,3)),('m','<f8',(4,6))]+
                [(name,'<u8') for name in ('layer','owner','terminal','fixed','bridge','flags')])
assert parent.itemsize==368
signed=Path('../../goal_stitch1')
start=(signed/'audit.py').read_text()
def replace(src,old,new):
    assert src.count(old)==1,old
    return src.replace(old,new)
start=replace(start,"        self.lib=ctypes.CDLL('../rows.so')","        self.lib=ctypes.CDLL('../../goal_stitch1/rows.so')")
start=replace(start,'            self.record(layer,b,t,touched,new)',
              '''            self.record(layer,b,t,touched,new)
            self.store(layer,child[:,0],gids,self.owner[child[:,1]],xp,row,new,nodes)''')
exec(compile(start,'audit.py','exec'))

class Collect(Check):
    def __init__(self):
        super().__init__()
        self.stream=open('band.bin','wb')
        self.source=open('source.bin','wb')
        self.counts=[]
        self.bands=[]

    def rows(self,k,actual,f,m,b,levels,end,nodes,tri,columns):
        before=flags(b)
        if k==1:
            self.wall=levels[:,0].copy()
            self.owner=np.full(len(tri),-1,dtype=int)
            self.col=np.full(len(nodes),-1,dtype=int)
            self.step=np.full(len(nodes),-1,dtype=int)
            i,j=np.nonzero(np.arange(levels.shape[1])<=end[:,None])
            self.col[levels[i,j]]=i
            self.step[levels[i,j]]=j
            self.final=nodes['id'][levels[np.arange(len(end)),end]]
            self.end=end
            self.stop=end[tri].min(axis=1)
        owners=actual['owner'].astype(int)
        assert np.all((owners>=0)&(owners<6))
        assert np.all((self.owner[f]==-1)|(self.owner[f]==owners))
        self.owner[f]=owners
        assert np.array_equal(self.owner[f],owners)
        self.recent.append((actual,f,m,before,nodes))
        if k%2==0:
            self.pair(k,tri,columns,nodes)
            self.recent.clear()
        elif k==max(end):
            self.record(k,before,nodes,np.zeros(len(f),bool),np.empty(0,dtype=int))
            self.recent.clear()

    def record(self,k,old,nodes,touched,new):
        self.counts.append(statistics(old[~touched])+statistics(new))
        actual,f,m,b,_=self.recent[(k-1)%2]
        assert np.array_equal(old,b)
        selected=(self.stop[f]<=k)&~touched
        if not np.any(selected): return
        a=actual[selected]
        xyz=nodes['xyz'][unique_key(nodes['id'],a['v'])]
        self.store(k,a['id'],a['v'],a['owner'],xyz,m[selected],old[selected],nodes)

    def store(self,k,ids,v,owner,x,m,flags_before,nodes):
        slot=np.zeros_like(v,dtype=int)
        original=v<reserved
        slot[original]=unique_key(nodes['id'],v[original])
        col=np.where(original,self.col[slot],-1)
        step=np.where(original,self.step[slot],-1)
        terminal=(col>=0)&(self.end[col]==step)
        keep=np.any(terminal,axis=1)
        if not np.any(keep): return
        c,s=col[keep],step[keep]
        fixed=np.zeros(len(c),dtype='<u8')
        bridge=fixed.copy()
        for bit,(i,j) in enumerate(combinations(range(4),2)):
            both=(c[:,i]>=0)&(c[:,j]>=0)
            fixed[both&(c[:,i]==c[:,j])]|=1<<bit
            bridge[both&(np.abs(s[:,i]-s[:,j])>1)]|=1<<bit
        tensor=m[keep].reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]
        self.append(ids[keep],v[keep],x[keep],tensor,k,owner[keep],terminal[keep],fixed,bridge,flags_before[keep])

    def append(self,ids,v,x,m,layer,owner,terminal,fixed,bridge,bad):
        data=np.empty(len(v),dtype=parent)
        data['v'],data['x'],data['m']=v,x,m
        data['layer'],data['owner']=layer,owner
        data['terminal']=terminal@np.asarray([1,2,4,8])
        data['fixed'],data['bridge'],data['flags']=fixed,bridge,bad
        assert (v<2**63).all() and (data['terminal']>0).all() and (data['owner']<6).all()
        data.tofile(self.stream)
        ids.astype('<u8').tofile(self.source)
        self.bands.append(statistics(bad))

    def finish(self,nodes,pre,original,m6):
        assert np.array_equal(self.final,original)
        fix=np.genfromtxt('effect.csv',delimiter=',',names=True,dtype=None)
        names=['cells','q','J','shape','length','any']
        assert np.array_equal(np.column_stack([fix[k] for k in names]),self.counts)
        base=np.sum(self.counts,axis=0)
        print('BL after 690022',base)
        print('BL band',np.sum(self.bands,axis=0))
        self.bands=[]
        _,p,b=sidecar(Path('after.bin'))
        index=unique_key(p['id'],self.final)
        wall=unique_key(nodes['id'],self.final)
        assert np.array_equal(p['xyz'][index],nodes['xyz'][wall])
        assert np.array_equal(p['metric'][index],nodes['metric'][wall])
        skin=np.zeros(len(p),dtype=bool)
        skin[index]=True
        outer=[]
        for i in range(0,len(b),50000):
            cells=b[i:i+50000]
            local=unique_key(p['id'],cells['v'])
            x,m=p['xyz'][local],p['metric'][local]
            bad=flags(measures(x,m))
            outer.append(statistics(bad))
            terminal=skin[local]
            use=terminal.any(axis=1)
            if np.any(use):
                self.append(cells['id'][use],cells['v'][use],x[use],m[use],0,cells['owner'][use],terminal[use],0,0,bad[use])
        total=np.sum(outer,axis=0)
        print('H8 initial',total)
        print('H8 band',np.sum(self.bands,axis=0))
        assert np.array_equal(total,[249611,569,506,652,6591,6784] if m6 else [3257622,353012,337499,357714,233055,446139])
        self.stream.close()
        self.source.close()
        np.savetxt('baseline.txt',[base,total,4*np.bincount(pre['owner'],minlength=6)+1000,
                                   np.bincount(b['owner'],minlength=6)],fmt='%d')

def assemble():
    # Keep the signed unpacking of the actual owner, cut and original wall.
    code=(signed/'replay.py').read_text()
    scope={'source':Path('verify.py').read_text()}
    exec(code[code.index('def change('):code.index("change('census=Census()")],scope)
    src=scope['source']
    src=replace(src,'census=Census()', '''audit=Collect()
columns=np.column_stack([info[field] for field in ("x","y","z","dx","dy","dz","miter","h0","growth")]+[p["metric"][indices(p["id"],ids)]])''')
    src=replace(src,'census.add(actual,faces,k,bad)','audit.rows(k,actual,faces,M+plus,result,levels,end,nodes,tri,columns)')
    src=replace(src,'verify(census)',"audit.finish(nodes,sidecar(Path('outer.bin'))[2],info['front'],m6)")
    exec(compile(src,"verify.py","exec"),globals())
if __name__=='__main__': assemble()
