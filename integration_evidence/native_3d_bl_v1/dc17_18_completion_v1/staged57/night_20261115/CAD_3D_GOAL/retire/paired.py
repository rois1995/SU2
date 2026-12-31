"""Consolidate only hash-matched files of a stopped continuous/disk pair. Default is read-only."""
from pathlib import Path
import ast
import hashlib
import os
import subprocess
import sys

root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert __debug__ and Path.cwd()==root
assert sys.argv[1] in ('goal_iges2','goal_crm2','goal_iges3','goal_crm3','goal_iges4','goal_crm4','goal_iges5','goal_crm5','goal_iges6','goal_crm6') and sys.argv[2:] in ([],['deduplicate'])
folder=root/sys.argv[1]
disk=folder/'replay'
m6=folder.name.startswith('goal_iges')

def idle():
    tasks=subprocess.check_output(['qstat','-u','arausa'],universal_newlines=True)
    for d in (folder,disk):
        job=(d/'submit.log').read_text().strip()
        assert job.isdigit() and job not in tasks and d.resolve()==d
        assert (d/('cad_pair.o'+job)).is_file()
        assert 'CFD_RC=0' in (d/('cad_pair.o'+job)).read_text().splitlines()
        assert (d/'account.log').is_file() and (d/'receipt.list').is_file()

def manifest(path):
    return {f:h for h,f in (s.split('  ',1) for s in path.read_text().splitlines())}

idle()
expected=manifest(folder/'results.sha256')
start=manifest(disk/'start.sha256')
end=manifest(disk/'results.sha256')
signatures={}
for d in (folder,disk):
    for line in (d/'receipt.list').read_text().splitlines():
        h,f=line.split('  ',1)
        if f.endswith('.sha256'):
            assert hashlib.sha256((d/f).read_bytes()).hexdigest()==h
def consider(dest,name,source,signed):
    assert '/' not in source+name
    if signed[name]!=expected[source]:
        print('kept distinct',dest.name,name,flush=True)
        return
    signatures[dest/name]=(folder/source,signed[name])

# The canonical files are the actual published meshes, solutions and samples of the continuous job.
mesh='mesh.su2' if m6 else 'HLPW5_TC1_Adapt.su2'
restart='restart.dat' if m6 else 'restart_flow.dat'
first='adapted_mesh_adap_00001.su2'
second='adapted_mesh_adap_00002.su2'
for suffix in ('','.native_ref','.native_bl_base'):
    consider(disk,mesh+suffix,first+suffix,start)
    consider(disk,first+suffix,second+suffix,end)
consider(disk,restart,'restart_flow_adap_00001.dat',start)
consider(disk,'restart_flow_adap_00001.dat','restart_flow_adap_00002.dat',end)
if folder.name.endswith(('4','5','6')):
    target,=(p for p in expected if p.endswith('.native_target'))
    consider(disk,'donor.native_target',target,start)
    for i in range(6):
        consider(disk,'neighbours-1-%d.bin'%i,'neighbours-2-%d.bin'%i,end)
        consider(disk,'height-1-%d.bin'%i,'height-2-%d.bin'%i,end)
else:
    for i in range(6):
        name='height-2-%d.bin'%i
        consider(disk,name,name,start)
for i,path in enumerate((first,second),1):
    consider(folder,'prebl-%d.bin'%i,path+'.native_bl_base',expected)
consider(disk,'prebl-1.bin',second+'.native_bl_base',end)
for stem,suffix in [('input','.bin'),('columns','.csv'),('triangles','.csv')]:
    consider(disk,stem+'-1'+suffix,stem+'-2'+suffix,end)
for stem in ('flow','surface_flow'):
    name=stem+'_adap_00001.vtu'
    if name in end and stem+'_adap_00002.vtu' in expected:
        consider(disk,name,stem+'_adap_00002.vtu',end)

if folder.name.endswith(('3','4','5','6')):
    ledger=(disk/'ledger.log').read_text().splitlines()
    assert "growth divergence None" in ledger
    if folder.name.endswith(('5','6')):
        def verdict(path,stage):
            line,=(s for s in (path/'ledger.log').read_text().splitlines() if s.startswith('unmet checks '))
            reports=ast.literal_eval(line[len('unmet checks '):])
            evidence=[]
            for row in reports:
                if isinstance(row,str):
                    assert row in ('q/J/L event 1','q/J/L event 2') and (path==folder or row.endswith('1'))
                    if row.endswith(str(stage)):evidence.append('quality')
                else:
                    kind,num,values=row
                    assert kind=='station' and 1<=num<=stage
                    assert [p['final'] for p in values]==['0','1'] and all(int(p['stage'])==num for p in values)
                    if num==stage:evidence.append([{k:v for k,v in p.items() if k!='stage'} for p in values])
            return evidence
        assert verdict(folder,2)==verdict(disk,1)
        assert (disk/'check.log').read_text().count('equal bytes True')==4
    else:
        assert "unmet checks ['q/J/L event 1']" in ledger or "unmet checks []" in ledger
    assert 'CFD comparison %s different entries 0'%('(500, 18)' if m6 else '(1, 25)') in ledger
    if folder.name.endswith('6'):
        for name in ('sectors','arcs'):
            consider(disk,name+'-1.csv',name+'-2.csv',end)
    for name in ('front','stopping','panels','markers'):
        consider(disk,name+'-1.csv',name+'-2.csv',end)
    for i in range(6):
        consider(disk,'failed-1-%d.bin'%i,'failed-2-%d.bin'%i,end)
    if not m6:
        consider(disk,'surface_adap_00001.csv','surface_adap_00002.csv',end)

def fingerprint(p):
    stat=p.stat()
    assert p.is_file() and p.resolve()==p and stat.st_uid==os.getuid() and stat.st_nlink==1
    return stat.st_dev,stat.st_ino,stat.st_size,stat.st_mtime_ns

checked={}
for dest,(source,digest) in signatures.items():
    assert source not in signatures
    for p in (dest,source):
        if p in checked:
            assert checked[p][1]==digest
            continue
        stamp=fingerprint(p)
        assert subprocess.check_output(['sha256sum',str(p)]).decode().split()[0]==digest and fingerprint(p)==stamp
        checked[p]=(stamp,digest)
    print(dest.relative_to(folder),source.name,digest,dest.stat().st_size,flush=True)
total=sum(checked[p][0][2] for p in signatures)
assert total>0 and len(signatures)>=10
print('redundant',len(signatures),'bytes',total,flush=True)
if sys.argv[2:]:
    idle()
    for dest,(source,digest) in signatures.items():
        tmp=dest.with_name('.'+dest.name+'.share')
        assert not tmp.exists() and not tmp.is_symlink()
        assert fingerprint(dest)==checked[dest][0] and fingerprint(source)==checked[source][0]
        tmp.symlink_to(os.path.relpath(str(source),str(dest.parent)))
        assert tmp.samefile(source)
        os.replace(tmp,dest)
        assert dest.is_symlink() and dest.samefile(source)
    for d in (folder,disk):
        args=['sha256sum','--quiet','-c','inputs.sha256','-c','results.sha256','-c','checks.sha256']
        if d==disk:
            args.extend(['-c','start.sha256'])
        if folder.name.endswith(('3','4','5','6')):
            args.extend(['-c','receipt.list'])
            for history in sorted(d.glob('quality-?/analysis.sha256')):
                subprocess.run(['sha256sum','--quiet','-c',history.name],cwd=str(history.parent),check=True)
        subprocess.run(args,cwd=str(d),check=True)
    print('shared bytes',total)
