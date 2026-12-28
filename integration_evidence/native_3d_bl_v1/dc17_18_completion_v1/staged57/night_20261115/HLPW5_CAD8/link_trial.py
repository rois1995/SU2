"""Link a private fixture to the same SU2 libraries without writing to src or build."""
import json
import os
from pathlib import Path
import shlex
import subprocess

work = Path.cwd()
build = Path(os.environ["STUDY"])/"build"
unit = "CNativeLocalCore3DPatch.cpp"
inc = "CNativeLocalCore3DCADPatch.inc"
src = build.parent/"src/Common/src/adaptation/native_local"
body = (src/inc).read_text()
sentinel = '      if (best_apex == 0) {'
assert body.count(sentinel)==1
body = body.replace(sentinel,(work/"link_trial.inc").read_text()+"\n"+sentinel)
needle = '      transaction.Undo();'
i = body.rindex(needle)
body = body[:i]+'''      if (ec.ratio > 10)
        std::cout << "LINK_OUTCOME " << ec.key[0] << " " << ec.key[1] << " refusal=" << int(refusal) << std::endl;
''' + body[i:]
cpp = '#include <fstream>\n' + (src/unit).read_text()
include = '#include "'+inc+'"'
assert cpp.count(include)==1
(work/"link_unit.cpp").write_text(cpp.replace(include,body))
os.chdir(build)
entry = next(e for e in json.load(open("compile_commands.json")) if e['file'].endswith('/'+unit))
flags = shlex.split(entry['command'])
link = shlex.split(subprocess.check_output(["../src/ninja", "-t", "commands", "UnitTests/test_driver"],
                                          text=True).splitlines()[-1])
cmd = flags[:flags.index('-MD')] + ['-I'+str(src),'-I../src/Common/include',str(work/'aft_patch.cpp'),
        str(work/'link_unit.cpp'),'-o',str(work/'link_trial')] + link[link.index('-Wl,--as-needed'):]
subprocess.run(cmd, check=True)
