"""Consolidate complete pre-BL saves inside the archived jobs on CFDHub."""
from pathlib import Path
import os, subprocess, sys
assert __debug__ and sys.argv[1:] in ([], ['share'])
root=Path.cwd()
assert root==Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
base='adapted_mesh_adap_00001.su2.native_bl_base'
sources=[
('goal_iges1',690043,'prebl.bin',base,'700a8ae1745e69435497ef3e78eaea4769e06a6f3bd30bb259c302b1ddfc93e7'),
('goal_crm1',690061,'prebl-1.bin',base,'e33b793d00a8e74f09ac829efb041dc93c0e0a95341615ce8b1cc45b604eab91')]
for f in ('disk.bin','repeat.bin'):
    sources.append(('goal_anchor1',690092,f,'memory.bin','1b88a70e057eb9bade96b7279af26afac749813393b160a51978ddb4204b4eae'))
def inactive():
    queue=subprocess.check_output(['qstat','-u','arausa']).decode()
    for folder,job,*rest in sources:
        assert str(job) not in queue and list((root/folder).glob('*.o'+str(job)))
inactive()
total=0
for folder,job,name,other,signature in sources:
    d=root/folder
    for f in [name,other]:
        p=d/f
        assert p.is_file() and p.resolve()==p and p.stat().st_nlink==1 and p.stat().st_uid==os.getuid()
        record={'goal_iges1':'payloads','goal_crm1':'results','goal_anchor1':p.stem}[folder]
        assert signature+'  '+f in (d/(record+'.sha256')).read_text().splitlines()
        assert signature==subprocess.check_output(['sha256sum',str(p)]).decode().split()[0]
    print(job,folder,name,other,signature,(d/name).stat().st_size,flush=True)
    total+=(d/name).stat().st_size
if sys.argv[1:]:
    inactive()
    for folder,job,name,other,signature in sources:
        d=root/folder
        p=d/name
        tmp=d/('.'+name+'.share')
        tmp.symlink_to(other)
        assert tmp.samefile(d/other) and p.resolve()==p
        os.replace(tmp,p)
        assert p.is_symlink() and p.samefile(d/other)
        assert signature==subprocess.check_output(['sha256sum',str(p)]).decode().split()[0]
print('shared' if sys.argv[1:] else 'redundant',total)
