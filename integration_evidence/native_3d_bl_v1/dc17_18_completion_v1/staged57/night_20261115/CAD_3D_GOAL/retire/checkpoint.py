"""Preserve stopped trial paths and evidence, sharing only byte-identical data."""
import os
from pathlib import Path
import subprocess
import sys
root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert __debug__ and sys.argv[1:] in ([],['share']) and root==Path.cwd()

def idle():
    q=subprocess.check_output(['qstat','-u','arausa']).decode()
    for path,j in [('goal_mapped2',689992),('goal_mapped2/replay',689994),('goal_crm1',690061),
                   ('goal_resume1/replay',690085),('goal_capvol1',690162),('goal_capvol2',690164)]:
        assert str(j) not in q and list(Path(path).glob('*.o'+str(j)))

def fingerprint(p):
    t=p.stat()
    assert p.resolve()==root/p and p.is_file() and t.st_nlink==1 and t.st_uid==os.getuid()
    return t.st_dev,t.st_ino,t.st_size,t.st_mtime_ns

def signature(p):
    return subprocess.check_output(['sha256sum',str(p)]).decode().split()[0]

idle()
pairs=[]
def add(duplicate,canonical,record,other):
    a,b=Path(duplicate),Path(canonical)
    ka,kb=fingerprint(a),fingerprint(b)
    key=signature(a)
    assert key==signature(b)
    for p,r in [(a,record),(b,other)]:
        if r:
            assert key+'  '+p.name in (p.parent/r).read_text().splitlines()
        else:
            assert str(p)=='goal_capvol1/offset/section-1.npz'
            assert key=='35fb1b04c43de5f9a933963688b6ce65080475d6d5abc8ee18cf8811e3a36949'
    print(a,b,key,ka[2],flush=True)
    pairs.append((a,b,ka,kb,key))

first='adapted_mesh_adap_00001.su2'
for src,dst in [('mesh.su2'+s,first+s) for s in ('','.native_ref','.native_bl_base')]+[('restart.dat','restart_flow_adap_00001.dat')]:
    add('goal_mapped2/replay/'+src,'goal_mapped2/'+dst,'inputs.sha256','payloads.sha256')
add('goal_resume1/replay/'+first+'.native_bl_base','goal_crm1/prebl-2.bin','results.sha256','results.sha256')
add('goal_capvol1/offset/section-1.npz','goal_capvol2/offset/section-1.npz',None,'sections.sha256')
assert len(pairs)==6 and len({p for pair in pairs for p in pair[:2]})==12
if sys.argv[1:]:
    idle()
    for a,b,ka,kb,key in pairs:
        assert fingerprint(a)==ka and fingerprint(b)==kb
        tmp=a.with_name('.'+a.name+'.share')
        assert not tmp.is_symlink() and not tmp.exists()
        tmp.symlink_to(os.path.relpath(str(b),str(a.parent)))
        assert tmp.samefile(b)
        os.replace(tmp,a)
        assert a.is_symlink() and a.samefile(b) and signature(a)==key
print('shared' if sys.argv[1:] else 'duplicate',sum(ka[2] for a,b,ka,kb,key in pairs))
