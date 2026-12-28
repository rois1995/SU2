"""Link a private reader of the first rejected trace. No change to branches, keys or the throw."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess as sp
import tempfile

build = Path(os.environ["STUDY"]) / "build"
unit, = (c for c in json.loads((build / "compile_commands.json").read_text())
         if c["file"].endswith("/CNativeBoundaryParameters3D.cpp"))
source = (build / unit["file"]).resolve()
text = source.read_text()
stop = 'throw std::invalid_argument("Entity feature trace endpoints differ from persistent associations.");'
assert text.count(stop) == 1 and not Path("trace_cfd").exists()
dump = r"""{
          std::ostringstream msg;
          msg << "M6_TRACE first=" << row.first[0] << " last=" << row.first[1] << " endpoint=" << endpoint
              << " facet=" << piece.facet << " reason=[" << reason << "] actual=";
          for (auto k : actual) msg << k << ",";
          msg << " expected=";
          for (auto k : expected) msg << k << ",";
          const auto mid = row.first[endpoint];
          for (const auto& t : coverage.traces) {
            if (t.first[0] != mid && t.first[1] != mid) continue;
            msg << " trace=" << t.second.pieces.size();
            for (auto id : t.first) {
              const auto& bp = records.at(id).point;
              const auto& b = bp.binding;
              msg << std::setprecision(17) << " node=" << id << " v=" << b.version << " dim=" << int(b.dimension)
                  << " feature=" << b.feature << " u=" << b.u << " vpar=" << b.v << " xyz="
                  << bp.node.p.x << "," << bp.node.p.y << "," << bp.node.p.z;
            }
          }
          std::cerr << msg.str() << std::endl;
          """
flags = shlex.split(unit["command"])
link = shlex.split(sp.check_output(["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"],
                                  cwd=build, text=True).splitlines()[-1])
assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
    reader = Path(temp) / source.name
    reader.write_text("#include <sstream>\n" + text.replace(stop, dump + stop + "\n        }"))
    for f in (source, reader):
        print(f.name, hashlib.sha256(f.read_bytes()).hexdigest(), flush=True)
    obj = str(reader.with_suffix(".o"))
    sp.run(flags[:flags.index("-MD")] + ["-iquote", str(source.parent), "-c", str(reader), "-o", obj],
           cwd=build, check=True)
    sp.run([link[0], "-o", str(Path.cwd() / "trace_cfd"), obj] + link[3:], cwd=build, check=True)
