"""Report layer coverage and its physical support independently of quality failures."""
import csv
import numpy as np

def measure(panels, areas, cols, stops, marker, specs):
    name=('last','depth','collision','layer','volume')
    why=stops[:,0].astype(int)
    depth=stops[:,1]
    h,cap,end,g=cols[:,10],cols[:,12],cols[:,13].astype(int),cols[:,21]
    assert len(marker)==len(panels)==len(areas) and set(marker)==set(range(len(specs)))
    assert np.isin(why,np.arange(len(name))).all() and (g>1.).all() and (h>0).all() and (cap>0).all()
    simulated=np.zeros_like(depth)
    step=h.copy()
    for k in range(1,end.max()+1):
        active=k<=end
        gap=cap-simulated
        assert np.all((gap[active]>1.e-15)&(gap[active]>=.25*step[active]))
        simulated[active]+=np.minimum(gap[active],step[active])
        step*=g
    assert np.allclose(depth,simulated,rtol=1.e-12,atol=0.)
    ratio=depth/cap
    assert (ratio>=0).all() and (ratio<=1.+1.e-12).all()
    rows=[]
    worst=[]
    for group in [-1,*range(len(specs))]:
        part=panels if group<0 else panels[marker==group]
        area=areas if group<0 else areas[marker==group]
        title='all' if group<0 else specs[group][0]
        used=np.unique(part)
        for tag,test in [('all',why>=0),('early',why>=2),*[(s,why==i) for i,s in enumerate(name)]]:
            vertices=used[test[used]]
            if not len(vertices): continue
            order=vertices[np.argsort(ratio[vertices],kind='stable')]
            labels=test[part]
            footprint=labels.any(axis=1)
            rows.append([title,tag,len(vertices),len(used),footprint.sum(),len(part),area[footprint].sum(),area.sum(),
                         (area*labels.mean(axis=1)).sum(),end[vertices].min(),*np.quantile(ratio[vertices],[0,.1,.5]),
                         (ratio[vertices]<.5).sum(),(ratio[vertices]<.9).sum(),h[vertices].min(),h[vertices].max()])
            if tag in ('all','early'): continue
            for i in order[:5]:
                worst.append([title,tag,int(cols[i,0]),*cols[i,2:5],int(stops[i,2]),h[i],end[i],depth[i],cap[i],ratio[i]])
    return rows,worst

def report(panels,areas,cols,stops,write):
    marker=np.loadtxt('panels.csv',dtype=int,ndmin=1)
    with open('markers.csv') as stream: specs=list(csv.reader(stream))
    a,b=measure(panels,areas,cols,stops,marker,specs)
    write('coverage','patch cause vertices total panels faces area patch_area area_share kmin min p10 median below50 below90 h0_min h0_max',a)
    write('early','patch cause id x y z crease h0 k reached cap ratio',b)

def test():
    c=np.ones((4,22))
    c[:,10]=.1
    c[:,13]=[2,1,1,2]
    c[:,21]=2.
    s=np.array([[1,.3,0],[2,.1,1],[3,.1,2],[4,.3,1]])
    args=(np.array([[0,1,2],[1,2,3]]),np.array([3.,6.]),c,s,np.array([0,1]),[['p'],['q']])
    rows,worst=measure(*args)
    assert rows[1][0:6]==['all','early',3,4,2,2] and rows[1][6:9]==[9.,9.,8.]
    assert worst[1][1]=='collision' and worst[2][1]=='layer' and worst[3][1]=='volume'
    s[0,1]=.5
    try: measure(*args)
    except AssertionError: return
    raise AssertionError('Changed growth went undetected')

if __name__=='__main__': test()
