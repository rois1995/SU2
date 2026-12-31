"""Inventory of superseded cold constructions and all Goal links under cad9."""
from pathlib import Path
import os, subprocess, sys
assert __debug__ and Path.cwd().name=='cad9'
records=[row.rstrip().split('  ',1) for row in ['bb7c2500555c86f1f01a4d97dce04424fe61646c1d7f4fb5bca9e371be162d5f  goal_fans1/goal_crm2-1/after.bin', 'f582110027f195806e650f803645ccc5125ff3783dc428b8e4e5380aae019ec0  goal_hproj1/second/after_h9.bin', '8240ba79e5d2f46c534e5af9cdfad762408c18e01ec3f509ea1238c6e33b1638  goal_ortho1/hlp/result.bin', '1092e90c7a3b1b0884032f2bb5be4ca63395cabad89e02e7bb071edaaf6bfffe  goal_fresh2/prebl.bin', '9c22bf244cb6ce86f742cce75bab29fd00a28179b8bf1071bad5fdf391fa3575  goal_capvol2/offset/section-2.npz']]
root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')

assert Path.cwd()==root and sys.argv[1:] in ([],['archive'])
resume=True
"""Restrict archival to superseded intermediate products recorded in earlier receipts."""
from pathlib import Path
assert __debug__
cold={
 'goal_qualified1':('cad_step.o689938','results','after.bin interior-0.bin outer.bin'),
 'goal_integral2':('cad_integral.o690032','results','after.bin interior-0.bin outer.bin'),
 'goal_fans1/goal_crm2-1':('../cad_section.o690239','raw','after.bin'),
 'goal_fans3/goal_crm2-1':('../cad_section.o690273','raw','after.bin'),
 'goal_hproj1/second':('../cad3d_hproj.o689557','outputs','after_h9.bin'),
 'goal_heights1/fixed':('../cad3d_heights.o689547','outputs','after_h9.bin'),
 'goal_sheet1':('cad3d_sheet.o689619','results','early.bin'),
 'goal_ortho1/hlp':('../cad_foot.o690095','results','result.bin'),
 'goal_directed1':('cad3d_directed.o689645','results','result.bin'),
 'goal_fresh2':('cad3d_direct.o689823','results','prebl.bin'),
 'goal_traceends2':('cad3d_direct.o689905','results','prebl.bin'),
 'goal_capvol2/offset':('../cad_bridge.o690164','sections','section-2.npz')
}

eligible={'goal_fans1/goal_crm2-1','goal_hproj1/second','goal_ortho1/hlp','goal_capvol2/offset','goal_fresh2'}
parents={d:(cold[d][0],cold[d][1]+'.sha256') for d in eligible}
targets={d+'/'+cold[d][2] for d in eligible}
assert len(records)==len(targets)==5
assert targets=={path for h,path in records}
def inactive():
    queue=subprocess.check_output(['qstat','-u','arausa']).decode()
    for d,(entry,manifest) in parents.items():
        assert entry[-6:] not in queue and (root/d/entry).is_file()
inactive()
checked={}
for signature,filename in records:
    p=Path(filename)
    assert p.is_file() and p.absolute()==p.resolve() and p.stat().st_uid==os.getuid() and p.stat().st_nlink==1
    listing='input.sha256' if resume and p.name=='target.bin' else parents[str(p.parent)][1]
    assert signature+'  '+p.name in (p.parent/listing).read_text().splitlines()
    checked[p]=p.stat()
    assert subprocess.check_output(['sha256sum', filename]).decode().split()[0]==signature
    print('verified', filename,p.stat().st_size,flush=True)
files={os.path.abspath(p) for p in targets}
roots={os.path.dirname(p) for p in files}
dirs=sorted(p for p in os.listdir('.') if p.startswith('goal_') and os.path.isdir(p))
if resume:
    study=root.parents[3]
    assert study.name=='SU2_native_3d_bl_study'
    dirs=[str(study)]
links=subprocess.check_output(['find',*dirs,'-type','l','-printf','%p\\0%l\\0']).decode().split('\0')[:-1]
assert links and len(links)%2==0
for alias,link in zip(links[::2],links[1::2]):
    dest=os.path.abspath(os.path.join(os.path.dirname(alias),link))
    assert dest not in files|roots,alias
    assert dest != str(root),alias
    if resume:
        assert os.path.realpath(alias) not in files|roots,alias
print('verified',len(links)//2,'links in',len(dirs),'directories')
print('total',sum(Path(f).stat().st_size for f in files))
inactive()

if 'archive' in sys.argv[1:]:
    for p,s in checked.items():
        assert p.resolve()==p.absolute() and (p.stat().st_ino,p.stat().st_mtime_ns,p.stat().st_ctime_ns,p.stat().st_size,p.stat().st_nlink)==(s.st_ino,s.st_mtime_ns,s.st_ctime_ns,s.st_size,1)
    for p in checked:
        p.unlink()
    assert all(not p.exists() for p in checked)
    print("retired",len(checked),sum(s.st_size for s in checked.values()))
