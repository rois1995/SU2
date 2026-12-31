"""Generate an unlinked candidate and a replay-only version from checked production sources."""
from pathlib import Path
import sys
import textwrap

assert __debug__
root=Path(sys.argv[1])
local=Path('Common/src/adaptation/native_local')
def read(name):
    return Path(name).read_text()

def edit(s,a,b):
    assert s.count(a)==1,(a,s.count(a))
    return s.replace(a,b)

def unit(suffix):
    return read(root/local/('CNativeLocalCore3D'+suffix))

def prepare():
    main=unit('Patch.cpp')
    anchor='#include "../../../include/adaptation/CNativeCavity3D.hpp"'
    main=edit(main,anchor,anchor+'\n#include "../../../include/adaptation/CNativeCurvedReference.hpp"')
    main=edit(main,'enum class Kind { Optimizer, Flip, Move }','enum class Kind { Optimizer, Flip, Move, Wall }')
    signature='ImproveWallFan(Slot center, const std::function<bool(Id)>& wall_marker)'
    main=edit(main,signature,signature[:-1]+', bool place)')
    anchor='  PatchRefusal ProposeMove('
    main=edit(main,anchor,'  PatchRefusal WallGain(const Attempt& patch) const;\n'+anchor)
    anchor='  patch.decision = DecidePatch(tally);'
    main=edit(main,anchor,'  if (patch.kind == Attempt::Kind::Wall) return WallGain(patch);\n'+anchor)
    move=read('move.inc')
    start,second=move.split('\n}\n\nPatchRefusal PatchRepair::WallGain',1)
    wall=unit('BLFootprint.inc')
    wall=edit(wall,signature,signature[:-1]+', bool place)')
    anchor='bool PatchRepair::ImproveWallFan'
    wall=edit(wall,anchor,'#include "CNativeLocalCore3DPlacement.inc"\n\n'+anchor)
    anchor='  if (!needed) return false;'
    wall=edit(wall,anchor,anchor+'\n  if (place) {\n'+textwrap.indent(start,'  ')+'\n  }')
    index=wall.index('size_t PatchRepair::ImproveBLWall')
    wall=wall[:index]+'PatchRefusal PatchRepair::WallGain'+second+'\n'+wall[index:]
    index=wall.index('  std::map<Id, Slot> candidates;',wall.index('size_t PatchRepair::ImproveBLWall'))
    wall=wall[:index]+read('sweep.inc')+'\n'+wall[wall.index('void Mesh::ImproveBLWall',index):]
    collapse=unit('Collapse.cpp')
    anchor='bool Mesh::WallFanWithin('
    collapse=edit(collapse,anchor,read('within.inc')+'\n'+anchor)
    declaration=('bool WallPlacementWithin(const std::vector<PointRow>& points, const std::vector<Face>& before, Slot to,\n'
                 '                         double limit, double cosine);\n\n')
    header=Path('Common/include/adaptation/CNativeLocalCore3D.hpp')
    headers=read(root/header)
    anchor='struct CellRow {'
    headers=edit(headers,anchor,declaration+anchor)
    tests=Path('UnitTests/Common/adaptation/CNativeCADPatch3D_tests.cpp')
    test=read(root/tests)+read('disk.inc')
    for path,s in [(local/('CNativeLocalCore3D'+suffix),s) for suffix,s in
                   [('Patch.cpp',main),('Collapse.cpp',collapse),('Placement.inc',read('tangent.inc')),
                    ('BLFootprint.inc',wall)]]+[(tests,test),(header,headers)]:
        out=Path('candidate')/path
        out.parent.mkdir(parents=True,exist_ok=True)
        out.write_text(s)
    # Private trial numbers and assembly only. Start from the already reconnected
    # wall during replay. The unit test always runs the complete two sweeps.
    wall=edit(wall,'&& ImproveWallFan(slot, wall_marker, false)',
              '&& !std::getenv("STUDY_REPLAY") && ImproveWallFan(slot, wall_marker, false)')
    main='#include <fstream>\n'+main
    wall=edit(wall,'namespace {','namespace {\nstd::ofstream placement_log;')
    key='  const auto bad = collect(), original = candidates.size();'
    wall=edit(wall,key,r'''  if (report_ && std::getenv("STUDY_REPLAY")) {
    placement_log.exceptions(std::ios::failbit | std::ios::badbit);
    placement_log.open(std::string("motion-") + std::getenv("OMPI_COMM_WORLD_RANK") + ".csv");
    placement_log << "vertex,step,refusal,line,old,new,off_before,off_after,far,next\n";
  }
'''+key)
    key='  return changed + moved;'
    wall=edit(wall,key,'  if (placement_log.is_open()) placement_log.close();\n'+key)
    key='  if (place) {'
    wall=edit(wall,key,key+r'''
    if (placement_log.is_open()) placement_log << id << ",0,-1,0,0,0,0,0,0,0\n";''')
    # Preserve the exact reason in the private trial, including the individual geometry guards.
    wall=edit(wall,'std::ofstream placement_log;', 'std::ofstream placement_log;\nunsigned refusal_line = 0;')
    start=wall.index('PatchRefusal PatchRepair::WallGain(')
    end=wall.index('size_t PatchRepair::ImproveBLWall',start)
    part=wall[start:end].replace('return PatchRefusal::','return refusal_line = __LINE__, PatchRefusal::')
    part=edit(part,'? PatchRefusal::None : PatchRefusal::Geometry;', '? PatchRefusal::None : (refusal_line = __LINE__, PatchRefusal::Geometry);')
    wall=wall[:start]+part+wall[end:]
    wall=edit(wall,'    if (RepairRung(patch, propose) != PatchRefusal::None) continue;',r'''    refusal_line = 0;
    const auto refusal = RepairRung(patch, propose);
    if (placement_log.is_open())
      placement_log << id << ',' << step << ',' << int(refusal) << ',' << refusal_line << ',' << patch.bad_before
                    << ',' << patch.bad_after << ',' << patch.off_before << ',' << patch.off_after << ','
                    << patch.decision.tally.far_faces << ',' << (patch.publish.empty() ? NoSlot : patch.publish[0].node.id)
                    << '\n';
    if (refusal != PatchRefusal::None) continue;''')
    main=edit(main,'#include "CNativeLocalCore3DCADPatch.inc"',declaration+'#include "CNativeLocalCore3DCADPatch.inc"')
    Path('patch.cpp').write_text(main+'''
namespace SU2NativeLocal3D {
double WallPriceProbe(const PointRow& a, const PointRow& b, const PointRow& c) {
  return PrismCost(a,b,c);
}
}
''')
    Path('CNativeLocalCore3DPlacement.inc').write_text(read('tangent.inc'))
    Path('CNativeLocalCore3DBLFootprint.inc').write_text(wall)
    Path('CNativeLocalCore3DCADPatch.inc').write_text(unit('CADPatch.inc'))
    Path('collapse.cpp').write_text(collapse)
    Path('patch_test.cpp').write_text(test)

if __name__=='__main__':
    prepare()
