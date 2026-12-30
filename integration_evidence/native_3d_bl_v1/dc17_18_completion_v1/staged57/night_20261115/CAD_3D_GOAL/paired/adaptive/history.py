"""Finite-volume histories at identical iteration numbers. This cannot isolate a single geometric defect."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import mean
from math import isfinite
import sys
assert __debug__
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from engineering.overview import verify

def load(d):
    records=(d/'receipt.list').read_text().splitlines()
    result=defaultdict(list)
    with verify(d,records,'history.csv').open() as f:
        header,*rows=csv.reader(f,skipinitialspace=True)
    header=[s.strip() for s in header]
    names=('Adap_Cycle','Inner_Iter','Adap_Iter','rms[Rho]','rms[nu]','CD','CL')
    cols=[header.index(n) for n in names]
    for row in rows:
        k,i,step,*y=(float(row[j]) for j in cols)
        assert i==len(result[k]) and all(isfinite(a) for a in y)
        result[k].append((step,*y))
    assert set(result)=={0,1,2}
    return verify(d,records,'run.cfg').read_bytes(),result

def compare(old,new):
    first,a=load(old)
    last,b=load(new)
    if first!=last:
        assert last==first+b'\nWRT_ADAP_TARGET= YES\n'
        print('Only extra option is donor target output.',file=sys.stderr)
    yield ['cycle','quantity','steps','window','reference_last','current_last','delta_last','max_abs_delta',
           'reference_mean','current_mean','reference_span','current_span']
    for k in (0,1,2):
        assert len(a[k])==len(b[k]) and [v[0] for v in a[k]]==[v[0] for v in b[k]]
        n=len(a[k])
        size=max(1,n//10)
        for i,key in enumerate(('logRho','logNu','CD','CL'),1):
            x=[t[i] for t in a[k]]
            y=[t[i] for t in b[k]]
            u,v=x[-size:],y[-size:]
            yield [k,key,n,size,x[-1],y[-1],y[-1]-x[-1],max(abs(h-j) for h,j in zip(x,y)),
                   mean(u),mean(v),max(u)-min(u),max(v)-min(v)]
if __name__=='__main__':
    csv.writer(sys.stdout,lineterminator='\n').writerows(compare(*(Path(n) for n in sys.argv[1:])))
