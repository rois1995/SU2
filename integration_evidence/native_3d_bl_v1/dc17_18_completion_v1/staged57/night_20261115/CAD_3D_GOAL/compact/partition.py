"""The only permitted change between sealed and reloaded BL-free volumes is ownership."""
from pathlib import Path
import struct
import sys
import numpy as np
from stars import sidecar

assert __debug__
def unpack(path,size):
    raw=Path(path).read_bytes()
    n,p,t=sidecar(Path(path))
    magic,version,ranks,wall,nv,nc,tail=struct.unpack_from("<QIIQQQQ",raw)
    assert version==2 and ranks==size and n==wall and len(t)==nc and len(p)==nv
    assert (t["owner"]<size).all() and len(np.unique(t["owner"]))==size
    print(size,"vertices",nv,"cells",nc,"wall",n,"payload",tail,"owners",np.bincount(t["owner"]))
    return raw[:12],raw[16:48+nv*80],t.view("u1").reshape(nc,80)[:,:76].tobytes(),raw[48+80*(nv+nc):]
assert unpack(sys.argv[1],1)==unpack(sys.argv[2],6)
print("same points, cells and geometry")
