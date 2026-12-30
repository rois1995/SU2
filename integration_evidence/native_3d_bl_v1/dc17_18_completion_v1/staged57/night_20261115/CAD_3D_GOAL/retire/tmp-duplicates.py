"""Reclaim only our /tmp staging copies that match independent local checkpoints byte for byte."""
import os,sys,pathlib,subprocess
P=pathlib.Path
cache=P('/tmp/su2-cad3d-20261228')
preserved=P(sys.argv[1]).absolute()
assert __debug__ and sys.argv[2:] in ([],['prune'])
assert preserved.parts[-2:]==('CAD_3D_GOAL','checkpoints') and preserved==preserved.resolve()
assert cache.resolve()==cache and cache.stat().st_uid==os.getuid()
pairs=[]
for saved in sorted(preserved.rglob('*')):
    if not saved.is_file() or saved.stat().st_size<=1000000:continue
    short=saved.relative_to(preserved)
    scratch=cache/short
    if not scratch.is_file() or scratch.is_symlink() or scratch.stat().st_nlink!=1:continue
    if scratch.stat().st_size!=saved.stat().st_size:continue
    assert (short.parts[0].startswith('goal_') or short.parts[0]=='prebl1') and short.suffix in {'.csv','.bin','.dat','.log','.native_ref','.npz','.txt','.vtu'}
    if saved!=saved.resolve() or scratch!=scratch.resolve():print('exclude', short, saved==saved.resolve(), scratch==scratch.resolve());continue
    assert scratch.stat().st_uid==os.getuid() and not saved.samefile(scratch)
    pairs.append((saved,scratch))
targets={q for p,q in pairs}
for d,dirs,files in os.walk(cache):
    for f in files+dirs:
        path=P(d)/f
        if path.is_symlink():assert path.resolve() not in targets
print('candidates',len(pairs),sum(q.stat().st_size for p,q in pairs),flush=True)
if sys.argv[2:]:
    assert sys.argv[2]=='prune' and len(pairs)==116
    done=0
    def state(p):
        s=p.stat()
        return s.st_dev,s.st_ino,s.st_size,s.st_ctime_ns,s.st_mtime_ns,s.st_nlink
    for p,q in pairs:
        snapshot=state(p),state(q)
        subprocess.run(['cmp','--',str(p),str(q)],check=True)
        assert snapshot==(state(p),state(q)) and p.resolve()==p and q.resolve()==q
        size=p.stat().st_size
        q.unlink()
        assert p.is_file() and p.stat().st_size==size
        print('identical',size,q.relative_to(cache),flush=True)
        done+=size
    print('released',done)
