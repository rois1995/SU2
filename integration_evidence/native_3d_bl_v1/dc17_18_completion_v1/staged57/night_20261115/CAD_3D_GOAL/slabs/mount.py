"""Mount the new interval grouping on the verified segmented-edge reader and C++ kernel."""
from pathlib import Path


def change(s, before, after):
    assert s.count(before) == 1, before
    return s.replace(before, after)


s = Path("segments.py").read_text()
s = change(s, "xp,row,new,nodes)", "xp,row,new,nodes,child[:,1],ends)")
s = change(s, "m[selected],old[selected],nodes)", "m[selected],old[selected],nodes,f[selected],None)")
s = change(s, "flags_before,nodes):", "flags_before,nodes,faces,ends):")
s = change(s, "self.wall=levels[:,0].copy()", "self.tri=tri\n            self.wall=levels[:,0].copy()")
s = change(s, "        self.append(ids[keep]", Path("corners.py.inc").read_text()+"        self.append(ids[keep]")
s = change(s, "        self.parts.append((data,", """        if layer:
            data['terminal']=self.tags
        self.parts.append((data,""")
s = change(s, '            out=data[keep]\n            out["terminal"]=touch[keep]@np.asarray([1,2,4,8])',
           '''            if data["layer"][0]:
                keys3=data["terminal"]>>32
                keep=np.isin(keys3,np.unique(keys3[keep]))
                subset=np.flatnonzero(keep)
                keep=subset[np.argsort(keys3[subset],kind="stable")]
            out=data[keep]''')
# The first row is immutable. It is included to veto marks on all incident edges.


t = Path("previous.inc").read_text()
t = change(t, "double length=0.,t=0.;", "double length=0.;")
t = change(t, "Vertex b,const Cut& cut)", "Vertex b,const Cut& cut,double t,Id id)")
t = change(t, "return (1.-cut.t)*u+cut.t*v;", "return (1.-t)*u+t*v;")
t = change(t, "return {cut.id,{mix", "return {id,{mix")
chord = Path("chords.inc").read_text()
chord = change(chord, "return span(start, end) <= Limit;", "return span(start, end) <= budget;")
chord = change(chord, "std::ceil(length/Limit)", "std::ceil(length/budget)")
chord = change(chord, "  void place(Id& last) {", """  void place(Id& last) {
    const double budget=std::sqrt(Limit*Limit-1.);""")
t = t[:t.index("  void balance() {")] + chord + t[t.index("struct Vertex {"):]
lift = Path("lift.inc").read_text()
lift = change(lift, """      if (a) knot.p[a-1]=Cut::D-step;
      if (b) knot.p[b-1]=step;""",
              """      for (unsigned j=0;j<3;++j) {
        const auto d=points[b].p[j]-points[a].p[j];
        if(d%Cut::D) throw std::runtime_error("Existing midpoint cannot be an endpoint");
        knot.p[j]=points[a].p[j]+(d/Cut::D)*step;
      }""")
t = t[:t.index("using Local =")] + lift + t[t.index("enum Refusal"):]
t = t[:t.index("struct Stencil {")] + Path("prism.inc").read_text() + t[t.index("template<class T>"):]
t = t[:t.index("void solve(")] + Path("solve.inc").read_text() + t[t.index("}  // namespace terminal"):]
Path("terminal.inc").write_text("#include <algorithm>\n#include <cstdint>\n"+t)

s = change(s, "            self.tri=tri", """            from envelope import support
            support(case/'prebl.bin',actual,f,m,b,levels,nodes,tri,columns)
            self.tri=tri""")
Path("band.py").write_text(s)
