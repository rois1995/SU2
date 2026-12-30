"""Measure overlength edges spanning multiple stations. Read the six signed owner ledgers."""
import csv
import numpy as np
from regions import a,b,distinct,edge_ids,edge_groups,summarize,read,write
assert __debug__

def select(d):
    edge=edge_ids(d['v'])
    length=d['L']
    use,multiplicity=distinct(edge,length,(d['k']>0)[:,None] & (length>1.8))
    i,j=np.unravel_index(use,length.shape)
    bridge=d['role'][i,j]==4
    i,j=i[bridge],j[bridge]
    gap=d['station'][i,a[j]].astype(int)-d['station'][i,b[j]]
    lo,hi=np.where(gap>0,b[j],a[j]),np.where(gap>0,a[j],b[j])
    assert np.all(np.abs(gap)>1) and np.all(d['station'][i,hi]<255)
    return i,j,lo,hi,edge[i,j],multiplicity[bridge]

def report():
    d,pop,ranks=read()
    i,j,l,h,key,n=select(d)
    source=d['v'][i,l]
    k=d['station'][i,l].astype(int)
    end=d['station'][i,h].astype(int)
    length=d['L'][i,j]
    low=d['p'][i,l]
    high=d['p'][i,h]
    size=np.linalg.norm(high-low,axis=1)
    names=['last','depth','collision','layer','volume','other']
    cols=np.loadtxt('columns.csv',delimiter=',',skiprows=1,ndmin=2)
    stops=np.loadtxt('stopping.csv',delimiter=',',skiprows=1,ndmin=2)
    assert len(stops)==len(cols)
    # A renamed or angular site need not be the primary top in columns.csv.
    # An unambiguous owner requires both global ID and unsplit station.
    tops=cols[:,1].astype(np.uint64)
    order=np.argsort(tops,kind='stable')
    left=np.searchsorted(tops[order],source,side='left')
    right=np.searchsorted(tops[order],source,side='right')
    slot=order[np.minimum(left,len(tops)-1)]
    known=(right==left+1)&(cols[slot,13]==k)
    cause=np.where(known,stops[slot,0],5).astype(int)
    reach=stops[slot,1]/cols[slot,12]
    assert np.isin(cause,range(len(names))).all() and (k>=1).all()
    ref=list(csv.DictReader(open('edges.csv')))
    assert sum(int(x['distinct']) for x in ref if x['zone']=='BL' and x['role']=='bridge')==len(i)
    severe=length>4.
    assert sum(int(x['distinct']) for x in ref if x['zone']=='BL' and x['role']=='bridge' and x['bin']=='>4')==severe.sum()
    result=[]
    for category,cut in [('all',np.ones(len(i),bool)),('above4',severe)]:
        for index,label in enumerate(names+['total']):
            s=cut if label=='total' else cut&(cause==index)
            if not s.any():continue
            worst=np.argmax(np.where(s,length,0.))
            w=s&known
            result.append([category,label,s.sum(),n[s].sum(),len(np.unique(source[s])),w.sum(),np.sum(w&(reach<.5)),
                           np.median((end-k)[s]),(end-k)[s].max(),np.median(length[s]),length[worst],
                           np.median(size[s]),size[worst],source[worst],k[worst],end[worst],
                           np.sum(np.ceil(length[s]/1.8).astype(int)-1),*summarize(edge_groups(key[s]))])
    header='population cause distinct incidences low_sites identified below_half median_gap max_gap median_L max_L median_distance worst_distance worst_site first last minimum_cuts components isolated p95 maximum'
    write('bridge',header,result)
    for row in result:
        if row[0]=='above4':print(*row[:9],row[10],row[16:])

def test():
    from regions import dtype
    data=np.zeros(4,dtype=dtype)
    data['v']=[[3,1,7,9],[7,4,3,2],[5,4,6,9],[4,2,7,8]]
    data['station']=[[2,2,5,4],[5,2,2,5],[2,2,3,1],[2,5,5,3]]
    data['k']=[5,5,3,0]
    data['L'][:,1]=[4.,5.,1.81,10.]
    data['role'][:,1]=[4,4,3,0]
    i,j,l,h,key,n=select(data)
    assert len(key)==1 and (i[0],j[0],l[0],h[0],n[0])==(1,1,2,0,2)

if __name__=='__main__':
    test()
    report()
