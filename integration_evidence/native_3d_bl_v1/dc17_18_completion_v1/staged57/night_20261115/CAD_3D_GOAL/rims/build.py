"""Reevaluate complete mixed curves and actual final samples on one frozen checkpoint."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import tempfile
from build_h8 import build, compile_copy, insert, read, root

def sealed(name,sha):
    raw=Path(name).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==sha,name
    return raw.decode()

def replace(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)

name = 'CNativeCADReference3D.cpp'
unit = read(name,'40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c')
unit = replace(unit,'  AssociateReference(*reference, facets, *attachment, stats, 0, 1);',"""
  int rank=0,size=1;
  MPI_Comm_rank(MPI_COMM_WORLD,&rank);
  MPI_Comm_size(MPI_COMM_WORLD,&size);
  AssociateReference(*reference, facets, *attachment, stats, rank, size);
  std::ostringstream line;
  line<<"ASSOCIATION rank="<<rank<<" facets="<<std::hex<<stats.association_digest
      <<" points="<<stats.vertex_association_digest;
  std::cout<<line.str()<<std::endl;
""")
read('native_local/CNativeLocalSurfaceGeometry3D.cpp','13227331f23a44cced10ce3b654b556f62b1c980344c151e64aaaeb794de45c2')
raw = sealed('disk.inc','e4f051b7e86d7bf75729ae724c235e499f3800b64a35edfa7aae273cf654e5d0')
trial = sealed('seam.inc','f24f632a39e8e88232065bedb4c341550d99d9fc05f357d303d8a13a8986db72')
trial = insert(trial,'void CheckCuts(',Path('adjacent.inc').read_text())
trial = insert(trial,'  const auto& attachment = *current.CADAttachment();','  Profiles profiles(geometry,current);')
trial = replace(trial,'largest,da,db','largest,da,db,new,neighbor,direct,direct_new,curve,left,right')
trial = insert(trial,'        out<<initial[0]', '''
        const auto result=profiles.Bound(face.facet,mid,sampled);
        const double direct=geometry.CADWallDistance(face.facet,mid,nullptr);
        const auto reference=profiles.Bound(face.facet,mid,direct);
        const int curve=candidate.point && candidate.point->binding.dimension==1 ?
                        int(candidate.point->binding.feature) : -1;
        const auto adjacent=curve<0 ? std::make_pair(-1,-1) : model.EdgeFaces(curve);
''')
trial = replace(trial,'<<trim(p)<<\',\'<<trim(q)',"""<<trim(p)<<','<<trim(q)<<','<<result.first<<','<<result.second<<','
           <<direct<<','<<reference.first<<','<<curve<<','<<adjacent.first<<','<<adjacent.second""")
trial = insert(trial,'  out.close();','  profiles.CheckWall(world);')
main=raw[raw.index('int main('):raw.index('    {\n      bl::StateSurfaceGeometry input')]
main+=raw[raw.index('    {\n      bl::StateSurfaceGeometry probe'):raw.index('    announce("CHAINS");')]
main+=raw[raw.index('    active_marker_tolerance=nullptr;'):]
main=main.replace('../goal_fresh2/','../goal_traceends2/')
main=replace(main,'const auto ceiling=size_t(19073)<<20;','const auto ceiling=modeled;')
main=replace(main,'if (sum>19073*1024 ||','if (')
unit+='\n'+raw[:raw.index('#include "endpoint.inc"')]+trial+'\n'+main
link = shlex.split(subprocess.check_output(
    ['../src/ninja','-f','candidate.ninja','-t','commands','SU2_CFD/src/SU2_CFD'],
    cwd=build,universal_newlines=True).splitlines()[-1])
assert link[1:3] == ['-o','SU2_CFD/src/SU2_CFD']
with tempfile.TemporaryDirectory(dir=root) as temp:
    Path('adjacent.cpp').write_text(unit)
    obj=compile_copy(name,unit,Path(temp))
    subprocess.run([link[0],'-o',str(root/'adjacent'),obj,*link[link.index('-Wl,--as-needed'):]],cwd=build,check=True)
