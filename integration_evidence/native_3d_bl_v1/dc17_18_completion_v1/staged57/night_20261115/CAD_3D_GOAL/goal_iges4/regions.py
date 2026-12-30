"""Offline measurements on final cells with at least one original strict failure."""
import csv
import sys
from pathlib import Path
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

assert __debug__
dtype = np.dtype([('id','<u8'),('v','<u8',4),('p','<f8',(4,3)),('q','<f8'),('J','<f8'),('vol','<f8'),
                  ('L','<f8',6),('tangent','<f8',6),('normal','<f8',6),('panel','<u4'),
                  ('k','u1'),('marker','u1'),('skin','u1'),('stop','u1'),('crease','u1'),('partial','u1'),
                  ('station','u1',4),('role','u1',6),('reserved','u1',4)])
assert dtype.itemsize == 328
a,b = np.tril_indices(4,-1)
names = ('outer','section','column','diagonal','bridge','apex')
cuts = (1.8,1.9,2.,2.5,4.)
ratios = np.array([.25,.5,.75,.9,.95,1.])
shape_names = ('<25%','25-50%','50-75%','75-90%','90-95%','95-100%','pass')
length_names = ('pass','1.8-1.9','1.9-2','2-2.5','2.5-4','>4')

def write(name, header, rows):
    with open(name+'.csv','w',newline='') as stream:
        out=csv.writer(stream,lineterminator='\n')
        out.writerow(header.split())
        out.writerows(rows)

def bins(q,j,length):
    return [np.searchsorted(ratios*limit,x,side='right') for x,limit in ((q,.2),(j,.05))]+[np.searchsorted(cuts,length)]

def labels(n,x,y):
    if not n:
        return np.empty(0,dtype=int)
    graph=coo_matrix((np.ones(len(x),dtype=bool),(x,y)),shape=(n,n))
    return connected_components(graph,directed=False)[1]

def neighbors(v):
    # Sorted triples include faces shared by different MPI owners.
    f = np.sort(v,axis=1)[:,[[0,1,2],[0,1,3],[0,2,3],[1,2,3]]].reshape(-1,3)
    order = np.lexsort(f.T)
    f = f[order]
    paired = (f[1:]==f[:-1]).all(axis=1)
    assert not (paired[1:] & paired[:-1]).any()
    return order[:-1][paired]//4, order[1:][paired]//4

def groups(mask,x,y):
    inside=mask[x]&mask[y]
    idx=np.cumsum(mask)-1
    return labels(mask.sum(),idx[x[inside]],idx[y[inside]])

def edge_ids(v):
    assert np.max(v)<2**32 and (np.diff(np.sort(v,axis=1).astype(np.int64),axis=1)>0).all()
    lo=np.minimum(v[:,a],v[:,b])
    hi=np.maximum(v[:,a],v[:,b])
    return (lo.astype(np.uint64)<<32)|hi.astype(np.uint64)

def edge_groups(edges):
    vertices,idx=np.unique(np.r_[edges>>32,edges&0xffffffff],return_inverse=True)
    lo,hi=np.split(idx,2)
    return labels(len(vertices),lo,hi)[lo]

def summarize(classes):
    n=np.bincount(classes)
    return [len(n),np.sum(n==1),int(np.percentile(n,95)) if len(n) else 0,n.max(initial=0)]

def read():
    r=[]
    tally=np.zeros((258,7))
    owner=[]
    for rank in range(6):
        path=Path(f'failed-{rank}.bin')
        assert path.stat().st_size%dtype.itemsize==0
        data=np.fromfile(path,dtype)
        c=np.loadtxt(f'census-{rank}.csv',ndmin=2,delimiter=',')
        assert (c[:,1]>0).all() and (c[:,-1]>0).all()
        index=c[:,0].astype(int)
        assert np.array_equal(index,np.unique(index))
        tally[index]+=c[:,1:]
        actual=np.where(data['k'],data['k'],np.where(data['skin'],256,257))
        q=data['q']<.2
        j=data['J']<.05
        l=data['L'].max(axis=1)>1.8
        assert (q|j|l).all() and np.isin(actual,index).all()
        for i,mask in enumerate([q,j,l,q|j,q|j|l],2):
            assert np.array_equal(np.bincount(actual[mask],minlength=258)[index],c[:,i])
        ext=np.loadtxt(f'outer-after-1-{rank}.csv',delimiter=',',dtype=str,ndmin=2,
                       usecols=(0,1,2,3),comments=None)
        assert ext[-1,0]=='total'
        counts=np.array(Path(f'outer-after-1-{rank}.csv').read_text().splitlines()[-1].split(',')[1:7],int)
        assert np.array_equal(counts,c[index>=256,1:7].sum(axis=0))
        r.append(data)
        owner.extend([rank]*len(data))
    d=np.concatenate(r)
    for field in ('p','q','J','vol','L','normal','tangent'):
        assert np.isfinite(d[field]).all()
    assert (d['vol']>0).all() and (d['L']>0).all() and not d['reserved'].any()
    assert (d['role']<len(names)).all() and np.array_equal((d['role']>0).all(axis=1),d['k']>0)
    assert len(np.unique(d['id']))==len(d)
    return d,tally,np.array(owner)

