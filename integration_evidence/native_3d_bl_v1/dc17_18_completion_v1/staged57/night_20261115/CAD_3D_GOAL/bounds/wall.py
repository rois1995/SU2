"""Reconstruct the physical wall from the volume and check its keys against the embedded atlas."""
from pathlib import Path
import struct
import numpy as np
from stars import sidecar

assert __debug__
staged = Path("../goal_traceends2")
markers="Fuselage WingLower WingUpper WingTEIB WingTEOB WingTip".split()
tol=np.array([.05,.02,.02,.005,.005,.01])

def references():
    with (staged/"initial.native_ref").open() as stream:
        assert stream.readline().strip()=="SU2_NATIVE_REFERENCE_3D 9"
        nm,nf=map(int,stream.readline().split()[:2])
        tags=[stream.readline().strip().strip('"') for i in range(nm)]
        assert tags==["Farfield","Symmetry"]+markers
        fids={}
        for i in range(nf):
            a,b=map(int,stream.readline().split(maxsplit=2)[:2])
            assert a not in fids
            fids[a]=b-2
    return fids


def extract(base, number, ids):
    nw,nodes,cells = sidecar(base)
    offsets = np.array([[1,2,3], [0,3,2], [0,1,3], [0,2,1]])
    row,f = np.where((cells["mask"][:,None] & (1 << np.arange(4,dtype=np.uint8))) != 0)
    faces = cells["v"][row[:,None],offsets[f]]
    facets = cells["facets"][row,f]
    with base.open("rb") as stream:
        stream.seek(48 + 80*(len(cells) + len(nodes)))
        magic,version,_,_,nv,nf,_,_,_ = struct.unpack("<8Qd",stream.read(72))
        assert magic == 0x4e41544956454138 and version == 9 and nf == len(row)
        stream.seek(nv * 72,1)
        saved = np.fromfile(stream,dtype="<u8",count=4*nf).reshape(nf,4)
        saved[:,:3].sort(axis=1)
        physical = np.column_stack((np.sort(faces,axis=1),facets))
        physical = physical[np.lexsort(physical[:,:3].T[::-1])]
        assert np.array_equal(physical,saved)
    marker = np.array([ids[int(i)] for i in facets])
    wall = np.flatnonzero(marker >= 0)
    assert len(wall) == nw and set(marker[wall]) == set(range(len(tol)))
    order = np.lexsort((f[wall],cells["id"][row[wall]],cells["owner"][row[wall]]))
    use = wall[order]
    idx = np.searchsorted(nodes["id"],faces[use])
    assert np.array_equal(nodes["id"][idx],faces[use])
    data = np.column_stack((tol[marker[use]],nodes["xyz"][idx].reshape((-1,9)))).astype("<f8")
    assert np.all(np.isfinite(data))
    with open(f"wall-{number}.bin","xb") as out:
        data.tofile(out)
    print(base,nw,"markers",np.bincount(marker[use]),"owners",np.bincount(cells["owner"][row[use]]))


mapping = references()
for event in (2,1):
    extract(Path(f"../goal_crm1/prebl-{event}.bin"),event,mapping)
