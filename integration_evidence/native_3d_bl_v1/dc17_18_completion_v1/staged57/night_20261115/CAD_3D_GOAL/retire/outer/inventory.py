"""Read-only inventory of reconnected cavities and all Goal links under cad9."""
from pathlib import Path
import os, subprocess, sys
assert __debug__ and Path.cwd().name=='cad9'
records=[row.rstrip().split('  ',1) for row in sys.stdin]
root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert Path.cwd()==root and len(records)==6

targets = {'goal_outer2/'+case+'-'+kind+'.bin' for case in ('goal_iges2-1','goal_iges2-2','goal_crm2-1') for kind in ('skin','reconnect')}
def inactive():
    queue=subprocess.check_output(['qstat','-u','arausa']).decode()
    assert '690271' not in queue and (root/'goal_outer2/cad_outer.o690271').is_file()
assert len(records)==len(targets) and targets=={path for h,path in records}
inactive()
for signature,filename in records:
    p=Path(filename)
    assert p.is_file() and p.absolute()==p.resolve() and p.stat().st_uid==os.getuid() and p.stat().st_nlink==1
    assert signature+'  '+p.name in (p.parent/(p.name.split('-')[0]+'-'+p.name.split('-')[1]+'.mesh.sha256')).read_text().splitlines()
    assert subprocess.check_output(['sha256sum', filename]).decode().split()[0]==signature
    print('verified', filename,p.stat().st_size,flush=True)
files={os.path.abspath(p) for p in targets}
roots={os.path.dirname(p) for p in files}
dirs=sorted(p for p in os.listdir('.') if p.startswith('goal_') and os.path.isdir(p))
links=subprocess.check_output(['find',*dirs,'-type','l','-printf','%p\\0%l\\0']).decode().split('\0')[:-1]
assert links and len(links)%2==0
for alias,link in zip(links[::2],links[1::2]):
    dest=os.path.abspath(os.path.join(os.path.dirname(alias),link))
    assert dest not in files|roots,alias
    assert dest != str(root),alias
print('verified',len(links)//2,'links in',len(dirs),'directories')
print('total',sum(Path(f).stat().st_size for f in files))
inactive()
