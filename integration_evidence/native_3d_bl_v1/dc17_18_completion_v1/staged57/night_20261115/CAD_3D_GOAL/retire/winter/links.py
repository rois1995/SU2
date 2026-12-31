"""Find paths into candidates across the complete study, including directory aliases."""
from pathlib import Path
import os,subprocess,sys
assert __debug__
root=Path('/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study')
assert Path.cwd().parents[3]==root
files={str(Path(line.strip()).absolute()) for line in sys.argv[1:]}
assert len(files)>0
links=subprocess.check_output(['find',str(root),'-type','l','-printf','%p\\0%l\\0']).decode().split(chr(0))[:-1]
assert links and len(links)%2==0
deps=set()
for name,link in zip(links[::2],links[1::2]):
    dest=os.path.abspath(os.path.join(os.path.dirname(name),link))
    for endpoint in set((dest,os.path.realpath(name))):
        for path in files:
            if path==endpoint or path.startswith(endpoint+'/'):
                deps.add(path)
                print('required',Path(path).relative_to(Path.cwd()),'by',Path(name).relative_to(root))
for path in sorted(files):
    p=Path(path)
    if path not in deps:print('independent',p.relative_to(Path.cwd()),p.stat().st_nlink,p.stat().st_size)
print('checked',len(links)//2,'links',len(files),'candidates',len(deps),'required')
