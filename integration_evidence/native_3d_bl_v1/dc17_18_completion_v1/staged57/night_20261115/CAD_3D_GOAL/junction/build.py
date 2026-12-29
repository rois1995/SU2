"""Re-use the checkpoint OCCT reader and solver link command. Measure without changing classifications."""
from pathlib import Path
import runpy
from build_h8 import read, insert

src = read("CNativeCADReference3D.cpp","783971ee6dab479960e4b39dd7bbe058b3d2493bd73a0e4dfd72d4095a7e5721")
src = insert(src, "  TopTools_IndexedMapOfShape edge_map;", """
  std::ofstream profile("profile.csv");
  profile.exceptions(std::ios::failbit | std::ios::badbit);
  profile << std::setprecision(17) << "edge,a,b,smooth,f,t,x,y,z,projected,direct,error,tol,same" << std::endl;""")
src = insert(src, "      impl->edges.push_back(std::move(rec));", Path("profile.inc").read_text())
src = insert(src, "  for (auto& vrec : impl->vertices) std::sort", "  profile.close();")
with open("authority.cpp", "x") as out:
    out.write("#include <fstream>\n#include <iomanip>\n"+src+"\n"+Path("mesh.inc").read_text())
runpy.run_path("authority.py")
