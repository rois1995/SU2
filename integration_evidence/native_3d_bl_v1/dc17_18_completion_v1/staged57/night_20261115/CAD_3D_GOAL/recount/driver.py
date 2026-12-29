"""Cross-check unchanged 689938 row fields and local SU2 measurements on sealed tetrahedra."""
from pathlib import Path
import subprocess
import ctypes
import numpy as np

def section(source,first,last):
    assert source.count(first)==1, first
    i=source.index(first)
    return source[i:source.index(last,i)]

def build():
    root=Path("../goal_build1/src/Common")
    kernel=(root/"src/adaptation/native_local/CNativeLocalCore3DMeasures.cpp").read_text()
    frame=(root/"include/adaptation/CNativeLocalBL3D.hpp").read_text()
    growth=Path("../goal_qualified1/step.cpp").read_text()
    rows=Path("../goal_qualified1/row.inc").read_text()
    assert rows in growth
    shape=section(kernel,'MetricMeasures NodalShape(', 'double ShapeMargin(')
    det=section(shape,'  const double det =','  const double volume =')
    fixed=shape.replace("NodalShape(","FactoredShape(").replace(det,Path("factor.inc").read_text())
    src=Path("reader.inc").read_text()
    assert src.count("// kernels")==1
    parts=[section(frame,"inline Point CanonicalBLPoint(","/*! H0:"),
           section(growth,"Vec3 Sub(Point a, Point b)", "Vec3 Normalize("),
           section(growth,"void Constrain(Tensor& t,", "}  // namespace study"),
           section(rows,"static std::array<Tensor,4> RowField(","static void CheckLayers("),
           section(kernel,"Point Difference(Point b, Point a)", "}  // namespace"),
           shape,fixed]
    Path("reader.cpp").write_text(src.replace("// kernels","\n".join(parts)))
    cmd=["g++","-std=c++17","-O3","-shared","-fPIC","-I"+str(root/"include/adaptation"),"reader.cpp","-o","reader.so"]
    print(" ".join(cmd))
    subprocess.run(cmd,check=True)

def setup():
    lib=ctypes.CDLL("./reader.so")
    lib.score.restype=ctypes.c_int
    lib.score.argtypes=[ctypes.c_int]*4+[ctypes.c_void_p]*8
    return lib

def certify(actual,faces,layer,tri,columns,slots,xyz,transitioned,independent,bad):
    native=np.empty((len(xyz),6))
    arrays=[np.ascontiguousarray(v,dtype=d) for v,d in zip(
            (columns,tri,faces,slots,xyz,transitioned,independent,native),
            ('d','i','i','i','d','d','d','d'))]
    n=len(actual)
    assert [a.shape for a in arrays]==[(len(columns),15),(len(tri),3),(n,),(n,4),(n,4,3),(n,4,6),(n,3),(n,6)]
    assert 0<=faces.min() and faces.max()<len(tri) and 0<=slots.min() and slots.max()<=3
    assert lib.score(n,len(columns),len(tri),layer,*(v.ctypes.data for v in arrays))==0
    assert np.isfinite(native).all()
    limit=np.array([.2,.05,-1.8])
    old=native[:,:3]*[1,1,-1]<limit
    new=native[:,3:]*[1,1,-1]<limit
    changed=np.flatnonzero(np.any((old!=bad)|(new!=bad),axis=1))
    for j in changed:
        print("disagreement",int(actual["id"][j]),int(faces[j]),layer,"direct",*native[j,:3],"factored",*native[j,3:],"independent",*independent[j])
    assert np.array_equal(new,bad), "Factored q,J,L and independent replay differ"
    for index in (5149914,5560232,6174284,6174285,8669829,20033849):
        if actual["id"][0] <= index <= actual["id"][-1]:
            j=index-int(actual["id"][0])
            assert actual["id"][j]==index
            panel=tri[faces[j]]
            print("protected id face row q J L",index,int(faces[j]),layer,*independent[j])
            print("  columns",*info["wall"][panel],"steps",*info["layers"][panel],"height",*info["h0"][panel])
    if layer==1:
        wall=np.loadtxt("wall-step.csv",skiprows=1,delimiter=",")
        assert np.array_equal(wall[:,:3].astype(int),info["wall"][tri])
        # A unit normal step leaves sqrt(Lmax^2-1) for a perpendicular diagonal.
        # This is a scale estimate only. The pass criterion uses measured P1 edges.
        for group,mask in [("all",np.ones(len(tri),bool)),("strip",wall[:,3]>0),
                           ("near",wall[:,4]>0),("smooth",wall[:,3:5].sum(axis=1)==0)]:
            for name,key in [("short",wall[:,9]<=np.sqrt(1.8**2-1)),
                             ("diagonal",(wall[:,9]>np.sqrt(1.8**2-1))&(wall[:,9]<=1.8)),
                             ("wall",wall[:,9]>1.8)]:
                subset=mask&key
                hit=bad[subset[faces]]
                print("base and first row",group,name,"panels,shape,long,any",subset.sum(),hit[:,:2].any(axis=1).sum(),hit[:,2].sum(),hit.any(axis=1).sum())
    return old

if __name__=="__main__":
    assert __debug__
    build()
    lib=setup()
    # Only inject measurements after the original connectivity and coordinate assertions.
    driver=Path("verify.py").read_text()
    driver=driver.replace("census=Census()", """census=Census()
columns=np.column_stack([info[field] for field in ("x","y","z","dx","dy","dz","miter","h0","growth")]+[p["metric"][indices(p["id"],ids)]])
code=code.replace("        M=np.concatenate", "        labels=np.column_stack((np.broadcast_to(np.arange(3),(len(t),3)),col))\\n        M=np.concatenate")
code=code.replace("            M=expand", "            labels=expand(labels,np.full(len(split),3))\\n            M=expand")""")
    assert driver.count("census.add(actual,faces,k,bad)")==1
    driver=driver.replace("census.add(actual,faces,k,bad)",
        'census.add(actual,faces,k,certify(actual,faces,k,tri,columns,labels,pts,nodes["metric"][vertices],result,bad))')
    exec(compile(driver,"verify.py","exec"))
