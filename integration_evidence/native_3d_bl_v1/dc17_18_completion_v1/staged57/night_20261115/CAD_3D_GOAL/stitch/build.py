"""Mount the new cells on the signed analytic row reader of 689972."""
from pathlib import Path
import hashlib
import json
import os
import shlex
import subprocess as sp

assert __debug__
home=Path.cwd()
study=Path(os.environ["STUDY"])
build=study/"build"
commands=json.loads((build/"compile_commands.json").read_text())
entry,=(e for e in commands if e["file"].endswith("/CNativeLocalCore3DMeasures.cpp"))
flags=shlex.split(entry["command"])
link=shlex.split(sp.check_output(["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
                                 cwd=build,universal_newlines=True).splitlines()[-1])
text=Path("../goal_condition2/reader.cpp").read_text()
assert hashlib.sha256(text.encode()).hexdigest()=="0101ca99bb9697eb231d48a008821737ea2db4b877dd0641d55b03f45c753061"
def change(needle,replacement):
    global text
    assert text.count(needle)==1,needle
    text=text.replace(needle,replacement)

text=text[:text.index("struct Trial {")]+text[text.index("struct Row {"):]
text=text[:text.index("Trial choose(")]+text[text.index("void examples()"):]
text=text[:text.index("struct EdgeMark {")]+Path("cells.inc").read_text()+Path("repair.inc").read_text()+text[text.index("}  // namespace offline"):]
change('#include <map>','#include <map>\n#include <fstream>\n#include <tuple>')
change('const double (*reference)[3]', 'const uint64_t (*ids)[4]')
change('offline::stacks.start','offline::patch.start')
change('offline::stacks.finish','offline::patch.finish')
change('if (!(reference[i][0]>0 && reference[i][1]>0 && reference[i][2]>0)) return 2;',
       'if (faces[i]<0 || faces[i]>=nfaces) return 2;')
change('offline::stacks.add(faces[i],slots[i],tet,m,b,length);',
       'offline::patch.halves[(layer-1)%2][faces[i]].accept(slots[i],ids[i],tet,m,b,length,layer%2==0);')
src=home/"rows.cpp"
src.write_text(text)
if os.environ.get("CHECK_ONLY")!="1":
    sp.run(flags[:flags.index("-MD")]+["-fPIC","-shared","-I"+str(study/"src/Common/include/adaptation"),str(src),
                                       "-o",str(home/"rows.so"),*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
