"""Reconcile the cut's owner reports with the independent post-join counts."""
from pathlib import Path
import numpy as np
import re
import sys
assert __debug__
folder=Path(sys.argv[1])
prefix=sys.argv[2]
if len(sys.argv)==4:
    assert sys.argv[3]=='prepare'
    skin=np.loadtxt(folder/'front.csv',delimiter=',',dtype='<u8',ndmin=2)
    assert skin.shape[1]==3
    np.sort(skin,axis=1).tofile(prefix+'-skin.bin')
    sys.exit(0)
assert len(sys.argv)==3
log=Path(prefix+'.log').read_text().splitlines()
rows=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in log if line.startswith('ARM case='+prefix+' ')]
assert sorted(int(row['rank']) for row in rows)==list(range(6))
def total(k):return sum(int(row[k]) for row in rows)
assert total('sent')==total('received') and total('grouped')==total('original')
assert all(int(row['cells'])<=int(row['limit'])==4*int(row['original'])+1000 for row in rows)
print('totals',[(k,total(k)) for k in ('sent','seeds','tests','infeasible','refused','done','erased','made')])
check=Path(prefix+'.audit').read_text().splitlines()
before,after=[list(map(int,line.split()[1:])) for line in check if line.startswith('outer ')]
assert before[0]==total('original')
assert after[:6]==[total(k) for k in ('cells','q','J','long','shape','bad')]
assert after[0]+total('erased')==before[0]+total('made')
print('deltas',np.subtract(after,before))
assert all(after[i]<=before[i] for i in [3,4,5,6,7])
assert total('done') and after[5]<before[5]
