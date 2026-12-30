"""Use the isolated wall replay, the 690061 layer accounting and the candidate's production growth."""
from pathlib import Path
from hashlib import sha256
import sys
assert __debug__
source=Path(sys.argv[1])
prev=Path(sys.argv[2])
def checked(file, signature):
    assert sha256(file.read_bytes()).hexdigest()==signature, file
    return file.read_text()
lines=checked(prev,'5d7fb9bbda2963dc99552e055ce808a0b7e0e1b5213a9085c270764d0f70ee30').splitlines(True)
def take(lo, hi):
    return ''.join(lines[lo-1:hi])
def insert(text, target, added):
    assert text.count(target) == 1, target
    return text.replace(target, added + "\n" + target)
bl=checked(source/'CNativeLocalBL3D.cpp','6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b')
rows=checked(source/'CNativeLocalBLRows.inc','f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')
rows = insert(rows, 'struct Vertex {', Path('ledger.inc').read_text())
rows = insert(rows, '        changes.before += check.any;', '        original.at(cells[begin].level).add(check, end - begin);')
rows = insert(rows, '      changes.before += prism.before.any;', '      original.at(source->level).add(prism.before, 3);')
rows = insert(rows, '    changes.after -= half.before.any;', '    retired.at(layer).add(half.before, 3);')
rows = insert(rows, '      ++changes.inserted;', '''
      OwnedCell measured = layers.at(id);
      for (unsigned j = 0; j < 4; ++j) measured.sensor[j] = half.v[tet[j]].metric;
      Quality check;
      check.Count(measured);
      inserted.at(layer).add(check, 1);''')
rows = insert(rows, '  BLRowChanges changes;', '''
  rows::original = {};
  rows::retired = {};
  rows::inserted = {};''')
rows = insert(rows, '  return changes;', '''
  static unsigned invocation = 0;
  std::ofstream log("layers-" + std::to_string(++invocation) + "-" + std::to_string(world.rank) + ".csv");
  log.exceptions(std::ios::failbit | std::ios::badbit);
  for (size_t i = 1; i < rows::original.size(); ++i)
    if (rows::original[i].count)
      log << i << rows::original[i] << rows::retired[i] << rows::inserted[i] << '\\n';
  log.close();''')
def replace(t, anchor, new):
    assert t.count(anchor)==1, anchor
    return t.replace(anchor,new)
from growth import instrument
bl=instrument(bl)
bl=insert(bl,'BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(',Path('sites.inc').read_text())
p=bl.index('  auto& res = result.extrusion;')
start,core=bl[:p],bl[p:]
core=insert(core,'  Id next_pid = top_point_id_base;', '''  study::first = top_point_id_base;
  study::reason.assign(nv, 0);''')
core=insert(core,'        ++res.vertex_layers[v];','        study::Advance(new_ids[v], layer);')
core=insert(core,'  phases.close();','  study::CheckStops(res, world.rank, frame, height_so_far);')
core=insert(core,'        ++res.stopped_by_thickness;', '        study::reason.at(v) = 1;')
core=insert(core,'        ++res.stopped_by_collision;', '        study::reason.at(v) = 2;')
for token,reason,count in [('v',4,3),('t[k]',3,1)]:
    mark=f'new_ids[{token}] = front.vertex_ids[{token}];'
    assert core.count(mark)==count
    core=core.replace(mark,mark+f' study::reason.at({token}) = {reason};')
rows=insert(rows,'  std::array<Tensor, 3> original, constrained;',
            '  Vec3 axis;\n  std::array<double, 3> spacing;')
rows=insert(rows,'    constrained = original;', '    axis = normal;\n    spacing = step;')
rows=insert(rows,'struct Vertex {', Path('defects.inc').read_text())
rows=insert(rows,'  std::array<Vertex, 9> v;',
            '  Vec3 axis;\n  std::array<double,3> height;\n  uint32_t panel;')
rows=insert(rows,'    unsigned advanced = 0;', '''    axis = field.axis;
    height = field.spacing;
    panel = cells->panel;''')
rows=insert(rows,'      ++changes.inserted;', '''
      Corners corner;
      std::array<double,4> spacing;
      for (unsigned j = 0; j < 4; ++j) {
        const auto s = tet[j] % 3;
        corner[j] = tet[j] < 6 ? s : tet[j];
        spacing[j] = tet[j] < 6 ? half.height[s] : .5 * (half.height[s] + half.height[Next(s)]);
      }
      census.Cell(measured, layer, half.panel, corner, half.axis, spacing, level);''')
