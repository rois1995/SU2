"""Add the saved-base quality driver to the private adaptive-front candidate."""
from hashlib import sha256
from pathlib import Path
import runpy
import sys
import subprocess
assert __debug__
root=Path(sys.argv[1])
target=Path('private')
path=Path('Common/src/adaptation/native_local')
subprocess.run([sys.executable,'-B','prepare.py',str(root),str(target)],check=True)
def change(text,anchor,replacement):
    assert text.count(anchor)==1,anchor
    return text.replace(anchor,replacement)
def before(text,anchor,part):
    return change(text,anchor,part+'\n'+anchor)
assembly=Path('assemble.py').read_text()
for name,signature in [('CNativeLocalBL3D.cpp','6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b'),
                       ('CNativeLocalBLRows.inc','f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')]:
    assembly=change(assembly,signature,sha256((target/path/name).read_bytes()).hexdigest())
assembly=change(assembly,"engine=source.parent/", "engine=reference.parent/")
sys.argv[1]=str(target/path)
exec(compile(assembly,'assemble.py','exec'),{'reference':root/path})
driver=Path('grow.cpp').read_text()
driver=driver.replace('#include "../../../include/adaptation/CNativeLocalBL3D.hpp"',
                      '#include "private/Common/include/adaptation/CNativeLocalBL3D.hpp"')
driver=change(driver,'#include "CNativeLocalBLFront.inc"','#include "sites.inc"\n#include "CNativeLocalBLFront.inc"')
start=driver.index('// Private provenance of the last successful advance')
end=driver.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(',start)
assert Path('sites.inc').read_text().strip()==driver[start:end].strip()
driver=driver[:start]+driver[end:]
driver=change(driver,'#include "CNativeLocalBLSections.inc"',Path('CNativeLocalBLSections.inc').read_text())
driver=before(driver,'#include "CNativeLocalBLFront.inc"',Path('rays.inc').read_text())
driver=before(driver,'          sites.emplace(arc.PointId(j), Site{v, Add(center[v], Scale(dir, radius[v])), dir, step[v]});',
    """          study::Advance(arc.PointId(j), k);
          study::rays.emplace(arc.PointId(j),study::Ray{j,arc.intervals,center[v],radius[v],
                                                     Add(center[v], Scale(dir, radius[v]))});""")
driver=before(driver,'      result.generated_tets += phase.generated;',
    '      rows::Local(world, [&]() {\n'+Path('raycheck.inc').read_text()+'      });')
driver=before(driver,'      result.generated_tets += phase.generated;', '''      if (!world.rank)
        std::cout << "BL_FANS lines=" << std::count(phase.open.begin(),phase.open.end(),uint8_t(1))
                  << " sites=" << res.extra_sites << " strips=" << phase.generated
                  << " front=" << res.outer_skin.coords.size() << " facets=" << res.outer_skin.triangles.size()
                  << " caps=" << phase.cell - next_cid - phase.generated << std::endl;''')
driver=before(driver,'      changes.before += check.any;\n      changes.after += check.any;',
              '      rows::original.at(source.level).add(check, 1);')
driver=change(driver,'    for (const auto& source : extrusion->local_rows) {',
              '''    const auto visit = [&](const BLRowCell& source, const Vec3* angular) {''')
driver=change(driver,'''      if (found == layers.end()) continue;
      const RowMetric field(*wall, *frame, specs, *extrusion, source);''',
'''      if (found == layers.end()) {
        if (angular) throw std::logic_error("Missing angular cell");
        return;
      }
      const RowMetric field(*wall, *frame, specs, *extrusion, source, angular);''')
driver=change(driver,'''      Cell(row, source.level, source.panel, corner, field.axis, height);
    }''', '''      Cell(row, source.level, source.panel, corner, field.axis, height, 0, angular!=nullptr);
    };
    for (const auto& source : extrusion->local_rows) visit(source,nullptr);
    for (const auto& strip : extrusion->strips) visit(strip.cell,&strip.normal);''')
driver=change(driver,'unsigned middle = 0) {','unsigned middle = 0, bool strip = false) {')
driver=change(driver,'r.stop |= Bit(study::reason.at(top));',
              'r.stop |= Bit(study::reason.at(extrusion->source.empty() ? top : extrusion->source.at(top)));')
driver=before(driver,'    unsigned index = 0;\n    for (unsigned i = 1; i < 4; ++i) {',
              '    if (strip) r.crease |= 128;')
driver=before(driver,'    receipt(workers,"growth",start);','''    if (!workers.rank) {
      std::ofstream out("front.csv");
      out.exceptions(std::ios::badbit | std::ios::failbit);
      for (const auto& t:ms.extrusion.outer_skin.triangles) {
        const auto& id=ms.extrusion.outer_skin.vertex_ids;
        out << id[t[0]] << ',' << id[t[1]] << ',' << id[t[2]] << '\\n';
      }
      out.close();
    }''')
driver=change(driver,'#include "CNativeLocalBLStars.inc"',Path('CNativeLocalBLStars.inc').read_text())
driver=before(driver,'  void Join() {','  Id first_cap = 0;')
driver=before(driver,'    const auto hub = skin.vertex_ids;', '    first_cap = cell + 1;')
driver=before(driver,'  if (!solver.Solve(x)) return false;',Path('checkpoint.inc').read_text())
driver=before(driver,'      if (!invalid) return true;', '''      if (!SU2_MPI::GetRank() && (!invalid || (it & (it-1)) == 0))
        std::cout << "BL_JOIN step=" << it << " variables=" << sites.size() << " constraints=" << active.size()
                  << " invalid=" << invalid << " cost=" << gap.squaredNorm() << std::endl;''')
driver=before(driver,'  const auto apply = [&](Cell& cell) {',"""  if (!world.rank)
    for (auto& pair : study::rays) {
      const auto i = index.find(pair.first);
      if (i != index.end()) pair.second.p = x.at(i->second);
    }""")
driver=change(driver,'else if (corner[i] == corner[j]) r.role[index] = 2;',
              'else if (corner[i] == corner[j] && study::Radial(v[i].id,v[j].id)) r.role[index] = 2;')
driver=change(driver,'        r.partial += extrusion->vertex_layers.at(col) < k;',
              """        if (strip) {
          const auto& t = wall->triangles.at(panel);
          if (std::none_of(corner.begin(),corner.end(),[&](unsigned j) {return t.at(j)==col;})) continue;
        }
        r.partial += extrusion->vertex_layers.at(col) < k;""")
Path('grow.cpp').write_text(driver)
