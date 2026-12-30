"""Compare the two final links through static instructions, ignoring addresses and linker offsets."""
import hashlib
import re
import subprocess
import sys
import collections

def read(*cmd):
    return subprocess.check_output(cmd,universal_newlines=True)

def sections(path):
    out={}
    for line in read('nm','-S',path).splitlines():
        p=line.split()
        if len(p)!=4 or p[2] not in ('T','t','W'):continue
        start,n,_,symbol=p
        if not symbol.startswith(('_ZN16SU2NativeLocal3D','_ZZN16SU2NativeLocal3D')): continue
        if not any(k in symbol for k in ('ExtrudeAndStitchBLMultiLayer','BuildBLWallFrame','9clearance','OuterClearance','FirstAdvanceOrder','WallVertexAltitudes','AdvanceTriangle','SolveCurvature')):continue
        if int(n,16)<96 or '.cold' in symbol: continue
        first=int(start,16)
        body=read('objdump','-d','--no-show-raw-insn','--start-address='+hex(first),
                  '--stop-address='+hex(first+int(n,16)),path)
        result=[]
        for item in body.splitlines():
            if not re.match(r'^\s*[0-9a-f]+:',item):continue
            insn=item.split(':',1)[1].strip().split('#')[0].strip()
            insn=re.sub(r'-?0x[0-9a-f]+\(%rip\)','OFFSET(%rip)',insn)
            insn=re.sub(r'\s[0-9a-f]+ <([^>]*)>',r' <\1>',insn)
            result.append(insn)
        assert symbol not in out and result
        out[symbol]=result
    return out

assert __debug__
a,b=map(sections,sys.argv[1:])
assert a.keys()==b.keys() and len(a)>=4
for k in sorted(a):
    s,t=a[k],b[k]
    sig=hashlib.sha256('\n'.join(s).encode()).hexdigest()
    print(len(s),sig,k[:41],k[-30:])
    if s!=t:
        i=next((i for i in range(min(len(s),len(t))) if s[i]!=t[i]),min(len(s),len(t)))
        print('different',i,len(s),len(t),s[i:i+1],t[i:i+1])
print('equal',sum(a[k]==b[k] for k in a),'of',len(a))