bl=replace(start+core,'#include "CNativeLocalBLRows.inc"',rows+Path('exterior.inc').read_text())
engine=source.parent/'native_engine3d/NativeRemeshRun.inc'
old='a58157f16c7450a84e0ead87047f59c04b8c41a47728bda91d52cec88ec37b4c'
shift=int(sha256(engine.read_bytes()).hexdigest()==old)
run=checked(engine,old if shift else
            'ec939dde7e2eff0348646cc0ed75596cf2fef7777b0b86b823acd5ec524ff20a').splitlines(True)
def production(lo,hi):
    return ''.join(run[lo-1-shift:hi-shift])
cuts=production(2261,2275)+production(2282,2302)
assert sha256(cuts.encode()).hexdigest()=='c94dd621e35486dcfdc4eb6a768f665a66fcc4ea25218d3553f355411e86d1e5'
driver=take(5630,5647)+take(5769,5783)+take(5785,5830)+take(5891,6049)+take(6142,6210)
driver=replace(driver,'argc!=4','argc!=7')
driver=replace(driver,'and unit','unit, event, donor points, donor cells')
driver=replace(driver,'const bool metric=units=="M";','''const bool metric=units=="M";
    const std::string event=argv[4];
    if (event!="1" && event!="2") throw std::invalid_argument("event");
    const auto np=std::stoull(argv[5]), nc=std::stoull(argv[6]);
    if (!np || !nc) throw std::invalid_argument("donor dimensions");''')
driver=replace(driver,'path+"/initial.native_ref"','path+"/adapted_mesh_adap_00001.su2.native_ref"')
driver=replace(driver,'path+"/prebl.bin"','path+"/prebl-"+event+".bin"')
driver+=Path('samples.inc').read_text()+take(6212,6223)+take(6230,6234)+take(6249,6300)+take(6302,6304)
driver=insert(driver, '        tris.close();', Path('coverage.inc').read_text())
driver=replace(driver,'Id p_base=0,c_base=0;', 'Id p_base=np-1, c_base=nc-1;')
driver=replace(driver,'const auto ms = bl::Extrude','auto ms = bl::Extrude')
driver=replace(driver,'const auto& protection','auto& protection')
driver=insert(driver,'      mopts.max_layers = 48;', '      mopts.first_height_tolerance = .10;')
driver+="""
    SetShapeAdmission(ShapeAdmission::ValidityOnly);
    constexpr double h_tol=.10;
    const auto max_layers=mopts.max_layers;
    const auto& extrusion=ms.extrusion;
"""+production(2261,2275)+"""
    max_p=std::max(max_p,p_base);
    max_c=std::max(max_c,c_base);
"""+production(2282,2286)+"""
    receipt(workers,"transition",start);
    bl::AuditExterior(outer_cells,workers.rank,"outer-before-1");
"""+production(2287,2300)+"""
    std::cout << "H8 rank=" << workers.rank << " cells=" << outer_cells.size()
              << " splits=" << h8_splits << " collapses=" << h8_collapses << " swaps=" << h8_swaps
              << " moves=" << h8_moves << std::endl;
    bl::AuditExterior(outer_cells,workers.rank,"outer-after-1");
    receipt(workers,"H8",start);
    bl::rows::census.Start(wall,frame,extrusion,workers.rank);
"""+production(2301,2302)+"""
    const auto layers=workers.reduce<uint64_t>(working.size(), CPassiveComm::Op::SUM);
    if (changes.unmeasured || layers+changes.removed!=ms.generated_tets+changes.inserted)
      throw std::runtime_error("Layer accounting");
    if (!workers.rank)
      std::cout << "BL_FINAL cells=" << layers << " points=" << changes.points << " before=" << changes.before
                << " after=" << changes.after << " removed=" << changes.removed << " inserted=" << changes.inserted
                << " unmeasured=" << changes.unmeasured << std::endl;
    receipt(workers,"rows",start);
    bl::rows::census.Retained(working,specs,outer_cells,workers.rank);
    receipt(workers,"census",start);
"""
finish=Path('finish.inc').read_text()
driver+=finish[finish.index('    const auto audit='):] + take(6416,6422)
assert driver.count('int main(')==1 and 'records.' not in driver and 'bl::study' not in driver
Path('grow.cpp').write_text(bl+'\n'+driver)
