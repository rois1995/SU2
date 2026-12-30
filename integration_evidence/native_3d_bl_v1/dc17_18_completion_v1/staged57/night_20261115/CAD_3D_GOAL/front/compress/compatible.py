"""Reconcile both endpoint metrics and select a compatible set of two-sided contractions."""
import csv
from collections import Counter
import sys
from pathlib import Path
import numpy as np
from audit import cell,examine,score,signed
assert __debug__

def envelope(a,b):
    # The positive and negative spectral parts of A-B are both positive
    # semidefinite. Thus each source can only gain directional resolution.
    idx=np.array([[0,1,2],[1,3,4],[2,4,5]])
    x,y=a[idx],b[idx]
    w,u=np.linalg.eigh(x-y)
    common=.5*(x+y+(u*np.abs(w))@u.T)
    for r in x,y:
        assert np.linalg.eigvalsh(common-r).min()>=-64*np.finfo(float).eps*np.linalg.norm(common)
    assert np.linalg.eigvalsh(common).min()>0.
    return common[np.triu_indices(3)]

def reconcile(old,a,b,p):
    # RowMetric::At adds the difference from the original support to the
    # local column metric. Apply the same update to each retained incident.
    outer=old[old['level']==0]
    support=[]
    for v in (a,b):
        values=outer['metric'][outer['v']==v]
        if not len(values) or not np.all(values==values[0]):return 'sensor',[]
        support.append(values[0])
    metric=envelope(*support)
    mask=np.isin(old['v'],[a,b])
    new=old[mask.sum(axis=1)==1].copy()
    for v,tensor in zip((a,b),support):
        at=new['v']==v
        new['metric'][at]+=metric-tensor
        new['metric'][at&(new['level']==0)[:,None]]=metric
        new['p'][at]=p
        new['v'][at]=a
    summary=[]
    for side,tag in [(True,'layer'),(False,'outer')]:
        before=score(old[(old['level']!=0)==side])
        after=score(new[(new['level']!=0)==side])
        if np.any(after>before):return tag,[]
        summary.extend((int(before[4]-after[4]),int(before[2]-after[2]),int(before[3]-after[3])))
    return 'eligible',summary

def run(folder):
    signed(folder,'raw.sha256','verified.sha256')
    parts=[np.fromfile(signed(folder,f'ends-{i}.bin','raw.sha256'),dtype=cell) for i in range(6)]
    data=np.concatenate(parts)
    owner=np.repeat(np.arange(len(parts)),list(map(len,parts)))
    with signed(folder,'pairs.csv','verified.sha256').open() as f:
        candidates={(int(r['a']),int(r['b'])) for r in csv.DictReader(f)}
    # The saved geometric screen gives only point proposals. Rerun the
    # actual topology, sign, volume, offset and quality checks before using one.
    with signed(folder,'columns.csv','verified.sha256').open() as f:
        columns={int(row['front']):np.array([float(row[c]) for c in ('dx','dy','dz')]) for row in csv.DictReader(f)}
    stats=Counter()
    proposal=[]
    if not (folder/'line.csv').exists():
        assert not candidates
        return
    with (folder/'line.csv').open() as f:
        for record in csv.DictReader(f):
            if record['status']!='candidate':continue
            a,b=int(record['a']),int(record['b'])
            assert (a,b) in candidates
            p=np.array([float(record[c]) for c in 'xyz'])
            keep=np.isin(data['v'],[a,b]).any(axis=1)
            old=data[keep]
            assert examine(old,a,b,p)=='candidate'
            ends=[old['p'][old['v']==i][0] for i in (a,b)]
            for v,x in zip((a,b),ends):
                assert abs((p-x)@columns[v])<=256*np.finfo(float).eps*(np.linalg.norm(ends)+np.linalg.norm(p-x))
            status,delta=reconcile(old,a,b,p)
            stats[status]+=1
            if status!='eligible':continue
            rank_count=len(np.unique(owner[keep]))
            n=int((np.isin(old['v'],[a,b]).sum(axis=1)==2).sum())
            proposal.append((-(delta[0]+delta[3]),-(delta[1]+delta[4]),-n,float(record['ratio']),
                             a,b,delta,rank_count,set(old['id'])))
    locked=set()
    with (folder/'compatible.csv').open('w',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow('a b selected_offline ratio owners cells removed bl_strict bl_shape bl_L outer_strict outer_shape outer_L'.split())
        for gain,shape,neg_n,ratio,a,b,delta,rank_count,ids in sorted(proposal):
            chosen=not locked.intersection(ids)
            if chosen:
                locked.update(ids)
                stats.update(dict(independent=1,removed=-neg_n,saved_strict=-gain,saved_shape=-shape,
                                  mpi=int(rank_count>1),unchanged_strict=int(gain==0)))
            out.writerow([a,b,int(chosen),ratio,rank_count,len(ids),-neg_n,*delta])
    print(folder.name,dict(stats))

def test():
    a=np.array([1.,0.,0.,2.,0.,3.])
    b=np.array([3.,0.,0.,1.,0.,2.])
    assert np.array_equal(envelope(a,b),[3,0,0,2,0,3])
    b[1]=.9
    assert np.allclose(envelope(b,a),envelope(a,b))
if __name__=='__main__':
    test()
    for f in sys.argv[2:]:run(Path(f))
