"""Read-only final-cell census for the paired BL runs, using the signed 690273 measurements."""
from pathlib import Path
assert __debug__

def overlay(engine, run, bl, rows, insert):
    def inc(name):
        return Path(name+'.inc').read_text()
    def once(text, key, value):
        assert text.count(key)==1,key
        return text.replace(key,value)
    engine=insert(engine,'void AuditExterior(',
                  'void AuditFinal(World&, const Owned&, const WallSurfaceMesh&, const BLWallFrame&, const std::vector<BLWallSpec>&, const BLExtrusionResult&, const BLRowChanges&, const BLProtectionState&, bool);')
    run=insert(run,'        const auto sampled = bl::BuildBLWallFrame(wall, specs, samples);',inc('coverage'))
    run=once(run,'    bl::AuditExterior(outer_cells, workers.rank, "outer-after-" + event);',
                 '    bl::AuditExterior(outer_cells, workers.rank, "outer-pass-" + event);')
    run=insert(run,'    const double t_h8 = workers.seconds() - t_h8_0;', '    bl::AuditFinal(workers, working, wall, frame, specs, extrusion, changes, protection, false);')
    run=insert(run,'    extrusion = {};', '''    {
      const auto begin = workers.seconds();
      bl::AuditFinal(workers, working, wall, frame, specs, extrusion, changes, protection, true);
      const auto peak = workers.reduce<uint64_t>(ProcessPeakRSS3D(), CPassiveComm::Op::SUM);
      if (!workers.rank)
        std::cout << "BL_CENSUS event=" << event << " seconds=" << workers.seconds() - begin
                  << " peak=" << peak << " points=" << extrusion.extra_sites << " skin="
                  << extrusion.outer_skin.coords.size() << " facets=" << extrusion.outer_skin.triangles.size()
                  << " stars=" << extrusion.stellar_points << " merged=" << fused.points << std::endl;
    }''')
    bl=insert(bl,'#include "CNativeLocalBLFront.inc"',inc('sites')+inc('rays'))
    pos=bl.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
    start,core=bl[:pos],bl[pos:]
    core=insert(core,'  Id next_pid = top_point_id_base;','''  study::first = top_point_id_base;
  study::level.clear();
  study::rays.clear();
  study::reason.assign(nv, 0);''')
    core=insert(core,'        ++res.vertex_layers[v];','        study::Advance(new_ids[v], layer);')
    core=insert(core,'  phases.close();','''  study::tag = std::to_string(calls);
  study::CheckStops(res, world.rank, frame, height_so_far);''')
    core=insert(core,'        ++res.stopped_by_thickness;', '        study::reason.at(v) = 1;')
    core=insert(core,'        ++res.stopped_by_collision;', '        study::reason.at(v) = 2;')
    for token,reason,count in [('v',4,3),('t[k]',3,1)]:
        mark=f'new_ids[{token}] = front.vertex_ids[{token}];'
        assert core.count(mark)==count
        core=core.replace(mark,mark+f' study::reason.at({token}) = {reason};')
    core=insert(core,'        result.generated_tets += phase.generated;', '''        for (const auto& pair : phase.replacement) {
          const auto& arc = pair.second;
          const unsigned k = study::level.at(pair.first - study::first);
          for (unsigned j = 0; j <= arc.intervals; ++j) {
            study::Advance(arc.PointId(j), k);
            study::rays.emplace(arc.PointId(j),study::Ray{phase.sites.at(arc.PointId(j)).normal,j,arc.intervals,{},0.,{}});
          }
        }''')
    core=insert(core,'      if (openings >= previous)', '''      if (!world.rank) std::cout << "BL_APERTURES event=" << study::tag << " retained=" << openings << std::endl;''')
    core=insert(core,'        for (const auto v : conflicts) blocked.at(v) = 1;',
                 '''        if (!world.rank) std::cout << "BL_EXCLUSIONS event=" << study::tag << " withdrawn=" << conflicts.size() << std::endl;''')
    core=insert(core,'    size_t previous = nv + 1;', '''    std::ofstream sectors, arcs;
    if (!world.rank) {
      sectors.exceptions(std::ios::failbit | std::ios::badbit);
      arcs.exceptions(std::ios::failbit | std::ios::badbit);
      sectors.open("sectors-" + study::tag + ".csv");
      arcs.open("arcs-" + study::tag + ".csv");
      sectors.precision(17);
      sectors << "previous,column,blocked,open,cut,reach,opening,density,angle,sx,sy,sz,tx,ty,tz" << std::endl;
      arcs << "column,level,station,first,intervals,reverse" << std::endl;
    }''')
    core=insert(core,'      if (!openings) {', '''      if (!world.rank) {
        for (size_t v = 0; v < nv; ++v) {
          const auto line = phase.layout.line[v];
          if (line == UINT32_MAX) continue;
          const auto& a = phase.layout.sector[line];
          sectors << previous << ',' << v << ',' << unsigned(blocked[v]) << ',' << unsigned(phase.open[v])
                  << ',' << cut[v] << ',' << height_so_far[v] << ',' << a.opening << ',' << a.density << ',' << a.angle;
          for (auto x : a.start) sectors << ',' << x;
          for (auto x : a.tangent) sectors << ',' << x;
          sectors << char(10);
        }
        sectors.flush();
      }''')
    core=insert(core,'          const unsigned k = study::level.at(pair.first - study::first);', '''          if (!world.rank)
            arcs << phase.sites.at(arc.first).column << ',' << unsigned(study::level.at(pair.first - study::first))
                 << ',' << pair.first << ',' << arc.first << ',' << arc.intervals << ',' << arc.reverse << char(10);''')
    rows=insert(rows,'struct Vertex {',inc('station') + inc('census'))
    core=once(core,'#include "CNativeLocalBLQuality.inc"','#include "CNativeLocalBLQuality.inc"\n'+inc('measured'))
    rows=insert(rows,'      check.Count(measured);\n      changes.before += check.any;',
                '      // Angular strips have no prism pair.')
    rows=insert(rows,'      changes.before += check.any;\n      changes.after += check.any;',
                '      rows::original.at(source.level).add(check, 1);')
    start=insert(start,'#include <fstream>', '#include <sstream>')
    return engine,run,start+core,rows
