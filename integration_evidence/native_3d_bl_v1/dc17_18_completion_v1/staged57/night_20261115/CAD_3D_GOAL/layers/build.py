"""Adapt the 689653 stage reader to hold strictly internal layer records by vertex index."""
import hashlib
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

assert __debug__
def load(path,digest=None):
    raw=Path(path).read_bytes()
    if digest: assert hashlib.sha256(raw).hexdigest()==digest,path
    return raw.decode()

def block(text,a,b):
    assert text.count(a)==1,a
    start=text.index(a)
    return text[start:text.index(b,start+1)]

def change(text,old,new):
    assert text.count(old)==1,old
    return text.replace(old,new)

def insert(text,before,extra):
    return change(text,before,extra+"\n"+before)

if len(sys.argv)>1:
    src=Path(sys.argv[1])
else:
    from build_h8 import src,root,build,compile_copy

unit="native_local/CNativeLocalBL3D.cpp"
bl=load(src/unit,"f7395dedfc3f4181d9b3561fadabc83ce2194fb73bfd91e7d7d8ebcefcf2503c")
run=load(src/"native_engine3d/NativeRemeshRun.inc","e51625145ee4f66ff0fed896607258f763c147d033f3319cd4e18948fd74ac47")
elastic=load("build_collar.py","11770622a774961f612f905567fd8ebc3699337c280d1b219de9ad5fa35680ba")
coordinate=load("build_coordinate.py","196b44a85277dbe4e2f460beb2e39ca0df941f0d9f06cb796584ce884f76858e")
collar=load("collar.inc","328918a9e19a710a58e5cae20de3d4161177892e2b2b874e725209f776c8aeb7")
assert load("elastic_motion.inc","124e92fd1e71984d8d095d0f28eac63c187f4438e18d58147e6fe6894bd69562")
move=load("coordinate.inc","3ff73263049f8bac2abc28f9ae926ed3c429ea18b511e447e513e0898a07a96d")
trace=load("measure_growth.inc","1b41aad98c9bfe3713285a418479987481ebbd0cf79c7e703a19f0aa7613c487")
columns=load("columns.inc","3a8c6b6d1de20e8144e14a29bc062188836e876a2d8d72b6ff5f59e7f8199cab")
frames=load("frames.cpp","4c334675b902bb7ccefb1486a5957092f1481b797ac04d597a0e0e74679a961f")
# Reuse the exact motion and row ordering from the coupled run.
exec("def growth(text):\n"+block(elastic,"    # The uncoupled extruder","\nobserver.read ="))
bl=growth(insert(bl,"    // Advance front surface.\n",trace))
bl=change(bl,collar,load("indexed.inc")+'\nnamespace study {\nusing Vector = std::array<double,3>;\nthread_local double height_tolerance;\n'+collar[collar.index('struct Growth'):])
bl+=move[:move.index("void Plan(")]+move[move.index("std::vector<Vector> Normals("):]
bl=insert(bl,"    staged.emplace_hint(staged.end(), et.cell.id, std::move(oc));","""
    if (study::interior.Add(oc,et,top_point_id_base)) {
      ++st.inserted_bl_tets;
      return;
    }""")
bl=change(bl,"staged.size() != working.size() + st.inserted_bl_tets",
          "staged.size() + study::interior.cells.size() != working.size() + st.inserted_bl_tets")
bl=insert(bl,"  Id next_pid = top_point_id_base;\n  Id next_cid = cell_id_base;\n\n  const size_t n_local", """
  for (const auto& entry:working) {
    if (entry.first>=cell_id_base) throw std::logic_error("Initial cell range");
    for (const auto& v:entry.second.cell.v)
      if (v.id>=top_point_id_base) throw std::logic_error("Initial point range");
  }""")
prefix=frames[:frames.index('void Chords(')]
prefix=change(prefix,'path + "/height-" + std::to_string(r) + ".csv"',
              'ranks==1 ? path+"/source.csv" : path+"/height-"+std::to_string(r)+".csv"')
prefix=change(prefix,'result.size() != 41594','result.size() != (ranks==1 ? 19506u : 41594u)')
prefix=prefix.replace('"../../include/','"../../../include/')
prefix+='#include "../../../include/adaptation/CNativeImport3D.hpp"\n'
body=load("main.inc")
scan=block(run,"    // 2. Scan distributed BL-free working mesh","    // Opt-in reusable pre-BL")
diff=block(run,"    // CAD-3D / CAD-4A: populate exact OCCT","    const double h_tol =")
index=block(run,"    const std::array<std::array<unsigned, 3>, 4> fidx",";")+";\n"
body=change(body,"    // solver wall",index+scan+diff.replace("preparation.pending->state.original","base.reference"))
body=change(body,"    // solver growth",block(run,"      p_base = workers.reduce<uint64_t>(p_base","      if (!ms.valid"))
body=change(body,"    // solver columns",columns.replace("control.timings && ","").replace("wall_vol_alt_cap","altitudes"))
exec("def transition(text):\n"+block(coordinate,'    text = change(text, "        std::unordered_map<Id, double> h_node;', '\ndef compile_all('))
metric=transition(block(run,"    Owned outer_cells;","    Id max_p = 0, max_c = 0;")+
                  block(run,"      if (!outer_skin_h.empty()) {","\n    }\n    if (!outer_cells.empty()) {"))
for name in ("Hgrad","Hmin","Hmax"):
    metric=change(metric,'SU2_TYPE::GetValue(config.GetAdap_'+name+'())','specs.front().'+name.lower())
apply=block(metric,"              const auto hit = h_node.find(row.cell.v[k].id);","\n            }")
metric=insert(metric,"        apply_h_node(working);","        for (auto& item:records.nodes) {\n"+
              apply.replace("row.cell.v[k].id","item.node.id").replace("row.sensor[k]","item.metric")+"\n        }")
body=change(body,"    // solver transition",metric)
code="#include <cstring>\n#include <fstream>\n#include <tuple>\n"+bl+"\n"+prefix+"\n"+body
print(hashlib.sha256(code.encode()).hexdigest(),"generated.cpp")
Path("generated.cpp").write_text(code)
if len(sys.argv)>1: sys.exit()
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(unit,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"grow"),obj,*libraries],cwd=build,check=True)
