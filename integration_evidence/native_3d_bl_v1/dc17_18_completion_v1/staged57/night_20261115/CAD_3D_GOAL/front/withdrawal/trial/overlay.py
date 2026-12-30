from pathlib import Path
import sys
import growth
assert __debug__
def once(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)
def include(path):return Path(path+'.inc').read_text()
a=Path(sys.argv[1])/'Common/src/adaptation'
s=Path('driver.cpp').read_text()
s=s[:s.index('namespace SU2NativeLocal3D {')] + s[s.index('int main'):]
s=s[:s.index('    if (argc==2')] + s[s.index('    if (argc!=7'):]
s=once(s,'argc!=7','argc!=9')
s=once(s,'path+"/prebl-"+event+".bin"','argv[7]')
s=once(s,'    const auto frame=bl::BuildBLWallFrame(wall,specs,&all_h0_samples,&altitudes);',
       '    auto frame=bl::BuildBLWallFrame(wall,specs,&all_h0_samples,&altitudes);\n'+include('pinned'))
i=s.index('    SetShapeAdmission(')
j=s.index('    const auto audit=bl::VerifyBLFirstHeights')
s=s[:i]+'''    if (!workers.rank)
      std::cout << "BL_COUNTS validity=" << ms.extrusion.stopped_by_validity
                << " collision=" << ms.extrusion.stopped_by_collision
                << " full=" << ms.extrusion.stopped_by_thickness
                << " extra=" << ms.extrusion.outer_skin.coords.size()-wall.coords.size() << std::endl;
'''+s[j:]
Path('stage.cpp').write_text(s)
s=Path('CNativeLocalBL3D.cpp').read_text()
s=growth.instrument(s)
def before(key,txt):
    global s
    s=once(s,key,txt+'\n'+key)
before('#include "CNativeLocalBLFront.inc"', include('sites'))
i=s.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
head,s=s[:i],s[i:]
before('  Id next_pid = top_point_id_base;','  study::reason.assign(nv,0);')
before('        ++res.stopped_by_thickness;', '        study::reason.at(v) = 1;')
before('        ++res.stopped_by_collision;', '        study::reason.at(v) = 2;')
for variable,num,n in [('v',4,3),('t[k]',3,1)]:
    mark=f'new_ids[{variable}] = front.vertex_ids[{variable}];'
    assert s.count(mark)==n
    s=s.replace(mark,mark+f' study::reason.at({variable})={num};')
before('  phases.close();','  study::tag="1"; study::CheckStops(res,world.rank,frame,height_so_far); witness.close();')
before('    std::ofstream phases("growth-" + tag + ".csv");','''    std::ofstream witness("obstacles-" + tag + ".bin",std::ios::binary);
    witness.exceptions(std::ios::failbit | std::ios::badbit);
    const bool coordinate = std::getenv("STUDY_ACTIVE_SET") != nullptr;''')
before('      record(layer,retry,"corrected",du);', include('obstacles'))
s=once(s,'if (front::CoordinateMotion(world,', 'if (coordinate && front::CoordinateMotion(world,')
before('      size_t bad_vol_local = 0;', '''      if (obstacles && layer>1) {
        const auto n=world.reduce<uint64_t>(rejected.size(),CPassiveComm::Op::SUM);
        if (!world.rank) std::cout << "BL_VOTE layer=" << layer << " retry=" << retry
            << " before=" << obstacles << " left=" << n
            << " stopped=" << std::count(stop_wall_local.begin(),stop_wall_local.end(),1) << std::endl;
      }''')
before('          rejected.clear();','''          if (!world.rank) std::cout << "BL_HOLD layer=" << layer << " retry=" << retry
              << " changed=" << held.size() << std::endl;''')
Path('grow.cpp').write_text(head+s)
s=(a/'CNativeCADReference3D.cpp').read_text()
k='  AssociateReference(*reference, facets, *attachment, stats, 0, 1);'
s=once(s,k,'''  int rank, size;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &size);
  AssociateReference(*reference, facets, *attachment, stats, rank, size);''')
Path('collective.cpp').write_text(s)