def classify(d):
    k,skin,stop=d['k'],d['skin'],d['stop']
    bl=k!=0
    early=(stop&28)!=0
    roof=skin!=0
    return {'all':np.ones(len(d),bool),'BL':bl,'BL1':k==1,'BL1-10':bl&(k<=10),'BL11-20':(k>=11)&(k<=20),
            'BL21+':k>20,'strip':bl&((d['crease']&128)!=0),'sheet':bl&((d['crease']&128)==0),'interior':bl&~roof,'pinched':bl&(d['partial']!=0),'end':bl&roof,
            'end_early':bl&early,'end_collision':bl&((stop&4)!=0),'end_layer':bl&((stop&8)!=0),
            'end_volume':bl&((stop&16)!=0),'end_depth':bl&roof&(stop==2),'crease_convex':bl&((d['crease']&2)!=0),
            'crease_concave':bl&((d['crease']&4)!=0),'transfer':~bl&roof,'exterior':~bl&~roof,
            'outer':~bl,**{f'patch{i}':d['marker']==i for i in np.unique(d['marker'][bl])}}

def distinct(key,length,valid):
    # Sort equal keys by decreasing metric value. Break exact ties by stable incidence order.
    use=np.flatnonzero(valid)
    values=length.ravel()[use]
    k=key.ravel()[use]
    ordered=use[np.lexsort((-values,k))]
    ordered_keys=key.ravel()[ordered]
    first=np.flatnonzero(np.r_[True,ordered_keys[1:]!=ordered_keys[:-1]]) if len(ordered) else np.array([],int)
    return ordered[first],np.diff(np.r_[first,len(ordered)])

def near_diagonal(data):
    high=data['L']>1.8
    return ((data['q']>=.2)&(data['J']>=.05)&(data['skin']==0)&(data['partial']==0)&
            (high.sum(axis=1)==1)&(data['L'].max(axis=1)<=1.9)&
            ((data['role']==3)&high&(data['tangent']<=1.8)&(data['normal']<=1.)).any(axis=1))

def check():
    from physical import check as verify_geometry
    verify_geometry()
    v=np.array([[4,3,2,1],[2,5,4,3],[6,7,8,2],[7,4,5,9]],np.uint64)
    x,y=neighbors(v)
    assert summarize(groups(np.ones(4,bool),x,y))==[3,2,1,2]
    assert summarize(groups(np.array([1,0,1,1],bool),x,y))==[3,3,1,1]
    ids=edge_ids(v)
    assert len(np.unique(ids))==20
    i,n=distinct(np.array([1,2,3,2,2]),np.array([3,5,1,9,7]),np.ones(5,bool))
    assert i.tolist()==[0,3,2] and n.tolist()==[1,3,1]
    assert summarize(edge_groups(np.array([1,2,3,(4<<32)+5],np.uint64)))==[2,1,2,3]
    assert bins([.05,.2],[.0125,.05],[1.8,1.9,2,2.5,4,5])[2].tolist()==list(range(6))
    assert all(t.tolist()==[1,6] for t in bins([.05,.2],[.0125,.05],[])[:2])
    sample=np.zeros(4,dtype)
    sample['L'][:,1]=[1.82,1.83,1.87,1.9]
    sample['q']=.2
    sample['J']=.05
    sample['role'][:,1]=[3,3,2,3]
    sample['normal'][:,1]=[.99,1.01,1,1]
    sample['skin'][3]=2
    assert near_diagonal(sample).tolist()==[True,False,False,False]

