"""Find the first differences between live and replayed growth on the same saved base."""
from pathlib import Path
from collections import Counter
import csv
import hashlib
import sys
import numpy as np
assert __debug__
g=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(g/'goal_iges2'))
import compare

def receipt(root,file):
    return {path:h for h,path in (s.split('  ',1) for s in (root/file).read_text().splitlines())}

def verify(root,index,file):
    path=root/file
    assert hashlib.sha256(path.read_bytes()).hexdigest()==index[file],path
    return path

def assess(path):
    tag,event=path.name.rsplit('-',1)
    run=g/tag
    checks=receipt(run,'receipt.list')
    verify(run,checks,'results.sha256')
    parent=receipt(run,'results.sha256')
    record=receipt(path,'verified.sha256')
    verify(path,record,'inputs.sha256')
    inputs=receipt(path,'inputs.sha256')
    base='prebl-'+event+'.bin'
    assert inputs['../../'+tag+'/'+base]==parent[base]
    print(tag,event,'base',parent[base])
    if 'columns-'+event+'.csv' not in parent:
        print('historical run without a column table')
        return
    for rank in range(6):
        for name in ('growth','stops'):
            verify(run,parent,f'{name}-{event}-{rank}.csv')
            verify(path,record,f'{name}-1-{rank}.csv')
    left=compare.event(run,event)
    right=compare.event(path,1)
    print('first discrepancy',compare.first_diff(left,right))
    differences=Counter()
    for x,y in zip(left[0],right[0]):
        for a,b in zip(x[1:],y[1:]):
            if a[:4]!=b[:4]:break
            if a[4]!=b[4]:differences[a[2]]+=1
    print('checksum differences on aligned steps across ranks',dict(differences))
    old=verify(run,parent,'columns-'+event+'.csv')
    new=verify(path,record,'columns.csv')
    with old.open() as a,new.open() as b:
        h=next(csv.reader(a))
        assert h==next(csv.reader(b))
    def read(f):
        p=np.loadtxt(f,delimiter=',',skiprows=1,ndmin=2)
        assert np.isfinite(p).all() and p.shape[1]==len(h)
        return p
    x,y=map(read,[old,new])
    assert x.shape==y.shape and np.array_equal(x[:,0],y[:,0])
    rows=[]
    for j,key in enumerate(h):
        error=abs(x[:,j]-y[:,j])
        different=np.flatnonzero(error)
        first=[int(x[different[0],0]),x[different[0],j],y[different[0],j]] if len(different) else ['']*3
        rows.append([key,len(different),error.max(),*first])
    print('number of changed wall rows',np.any(x!=y,axis=1).sum(),'of',len(x))
    with (path/'field_changes.csv').open('w',newline='') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerows([['field','changed','max_abs','first_wall','original','reconstruction'],*rows])

if __name__=='__main__':
    compare.test()
    for name in sys.argv[1:]:assess(Path(name))
