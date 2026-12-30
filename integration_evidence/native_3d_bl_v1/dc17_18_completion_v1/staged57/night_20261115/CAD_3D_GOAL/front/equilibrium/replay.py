"""Select only the inputs needed by the two original extrusion stages."""
from pathlib import Path
import csv
from hashlib import sha256
import sys
import subprocess
assert __debug__
case,event,mode=sys.argv[1:]
assert case in ('goal_iges3','goal_crm3') and event in ('1','2') and mode in ('prepare','verify')
folder=Path('../..')/case
version=7
m6=case=='goal_iges3'
unit='M' if m6 else 'IN'
def manifest(path):
    out={}
    for line in path.read_text().splitlines():
        key,name=line.split('  ',1)
        assert len(key)==64 and name not in out
        out[name]=key
    return out
data=manifest(folder/'results.sha256')
base=manifest(folder/'inputs.sha256')
anchor='adapted_mesh_adap_00001.su2'
cfg=folder/'run.cfg'
model,=[x for x in base if x.endswith('.igs' if m6 else '.stp')]
files=[(data,x) for x in [anchor+'.native_ref',f'prebl-{event}.bin',*[f'height-{event}-{i}.bin' for i in range(6)]]]
donor=(('mesh.su2' if m6 else 'HLPW5_TC1_Adapt.su2') if event=='1' else anchor)
files.extend([(base,model),(base if event=='1' else data,donor)])
expected=[]
for tag in ['growth','stops']:
    for rank in range(6):
        expected.append((f'{tag}-1-{rank}.csv',f'{tag}-{event}-{rank}.csv'))
expected.append(("stopping-1.csv",f"stopping-{event}.csv"))
for tag in ("triangles","panels","markers","columns","front"):
    expected.append((tag+".csv",f"{tag}-{event}.csv"))
for tag in ("layers","outer-before","outer-after","census","failed"):
    ext="bin" if tag=="failed" else "csv"
    for rank in range(6):
        expected.append((f"{tag}-1-{rank}.{ext}",f"{tag}-{event}-{rank}.{ext}"))
files.extend((data,y) for x,y in expected)

assert len(expected)==len(set(x for x,y in expected))==len(set(y for x,y in expected))==48

if mode=='prepare':
    with Path('inputs.sha256').open('x') as out:
        for record,name in files:
            out.write(f'{record[name]}  {folder/name}\n')
    subprocess.run(['sha256sum','--quiet','-c','inputs.sha256'],check=True)
    with (folder/donor).open('rb') as mesh:
        dimensions={}
        for line in mesh:
            if line.startswith((b'NELEM=',b'NPOIN=')):
                name,value=line.decode().split('=',1)
                dimensions[name]=int(value.split()[0])
                if len(dimensions)==2: break
    assert min(dimensions.values())>0 and len(dimensions)==2
    print('../grow'+str(version),folder/model,folder,unit,event,dimensions['NPOIN'],dimensions['NELEM'])
else:
    def digest(path):
        h=sha256()
        with Path(path).open('rb') as stream:
            for block in iter(lambda:stream.read(1<<20),b''): h.update(block)
        return h.hexdigest()
    changes=[]
    with open('comparison.csv','w',newline='') as stream:
        out=csv.writer(stream,lineterminator='\n')
        out.writerow(['solver','stage','equal','reference','obtained'])
        for x,y in expected:
            trial=digest(x)
            ok=trial==data[y]
            out.writerow([y,x,int(ok),data[y],trial])
            if not ok:changes.append(y)
    print(case,event,len(expected)-len(changes),'matched of',len(expected),'different',changes)
    if changes:sys.exit(2)
