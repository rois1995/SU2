from pathlib import Path
import tempfile
from contour import check
from stars_at_end import load,neighbour,dtype,np,measures
assert __debug__
check()
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    # A two-cell cavity crossing an owner boundary with one long edge between levels.
    x=np.zeros(2,dtype=neighbour)
    x['id']=[1,2]
    x['v']=[[1,2,3,4],[1,3,2,5]]
    pos=np.array([[0,0,0],[1,0,0],[0,1,0],[0,0,2],[0,0,-1.]])
    x['p']=pos[x['v']-1]
    x['tensor']=[1,0,0,1,0,1]
    x['trace']=7
    x['keep']=1
    x['k']=[4,3]
    x['station']=[[1,3,3,4],[1,3,3,3]]
    data=np.zeros(1,dtype=dtype)
    for name in ['id','v','p','k','station']:data[name]=x[name][:1]
    data['role'][0,3]=4
    data['L'][0,3:]=[2.,np.sqrt(5.),np.sqrt(5.)]
    data['q'][0],data['J'][0],_=measures(x['p'],x['tensor'])[0]
    for i in range(6):
        x[i:i+1].tofile(root/f'neighbours-1-{i}.bin')
        data[i:i+1].tofile(root/f'failed-1-{i}.bin')
    assert len(load(root,1)[0])==2
    x[1:1].tofile(root/'neighbours-1-1.bin')
    try:load(root,1)
    except AssertionError:print('missing cross-owner incident cell detected')
    else:raise AssertionError
