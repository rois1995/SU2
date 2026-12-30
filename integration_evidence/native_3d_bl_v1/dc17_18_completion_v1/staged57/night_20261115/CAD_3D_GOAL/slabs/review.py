"""Rebuild each swept interval from its unchanged rays and independently audit its replacement."""
from band import parent, flags, statistics, boundary, measures, points_at
from pathlib import Path
import numpy as np
import csv
import time
import ctypes


def key(group, ids):
    joint=np.empty(ids.shape+(2,),dtype='<u8')
    joint[...,0]=group[:,None]
    joint[...,1]=ids
    return joint.view('V16').ravel()


def field(group, ids, parent_key, order, old, knots):
    # The same point can have different prescribed metrics in different rows.
    added=ids>=2**63
    cut=knots[points_at(knots["id"],ids[added])]
    a,b=ids.copy(),ids.copy()
    a[added],b[added]=cut["ends"].T
    t=np.zeros(ids.shape)
    t[added]=cut["t"]
    i,j=[order[points_at(parent_key,key(group,nodes))].reshape(ids.shape) for nodes in (a,b)]
    for name in ('x','m'):
        values=old[name].reshape(-1,old[name].shape[2])
        yield (1.-t[:,:,None])*values[i]+t[:,:,None]*values[j]


def report_requests():
    dt=[("ends","<u8",2),("length","<f8"),("count","<u8"),("reject","<u8")]
    need=np.fromfile("requests.bin",dtype=dt)
    assert (need["length"]>1.8).all() and (need["ends"][:,0]<need["ends"][:,1]).all()
    assert np.isin(need["reject"],[0,1,2,3,4,8]).all()
    def report(name,data):
        print(name,len(data),"kept/BL/outer/both/fixed/open",
              *(np.count_nonzero(data["reject"]==j) for j in (0,1,2,3,4,8)))
    report("ALL",need)
    report("LONG",need[need["length"]>3.6])
    if Path.cwd().name=="hlp":
        proof=np.genfromtxt("../forced-initial.csv",names=True,delimiter=",")
        info=np.genfromtxt("columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
        positions={int(r["wall"]):i for i,r in enumerate(info)}
        a,b=[np.array([positions[int(v)] for v in proof[name]]) for name in ('a','b')]
        depth=np.minimum(info["target_T"],info["h0"]*(info["growth"]**info["layers"]-1)/(info["growth"]-1))
        ok=np.ones(len(a),bool)
        for v,name in ((a,"Ta"),(b,"Tb")):
            ok&=(depth[v]-proof[name])**2<=1.e-24*(1+depth[v]**2)
        assert ok.sum()==602
        front=np.sort(np.column_stack([info["front"][i[ok]] for i in (a,b)]),axis=1)
        look={tuple(pair):i for i,pair in enumerate(need["ends"].tolist())}
        match=np.array([look.get(tuple(t),-1) for t in front])
        print("retained depths",len(front),"absent from section requests",np.sum(match<0))
        report("FORCED",need[match[match>=0]])
        i=proof["minP1"][ok].argmax()
        print("worst",front[i],"bound",proof["minP1"][ok][i],
              "request",need[match[i]] if match[i]>=0 else None)
    return need


def volume(x):
    v=np.linalg.det(x[:,1:]-x[:,:1])
    assert (v>0).all()
    return v


def counts(cell_flags,offset):
    terms=[cell_flags&1,cell_flags&2,cell_flags&3,cell_flags&4,cell_flags]
    return np.column_stack([np.add.reduceat((t!=0).astype(int),offset) for t in terms])


def verify():
    assert __debug__
    data=np.memmap('band.bin',mode='r',dtype=parent)
    assert len(data)*8==Path('source.bin').stat().st_size
    start=time.monotonic()
    lib=ctypes.CDLL('../rows.so')
    lib.improve.argtypes=[ctypes.c_void_p,ctypes.c_uint64]
    lib.improve.restype=ctypes.c_int
    assert lib.improve(data.ctypes.data,len(data))==0
    print("solver seconds",time.monotonic()-start)
    need=report_requests()
    knots=np.fromfile('knots.bin',dtype=[('id','<u8'),('ends','<u8',2),('t','<f8')])
    kept=need[need['reject']==0]
    assert len(knots) and np.all(knots['id']>=2**63) and np.all(knots['id'][1:]>knots['id'][:-1])
    assert np.all((knots['t']>0)&(knots['t']<1))
    assert np.array_equal(knots["ends"],np.repeat(kept["ends"],kept["count"].astype(int),axis=0))
    child=np.fromfile('new.bin',dtype='<u8').reshape(-1,7)
    assert len(child) and (child[1:,0]>=child[:-1,0]).all() and (child[:,1]<=len(data)).all()
    base=child[:,0].astype(int)
    starts,new_start=np.unique(base,return_index=True)
    end=child[new_start,1].astype(int)
    assert (end>starts).all() and (starts[1:]>=end[:-1]).all()
    assert np.array_equal(end[np.searchsorted(starts,base)],child[:,1])
    sizes=end-starts
    old_start=np.cumsum(sizes)-sizes
    retired=np.arange(sizes.sum())+np.repeat(starts-old_start,sizes)
    old=data[retired]
    labels=np.repeat(starts,sizes)
    assert np.all(old["layer"]!=1) and np.array_equal(old["layer"],data["layer"][labels])
    assert np.array_equal(old["owner"],data["owner"][labels])
    assert np.array_equal(old["terminal"]>>32,data["terminal"][labels]>>32)
    assert np.all(sizes[old['layer'][old_start]==0]==1)

    ids=child[:,2:6]
    assert np.array_equal(np.unique(ids[ids>=2**63]),knots['id'])
    before=boundary(old["v"])
    after=boundary(ids)
    assert all(np.array_equal(a,b) for a,b in zip(before,after)), "Oriented exterior changed"
    print("oriented boundary",len(before[0]))
    pairs=key(labels,old['v'])
    order=pairs.argsort()
    pairs=pairs[order]
    same=np.flatnonzero(pairs[1:]==pairs[:-1])
    for name in ("x","m"):
        values=old[name].reshape(-1,old[name].shape[2])
        assert np.array_equal(values[order[same]],values[order[same+1]])
    results=[]
    volumes=[]
    for i in range(0,len(ids),30000):
        part=slice(i,i+30000)
        x,m=field(base[part],ids[part],pairs,order,old,knots)
        volumes.append(volume(x))
        results.append(measures(x,m))
    scale=volume(old['x'])
    residual=abs(np.concatenate(volumes).sum(dtype=np.longdouble)/scale.sum(dtype=np.longdouble)-1)
    print("volume relative residual",float(residual))
    assert residual<1.e-10
    values=np.concatenate(results)
    assert np.array_equal(flags(values),child[:,6])
    prior=measures(old["x"],old["m"])
    assert np.array_equal(flags(prior),old["flags"])
    assert np.all(counts(child[:,6],new_start)<=counts(old["flags"],old_start))
    for j,limit in enumerate((.2,.05,1.8)):
        sign=1 if j==2 else -1
        worst=np.maximum(sign*limit,np.maximum.reduceat(prior[:,j]*sign,old_start))
        tested=np.maximum.reduceat(values[:,j]*sign,new_start)
        assert np.all(tested<=worst+1.e-11*np.maximum(1.,np.abs(worst)))

    bl,outer,limits,owners=np.loadtxt('baseline.txt',dtype=np.int64)
    outer_new=data['layer'][base]==0
    net=owners+np.bincount(data["owner"][base[outer_new]].astype(int),minlength=6)
    net-=np.bincount(old["owner"][old["layer"]==0].astype(int),minlength=6)
    assert np.all(net<=limits)
    print("exterior counts",net,"limits",limits)
    for name,baseline in (("BL",bl),("H8",outer)):
        a=statistics(old["flags"][(old["layer"]==0)==(name=="H8")])
        b=statistics(child[(outer_new==(name=="H8")),6])
        assert np.all(b[1:]<=a[1:])
        print("FINAL",name,"before",*baseline,"retired",*a,"added",*b,"after",*(baseline-a+b))
        if name=="H8":
            assert net.sum()==(baseline-a+b)[0]
    with open("changes.csv","w") as stream:
        writer=csv.writer(stream,lineterminator="\n")
        fields=["count","q","J","shape","length","any"]
        writer.writerow(["k"]+["old_"+f for f in fields]+fields)
        for k in range(int(data["layer"].max())+1):
            writer.writerow([k,*statistics(old["flags"][old["layer"]==k]),*statistics(child[data["layer"][base]==k,6])])
    print("VERIFIED",len(starts),"groups",len(old),"retired",len(child),"added")


verify()
