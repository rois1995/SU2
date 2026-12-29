"""Extract and verify the exterior of an actual post-H9 assembly, including open and physical faces."""
from pathlib import Path
from itertools import combinations
import re
import hashlib
import struct
import sys
import numpy as np
from stars import sidecar
from volume import measures,report

assert __debug__


def prepare():
    driver=Path("plan_outer.cpp").read_bytes()
    assert hashlib.sha256(driver).hexdigest()=="cc6be01305de1db493620f15d1ef18027005335056b8c84fef4f015daa1b7d1b"
    text=driver.decode()
    lo=text.index("    const auto start=world.seconds();")
    hi=text.index('    audit("after");')
    handler = """  } catch (const CElectedFailure& e) {
    std::cerr << "Collective error from rank " << e.rank << " " << e.message << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
"""
    catch="  } catch (const std::exception& e)"
    assert text[hi:].count(catch)==1
    Path("band.cpp").write_text("#include <set>\n"+text[:lo]+Path("band.inc").read_text()+
                                 text[hi:].replace(catch,handler+catch))


def split(path):
    _,nodes,full=sidecar(path/"after_h9.bin")
    _,inside,protected=sidecar(path/"front-protected.bin")
    at=np.searchsorted(full["id"],protected["id"])
    assert np.array_equal(full["id"][at],protected["id"])
    assert np.array_equal(full["v"][at],protected["v"])
    select=np.ones(len(full),bool)
    select[at]=False
    exterior=full[select]
    keys=np.unique(exterior["v"])
    shared=np.intersect1d(keys,inside["id"])
    assert np.array_equal(shared,np.unique(np.loadtxt(path/"front-wall.txt",dtype="u8")))
    used=nodes[np.searchsorted(nodes["id"],keys)]
    assert np.array_equal(used["id"],keys)
    with open("outer.bin","xb") as f:
        f.write(struct.pack("<QIIQQQQ",0x535532424C424153,2,6,0,len(used),len(exterior),0))
        used.tofile(f)
        exterior.tofile(f)
    return path/"front-outer.bin"


def limits(saved):
    if saved:
        base=Path("../../goal_plan1/front-proposed.bin")
        Path("outer.bin").symlink_to("../../goal_plan1/plan.bin")
    else:
        base=split(Path("../../goal_collar1/first"))
    _,_,cells=sidecar(base)
    np.savetxt("limits.txt",4*np.bincount(cells["owner"].astype(int),minlength=6)+1000,fmt="%d")
    # Disjoint experimental IDs. No deleted pre-H8 point or donor ID can be reused.
    _,nodes,outer=sidecar(Path("outer.bin"))
    assert max(nodes["id"].max(),outer["id"].max()) < 2**40
    source=Path("../../h8observer2" if saved else "../../goal_collar1/first")
    front=np.sort(np.loadtxt(source/"front-wall.txt",dtype="u8"),axis=1)
    assert len(np.unique(front,axis=0))==len(front)
    boundary(outer,np.unique(front,axis=0))
    np.savetxt("frozen.txt",front,fmt="%d")
    Path("ids.txt").write_text(str(2**40)+"\n"+str(2**40)+"\n")


def boundary(cells,front):
    # Check every internal face, including those between owners. Each physical and skin face occurs once.
    v=cells["v"]
    oriented=np.concatenate([v[:,order] for order in [[1,2,3],[0,3,2],[0,1,3],[0,2,1]]])
    a,b,c=oriented.T
    sign=(a>b)^(b>c)^(a>c)
    facets=np.concatenate([np.where(cells["mask"]&(1<<i),cells["facets"][:,i],np.uint64(2**64-1)) for i in range(4)])
    face=np.sort(oriented,axis=1)
    ix=np.lexsort(face.T[::-1])
    same=np.all(face[ix[1:]]==face[ix[:-1]],axis=1)
    assert not (same[1:]&same[:-1]).any()
    assert (sign[ix[1:][same]]!=sign[ix[:-1][same]]).all()
    lone=~(np.r_[False,same]|np.r_[same,False])
    wall=facets!=2**64-1
    assert not wall[ix[~lone]].any()
    surface=ix[lone]
    assert np.array_equal(face[surface[~wall[surface]]],front)
    physical=face[surface[wall[surface]]]
    return np.column_stack((face[surface],facets[surface],sign[surface])),physical


