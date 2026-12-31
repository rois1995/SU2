"""Private construction trial on a copy of the complete pinned local BL unit."""
from pathlib import Path
import sys
assert __debug__
local=Path(sys.argv[1])/'Common/src/adaptation/native_local'

def patch(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

s=(local/'CNativeLocalBLSections.inc').read_text()
s=patch(s,'struct Sections {','''struct Aperture {
  double radius = std::numeric_limits<double>::infinity();
  double smaller = 0.;
};

struct Sections {''')
s=patch(s,'const std::vector<uint8_t>& blocked) {','std::vector<Aperture>& limits, size_t& remaining_work) {')
s=patch(s,'const bool constrained = blocked[v] ||','const bool constrained = limits[v].radius == 0. ||')
s=patch(s,'      open[v] = eligible && reach[v] * layout.sector[i].opening >= 1.;','''      open[v] = eligible && reach[v] * layout.sector[i].opening >= 1.;
      if (open[v] && !stopped && std::isfinite(limits[v].radius)) {
        distance[v] = Support(v) * limits[v].radius;
        queue.emplace(distance[v], v);
      }''')
s=patch(s,'      const double room = distance[v] / Support(v);','''      auto& limit = limits[v];
      limit.smaller = 0.;
      const double support = Support(v);
      const double room = distance[v] == support * limit.radius ? limit.radius : distance[v] / support;''')
s=patch(s,'''        if (k > 1 && next * arc.opening >= 1. && remaining <= room) {
          if (remaining * arc.opening >= 1.) {
            cut[v] = d;
            open[v] = 1;
          }
          break;
        }''','''        if (remaining * arc.opening < 1.) break;
        if (open[v]) {
          // Bisect the range of effective radii at an actual station of this line.
          limit.smaller = remaining;
          if (remaining <= .5 * ((reach[v] - cut[v]) + 1. / arc.opening)) break;
        } else if (k > 1 && next * arc.opening >= 1. && remaining <= room) {
          cut[v] = d;
          open[v] = 1;
          remaining_work += result.vertex_layers[v] - k + 1;
        }''')
Path('CNativeLocalBLSections.inc').write_text(s)
s=(local/'CNativeLocalBL3D.cpp').read_text()
s=patch(s,'    std::vector<uint8_t> blocked(nv);','    std::vector<front::Aperture> limits(nv);')
s=patch(s,'    size_t previous = nv + 1;', '    size_t previous = std::numeric_limits<size_t>::max();')
s=patch(s,'      const auto cut = phase.Plan(v_neighbors, height_so_far, next_step, active, blocked);',
'''      size_t remaining = 0;
      const auto cut = phase.Plan(v_neighbors, height_so_far, next_step, active, limits, remaining);''')
s=patch(s,'''      if (openings >= previous) throw std::logic_error("Non-decreasing BL opening conflict set.");
      previous = openings;''','''      if (remaining >= previous) throw std::logic_error("Non-decreasing BL opening span.");
      previous = remaining;''')
s=patch(s,'        for (const auto v : conflicts) blocked.at(v) = 1;','''        for (const auto v : conflicts) {
          auto& limit = limits.at(v);
          if (!phase.open[v] || !(limit.smaller < height_so_far[v] - cut[v]))
            throw std::logic_error("Invalid BL aperture restriction.");
          limit.radius = limit.smaller;
        }''')
Path('CNativeLocalBL3D.cpp').write_text(s)
s=patch(s,'    std::vector<front::Aperture> limits(nv);','''    const bool delay = std::getenv("STUDY_DELAY") != nullptr;
    std::ofstream passes;
    if (!world.rank) {
      passes.exceptions(std::ios::failbit | std::ios::badbit);
      passes.open("passes.csv");
      passes << "span,opened,affected,can_delay" << std::endl;
    }
    std::vector<front::Aperture> limits(nv);''')
s=patch(s,'          limit.radius = limit.smaller;','          limit.radius = delay ? limit.smaller : 0.;')
s=patch(s,'      if (!openings) {','''      if (!world.rank) passes << remaining << ',' << openings;
      if (!openings) {
        if (!world.rank) passes << ",0,0" << std::endl;''')
s=patch(s,'        // Keep only directions from the accepted opening, never those of a discarded candidate.','''        if (!world.rank) {
          passes << ",0,0" << std::endl;
          std::ofstream selected("accepted.csv");
          selected.exceptions(std::ios::failbit | std::ios::badbit);
          selected << "column,level,reach,cut,intervals" << std::endl << std::setprecision(17);
          for (size_t v=0;v<nv;++v) if (phase.open[v])
            selected << v << ',' << unsigned(res.released[v]) << ',' << height_so_far[v] << ',' << cut[v]
                     << ',' << phase.current[v].arc.intervals << '\\n';
        }''')
s=patch(s,'      if (conflicts.empty()) {','''      if (!world.rank) {
        const auto count = std::count_if(conflicts.begin(),conflicts.end(),[&](uint32_t v){return limits.at(v).smaller>0.;});
        passes << ',' << conflicts.size() << ',' << count << std::endl;
      }
      if (conflicts.empty()) {''')
s=patch(s,'#include "CNativeLocalBLFront.inc"',Path('sites.inc').read_text()+'\n#include "CNativeLocalBLFront.inc"')
pos=s.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
head,s=s[:pos],s[pos:]
s=patch(s,'  Id next_pid = top_point_id_base;','  study::reason.assign(nv,0);\n  Id next_pid = top_point_id_base;')
for term,val in [('thickness',1),('collision',2)]:
    marker='++res.stopped_by_'+term+';'
    s=patch(s,marker,marker+' study::reason.at(v)='+str(val)+';')
for v,num,n in [('v',4,3),('t[k]',3,1)]:
    mark=f'new_ids[{v}] = front.vertex_ids[{v}];'
    assert s.count(mark)==n
    s=s.replace(mark,mark+f' study::reason.at({v})={num};')
s=patch(s,'  front.BuildIndex();','  study::tag="1"; study::CheckStops(res,world.rank,frame,height_so_far);\n  front.BuildIndex();')
Path('grow.cpp').write_text('#include <fstream>\n#include <iomanip>\n'+head+s)
# Reuse the pinned growth reader, then splice H8 and the production quality audit.
import growth
s=growth.instrument(Path('grow.cpp').read_text())
Path('grow.cpp').write_text(s)
s=Path('base.cpp').read_text()
production=(local.parent/'native_engine3d/NativeRemeshRun.inc').read_text()
i=production.index('    Owned outer_cells;',production.index('    // 3. H7-protected H8'))
j=production.index('    if (mesh.worker_source)',i)
k=production.index('    max_p = workers.reduce',j)
a=production.index('    bl::MemoryBudget exterior_budget',k)
b=production.index('    const auto cavities = bl::ReconnectBLExterior',a)
h8=production[i:j]+'''    max_p=std::max(max_p,p_base);
    max_c=std::max(max_c,c_base);
'''+production[k:a]+'''    bl::MemoryBudget exterior_budget{ceiling,working.size()*owned_row_bytes,owned_row_bytes};
'''+production[b:production.index('    if (control.timings)',b)]
h8=patch(h8,'    if (!outer_cells.empty()) {','    receipt(workers,"transition",start);\n    if (!outer_cells.empty()) {')
h8=patch(h8,'    const auto fused = bl::MergeBLEnds','    receipt(workers,"H8",start);\n    const auto fused = bl::MergeBLEnds')
h8=patch(h8,'    const auto changes = bl::RecombineBLRows','    receipt(workers,"merge",start);\n    const auto changes = bl::RecombineBLRows')
h8=patch(h8,'    const auto cavities = bl::ReconnectBLExterior','    receipt(workers,"rows",start);\n    const auto cavities = bl::ReconnectBLExterior')
audit='''    SetShapeAdmission(ShapeAdmission::ValidityOnly);
    constexpr double h_tol=.10;
    auto& extrusion=ms.extrusion;
    size_t exact_bl_pts=extrusion.extra_sites+extrusion.stellar_points, bl_tets_built=ms.generated_tets;
    const auto max_layers=mopts.max_layers;
'''+h8+'''    receipt(workers,"cavities",start);
    if (changes.unmeasured || workers.reduce<uint64_t>(working.size(),CPassiveComm::Op::SUM)!=bl_tets_built)
      throw std::logic_error("Different number of layer cells");
    working.merge(outer_cells);
    if (!outer_cells.empty()) throw std::logic_error("Conflicting cell numbers");
    const auto q = bl::ImproveBLQuality(workers,wall,frame,specs,extrusion,changes,protection,working,min_tet_ratio,true);
    if (!workers.rank) std::cout << "BL_FINAL cells=" << q.cells << " layers=" << q.layers
        << " rejected=" << q.rejected << " layer_rejected=" << q.layer_rejected
        << " shape=" << q.shape << " large=" << q.large << " severe=" << q.severe << " over4=" << q.over4 << std::endl;
    receipt(workers,"quality",start);
'''
key='    const auto audit=bl::VerifyBLFirstHeights'
Path('stage.cpp').write_text(patch(s,key,audit+key))
