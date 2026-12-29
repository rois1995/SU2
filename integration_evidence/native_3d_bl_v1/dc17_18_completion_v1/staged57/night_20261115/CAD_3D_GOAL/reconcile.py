"""Diagnose the exact chord assertion without changing the saved measurements or repeating the solver."""
import ctypes
import math
from pathlib import Path
import numpy as np
from stars import sidecar

previous=Path("check_sheet.py").read_text()
exec(previous[:previous.index("assert __debug__")])
assert __debug__ and hashlib.sha256(previous.encode()).hexdigest()=="3466cd22a47ad261f98e811299da8c7ea47cf98e9a383202b6908e15db6572ff"
fma=ctypes.CDLL("libm.so.6").fma
fma.argtypes=[ctypes.c_double]*3
fma.restype=ctypes.c_double


def norms(points,e,p):
    mid=points["xyz"][np.searchsorted(points["id"],list(e))].mean(axis=0)
    d=[abs(float(p["p"+k])-float(x)) for k,x in zip("xyz",mid)]
    a=max(d)
    if a==0: return 0.,0.
    x,y,z=[v*(1./a) for v in d]
    fused=a*math.sqrt(fma(z,z,fma(x,x,y*y)))
    x,y,z=[v/a for v in d]
    strict=a*math.sqrt(x*x+y*y+z*z)
    return fused,strict


for name in ("goal_pair2","goal_direct1"):
    for stage,file in [("initial","input.bin"),("final","prebl.bin")]:
        _,points,_=sidecar(Path("..")/(name if stage=="final" else "goal_pair2")/file)
        path=stage+"-"+name+".csv"
        current={(pair(r),r["facet"]):r for r in rows(path)}
        measured=different=0
        for r in rows("../goal_audit3/"+path):
            e=pair(r)
            t=current[e,r["facet"]]
            for k in ("tol","trim","trace","frozen","support","projected"):
                assert r[k]==t[k],(e,k,r[k],t[k])
            if r["chord"]=="-1":
                assert t["chord"]=="-1"
                continue
            assert r["refusal"]==t["refusal"]=="0"
            assert all(t[k]==r[k] for k in ("px","py","pz"))
            expected=norms(points,e,t)
            observed=float(r["chord"]),float(t["chord"])
            assert observed==expected,(e,observed,expected)
            assert (observed[0]>float(r["tol"]))==(observed[1]>float(r["tol"]))
            measured+=1
            if observed[0]!=observed[1]:
                different+=1
                print(path,e,observed,"exact predictions",expected)
        print(path,"chords",measured,"different",different)
# Keep the original assertion failure in stars.log. Execute all remaining, independent checks.
check=previous[previous.index("assert __debug__"):]
assert check.count('"frozen","chord","projected"')==0
definition=previous[previous.index("def checks"):previous.index("assert __debug__")]
assert definition.count('"frozen","chord","projected"')==1
exec(definition.replace('"frozen","chord","projected"','"frozen","projected"'))
exec(check)
