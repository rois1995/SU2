"""Pair wall panels by wall identity and classify changes where the aperture changed."""
from pathlib import Path
import numpy as np
from regions import dtype
import csv, subprocess
assert __debug__

def snapshot(path,sha):
    subprocess.run(['sha256sum','--quiet','-c',sha],cwd=path,check=True)
    data=np.concatenate([np.fromfile(path/f'failed-1-{i}.bin',dtype) for i in range(6)])
    assert len(np.unique(data['id']))==len(data)
    def table(name,skip=0):return np.loadtxt(path/(name+'-1.csv'),delimiter=',',dtype=int,skiprows=skip)
    c=np.loadtxt(path/'columns-1.csv',delimiter=',',skiprows=1)
    wall=table('triangles')
    f=table('front')
    tip=c[:,1].astype(int)
    extra=np.setdiff1d(f,tip)
    assert len(np.unique(tip))==len(tip) and np.isin(tip,f).all()
    # Sections::Join puts the primary point first on each consecutive arc.
    slot=np.argsort(tip)
    owners=slot[np.searchsorted(tip[slot],extra)-1]
    count=np.bincount(owners,minlength=len(tip))
    for k in np.unique(owners):assert np.array_equal(extra[owners==k],tip[k]+np.arange(1,count[k]+1))
    primary=f[:len(wall)]
    ends=tip[wall]
    assert np.all((primary==ends)|(primary==ends+count[wall]))
    assert len(f)==len(wall)+2*len(extra)
    print(path,'open',sum(count>0),'added',len(extra),'total',len(data))
    return c,wall,count,data

def compare():
    old,w0,a,d=snapshot(Path('goal_iges5'),'event-1.sha256')
    cur,w,b,h=snapshot(Path('goal_iges6'),'snapshot.sha256')
    assert np.array_equal(w0,w) and np.array_equal(old[:,np.r_[0,2:13,17:22]],cur[:,np.r_[0,2:13,17:22]])
    known=np.loadtxt('goal_iges6/arcs-1.csv',delimiter=',',dtype=int,skiprows=1)
    last=known[cur[known[:,0],13]==known[:,1]]
    assert sorted(last[:,0])==list(np.flatnonzero(b))
    assert np.array_equal(last[:,4],b[last[:,0]]) and np.array_equal(last[:,3],cur[last[:,0],1])
    stages=np.loadtxt('goal_iges6/sectors-1.csv',delimiter=',',skiprows=1)
    start=(stages[:,0]==len(cur)+1)&(stages[:,3]==1)
    eligible=np.zeros(len(cur),bool)
    eligible[stages[start,1].astype(int)]=True
    assert np.all(eligible[b>0])
    lost=(a>0)&(b==0)
    changed=cur[:,13]!=old[:,13]
    print('lost eligible',sum(lost&eligible),'lost at entry',sum(lost&~eligible),'retained',sum((a>0)&(b>0)),'new',sum((a==0)&(b>0)))
    # Disjoint groups. The neighbours are selected by sharing a wall vertex.
    label=np.full(len(w),'other',object)
    label[np.isin(w,w[lost[w].any(axis=1)]).any(axis=1)]='one_ring'
    label[((a>0)&(b>0))[w].any(axis=1)]='retained'
    label[((a==0)&(b>0))[w].any(axis=1)]='new'
    label[(lost&~eligible)[w].any(axis=1)]='lost_initial'
    label[(lost&eligible)[w].any(axis=1)]='lost_on_retry'
    with open('paired-1.csv','w',newline='') as out:
        s=csv.writer(out)
        s.writerow(['job','class','panels','with_depth_change','all','shape','severe','long','over4'])
        for job,rows in ((690410,d),(690424,h)):
            region=np.full(len(rows),'outer',object)
            use=rows['k']>0
            region[use]=label[rows['panel'][use]]
            for g in sorted(set(label)|{'outer'}):
                z=rows[region==g]
                q,j,L=z['q'],z['J'],z['L'].max(axis=1)
                shape=(q<.2)|(j<.05)
                severe=(q<.05)|(j<.0125)
                assert np.all(shape|(L>1.8))
                s.writerow([job,g,sum(label==g),sum((label==g)&changed[w].any(axis=1)),len(z),sum(shape),sum(severe),sum(L>1.8),sum(L>4.)])

if __name__=='__main__':compare()