def analyze():
    d,pop,owners=read()
    panels=np.loadtxt('triangles.csv',delimiter=',',dtype=int,ndmin=2)
    cols=np.loadtxt('columns.csv',delimiter=',',skiprows=1,ndmin=2)
    stops=np.loadtxt('stopping.csv',delimiter=',',skiprows=1,ndmin=2)
    assert panels.shape[1]==3 and cols.shape==(len(stops),22)
    assert np.array_equal(np.unique(panels),np.arange(len(cols))) and np.isfinite(cols).all()
    assert (stops[:,1]>=0).all() and (stops[:,0]<=4).all()
    pts=cols[panels,2:5]
    areas=np.linalg.norm(np.cross(pts[:,1]-pts[:,0],pts[:,2]-pts[:,0]),axis=1)*.5
    assert (areas>0).all()
    from wall_depth import report
    report(panels,areas,cols,stops,write)
    def area(mask):
        f=np.unique(d['panel'][mask])
        return areas[f[f!=0xffffffff]].sum()
    key=edge_ids(d['v'])
    skin=np.loadtxt('front.csv',delimiter=',',dtype=np.uint64,ndmin=2) if Path('front.csv').exists() else cols[panels,1].astype(np.uint64)
    left,right=skin, np.roll(skin,-1,axis=1)
    interface=np.unique((np.minimum(left,right)<<32)|np.maximum(left,right))
    length=d['L']
    worst=length.argmax(axis=1)
    longest=length.max(axis=1)
    long=length>1.8
    q=d['q']<.2
    j=d['J']<.05
    shape=q|j
    length_fail=long.any(axis=1)
    assert (shape|length_fail).all()
    masks=classify(d)
    from physical import report as dimensions
    dimensions(d,panels,cols,masks,write)
    category=bins(d['q'],d['J'],longest)
    types=d['role'].copy()
    # Resolve exact edges of the outer skin independently from other outer edges.
    outer=(d['k']==0)
    ls=1<<a
    rs=1<<b
    attach=d['skin'][:,None]
    attached=(attach&(ls|rs))!=0
    types[outer[:,None]&attached]=6
    skin_edge=np.isin(key,interface)
    types[outer[:,None]&skin_edge]=7
    role_names=names+('attachment','interface')
    for mask,title in ((masks['BL'],'BL'),(masks['transfer'],'transfer'),(masks['exterior'],'exterior')):
        target=pop[1:256].sum(axis=0) if title=='BL' else pop[256 if title=='transfer' else 257]
        counts=[np.sum(m&mask) for m in (q,j,length_fail,shape,masks['all'])]
        assert np.array_equal(counts,target[1:6])
        print(title,'total',int(target[0]),'rejected',counts,'volume',d['vol'][mask].sum(),target[-1])
    write('population','k cells q J L shape any volume',[[i,*values[:6].astype(np.int64),values[-1]]
                                                          for i,values in enumerate(pop) if values[0]])
    count_header='cells q J L shape only_L both volume area q_min J_min L_max'
    def counts(m):
        size=m.sum()
        return [size,*[np.sum(x&m) for x in (q,j,length_fail,shape,~shape,shape&length_fail)],
                d['vol'][m].sum(),area(m),d['q'][m].min(initial=np.inf),d['J'][m].min(initial=np.inf),
                longest[m].max(initial=0)]
    hist=[]
    edge_hist=[]
    edge_summary=[]
    roles=[]
    col=np.arange(len(d))
    principal=types[col,worst]
    for name,m in masks.items():
        if not m.any(): continue
        for metric,labels0,idx in zip(('q','J','L'),(shape_names,shape_names,length_names),category):
            sizes=np.bincount(idx[m],minlength=len(labels0))
            volumes=np.bincount(idx[m],weights=d['vol'][m],minlength=len(labels0))
            hist.extend((name,metric,label,n,v) for label,n,v in zip(labels0,sizes,volumes))
        roles.append([name,'all',*counts(m)])
        for k,rname in enumerate(role_names):
            sel=m&(principal==k)
            if sel.any(): roles.append([name,rname,*counts(sel)])
        ref,multiplicity=distinct(key,length,m[:,None]&long)
        idx=np.unravel_index(ref,length.shape)
        loc=length[idx]
        long_edges=key[idx]
        codes=np.searchsorted(cuts,loc)
        edge_summary.append([name,len(ref),multiplicity.sum(),multiplicity.max(initial=0),
                             len(np.unique(key[q&m])),len(np.unique(key[j&m])),len(np.unique(key[shape&m])),
                             len(np.unique(key[m])),*summarize(edge_groups(long_edges))])
        for number in [-1,*np.unique(types[idx])]:
            keep=np.ones(len(ref),bool) if number<0 else types[idx]==number
            for part in range(1,len(length_names)):
                s=keep&(codes==part)
                e=ref[s]
                edge_hist.append([name,'all' if number<0 else role_names[number],length_names[part],
                                  s.sum(),multiplicity[s].sum(),skin_edge.ravel()[e].sum(),
                                  d['tangent'].ravel()[e].max(initial=0),d['normal'].ravel()[e].max(initial=0)])
        if name=='all':
            order=np.argsort(-loc)[:30]
            top=[]
            for pos in order:
                row,slot=idx[0][pos],idx[1][pos]
                r=d[row]
                i,t=a[slot],b[slot]
                top.append([loc[pos],int(multiplicity[pos]),role_names[types[row,slot]],int(skin_edge[row,slot]),
                            r['k'],r['marker'],r['stop'],r['q'],r['J'],r['tangent'][slot],r['normal'][slot],
                            r['v'][i],r['v'][t],*r['p'][i],*r['p'][t]])
            write('worst_edges','L incidences role skin k marker stop q J tangent normal a b ax ay az bx by bz',top)
    write('histogram','zone metric bin cells volume',hist)
    write('by_role','zone longest_role '+count_header,roles)
    write('edges','zone role bin distinct incidences on_skin max_tangent max_normal',edge_hist)
    summary='regions singleton p95 largest'
    write('edge_totals','zone long incidences maximum q_touch J_touch shape_touch any_touch '+summary,edge_summary)
    x,y=neighbors(d['v'])
    cross=owners[x]!=owners[y]
    near=near_diagonal(d)
    family={'q':q,'J':j,'shape':shape,'L':length_fail,'only_L':~shape,
            'q_below_half':d['q']<.1,'J_below_half':d['J']<.025,'L_over_2.5':longest>2.5,'L_over_4':longest>4}
    details=[]
    components=[]
    for name in ('all','BL','transfer','exterior','outer'):
        m=masks[name]
        for title,sub in [('any',m),*family.items()]:
            keep=m&sub
            if not keep.any(): continue
            g=groups(keep,x,y)
            n=np.bincount(g)
            components.append([name,title,*summarize(g),np.sum(keep[x]&keep[y]&cross),*counts(keep)])
            if name=='all' and title=='any':
                # Count only isolated edges with no severe or non-diagonal overrun in any incident row.
                values,inv=np.unique(key[long],return_inverse=True)
                parts=edge_groups(values)
                solo=np.bincount(parts)[parts]==1
                eligible=np.zeros(len(d),bool)
                eligible[np.nonzero(long)[0][solo[inv]]]=True
                severe_incidence=np.bincount(inv,weights=(~near)[np.nonzero(long)[0]])>0
                candidate=solo&~severe_incidence
                assert not (candidate&~solo).any()
                print('isolated BL diagonals at 1.9, pure incidences only',int(candidate.sum()),
                      'cells',int(candidate[inv].sum()),'all mild cells',int(near.sum()),
                      'connected to other strict failures by face',int((near&eligible&(n[g]>1)).sum()),
                      'strict remainder',int(len(d)-candidate[inv].sum()))
            if name not in ('all','BL') or title not in ('any','q','J','L','shape'): continue
            rows=np.flatnonzero(keep)
            severity={'q':-d['q'],'J':-d['J'],'shape':-np.minimum(d['q']/.2,d['J']/.05),
                      'L':longest,'any':np.maximum.reduce([.2/d['q'],.05/d['J'],longest/1.8])}
            worst_index=rows[np.argmax(severity[title][keep])]
            pick=np.r_[np.argsort(-n)[:8],g[np.searchsorted(rows,worst_index)]]
            for i in np.unique(pick):
                chosen=rows[g==i]
                bbox=d['p'][chosen]
                z=d['k'][chosen]
                ids=d['marker'][chosen]
                selection=np.zeros(len(d),bool)
                selection[chosen]=True
                details.append([name,title,i,int(worst_index in chosen),z.min(),z.max(),
                                '+'.join(str(r) for r in np.unique(ids)),np.unique(owners[chosen]).size,
                                *bbox.min(axis=(0,1)),*bbox.max(axis=(0,1)),*counts(selection)])
    write('regions','zone metric '+summary+' shared_faces '+count_header,components)
    write('largest','zone metric group worst kmin kmax markers ranks xmin ymin zmin xmax ymax zmax '+count_header,details)
    print('strict',len(d),'of',int(pop[:,0].sum()),'long edges',edge_summary[0][1],'components',components[0][2])

if __name__=='__main__':
    check()
    if sys.argv[1:]!=['--check']: analyze()
