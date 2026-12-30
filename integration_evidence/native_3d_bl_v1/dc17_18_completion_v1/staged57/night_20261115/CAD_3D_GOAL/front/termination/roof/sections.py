"""Audit whether sampling the top edge at every intermediate station can suffice."""
from pathlib import Path
import numpy as np
import csv,sys
from contour import ratios,bounds,check
from bridges import select
from regions import dtype,write
assert __debug__

def match(cols,ids,level):
    primary=cols[:,1].astype(np.uint64)
    order=np.argsort(primary,kind='stable')
    lo,hi=np.searchsorted(primary[order],ids,'left'),np.searchsorted(primary[order],ids,'right')
    column=order[np.minimum(lo,len(order)-1)]
    return column,(hi==lo+1)&(cols[column,13]==level)

def study(folder):
    def read(name):
        return np.loadtxt(folder/(name+'.csv'),skiprows=1,delimiter=',',ndmin=2)
    cols=read('columns')
    stop=read('stopping')
    assert cols.shape[1]==22 and stop.shape==(len(cols),3)
    front=np.loadtxt(folder/'front.csv',delimiter=',',dtype=np.uint64,ndmin=2)
    assert front.max()<2**32
    other=np.roll(front,-1,axis=1)
    skin=((np.minimum(front,other)<<32)|np.maximum(front,other)).ravel()
    fail=[]
    for r in range(6):
        path=folder/f'failed-{r}.bin'
        assert path.stat().st_size%dtype.itemsize==0
        fail.append(np.fromfile(path,dtype))
    d=np.concatenate(fail)
    del fail
    i,j,l,h,key,mult=select(d)
    source,target=d['v'][i,l],d['v'][i,h]
    left,ok1=match(cols,source,d['station'][i,l])
    right,ok2=match(cols,target,d['station'][i,h])
    edge=np.isin(key,skin)
    use=edge&ok1&ok2
    length=d['L'][i,j]
    for critical,tag in [(False,'all'),(True,'>4')]:
        k=(length>4.) if critical else np.ones(len(i),bool)
        lookup=[r for r in csv.DictReader((folder/'edges.csv').open()) if r['zone']=='BL' and
                r['role']=='bridge' and (not critical or r['bin']==tag)]
        assert k.sum()==sum(int(r['distinct']) for r in lookup)
        assert np.sum(k&edge)==sum(int(r['on_skin']) for r in lookup)
        print(tag,'distinct,skin,matched',k.sum(),np.sum(k&edge),np.sum(k&use))
    a,b=left[use],right[use]
    if not len(a):return
    cuts=ratios(cols[a],cols[b],stop[a,1],stop[b,1])
    L=length[use]
    low,high=bounds(cuts,L)
    jump=(cols[b,13]-cols[a,13]).astype(int)
    head=stop[a,0].astype(int)
    tail=stop[b,0].astype(int)
    rows=[]
    for limit in [1.8,4.]:
        for label,subset in [('any',np.ones(len(L),bool)),('nominal',(head==1)&(tail==1)),('obstacle',(head>1)|(tail>1))]:
            sample=(L>limit)&subset
            if not sample.any():continue
            worst=np.argmax(np.where(sample,low,-1.))
            def number(cond):return int(np.sum(sample&cond))
            ratio=stop[a,1]/stop[b,1]
            rows.append([limit,label,sample.sum(),number(L>1.8*jump),number(low>1.8),number(high<=1.8),
                         number(low>4.),number(high<=4.),number(ratio>=.9),number(ratio<.5),
                         np.median(ratio[sample]),np.median((cols[a,10]/cols[b,10])[sample]),
                         np.median(jump[sample]),L[sample].max(),low[worst],high[worst],
                         jump[worst],source[use][worst],target[use][worst],*cols[a[worst],2:5]])
    write('bounds','min_L population measured insufficient_slots impossible_18 safe_18 impossible_4 safe_4 ratio90 ratio_below50 median_depth_ratio median_h0_ratio median_jump max_L worst_lower upper_at_worst jump low_id high_id x y z',rows)
    for row in rows:
        if row[1]=='any':print('station',*row[:8],row[14])
    assert np.all(low>0.) and np.all(high<=L)

if __name__=='__main__':
    check()
    study(Path(sys.argv[1]))
