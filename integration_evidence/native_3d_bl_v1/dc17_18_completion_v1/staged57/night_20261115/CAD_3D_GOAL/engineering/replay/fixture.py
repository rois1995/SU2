"""Small full-path check with one face crossing an ownership boundary."""
import csv
import os
from pathlib import Path
import tempfile
import numpy as np
from regions import analyze, dtype

assert __debug__
root=Path.cwd()
with tempfile.TemporaryDirectory() as work:
    os.chdir(work)
    columns=np.zeros((3,22))
    columns[:,1]=[1,2,3]
    columns[1,2]=columns[2,3]=1
    stops=np.ones((3,3))
    columns[:,10]=columns[:,12]=columns[:,13]=1.
    columns[:,21]=1.2
    Path('panels.csv').write_text('0\n')
    Path('markers.csv').write_text('p,1,0.1\n')
    np.savetxt('triangles.csv',[[0,1,2]],fmt='%d',delimiter=',')
    np.savetxt('columns.csv',columns,delimiter=',',header='test')
    np.savetxt('stopping.csv',stops,delimiter=',',header='test')
    for rank in range(6):
        r=np.zeros(3,dtype=dtype)
        r['id']=np.arange(3)+3*rank
        r['v']=(np.arange(12)+rank*12+1).reshape(3,4)
        if rank==1:
            r['v'][0]=[2,1,3,13]
        r['vol']=1.
        r['q']=[.2,.1,.2]
        r['J']=[.05,.05,.01]
        r['panel']=[0,0xffffffff,0xffffffff]
        r['marker']=[0,255,255]
        r['k']=[2,0,0]
        r['L']=1.
        r['L'][0,0]=1.85
        r['normal']=1.
        r['tangent']=1.5
        r['role'][0]=3
        r['skin']=[0,1,0]
        r.tofile(f'failed-{rank}.bin')
        np.savetxt(f'census-{rank}.csv',[[2,1,0,0,1,0,1,1],[256,1,1,0,0,1,1,1],[257,1,0,1,0,1,1,1]],fmt='%d',delimiter=',')
        Path(f'outer-after-1-{rank}.csv').write_text('1,0.1,0.05,1\ntotal,2,1,1,0,2,2,0.1,0.01,1.8\n')
    analyze()
    def row(path,**select):
        with open(path+'.csv') as stream:
            one,=[r for r in csv.DictReader(stream) if all(r[k]==v for k,v in select.items())]
        return one
    stats=row('regions',zone='all',metric='any')
    assert [int(stats[s]) for s in ('regions','shared_faces','largest','cells','only_L')]==[17,1,2,18,6]
    stats=row('edge_totals',zone='all')
    assert [int(stats[s]) for s in ('long','incidences','regions','q_touch','J_touch')]==[5,6,5,36,36]
    assert int(row('edges',zone='all',role='diagonal',bin='1.8-1.9')['distinct'])==5
    assert int(row('histogram',zone='BL',metric='L',bin='1.8-1.9')['cells'])==6
    os.chdir(root)
