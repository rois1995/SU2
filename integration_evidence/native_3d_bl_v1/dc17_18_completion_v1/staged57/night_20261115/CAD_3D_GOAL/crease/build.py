"""Rebuild the affected units on a private copy of the exact 689576 source tree."""
from pathlib import Path
import tempfile
import hashlib
import shlex
import shutil
import subprocess
import sys
assert __debug__
dry=len(sys.argv)==2
if dry:
    base=Path(sys.argv[1])
    root=Path.cwd()
else:
    from build_h8 import build,commands,src,root,insert
    base=src.parents[2]

def change(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)

with tempfile.TemporaryDirectory(dir=root) as work:
    private=Path(work)
    if not dry:
        for folder in base.iterdir():
            if folder.is_dir() and folder.name!="Common": (private/folder.name).symlink_to(folder)
    shutil.copytree(base/"Common/include",private/"Common/include",symlinks=True)
    units=private/"Common/src/adaptation"
    shutil.copytree(base/"Common/src/adaptation",units)
    subprocess.run(["patch","-p1","-F0","-i",str(root/"crease.patch")],cwd=private,check=True)
    entries=("CNativeAffineReference.cpp","CNativeBoundaryParameters3D.cpp","CNativeCanonicalTrace3D.cpp",
             "CNativeGeometryBackend3D.cpp","CNativeCADReference3D.cpp")
    cad=units/entries[-1]
    source=cad.read_text()
    source=change(source,"  TopTools_IndexedMapOfShape edge_map;",'''  std::ofstream profile("spans.csv");
  profile.exceptions(std::ios::failbit|std::ios::badbit);
  profile << std::setprecision(17) << "edge,a,b,smooth,knots,calls,fallback,res,first,last,start,end\\n";
  TopTools_IndexedMapOfShape edge_map;''')
    source=change(source,'          const auto value=[&](double t) {','''          size_t calls=0,fallback=0;
          const auto value=[&](double t) {
            ++calls;''')
    source=change(source,'              if (!eval_face_normal(owners[k],','              ++fallback;\n              if (!eval_face_normal(owners[k],')
    target='          rec.smooth_seam = rec.creases.empty();'
    source=change(source,target,target+'''
          const auto emit=[&](double start,double end) {
            profile << impl->edges.size() << ',' << rec.face0 << ',' << rec.face1 << ',' << rec.smooth_seam
                    << ',' << knots.size() << ',' << calls << ',' << fallback << ',' << resolution
                    << ',' << first << ',' << last << ',' << start << ',' << end << '\\n';
          };
          if (rec.creases.empty()) emit(last,first);
          for (const auto& range : rec.creases) emit(range.first,range.second);''')
    main=Path("mesh.inc").read_text()
    main=main[:main.index('    Inspect(ref,"original"')]+Path("recover.inc").read_text()+main[main.index('    active_marker_tolerance=nullptr;'):]
    cad.write_text("#include <iomanip>\n#include <cstring>\n"+source+"\n"+main)
    files=[units/f for f in entries]+[private/"Common/include/adaptation/CNativeAffineReference.hpp"]
    with open("compiled.sha256","x") as out:
        for path in files:
            print(hashlib.sha256(path.read_bytes()).hexdigest(),"",path.relative_to(private),file=out)
    if dry: sys.exit()
    subprocess.run(["sha256sum","-c","inputs-pinned.sha256"],check=True)
    objects=[]
    for f in entries:
        entry,=[e for e in commands if e["file"].endswith("/"+f)]
        assert (build/entry["file"]).samefile(src/f)
        argv=shlex.split(entry["command"])
        obj=str(private/(f+".o"))
        print(f,flush=True)
        subprocess.run(argv[:argv.index("-MD")]+["-iquote",str(units),"-c",str(units/f),"-o",obj],cwd=build,check=True)
        objects.append(obj)
    link=shlex.split(subprocess.check_output(
        ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
    subprocess.run([link[0],"-o",str(root/"early"),*objects,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
