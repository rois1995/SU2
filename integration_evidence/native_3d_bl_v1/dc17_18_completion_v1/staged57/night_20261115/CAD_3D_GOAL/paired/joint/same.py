"""Full continuous identity, independent of the disk replay and the strict verdict."""
import csv
from hashlib import sha256
from pathlib import Path
import re
import sys

assert __debug__

def records(path):
    rows=[s.split('  ',1) for s in path.read_text().splitlines()]
    result={name:value for value,name in rows}
    assert len(result)==len(rows)>0 and all(re.fullmatch('[a-f0-9]{64}',v) for v in result.values())
    return result

def signed(folder):
    receipt=records(folder/'receipt.list')
    def digest(name):
        h=sha256((folder/name).read_bytes()).hexdigest()
        assert receipt[name]==h,name
        return h
    job=(folder/'submit.log').read_text().strip()
    assert job.isdecimal()
    log='cad_pair.o'+job
    for name in ('submit.log',log,'run.log','ledger.log','results.sha256','inputs.sha256','pin.sha256','run.cfg'):
        digest(name)
    assert 'CFD_RC=0' in (folder/log).read_text().splitlines()
    assert 'Exit Success (SU2_CFD)' in (folder/'run.log').read_text()
    assert 'region_status=0' in (folder/log).read_text().splitlines()
    r=records(folder/'results.sha256')
    assert r['inputs.sha256']==receipt['inputs.sha256']
    inputs=records(folder/'inputs.sha256')
    assert inputs['pin.sha256']==receipt['pin.sha256']
    assert records(folder/'pin.sha256')['run.cfg']==receipt['run.cfg']
    for name in ('history.csv','restart_flow_adap_00001.native_target'):
        assert name in r
    for e in (1,2):
        paths=[f'adapted_mesh_adap_{e:05}.su2'+tail for tail in ('','.native_ref','.native_bl_base')]
        paths.append(f'restart_flow_adap_{e:05}.dat')
        paths.extend(f'{name}-{e}.csv' for name in ('arcs','sectors','front','triangles','columns','stopping'))
        paths.extend(f'{name}-{e}.bin' for name in ('prebl','input'))
        for rank in range(6):
            paths.extend(f'{name}-{e}-{rank}.bin' for name in ('failed','neighbours','height'))
            paths.extend(f'{name}-{e}-{rank}.csv' for name in ('growth','layers','census','stops'))
        assert all(p in r for p in paths)
    print(folder,job,inputs['observe_cfd'],(folder/'ledger.log').read_text().splitlines()[-1])
    return job,r

def compare(a,b):
    # The wall clock and the six rank peaks are reported separately.
    for name in sorted(a.keys()|b.keys()):
        if name in ('run.log','fixture.log') or re.fullmatch('peak-[0-5].kib',name):
            continue
        yield name,int(a.get(name)==b.get(name)),a.get(name),b.get(name)

if __name__=='__main__':
    A=Path(sys.argv[1])
    i,a=signed(A)
    if len(sys.argv)==2:
        assert all(x[1] for x in compare(a,a))
        wrong=dict(a,history='extra')
        wrong['neighbours-2-5.bin']=''
        del wrong['arcs-1.csv']
        assert [x[0] for x in compare(a,wrong) if not x[1]]==['arcs-1.csv','history','neighbours-2-5.bin']
        print('controls only')
        sys.exit()
    B=Path(sys.argv[2])
    j,b=signed(B)
    assert i!=j and A.resolve()!=B.resolve()
    rows=list(compare(a,b))
    with (B/'repeat.csv').open('x') as out:
        w=csv.writer(out,lineterminator='\n')
        w.writerow(('file','equal',i,j))
        w.writerows(rows)
    bad=[x[0] for x in rows if not x[1]]
    print('compared',len(rows),'different',len(bad),'first',bad[:1])
    assert not bad
