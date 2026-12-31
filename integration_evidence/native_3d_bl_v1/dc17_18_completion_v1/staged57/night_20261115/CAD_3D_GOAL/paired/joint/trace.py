"""Add the private section history to an assembled continuous and restart pair."""
from pathlib import Path
assert __debug__
path = Path('sections.py')
s = path.read_text()
where = "    rows=insert(rows,'struct Vertex {',inc('station') + inc('census'))"
assert s.count(where) == 1
snippet = """    core=insert(core,'    size_t previous = nv + 1;', '''    std::ofstream sectors, arcs;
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
"""
path.write_text(s.replace(where, snippet+where))
