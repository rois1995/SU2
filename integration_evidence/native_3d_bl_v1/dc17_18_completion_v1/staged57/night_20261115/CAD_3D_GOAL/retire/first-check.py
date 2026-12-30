"""Read-only inventory of old first-pass files and all Goal links under cad9."""
from pathlib import Path
import os, subprocess, sys
assert __debug__ and Path.cwd().name=='cad9'
records=[row.rstrip().split('  ',1) for row in sys.stdin]
assert len(records)==15
selected={'goal_'+c for c in ('elastic2','matched1','coordinate3','collar1','rebuilt1')}
targets={c+'/first/'+f for c in selected for f in ('after_h9.bin','front-protected.bin')}
assert targets=={path for h,path in records[:10]} and selected=={path.split('/')[0] for h,path in records[10:]}
for signature,filename in records:
    p=Path(filename)
    assert p.is_file() and p.absolute()==p.resolve() and p.stat().st_uid==os.getuid() and p.stat().st_nlink==1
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
    if dest in {os.path.dirname(p) for p in roots}:
        print('directory alias',alias,dest)
        raise ValueError('check indirect dependencies')
print('verified',len(links)//2,'links in',len(dirs),'directories')
print('total',sum(Path(f).stat().st_size for f in files))
