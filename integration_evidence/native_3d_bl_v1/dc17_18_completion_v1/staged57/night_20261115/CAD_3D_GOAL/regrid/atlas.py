"""Read protected edges and immutable corners in a v9 SU2BLBAS payload."""
import struct
import numpy as np

assert __debug__


def traces(path):
    with path.open("rb") as f:
        f.seek(48+80*sum(struct.unpack("<QIIQQQQ",f.read(48))[4:6]))
        atlas=struct.unpack("<8Qd",f.read(72))[7]
        f.seek(-atlas,2)
        sid,_,identity,_,r,e,c,b,s,t,_=struct.unpack("<3Qd7Q",f.read(88))
        assert sid==1 and identity
        f.seek(16*r,1)
        features=set(np.fromfile(f,dtype='<u8',count=3*e).reshape(e,3)[:,:2].ravel())
        corners=set(np.fromfile(f,dtype="<u8",count=c))
        f.seek(16*(b+s),1)
        edges=set()
        for _ in range(t):
            a,b,n=struct.unpack("<3Q",f.read(24))
            assert a<b and n and (a,b) not in edges
            edges.add((a,b))
            for _ in range(n):
                f.seek(8,1)
                for _ in range(5):
                    sign,x,y=struct.unpack("<3Q",f.read(24))
                    assert sign<2 and y
                    f.seek(8*(x+y),1)
        assert f.tell()<=path.stat().st_size
    return edges,corners,features
