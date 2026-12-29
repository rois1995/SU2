"""Replace exact redundant outputs in finished goal jobs with relative links to their immutable peers."""
from pathlib import Path
import hashlib,os,re,subprocess
root=Path.cwd()
assert root==Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert __debug__
active=subprocess.check_output(['qstat','-u','arausa'],universal_newlines=True)
def verify(job,name,digest):
    p=Path(name)
    assert re.fullmatch(r'goal_[a-z0-9]+/(input.bin|prepared.bin|initial.native_ref|previous.bin)',name)
    assert job not in active and p.resolve()==root/p and p.is_file() and not p.is_symlink()
    assert p.stat().st_uid==os.getuid() and p.stat().st_nlink==1
    account=(p.parent/'account.log').read_text()
    assert re.search(r'^jobnumber +'+job+' ',account,re.M) and re.search(r'^exit_status +[0-9]+',account,re.M)
    assert digest+'  '+p.name in (p.parent/'results.sha256').read_text().splitlines()
    h=hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda:f.read(1<<20),b''):
            h.update(chunk)
    assert h.hexdigest()==digest
    return p
pairs={}
for line in Path('goal_build4/copies.txt').read_text().splitlines():
    job,source,chosen,target,h=line.split()
    a,b=verify(job,source,h),verify(chosen,target,h)
    assert a!=b and a not in pairs and a.stat().st_size==b.stat().st_size
    pairs[a]=b
assert len(pairs)==15 and not set(pairs).intersection(pairs.values())
total=0
for a,b in pairs.items():
    temp=a.with_name('.'+a.name+'.link')
    assert not temp.exists() and not temp.is_symlink()
    temp.symlink_to(os.path.relpath(str(b),str(a.parent)))
    assert temp.samefile(b) and not a.is_symlink()
    size=a.stat().st_size
    os.replace(temp,a)
    assert a.is_symlink() and a.samefile(b)
    print(a,b,size,flush=True)
    total+=size
print("Bytes",total)
