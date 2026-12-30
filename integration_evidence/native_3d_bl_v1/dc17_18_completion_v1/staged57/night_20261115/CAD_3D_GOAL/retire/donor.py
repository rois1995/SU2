"""Share only the verified input copies of the completed 690085 with their immutable source."""
from pathlib import Path
import os
import subprocess
import sys
assert __debug__
root=Path.cwd()
assert root==Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9')
assert sys.argv[1:] in ([],['deduplicate'])
a=root/'goal_resume1/replay'
b=root/'goal_crm1'
def manifest(path):
    return {f:h for h,f in (s.split('  ',1) for s in path.read_text().splitlines())}
signed=manifest(a/'start.sha256')
parent=manifest(b/'results.sha256')
mesh='HLPW5_TC1_Adapt.su2'
pairs={mesh+s:'adapted_mesh_adap_00001.su2'+s for s in ('','.native_ref','.native_bl_base')}
pairs['restart_flow.dat']='restart_flow_adap_00001.dat'
pairs.update({'height-2-%d.bin'%i:'height-2-%d.bin'%i for i in range(6)})
assert len(pairs)==10
def idle():
    tasks=subprocess.check_output(['qstat','-u','arausa'],universal_newlines=True)
    assert '690061' not in tasks and '690085' not in tasks
    for folder,job in [(a,690085),(b,690061)]:
        assert folder.resolve()==folder
        assert list(folder.glob('*.o'+str(job)))
idle()
total=0
for name,source in pairs.items():
    assert signed[name]==parent[source]
    for path in (a/name,b/source):
        assert path.is_file() and path.resolve()==path and path.stat().st_uid==os.getuid() and path.stat().st_nlink==1
        assert subprocess.check_output(['sha256sum',str(path)]).decode().split()[0]==signed[name]
    total+=(a/name).stat().st_size
    print(name,source,signed[name],flush=True)
if sys.argv[1:]:
    idle()
    for name,source in pairs.items():
        dest=a/name
        tmp=a/('.'+name+'.share')
        assert not tmp.exists() and not tmp.is_symlink() and dest.resolve()==dest
        tmp.symlink_to(os.path.relpath(str(b/source),str(a)))
        assert tmp.samefile(b/source)
        os.replace(tmp,dest)
        assert dest.is_symlink() and dest.samefile(b/source)
    subprocess.run(['sha256sum','--quiet','-c','start.sha256','-c','input.sha256'],cwd=str(a),check=True)
    print('shared bytes',total)
else:
    print('redundant bytes',total)
