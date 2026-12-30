"""Compare the orthonormal wall test to the independently labeled prisms at the same target."""
import csv
import hashlib
from pathlib import Path
assert __debug__
root=Path(__file__).resolve().parents[1]
def read(path):
    with path.open() as stream:
        return [[int(row[k]) for k in ('k','cells','q','J','shape','length',('any' if 'any' in row else 'union'))]
                for row in csv.DictReader(stream)]
def totals(rows):
    assert len(rows)>0
    return [sum(col) for col in list(zip(*rows))[1:]]
def compare(case, expected):
    old=read(root/'goal_panels1'/case/'effect.csv')
    assert totals(old)[3:]==expected
    d=root/'goal_ortho1'/case
    new=read(d/'distribution.csv')
    assert hashlib.sha256((d/'distribution.csv').read_bytes()).hexdigest()+'  distribution.csv' in (d/'results.sha256').read_text().splitlines()
    for data in (old,new):
        assert [x[0] for x in data]==list(range(1,len(data)+1))
        for _,n,q,j,s,l,t in data:
            assert max(q,j)<=s<=q+j and max(s,l)<=t<=min(n,s+l)
    print(case,'layers',len(old),len(new))
    for k0,k1 in ((1,1),(2,10),(11,20),(21,30),(31,max(len(old),len(new))),(1,max(len(old),len(new)))):
        a,b=[totals(data[k0-1:k1]) for data in (old,new)]
        print(k0,k1,*a,*b,*[y-x for x,y in zip(a,b)])
    for data in (old,new):
        n,q,j,s,l,t=totals(data)
        print('shapeOnly',t-l,'lengthOnly',t-s,'both',s+l-t,'peak level',max(data,key=lambda d:d[-1])[0])
compare('m6',[9830,15024,23412])
compare('hlp',[266111,354629,565817])
