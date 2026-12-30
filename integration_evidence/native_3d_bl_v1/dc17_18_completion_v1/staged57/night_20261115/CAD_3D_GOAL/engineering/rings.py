"""Classify long exterior edges using every stored incidence, including remote sectors."""
from pathlib import Path
import csv
import hashlib
import sys
import numpy as np
assert __debug__
g=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(g/'engineering/replay'))
from regions import a,b,dtype,edge_ids,length_names,cuts

opposite=np.array([sorted(set(range(4))-{i,j}) for i,j in zip(a,b)])

def summarize(volume,owner,skin):
    key=edge_ids(volume['v'])
    cells,loc=np.where(volume['L']>cuts[0])
    edges,index,count=np.unique(key[cells,loc],return_inverse=True,return_counts=True)
    lo,hi=np.zeros(len(edges)),np.zeros(len(edges))
    lo.fill(np.inf)
    np.minimum.at(lo,index,volume['L'][cells,loc])
    np.maximum.at(hi,index,volume['L'][cells,loc])
    assert np.array_equal(lo,hi), np.max(hi-lo)
    bits=np.zeros(len(edges),np.uint8)
    np.bitwise_or.at(bits,index,1<<owner[cells])
    many=bits&(bits-1)!=0
    # In a closed link each opposite vertex has degree two. Missing or
    # physical sectors leave endpoints of degree one.
    rim=volume['v'][cells[:,None],opposite[loc]]
    assert len(edges)<2**32
    ports=(index.astype(np.uint64)[:,None]<<32)|rim
    nodes,degree=np.unique(ports,return_counts=True)
    assert (degree<=2).all()
    ends=np.bincount((nodes[degree==1]>>32).astype(int),minlength=len(edges))
    assert np.isin(ends,[0,2]).all(),np.unique(ends,return_counts=True)
    interface=np.isin(edges,skin)
    assert (ends[interface]==2).all()
    attached=np.zeros(len(edges),bool)
    np.logical_or.at(attached,index,(volume['skin'][cells]&((1<<a[loc])|(1<<b[loc])))!=0)
    assert attached[interface].all()
    kind=np.where(interface,'interface',np.where(ends!=0,'open',np.where(many,'mpi','local')))
    return edges,hi,count,kind,many,attached,index,cells,loc

def verify(folder,manifest,name):
    f=folder/name
    assert hashlib.sha256(f.read_bytes()).hexdigest()+'  '+name in manifest,f
    return f

def run(folder):
    source=g/'checkpoints'/folder.parent.name/folder.name
    manifest=(folder/'verified.sha256').read_text().splitlines()
    raw=verify(folder,manifest,'raw.sha256').read_text().splitlines()
    parts=[]
    for rank in range(6):
        path=verify(source,raw,f'failed-{rank}.bin')
        assert path.stat().st_size%dtype.itemsize==0
        data=np.fromfile(path,dtype)
        parts.append(data[data['k']==0])
    del data
    volume=np.concatenate(parts)
    owner=np.repeat(np.arange(6),list(map(len,parts)))
    if (folder/'front.csv').exists():
        skin=np.loadtxt(verify(folder,manifest,'front.csv'),delimiter=',',dtype=np.uint64,ndmin=2)
    else:
        f=verify(folder,manifest,'triangles.csv')
        panels=np.loadtxt(f,delimiter=',',dtype=int,ndmin=2)
        f=verify(folder,manifest,'columns.csv')
        top=np.loadtxt(f,delimiter=',',usecols=[1],dtype=np.uint64,skiprows=1)
        skin=top[panels]
    left,right=skin,np.roll(skin,-1,axis=1)
    keys=np.unique((np.minimum(left,right)<<32)|np.maximum(left,right))
    edges,L,count,kind,many,attached,index,cells,loc=summarize(volume,owner,keys)
    with verify(folder,manifest,'edge_totals.csv').open() as f:
        record,=(row for row in csv.DictReader(f) if row['zone']=='outer')
    assert int(record['long'])==len(edges) and int(record['incidences'])==count.sum()
    bars=np.searchsorted(cuts,L)
    strong=(volume['q']<.05)|(volume['J']<.0125)
    longest=volume['L'][cells].argmax(axis=1)==loc
    assert longest.sum()==(volume['L'].max(axis=1)>1.8).sum()
    print(folder.name,len(edges),'outer edges,',strong.sum(),'severe shape failures,',
          (strong&(volume['L'].max(axis=1)<=1.8)).sum(),'without L')
    with (folder/'rings.csv').open('w',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['link','distinct','incidences','multi_owner','attached',*length_names[1:],
                      'strict_cells_by_longest','severe_by_longest','L_max','u','v','degree'])
        for label in ('interface','open','mpi','local'):
            group=kind==label
            if not group.any():continue
            worst=np.argmax(L*group)
            selected=cells[group[index]&longest]
            record=[label,group.sum(),count[group].sum(),many[group].sum(),attached[group].sum(),
                    *np.bincount(bars[group],minlength=6)[1:],len(selected),strong[selected].sum(),
                    L[worst],int(edges[worst])>>32,int(edges[worst])&0xffffffff,count[worst]]
            print(*record)
            out.writerow(record)

def test():
    r=np.zeros(4,dtype=dtype)
    r['v']=[[0,1,2,3],[0,1,3,4],[0,1,4,2],[5,6,7,8]]
    r['skin'][:]=3
    r['L'][:,0]=2.
    for ranks,expect in (([0,0,1,0],'mpi'),([1,1,1,1],'local')):
        e,L,n,k,*_=summarize(r,np.array(ranks),np.array([(5<<32)|6],np.uint64))
        assert list(k)==[expect,'interface'] and list(n)==[3,1]
    assert list(summarize(r[1:],np.arange(3),[])[3])==['open','open']
if __name__=='__main__':
    test()
    for path in sys.argv[1:]:run(Path(path))
