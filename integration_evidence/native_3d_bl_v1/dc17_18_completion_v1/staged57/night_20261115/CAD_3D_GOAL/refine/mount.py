"""Use the edge ledger, oriented links, geometry checks and synchronized mark removal of 690026."""
from pathlib import Path
src=Path('previous.inc').read_text()
def section(a,b,fragment):
    global src
    assert src.count(a)==1 and src.count(b)==1, (a,b)
    i,j=src.index(a),src.index(b)
    assert i<j
    src=src[:i]+fragment+'\n'+src[j:]
def change(a,b):
    global src
    assert src.count(a)==1,a
    src=src.replace(a,b)
change('double length=0.,t=0.;','double length=0.;')
section('  void balance() {','struct Vertex {',Path('chords.inc').read_text())
change('Vertex sample(Vertex a,Vertex b,const Cut& cut)', 'Vertex sample(Vertex a,Vertex b,const Cut& cut,double t,Id id)')
change('return (1.-cut.t)*u+cut.t*v;', 'return (1.-t)*u+t*v;')
change('return {cut.id,{mix', 'return {id,{mix')
section('using Local =','enum Refusal',Path('lift.inc').read_text())
change('std::array<Vertex,10> point{};', 'std::array<Vertex,4> point{};')
change('    point[k+4]=sample(point[sides[k][0]],point[sides[k][1]],c);','')
section('    Children out;','      Tetrahedron x;', '''    Children out;
    for (unsigned j=0;j<4;++j) {
      Lift p{point[j]};
      if (j) p.p[j-1]=Cut::D;
      out.points.push_back(p);
    }
    for (unsigned i=0;i<n;++i) {
      const auto k=order[i];
      if (marks&(1u<<k)) out.split(sides[k],*cut[k]);
    }
    out.flags.resize(out.cells.size());
    for (unsigned i=0;i<out.cells.size();++i) {''')
change('const auto& v=point[out.cells[i][j]];', 'const auto& v=out.points[out.cells[i][j]].vertex;')
change('    c.balance();\n    c.id=First+ ++candidate;\n    c.marked=true;', '    c.place(candidate);')
section('    write(a,c.id);','    ++kept;', '''    for (unsigned i=0;i<c.position.size();++i) {
      write(a,c.id+i);
      write(a,c.ends);
      write(a,double(c.position[i])/Cut::D);
    }
    multicut+=c.position.size()>1;
    worst=std::max(worst,c.length);
    total+=c.position.size();''')
change('  Id kept=0,', '  Id total=0,multicut=0;\n  double worst=0.;\n  Id kept=0,')
change('for(unsigned i=0;i<out.count;++i)','for(unsigned i=0;i<out.cells.size();++i)')
change('write(b,s.point[j].id);','write(b,out.points[j].vertex.id);')
change('"KNOTS kept="<<kept', '"KNOTS total="<<total<<" multicut="<<multicut<<" longest="<<worst<<" kept="<<kept')
change('" active="<<candidate', '" requested_points="<<candidate')
change('namespace terminal {', '#include <algorithm>\n#include <cstdint>\nnamespace terminal {')
change('  std::map<Edge,Cut> cuts;', Path("self.inc").read_text()+'\n  std::map<Edge,Cut> cuts;')
Path("terminal.inc").write_text(src)
control=Path("previous.inc").read_text().replace('namespace terminal','namespace single').replace('terminal::','single::')
assert control.count('int improve(')==1
Path("terminal.inc").write_text(src+'\n'+control.replace('int improve(', 'int control('))
