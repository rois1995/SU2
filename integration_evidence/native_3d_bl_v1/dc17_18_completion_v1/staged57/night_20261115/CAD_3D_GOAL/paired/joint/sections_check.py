"""Replay branch birth, level increments and section populations independently of the observer."""
import csv
import math
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from engineering.overview import read,verify
assert __debug__

def steps(h,g,cap,count):
    d=0.
    for k in range(1,count+1):
        gap=cap-d
        assert gap>1.e-15 and gap>=.25*h
        step=min(h,gap)
        yield k,d,step
        d+=step
        h*=g

def reconstruct(col,sector,entries):
    h,g,t=(float(col[name]) for name in ('h0','growth','target_T'))
    n=int(col['layers'])
    cut,reach,density=(float(sector[name]) for name in ('cut','reach','density'))
    assert 0<cut<reach<=t+1.e-12*t and int(sector['open'])==1 and not int(sector['blocked'])
    assert sorted(entries)==list(range(min(entries),n+1)) and min(entries)>1
    radius=0.
    for k,d,step in steps(h,g,t,n):
        if k not in entries: continue
        if radius==0.:
            assert d==cut
            first=step/h
        radius+=step
        assert int(entries[k]['intervals'])==math.ceil(radius*density)
    assert d+step==reach and int(entries[n]['first'])==int(col['front'])
    return first,int(entries[n]['intervals'])

def check():
    col=dict(h0=1,growth=2,target_T=6,layers=3,front=20)
    s=dict(cut=1,reach=6,density=.5,open=1,blocked=0)
    arcs={2:dict(intervals=1),3:dict(intervals=3,first=20)}
    assert reconstruct(col,s,arcs)==(2.,3)
    arcs[3]['intervals']=1
    try:reconstruct(col,s,arcs)
    except AssertionError: return
    raise AssertionError('restart of normal growth was not detected')

def recorded(path,name):
    return verify(path,(path/'receipt.list').read_text().splitlines(),name)

def event(folder,num,reference):
    disk=folder.name=='replay'
    evidence=folder.parent if disk else folder
    def load(stem):
        path=recorded(folder,f'{stem}-{num}.csv')
        if disk:
            assert path.read_bytes()==recorded(evidence,f'{stem}-2.csv').read_bytes(),stem
        return read(path)
    sectors=load('sectors')
    arcs=load('arcs')
    candidates={}
    for s in sectors:
        key=int(s['previous'])
        v=int(s['column'])
        stage=candidates.setdefault(key,{})
        assert v not in stage
        stage[v]=s
    accepted={}
    opened=[]
    for old,stage in candidates.items():
        assert old==(opened[-1] if opened else int(reference['columns'])+1)
        accepted={v:s for v,s in stage.items() if int(s['open'])}
        opened.append(len(accepted))
        assert opened[-1]<old
    table={}
    total=0
    extents=[]
    for arc in arcs:
        count=int(arc['intervals'])
        k=int(arc['level'])
        v=int(arc['column'])
        first=int(arc['first'])
        assert count>0 and k>1 and v in accepted
        by_level=table.setdefault(v,{})
        assert k not in by_level
        by_level[k]=arc
        extents.append((first,first+count))
        total+=count
    extents.sort()
    assert all(x[1]<y[0] for x,y in zip(extents,extents[1:]))
    assert set(accepted)==set(table)
    which={}
    with recorded(folder,f'columns-{num}.csv').open() as f:
        for i,col in enumerate(csv.DictReader(f)):
            if i in accepted:which[i]=col
    assert len(which)==len(accepted) and i+1==int(reference['columns'])
    result=[reconstruct(which[v],s,table[v]) for v,s in accepted.items()]
    outer=sum(n for ratio,n in result)
    assert outer+int(reference['columns'])-int(reference['merged'])==int(reference['skin'])
    assert total==int(reference['extra_sites'])
    ratio=[f for f,n in result]
    return [num,len(opened),opened[0] if opened else 0,len(accepted),len(arcs),total,len(arcs)+total,outer,
            min(ratio,default=0),max(ratio,default=0)]

if __name__=='__main__':
    check()
    if len(sys.argv)>1:
        root=Path(sys.argv[1])
        disk=root.name=='replay'
        data=read((root.parent if disk else root)/'fronts.csv')
        assert len(data)==2
        w=csv.writer(sys.stdout,lineterminator='\n')
        w.writerow('event trials opened kept arcs extra_sites ray_points extra_front min_step_over_h0 max_step_over_h0'.split())
        for n,r in enumerate(data[-1:] if disk else data,1):w.writerow(event(root,n,r))
