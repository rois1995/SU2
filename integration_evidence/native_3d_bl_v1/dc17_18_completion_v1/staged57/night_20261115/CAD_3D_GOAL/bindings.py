"""Inspect the two physical parent windings and assigned original facets of a reconnectable chord."""
from pathlib import Path
import struct
import sys
import numpy as np


def data(path):
    with open(path,'rb') as f:
        magic,version,workers,nw,nv,nc,length = struct.unpack('<QIIQQQQ',f.read(48))
        base = 48+80*(nv+nc)
        assert magic==0x535532424C424153 and version==2 and length+base==path.stat().st_size
        f.seek(base)
        _,schema,_,revision,ns,nf,_,atlas,tol = struct.unpack('<8Qd',f.read(72))
        assert schema==9 and revision>0 and length==72+72*ns+32*nf+atlas
    points = np.memmap(path,mode="r",offset=base+72,shape=ns,
                       dtype=[("id","<u8"),("xyz","<f8",3),("feature","<u8"),("version","<u8"),("dim","<u8"),("uv","<f8",2)])
    assert np.all(points["id"][1:]>points["id"][:-1])
    faces = np.memmap(path,mode="r",offset=base+72+ns*72,shape=(nf,4),dtype="<u8")
    with open(path,'rb') as f:
        f.seek(-atlas,2)
        sid,_,identity,_,nr,nfeatures,nc,nb,nsh,_,_=struct.unpack('<3Qd7Q',f.read(88))
        assert sid==1 and identity
        f.seek(16*nr+24*nfeatures+8*nc+16*nb,1)
        sheets=np.fromfile(f,dtype='<u8',count=2*nsh).reshape(-1,2)
    return points,faces,sheets


def point(points,v):
    row=points[np.searchsorted(points["id"],v)]
    assert row["id"]==v
    return row


def normal(points,face):
    a,b,c=[point(points,v)["xyz"] for v in face]
    z=np.cross(b-a,c-a)
    return z/np.linalg.norm(z)


def authority(directory,need):
    facets={}
    nets={}
    with (directory/"initial.native_ref").open("rb") as f:
        assert f.readline().strip()==b"SU2_NATIVE_REFERENCE_3D 9"
        nm,nf,na,ns,ne,_,_,_,_,nc=map(int,f.readline().split()[:10])
        for i in range(nm):
            f.readline()
        for i in range(nf):
            row=f.readline()
            facet=int(row.split(None,1)[0])
            if facet in need:
                ids=[int(row.split()[2+4*j]) for j in range(3)]
                facets[facet]=ids
        for i in range(na+ns+ne):
            f.readline()
        for i in range(nc):
            row=f.readline()
            facet=int(row.split(None,1)[0])
            if facet in need:
                nets[facet]=np.fromstring(row,sep=' ')[1:].reshape(10,3)
    return facets,nets


def profile(directory,pairs):
    base,original,_=data(directory/"input.bin")
    points,faces,sheets=data(directory/"prebl.bin")
    focus={i for pair in pairs for i in pair}
    for a,b in pairs:
        for i in faces[(faces[:,:3]==a).any(axis=1)&(faces[:,:3]==b).any(axis=1),:3].ravel():
            focus.add(int(i))
    orig=original[np.isin(original[:,:3],list(focus)).any(axis=1)]
    facets,nets=authority(directory,set(map(int,orig[:,3])))
    for a,b in pairs:
        rows=faces[(faces[:,:3]==a).any(axis=1)&(faces[:,:3]==b).any(axis=1)]
        assert len(rows)==2
        order=[]
        refs=[]
        for x,y,z,facet in rows:
            vertices=[x,y,z]
            i=next(i for i,v in enumerate(vertices) if v!=a and v!=b)
            order.append(vertices[i:]+vertices[:i])
            candidates=original[original[:,3]==facet,:3]
            assert len(candidates)==1,(facet,candidates)
            refs.append(normal(base,candidates[0]))
        (w,u,v),(z,t,s)=order
        assert (u,v)==(s,t)
        print("edge",a,b,"parents",order,"facets",rows[:,3])
        print("sheets",sheets[np.searchsorted(sheets[:,0],rows[:,3]),1])
        mapped={}
        for k in (w,u,v,z):
            r=point(points,k)
            if r["version"]!=100:
                at=original[(original[:,:3]==k).any(axis=1)]
                assert r["dim"]==0 and r["feature"]==k
                matched=at[np.isin(sheets[np.searchsorted(sheets[:,0],at[:,3]),1],sheets[np.searchsorted(sheets[:,0],rows[:,3]),1])]
                for f in matched[:,3]:
                    x=facets[f].index(k)
                    j,l=((3,8),(5,4),(7,6))[x]
                    net=nets[f]
                    assert np.array_equal(net[x],r["xyz"])
                    n=np.cross(net[j]-net[x],net[l]-net[x])
                    mapped[k,f]=n/np.linalg.norm(n)
            print(k,"x",r["xyz"],"binding",r["version"],r["dim"],r["feature"],"uv",r["uv"])
        for surface in (order,[(w,u,z),(z,v,w)]):
            for (k,f),n in mapped.items():
                print("mapped",k,"on facet",f,"dot",[round(float(normal(points,t)@n),6) if k in t else None for t in surface])
            print("dot",np.round([[normal(points,f)@rn for rn in refs] for f in surface],5).tolist())


if __name__=="__main__":
    root=Path(sys.argv[1])
    profile(root/"prebl1",[(25525,1629246),(48,218)])
    profile(root/"goal_coordinate3"/"first",[(8184,142312),(23711,70998),(24152,124925)])
    profile(root/"goal_budget1"/"first",[(4224,274366),(23711,81444)])
