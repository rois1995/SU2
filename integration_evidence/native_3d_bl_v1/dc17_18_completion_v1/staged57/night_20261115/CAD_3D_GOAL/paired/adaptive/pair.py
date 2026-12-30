"""Compare a published cycle and its isolated replay, including the witnesses of failed quality."""
import csv
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from engineering.overview import read,verify

assert __debug__
root=Path(sys.argv[1])
disk=root/'replay'
def signed(folder,name):
    return verify(folder,set((folder/'receipt.list').read_text().splitlines()),name)
def hashes(folder,name):
    records=[line.split('  ',1) for line in signed(folder,name).read_text().splitlines()]
    result={name:digest for digest,name in records}
    assert len(result)==len(records) and all(len(digest)==64 for digest in result.values())
    return result

old=hashes(root,'results.sha256')
new=hashes(disk,'results.sha256')
assert hashes(root,'inputs.sha256')['observe_cfd']==hashes(disk,'start.sha256')['observe_cfd']
rows=[]
def compare(category,before,after,source,target):
    rows.append([category,source,target,int(before[source]==after[target]),before[source],after[target]])
for suffix in ('.su2','.su2.native_ref','.su2.native_bl_base','.dat'):
    stem=('restart_flow' if suffix=='.dat' else 'adapted_mesh')+'_adap_0000'
    compare('output',old,new,stem+'2'+suffix,stem+'1'+suffix)
for name in 'input.bin prebl.bin columns.csv triangles.csv front.csv stopping.csv panels.csv markers.csv'.split():
    compare('section',old,new,name.replace('.','-2.'),name.replace('.','-1.'))
categories='height growth stops layers outer-before outer-pass outer-after census failed'.split()
targets=[p for p in old if p.endswith('.native_target')]
if targets:
    donor,=targets
    compare('target',old,hashes(disk,'start.sha256'),donor,'donor.native_target')
    categories+=['unbound','neighbours']
for category in categories:
    for k in range(6):
        suffix='-%d.'%k+('bin' if category in ['height','failed','neighbours'] else 'csv')
        compare('rank',old,new,category+'-2'+suffix,category+'-1'+suffix)
a=hashes(root,'quality-2/analysis.sha256')
b=hashes(disk,'quality-1/analysis.sha256')
assert set(a)==set(b) and {'by_role.csv','regions.csv','histogram.csv','edges.csv'}<=set(a)
for name in sorted(a):
    if name.endswith('.csv') and not name.startswith(('census-','outer-after-')):
        compare('engineering',a,b,name,name)
with (disk/'reproduction.csv').open('w',newline='') as stream:
    writer=csv.writer(stream,lineterminator='\n')
    writer.writerow(['kind','continuous','disk','equal','sha256_E2','sha256_disk'])
    writer.writerows(rows)
for kind in sorted({r[0] for r in rows}):
    subset=[row for row in rows if row[0]==kind]
    print(kind,sum(r[3] for r in subset),'/',len(subset))
assert all(row[3] for row in rows),[r[1] for r in rows if not r[3]]
continuous=read(root/'transfer.csv')[-1]
isolated,=read(disk/'transfer.csv')
assert continuous.pop('event')=='2' and isolated.pop('event')=='1' and continuous==isolated
print('transfer',continuous)
ledger=signed(disk,'ledger.log').read_text().splitlines()
steps=read(root/'cycle.csv')[-1]['steps']
header=next(csv.reader(signed(disk,'history.csv').open(),skipinitialspace=True))
n=len(header)-header.index('Adap_Iter')-1
assert 'growth divergence None' in ledger and f'CFD comparison ({steps}, {n}) different entries 0' in ledger
assert signed(disk,'check.log').read_text().count('equal bytes True')==4
print(*ledger[-3:],sep='\n')
