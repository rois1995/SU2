"""Move only the published meshes and solutions of two superseded CRM-HL pairs to cold storage."""
import os
from pathlib import Path
import subprocess
import sys
assert __debug__
study=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study')
root=study/'cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9'
assert Path.cwd()==root and sys.argv[1:] in ([],['archive'])
jobs={'goal_crm2':'690127','goal_crm2/replay':'690177','goal_crm3':'690290','goal_crm3/replay':'690347'}
names=['adapted_mesh_adap_00001.su2','restart_flow_adap_00001.dat',
       'adapted_mesh_adap_00002.su2','restart_flow_adap_00002.dat']
copies=['HLPW5_TC1_Adapt.su2','restart_flow.dat',names[0],names[1]]
files={}
links={}
def idle():
    queue=subprocess.check_output(['qstat','-u','arausa']).decode()
    for folder,job in jobs.items():
        p=Path(folder)
        assert job not in queue and p.resolve()==p.absolute() and (p/'submit.log').read_text().strip()==job
        assert 'CFD_RC=0' in (p/('cad_pair.o'+job)).read_text().splitlines()
        assert ('jobnumber' in (p/'account.log').read_text()) and job in (p/'account.log').read_text()
def stamp(p):
    s=p.lstat()
    assert s.st_uid==os.getuid() and s.st_nlink==1 and p.parent.resolve()==p.parent.absolute()
    return s.st_dev,s.st_ino,s.st_size,s.st_ctime_ns,s.st_mtime_ns
idle()
for folder in ['goal_crm2','goal_crm3']:
    p=Path(folder)
    for name,copy in zip(names,copies):
        source=p/name
        linked=p/'replay'/copy
        assert source.is_file() and source.resolve()==source.absolute()
        assert linked.is_symlink() and os.readlink(str(linked))=='../'+name and linked.samefile(source)
        sig,=[s.split()[0] for s in (p/'results.sha256').read_text().splitlines() if s.endswith('  '+name)]
        manifest='start.sha256' if copy in copies[:2] else 'results.sha256'
        assert sig+'  '+copy in (linked.parent/manifest).read_text().splitlines()
        files[source]=sig
        links[linked]=source
assert len(files)==len(links)==8
watched=set(files)|set(links)
snapshot={p:stamp(p) for p in watched}
protected={str(q.absolute()) for p in watched for q in (p,*p.parents)}
items=subprocess.check_output(['find',str(study),'-type','l','-printf','%p\\0%l\\0']).decode().split(chr(0))[:-1]
assert items and len(items)%2==0
aliases={str(p.absolute()) for p in links}
for alias,link in zip(items[::2],items[1::2]):
    if alias in aliases: continue
    dest=os.path.abspath(os.path.join(os.path.dirname(alias),link))
    assert dest not in protected and os.path.realpath(alias) not in protected,alias
for p,signature in sorted(files.items()):
    print(signature,p,sep='  ',flush=True)
for p,source in sorted(links.items()):
    print('alias',p,'../'+source.name,file=sys.stderr)
print('checked',len(items)//2,'links and',sum(snapshot[p][2] for p in files),'bytes',file=sys.stderr)
if sys.argv[1:]:
    assert sys.stdin.read()==''.join(sig+'  '+str(p)+'\n' for p,sig in sorted(files.items()))
    for p,sig in files.items():
        assert subprocess.check_output(['sha256sum',str(p)]).decode().split()[0]==sig
    idle()
    assert all(stamp(p)==snapshot[p] for p in watched)
    for p in [*links,*files]:
        p.unlink()
    assert all(not p.exists() and not p.is_symlink() for p in watched)
    print('retired',len(files),'payloads and',len(links),'aliases',file=sys.stderr)
