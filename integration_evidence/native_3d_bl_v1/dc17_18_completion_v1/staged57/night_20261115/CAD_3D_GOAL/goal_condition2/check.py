"""Compile the candidate privately, then replay both measures on documented row tensors."""
from pathlib import Path
import json
import os
import shlex
import subprocess as sp
import sys
from paired import add_pair_checks

root=Path.cwd()
study=Path(os.environ["STUDY"])
build=study/"build"
commands=json.loads((build/"compile_commands.json").read_text())
line=sp.check_output(["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
                     cwd=build,universal_newlines=True)
link=shlex.split(line.splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
assert __debug__

def compile_checks():
    objects=["UnitTests/test_driver.p/test_driver.cpp.o"]
    for row in (root/"changes.sha256").read_text().splitlines():
        path=row.split()[-1]
        source=study/"src"/path
        entry,=(e for e in commands if e["file"]=="../src/"+path)
        flags=shlex.split(entry["command"])
        obj=root/(source.name+".o")
        assert not obj.exists()
        sp.run(flags[:flags.index("-MD")]+["-iquote",str(source.parent),"-c",str(root/"new"/path),"-o",str(obj)],
               cwd=build,check=True)
        objects.append(str(obj))
        print("Compiled",path,flush=True)
    sp.run([link[0],"-o",str(root/"cadcheck"),*objects,*libraries],cwd=build,check=True)

def build_reader():
    harness=Path("../goal_recount1/driver.py").read_text()
    kernel_path=Path("new/Common/src/adaptation/native_local/CNativeLocalCore3DMeasures.cpp")
    base=study/"src/Common/src/adaptation/native_local/CNativeLocalCore3DMeasures.cpp"
    assert base.read_text()==(Path("../goal_build1/src")/kernel_path.relative_to("new")).read_text()
    def change(a,b):
        nonlocal harness
        assert harness.count(a)==1,a
        harness=harness.replace(a,b)
    change('root=Path("../goal_build1/src/Common")','root=Path(os.environ["STUDY"])/"src/Common"')
    change('    fixed=shape.replace("NodalShape(","FactoredShape(").replace(det,Path("factor.inc").read_text())',
           '    fixed=section(kernel_path.read_text(),"MetricMeasures NodalShape(", "double ShapeMargin(").replace("NodalShape(","CheckedShape(")')
    change('src=Path("reader.inc").read_text()', 'src=Path("../goal_recount1/reader.inc").read_text().replace("FactoredShape(","CheckedShape(")')
    change('src.replace("// kernels","\\n".join(parts))',
           'add_pair_checks(src.replace("// kernels","\\n".join(parts)),root/"include/adaptation/CNativeMetric3D.hpp")')
    a=harness.index('    cmd=["g++"')
    b=harness.index('def setup():',a)
    harness=harness[:a]+'''    entry,=(e for e in commands if e["file"].endswith("/"+base.name))
    flags=shlex.split(entry["command"])
    cmd=flags[:flags.index("-MD")]+["-fPIC","-shared","-I"+str(root/"include/adaptation"),str(Path("reader.cpp").resolve()),
                                    "-o",str(Path("reader.so").resolve()),*libraries]
    subprocess.run(cmd,cwd=study/"build",check=True)

'''+harness[b:]
    change('"factored",*native','"filtered",*native')
    change('"Factored q,J,L','"Filtered q,J,L')
    env=dict(globals())
    env.update(base=base,kernel_path=kernel_path)
    change("    build()\n","")
    change('if __name__=="__main__":','if __name__=="__main__" and sys.argv[1:]!=["reader"]:')
    if sys.argv[-1]=="M": os.chdir("m6")
    exec(compile(harness,"../goal_recount1/driver.py","exec"),env)
    if sys.argv[1:]==["reader"]:
        env["build"]()
        env["setup"]()

if __name__=="__main__":
    if sys.argv[1:]==["build"]:
        compile_checks()
    else:
        build_reader()
