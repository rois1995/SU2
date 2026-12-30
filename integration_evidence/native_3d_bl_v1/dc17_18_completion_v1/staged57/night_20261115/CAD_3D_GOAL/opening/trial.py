"""Re-plan the two unchanged surfaces. Compare all cells to the control before volume motion."""
from pathlib import Path
import numpy as np
from limit import obstruction
import subprocess,sys
assert __debug__
home=Path(__file__).resolve().parent
kind=sys.argv[1]
assert kind in ("m6","hlp")
record=home.parent/"goal_direction1"/kind
sys.path.insert(0,str(record.parent))
work=(record.parent/"work.py").read_text()
init=work[work.index('src=(home/'):work.index('def incidence(')]
init=init.replace('home/','record.parent/').replace('exec((record.parent/"input.py").read_text())','')
exec(init)
reader=work[work.index('from volume import report'):work.index('for label,c,tr,nodes in')]
exec(reader.replace('home/','record.parent/'))
previous=home.parent/("goal_integral1" if kind=="m6" else "goal_integral2")
c=table(previous/"columns.csv")
tr=np.loadtxt(previous/"triangles.csv",delimiter=",",dtype=int)
for name in ("plan.dat","frame.dat"):
    Path(name).symlink_to(record/name)
subprocess.run([str(home/"frame"),"frame"],check=True)
history,fields=[np.loadtxt(folder/"control.csv",delimiter=",") for folder in (record,Path("."))]
assert history.shape==fields.shape==(len(c),20)
assert np.all(np.isfinite(fields)) and np.array_equal(fields[:,0],np.arange(len(c)))
assert np.array_equal(history[:,1],c["wall"])
assert np.array_equal(history[:,0:6],fields[:,0:6]) and np.array_equal(history[:,7:17],fields[:,7:17])
assert np.array_equal(history[:,19],fields[:,19])
for col,tag in [(6,"local"),(17,"fixed"),(18,"local raw")]:
    delta=fields[:,col]-history[:,col]
    print(tag,"larger smaller min max",sum(delta>0),sum(delta<0),delta.min(),delta.max())
    assert np.all(delta>=-1.e-6*history[:,col])
x=fields[:,2:5]
assert np.array_equal(x,np.column_stack([c[j] for j in "xyz"]))
for col,tag in [(5,"h0"),(6,"target_T"),(7,"dx"),(8,"dy"),(9,"dz"),(10,"miter")]:
    i=abs(c[tag]-history[:,col]).argmax()
    print("vs actual growth",tag,sum(c[tag]!=history[:,col]),"max difference",c[tag][i]-history[i,col],"id",c["wall"][i])
a=None
nodes=np.empty(len(c),dtype=[("id","<u8"),("xyz","<f8",3),("metric","<f8",6)])
nodes["id"],nodes["xyz"],nodes["metric"]=c["wall"],x,fields[:,11:17]
m=metric(nodes["metric"])
nodes=np.sort(nodes,order="id")
assert (np.diff(nodes["id"].astype(int))>0).all()
nf=normal(x[tr])
for label,r in (("initial",history),("forecast",fields)):
    for i,tag in enumerate(("h0","target_T","dx","dy","dz","miter")):
        c[tag]=r[:,5+i]
    law,_,_=schedules(c,tr,nodes)
    c["layers"]=law[:,11]
    u,v,L=obstruction(label,c,tr,m,nf)
    if a is None:
        a=c.copy()
    else:
        assert np.all(c["layers"]>=a["layers"])
        for col in [6,17]:
            i,j=fields[u,col],fields[v,col]
            assert np.all(np.maximum(i,j)*(1-1.e-6)<=np.minimum(i,j)+.4*L)
        T=c["target_T"]
        assert np.all(T>=c["h0"]) and np.all(T<=fields[:,18]) and np.all(T<=4 if kind=="hlp" else T<=.01)
        print("planned steps",a["layers"].sum(),c["layers"].sum(),"added",sum(c["layers"]>a["layers"]))
        # Test the transverse width assumption against the two actual requested offsets.
        d=fields[:,7:10]
        scale=fields[:,10]
        top=x+d*(c["h0"]*scale+(T-c["h0"])*np.minimum(2.85,scale))[:,None]
        chord=np.linalg.norm(top[u]-top[v],axis=1)
        for i in [u,v]:
            ceiling=np.maximum(.4 if kind=="hlp" else .001,1.5*np.maximum(chord,L)/(c["growth"][i]-1))
            assert np.all(T[i]*(1-1.e-6)<=ceiling)
for k in (4502,4501,279792,5641,270090):
    idx=np.flatnonzero(c["wall"]==k)
    if not len(idx): continue
    i=idx[0]
    print("witness",k,a["target_T"][i],c["target_T"][i],a["layers"][i],c["layers"][i])
inverted=0
bad_rows=[]
row_check("forecast",c,tr,nodes)
assert inverted==2*len(bad_rows)
np.savetxt("inversions.csv",np.array(bad_rows,dtype=int).reshape(-1,6),
           delimiter=",",fmt="%d",header="cell,step,face,a,b,c",comments="")
prior,now=[np.loadtxt(path,dtype=int,skiprows=1,delimiter=",")
           for path in (record/"quality-initial.csv","quality-forecast.csv")]
assert np.array_equal(prior[:,:3],now[:,:3])
print("affected stacks improved, unchanged, worse",*(sum(op(now[:,6],prior[:,6]))
      for op in (np.less,np.equal,np.greater)))
print("net misses",(now[:,3:]-prior[:,3:]).sum(axis=0).tolist(),"inversions",len(bad_rows),
      "first",bad_rows[:2])