def inspect(file,front,expected):
    _,nodes,cells=sidecar(Path(file))
    assert np.all(cells["sensor"]==1) and np.all(cells["owner"]<6)
    closed,physical=boundary(cells,front)
    ids=nodes["id"]
    fixed=nodes[np.searchsorted(ids,np.unique(closed[:,:3]))]
    idx=np.searchsorted(ids,cells["v"])
    assert np.array_equal(ids[idx],cells["v"])
    data=np.vstack([measures(nodes["xyz"][b],nodes["metric"][b]) for b in np.array_split(idx,16)])
    numbers=report(file,data,cells["id"])
    assert np.array_equal(np.array(numbers)[[0,3,4,5]],expected)
    q,j,L=data.T
    failed=(q<.2)|(j<.05)|(L>1.8)
    if failed.any():
        i=np.flatnonzero(failed)[0]
        print("first cell id q J L",cells["id"][i],q[i],j[i],L[i])
    n=len(nodes)
    def pair(tri):
        a,b=tri.ravel(),np.roll(tri,-1,axis=1).ravel()
        return np.unique(np.minimum(a,b)*n+np.maximum(a,b))
    skin=pair(np.searchsorted(ids,front))
    wall=pair(np.searchsorted(ids,physical))
    codes=np.stack([np.minimum(a,b)*n+np.maximum(a,b) for a,b in combinations(idx.T,2)],axis=1)
    key,rev=np.unique(codes,return_inverse=True)
    lo=np.full(len(key),6)
    hi=np.zeros(len(key),int)
    np.minimum.at(lo,rev.ravel(),np.repeat(cells["owner"],6))
    np.maximum.at(hi,rev.ravel(),np.repeat(cells["owner"],6))
    a,b=np.divmod(key,n)
    d=nodes["xyz"][a]-nodes["xyz"][b]
    M=nodes["metric"][:,[0,1,2,1,3,4,2,4,5]].reshape(n,3,3)
    x,y=[np.sqrt(np.einsum("ni,nij,nj->n",d,M[z],d)) for z in [a,b]]
    mx=np.maximum(x,y)
    ratio=np.minimum(x,y)/mx
    length=mx*(2./3.)*(1+ratio+ratio**2)/(1+ratio)
    assert np.array_equal((length[rev.reshape(-1,6)]>1.8).any(axis=1),L>1.8)
    kind=np.select([np.isin(key,skin),np.isin(key,wall),lo!=hi],[0,1,2],default=3)
    for k,label in enumerate(["interface","physical","partition","interior"]):
        take=(length>1.8)&(kind==k)
        if take.any():
            i=np.argmax(length*take)
            print(file,label,"long",take.sum(),"worst",length[i],"edge",int(ids[a[i]]),int(ids[b[i]]))
    take=length>1.8
    np.savetxt(file+".csv",np.column_stack([ids[a[take]],ids[b[take]],kind[take],length[take]]),
               fmt=["%.0f","%.0f","%d","%.17g"],delimiter=",",header="a,b,class,L",comments="")
    return closed,fixed


if sys.argv[1:]==["build"]:
    prepare()
elif sys.argv[1:]==["limits"]:
    limits(Path.cwd().name=="saved")
else:
    assert sys.argv[1:]==["check"]
    saved=Path.cwd().name=="saved"
    source=Path("../../h8observer2" if saved else "../../goal_collar1/first")
    front=np.unique(np.sort(np.loadtxt(source/"front-wall.txt",dtype="u8"),axis=1),axis=0)
    log=Path("run.log").read_text()
    assert sorted(map(int,re.findall(r"^closure rank=(\d+)",log,re.M)))==list(range(6))
    assert int(re.search(r"^peak_KiB=(\d+)",log,re.M)[1])<=19073*1024
    def totals(stage):
        return list(map(int,re.search("^"+stage+r" cells=(\d+) shape=(\d+) long=(\d+) any=(\d+)",log,re.M).groups()))
    assert totals("shifted")==totals("before")
    if saved: assert totals("before")==[217613,560,6013,6150]
    start=inspect("outer.bin",front,totals("before"))
    final=inspect("final.bin",front,totals("after"))
    assert all(np.array_equal(a,b) for a,b in zip(start,final))
    print("verified physical and interface sides",len(start[0]),"including",len(front),"frozen front faces")
