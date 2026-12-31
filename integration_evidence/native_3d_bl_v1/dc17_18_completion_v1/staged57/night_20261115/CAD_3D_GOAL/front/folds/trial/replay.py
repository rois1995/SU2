"""Combine the stored paired growth driver with the full CAD transaction."""
from candidate import edit,root,read,local,prepare,unit
from pathlib import Path
from hashlib import sha256
from growth import instrument
import textwrap

assert __debug__
prepare()
s=read(root/local/'CNativeLocalBL3D.cpp')
s=edit(s,'#include "CNativeLocalBLFront.inc"',read('sites.inc')+'\n#include "CNativeLocalBLFront.inc"')
pos=s.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
head,s=s[:pos],s[pos:]
s=edit(s,'  Id next_pid = top_point_id_base;','  study::reason.assign(nv,0);\n  Id next_pid = top_point_id_base;')
for term,val in [('thickness',1),('collision',2)]:
    marker='++res.stopped_by_'+term+';'
    s=edit(s,marker,marker+' study::reason.at(v)='+str(val)+';')
for v,num,n in [('v',4,3),('t[k]',3,1)]:
    mark=f'new_ids[{v}] = front.vertex_ids[{v}];'
    assert s.count(mark)==n
    s=s.replace(mark,mark+f' study::reason.at({v})={num};')
s=edit(s,'  front.BuildIndex();','  study::tag="1"; study::CheckStops(res,world.rank,frame,height_so_far);\n  front.BuildIndex();')
Path('grow.cpp').write_text(instrument('#include <fstream>\n#include <iomanip>\n'+head+s))
# Only the already established paired H8 and quality driver is used here.
s=read('stage.cpp')
assert sha256(s.encode()).hexdigest()=='11d987490cc6e16eca10693cb71ab24676f2f4cd2739021647cd2573dbd970ee'
probe=read('probe.inc')
probe=edit(probe,'    opts.cad_wall=CADWallStage::Close;','''    opts.cad_wall=CADWallStage::Close;
    opts.surface_geom_angle_deg = markers.size()==1 ? 10. : 0.;''')
probe=edit(probe,'if (wall > initial || ((initial - wall) % 2))','if (wall != initial)')
s=edit(s,'int main(',probe+'\nint main(')
part=read('rebuild.inc')
anchor='      mem.caller_bytes = 0;'
part=edit(part,anchor,'''      const auto moves = workers.reduce<uint64_t>(geometry.Removals(), CPassiveComm::Op::SUM);
      if (!moves) {
        if (!workers.rank) std::cout << "WALL_UNCHANGED" << std::endl;
        return;
      }
      if (!workers.rank) std::cout << "WALL_MOVES n=" << moves << std::endl;
'''+anchor)
anchor='    const std::array<std::array<unsigned, 3>, 4> fidx'
s=edit(s,anchor,'''    const bool trial = std::getenv("STUDY_REPLAY") != nullptr;
    if (trial) {
      auto update = [&] {
'''+textwrap.indent(part,'    ')+'''      };
      update();
    }
'''+anchor)
anchor='    // CAD-3D / CAD-4A:'
s=edit(s,anchor,'    if (trial) {\n'+textwrap.indent(read('certificate.inc'),'  ')+'    }\n'+anchor)
a=s.index('    // Match the exact growth inputs')
b=s.index('    if (!workers.rank) {',a)
s=s[:a]+'    if (!trial) {\n'+textwrap.indent(s[a:b],'  ')+'    }\n'+s[b:]
columns=read('columns.inc')
columns=columns[columns.index('        const auto nominal'):]
columns='      if (!workers.rank) {\n'+columns.replace('wall, specs, samples','wall, specs, &all_h0_samples')
columns=columns.replace('outer_skin.coords.at(i)','outer_skin.coords.at(ms.extrusion.Primary(i))')
columns=columns.replace('outer_skin.vertex_ids.at(i)','outer_skin.vertex_ids.at(ms.extrusion.Primary(i))')
columns=edit(columns,'"columns-" + event + ".csv"','"columns.csv"')
anchor='    SetShapeAdmission(ShapeAdmission::ValidityOnly);'
s=edit(s,anchor,columns+'\n'+anchor)
Path('driver.cpp').write_text(s)
