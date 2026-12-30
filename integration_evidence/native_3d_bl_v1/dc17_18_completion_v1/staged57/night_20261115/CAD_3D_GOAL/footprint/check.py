"""Cross-check the private experiment and compare each stratum with its saved replay."""
import csv
import re
import sys
from pathlib import Path
assert __debug__
case=sys.argv[1]
n,vertices,samples,shape,length,any_bad,outer={
    'm6':(20420,10329,19506,9830,15024,23412,6769),
    'hlp':(168649,84545,41594,266111,354629,565817,131120)}[case]
log=Path('run.log').read_text()
def row(key):
    line,=[v for v in log.splitlines() if v.startswith(key)]
    return dict(re.findall(r'(\w+)=(\S+)',line))
b,a=row('BASE phase=0'),row('BASE phase=1')
wall=row('LAYER_WALL ')
assert int(b['n'])==n and int(a['n'])==int(wall['count'])
removed=(n-int(a['n']))//2
assert removed>0 and vertices-int(wall['columns'])==removed
assert int(wall['fixed_equal']) and int(wall['samples'])==samples
assert row('PREBL_HAUSDORFF_CERT ')['verdict']=='PASSED'
assert int(row('CONTACT ')['traces'])>=0
for phase,data in enumerate((b,a)):
    by_lock=[0]*4
    peak=0.
    for rank in range(6):
        with open('foot-{}-{}.csv'.format(phase,rank)) as stream:
            for record in csv.reader(stream):
                by_lock[int(record[-2])]+=1
                peak=max(peak,float(record[-1]))
    assert sum(by_lock)==int(data['poor']) and by_lock[-1]==int(data['locked']) and peak==float(data['max'])
    print('panel',phase,by_lock,'worst',peak)
totals={}
for rank in range(6):
    with open('layers-1-{}.csv'.format(rank)) as stream:
        for record in csv.reader(stream):
            k,*data=map(int,record)
            assert k and len(data)==18
            count=totals.setdefault(k,[0]*18)
            for i,v in enumerate(data):
                count[i]+=v
assert min(totals)==1
result=row('BL_FINAL ')
height=row('LAYER_H9 ')
assert int(height['pass']) and int(height['failed'])==0 and int(height['n'])==int(a['n'])
assert int(result['unmeasured'])==0
aggregate=[sum(v) for v in zip(*totals.values())]
assert aggregate[0]==int(height['emitted']) and aggregate[5]==int(result['before'])
assert aggregate[6]==int(result['removed']) and aggregate[12]==int(result['inserted'])
def remaining(v):
    count,q,j,l,s,u=[v[i]-v[i+6]+v[i+12] for i in range(6)]
    assert 0<=max(q,j)<=s<=q+j and 0<=max(s,l)<=u<=min(s+l,count)
    return count,q,j,l,s,u
with open('distribution.csv','w') as stream:
    writer=csv.writer(stream,lineterminator='\n')
    writer.writerow(['k','cells','q','J','length','shape','union'])
    for k,data in sorted(totals.items()):
        writer.writerow([k,*remaining(data)])
count,q,j,l,s,u=remaining(aggregate)
assert count==int(result['cells']) and u==int(result['after'])
after=row('after ')
print('BL',count,'q',q,'J',j,'L',l,'shape',s,'union',u)
print('differences','shape',s-shape,'length',l-length,'union',u-any_bad,'H8',int(after['any'])-outer)
with open('columns.csv') as f:
    cols=list(csv.DictReader(f))
assert len(cols)==vertices-removed
depth=sorted(int(r['layers']) for r in cols)
assert depth[0]>0 and depth[-1]==int(height['layers'])
assert all(float(r['growth'])==1.2 and float(r['h0'])>0 for r in cols)
print('layers',*[depth[(len(cols)-1)*i//10] for i in [0,1,5,9,10]])
print('peak KiB',sum(int(Path('peak-{}.kib'.format(r)).read_text()) for r in range(6)))
assert int(a['poor'])<int(b['poor']) and float(a['max'])<=float(b['max'])
print('panel improvement',removed,'points removed')
if u or int(after['any']): print('FINAL QUALITY FAILED',u+int(after['any']))
