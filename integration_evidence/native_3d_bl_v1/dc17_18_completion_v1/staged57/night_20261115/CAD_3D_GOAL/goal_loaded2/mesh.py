"""Reopen the exact coordinates from the saved affine adoption, changing only symmetry y."""
from pathlib import Path
import struct
import shutil

assert __debug__
name="HLPW5_TC1_Adapt.su2"
count=0
worst=0.
with (Path("../prebl1")/name).open("rb") as src, open(name,"xb") as dst, open("../goal_crease1/updated.bin","rb") as sealed:
    magic,rev,ranks,nw,nv,nc,nb=struct.unpack("<QIIQQQQ",sealed.read(48))
    assert magic==0x535532424c424153 and (rev,ranks,nw,nv,nc)==(2,6,77264,219472,1224216)
    for line in src:
        dst.write(line)
        if line.startswith(b"NPOIN="):
            assert int(line.split()[1])==nv
            break
    else:
        raise ValueError("Missing vertex table")
    for expected in range(nv):
        line=src.readline()
        xs,ys,zs,label=line.split()
        i,x,y,z=struct.unpack("<Q3d48x",sealed.read(80))
        assert i==expected==int(label) and float(xs)==x and float(zs)==z
        if float(ys)!=y:
            assert y==0 and 0<abs(float(ys))<=1.e-4
            line=b" ".join((xs,b"0",zs,label))+b"\n"
            count+=1
            worst=max(worst,abs(float(ys)))
        assert struct.pack("<3d",*map(float,line.split()[:3]))==struct.pack("<3d",x,y,z)
        dst.write(line)
    shutil.copyfileobj(src,dst)
assert count==187 and worst==3.671134427542133e-05
assert struct.unpack("<Q",struct.pack("<d",worst))[0]+1==struct.unpack("<Q",struct.pack("<d",3.6711344275421337e-05))[0]
print("same vertex array",nv,"symmetry substitutions",count,"max displacement",worst)
