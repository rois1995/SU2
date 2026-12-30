"""Measure non-overlapping trial replacements without publishing a mesh."""
from pathlib import Path
from collections import Counter,defaultdict
import csv,sys
import numpy as np
from stars_at_end import load,bit
from advance import Cavity,Ineligible,measures
from bridges import select
assert __debug__

names='cells severe over4 shape large any qmin jmin lmax'.split()
def no_loss(new,old):
    return all(a<=b for a,b in zip(new[1:6],old[1:6])) and new[6]>=min(.2,old[6]) and new[7]>=min(.05,old[7]) and new[8]<=max(1.8,old[8])

def schedules(p,col,faces,panel,mode):
    if mode=='all':
        yield None
        return
    m=int(col[p,13])
    end=int(col[panel[faces],13].max())
    for i in range(m+1,end):
        yield (i,)

def trial(folder,event,out,mode='all',bound=1.8):
    assert mode in ('all','single')
    d,bad=load(folder,event)
    col=np.loadtxt(folder/f'columns-{event}.csv',delimiter=',',skiprows=1)
    panel=np.loadtxt(folder/f'triangles-{event}.csv',delimiter=',',dtype=int)
    stop=np.loadtxt(folder/f'stopping-{event}.csv',delimiter=',',skiprows=1)
    assert col.shape==(len(stop),22) and panel.min()==0 and panel.max()==len(col)-1
    i,j,below,above,key,n=select(bad)
    low=bad['v'][i,below]
    L=bad['L'][i,j]
    high=defaultdict(float)
    for v,z in zip(low,L):high[int(v)]=max(float(z),high[int(v)])
    sites=defaultdict(list)
    for k,v in enumerate(col[:,1]):sites[int(v)].append(k)
    on=(d['keep'][:,None]&bit)!=0
    a,b=np.nonzero(on)
    v=d['v'][a,b]
    order=np.argsort(v,kind='stable')
    ids=v[order]
    faces=defaultdict(list)
    for f,t in enumerate(panel):
        for k in t:faces[int(k)].append(f)
    old=np.concatenate([measures(z['p'],z['tensor']) for z in np.array_split(d,len(d)//40000+1)])
    report=Counter()
    changed=set()
    used=Counter()
    fields=['v','max_bridge','outcome','primary','reason','m','added','reverse']
    for group in ('old_bl','old_ext','new_bl','new_ext'):
        fields.extend(group+'_'+k for k in names)
    if mode!='all':fields.append('levels')
    stream=csv.writer(out)
    stream.writerow(fields)
    for A in sorted(high,key=lambda a:(-high[a],a)):
        if high[A]<=bound:continue
        index=sites.get(A,[])
        ix=a[order[np.searchsorted(ids,A,'left'):np.searchsorted(ids,A,'right')]]
        assert len(ix)>0
        args=[None]*3
        extra=[]
        try:
            if len(index)!=1:raise Ineligible('ambiguous' if index else 'internal')
            p=index[0]
            args=[p,int(stop[p,0]),int(col[p,13])]
            candidates=[]
            failures=set()
            for levels in schedules(p,col,faces[p],panel,mode):
                try:
                    plan=Cavity(d[ix],p,col,stop,faces[p],panel,old[ix],levels)
                except Ineligible as error:
                    failures.add(str(error))
                    continue
                for reverse in [False,True]:
                    try:
                        bl,ext=plan.test(reverse)
                        joint=no_loss(bl,plan.orig[0]) and no_loss(ext,plan.orig[1])
                        def delta(j):
                            return bl[j]+ext[j]-plan.orig[0][j]-plan.orig[1][j]
                        score=(not (joint and delta(5)<0),delta(1),delta(2),delta(3),delta(5),
                               max(bl[-1],ext[-1]),reverse)
                        candidates.append((score,levels,plan,bl,ext))
                    except Ineligible as error:failures.add(str(error))
            if not candidates:raise Ineligible('+'.join(sorted(failures)) or 'no_span')
            score,levels,plan,bl,ext=min(candidates,key=lambda x:x[0])
            reject,reverse=score[0],score[-1]
            extra=[len(plan.fraction),int(reverse),*plan.orig[0],*plan.orig[1],*bl,*ext]
            if levels:extra+=['+'.join(map(str,levels))]
            if reject:raise Ineligible('quality')
            owned=set(plan.rows['id'])
            if owned&changed:raise Ineligible('conflict')
            changed.update(owned)
            for x,y in zip(plan.orig,(bl,ext)):
                used.update({name:b-a for name,a,b in zip(names[:6],x,y)})
            label='admitted'
        except Ineligible as error:label=str(error)
        report[label]+=1
        data=[A,high[A],label,*args,*extra]
        stream.writerow(data+['']*(len(fields)-len(data)))
    print('candidates',sum(report.values()),'bridges',len(i),'old tets replaced',len(changed))
    print('outcomes',dict(report),'changes',dict(used))
if __name__=='__main__':
    folder,event=Path(sys.argv[1]),int(sys.argv[2])
    with open(sys.argv[3],'x',newline='') as out:
        trial(folder,event,out,*([sys.argv[4],float(sys.argv[5])] if len(sys.argv)>4 else []))
