"""Read-only inventory of old first-pass files and all Goal links under cad9."""
from pathlib import Path
import os, subprocess, sys
assert __debug__ and Path.cwd().name=='cad9'
records=[row.rstrip().split('  ',1) for row in sys.stdin]
root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert Path.cwd()==root and len(records)==16
parents={'goal_lifeflow1': ('m6_mapped.o690012', 'payloads.sha256'), 'goal_outer1': ('cad_outer.o690084', 'hlp.sha256'), 'goal_fresh2': ('cad3d_direct.o689823', 'results.sha256'), 'goal_curve1': ('cad3d_curve.o689640', 'results.sha256'), 'goal_contour1': ('cad3d_disk.o689881', 'results.sha256'), 'goal_live1': ('cad3d_live.o689628', 'results.sha256')}
targets=set("""goal_lifeflow1/adapted_mesh_adap_00001.su2
goal_lifeflow1/adapted_mesh_adap_00001.su2.native_bl_base
goal_lifeflow1/adapted_mesh_adap_00001.su2.native_ref
goal_lifeflow1/adapted_mesh_adap_00002.su2
goal_lifeflow1/adapted_mesh_adap_00002.su2.native_bl_base
goal_lifeflow1/adapted_mesh_adap_00002.su2.native_ref
goal_lifeflow1/restart_flow_adap_00001.dat
goal_lifeflow1/restart_flow_adap_00002.dat
goal_lifeflow1/flow_adap_00001.vtu
goal_lifeflow1/flow_adap_00002.vtu
goal_outer1/hlp-focus.bin
goal_outer1/hlp-local.bin
goal_fresh2/prebl.bin
goal_curve1/prebl.bin
goal_contour1/result.bin
goal_live1/result.bin""".splitlines())
assert targets=={path for h,path in records}
def inactive():
    queue=subprocess.check_output(['qstat','-u','arausa']).decode()
    for d,(entry,manifest) in parents.items():
        assert entry[-6:] not in queue and (root/d/entry).is_file()
inactive()
for signature,filename in records:
    p=Path(filename)
    assert p.is_file() and p.absolute()==p.resolve() and p.stat().st_uid==os.getuid() and p.stat().st_nlink==1
    assert signature+'  '+p.name in (p.parent/parents[str(p.parent)][1]).read_text().splitlines()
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
