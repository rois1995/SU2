"""Reconcile CAD wall changes and compare both stages with a signed, same-build replay."""
from pathlib import Path
import csv
from hashlib import sha256
import re
import sys
assert __debug__
control=Path(sys.argv[1])
case=Path.cwd().name
assert control.name==case
def expected(directory,path,manifest):
    path=directory/path
    assert sha256(path.read_bytes()).hexdigest()+'  '+path.name in (directory/manifest).read_text().splitlines()
    return path
def phase(i):
    fields={}
    for path in sorted(Path('.').glob('foot-%d-*.csv'%i)):
        with path.open() as f:
            for row in csv.reader(f):
                key=tuple(sorted(map(int,row[1:4])))
                assert key not in fields
                fields[key]=float(row[-1])
    return fields
def getrow(log,name):
    line,=[v for v in log.splitlines() if v.startswith(name)]
    return dict(re.findall(r'(\w+)=(\S+)',line))
log=Path('run.log').read_text()
a,b=map(phase,(0,1))
begin=getrow(log,'BASE phase=0')
end=getrow(log,'BASE phase=1')
expected(control,'changes.log','verified.sha256')
ref=expected(control,'run.log','verified.sha256').read_text()
original=getrow(ref,'LAYER_WALL ')
fresh=getrow(log,'LAYER_WALL ')
removed=int(original['columns'])-int(fresh['columns'])
assert int(begin['n'])==int(original['count']) and int(end['n'])==int(fresh['count'])==int(begin['n'])-2*removed
assert getrow(log,'PREBL_HAUSDORFF_CERT ')['verdict']=='PASSED'
assert int(begin['poor'])==len(a) and int(end['poor'])==len(b)<=len(a)
assert int(getrow(log,'LAYER_H9 ')['pass'])==int(fresh['fixed_equal'])==1
assert fresh['samples']==original['samples']
for group,items in [('initial',a),('result',b),('gone',{k:a[k] for k in a.keys()-b.keys()}),('new',{k:b[k] for k in b.keys()-a.keys()})]:
    print('prisms',group,len(items),'severe',sum(v>4. for v in items.values()),'worst',max(items.values(),default=0.))
print('points removed',removed,'panels',begin['n'],end['n'])
for folder in (control,Path('.')):
    print(folder)
    for line in (folder/'changes.log').read_text().splitlines():
        if ' strict ' in line:print(line)
