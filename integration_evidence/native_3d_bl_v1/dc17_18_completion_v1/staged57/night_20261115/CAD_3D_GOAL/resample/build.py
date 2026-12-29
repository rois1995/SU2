"""Private 689653 wall replay. Don't change the on-disk SU2 build or share its source tree."""
from pathlib import Path
import hashlib,shlex,subprocess,sys,tempfile


def assemble(src,home,work):
    local=src/"native_local"
    for tail in ("Patch.cpp","CADPatch.inc","CADDisk.inc","CADFill.inc"):
        name="CNativeLocalCore3D"+tail
        (work/name).write_bytes((local/name).read_bytes())
    for name in ("m6_wall.inc","balance.inc","prism.inc"):
        (work/name).write_bytes((home/name).read_bytes())
    transform=(home/"coordinate.inc").read_bytes()
    assert hashlib.sha256(transform).hexdigest()=="3ff73263049f8bac2abc28f9ae926ed3c429ea18b511e447e513e0898a07a96d"
    constrain="void Constrain("+transform.decode().split("void Constrain(")[1].split("}  // namespace study")[0]
    prism=work/"prism.inc"
    code=prism.read_text()
    assert code.count("struct Column {")==1
    prism.write_text(code.replace("struct Column {",constrain+"\nstruct Column {"))
    subprocess.run(["patch","-p1","--fuzz=0","-i",str(home/"balance.patch")],cwd=work,check=True)
    subprocess.run(["patch","-p1","--fuzz=0","-i",str(home/"disk.patch")],cwd=work,check=True)
    for f in sorted(work.iterdir()):
        print(hashlib.sha256(f.read_bytes()).hexdigest(),f.name,flush=True)
    return (work/"CNativeLocalCore3DPatch.cpp").read_text()


assert __debug__
if len(sys.argv)>1:
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as directory:
        assemble(Path(sys.argv[1]),Path.cwd(),Path(directory))
    sys.exit()

from build_h8 import build, root, src, compile_copy
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    tmp=Path(work)
    code=assemble(src,root,tmp)
    unit="native_local/CNativeLocalCore3DPatch.cpp"
    tests=["UnitTests/test_driver.p/test_driver.cpp.o","UnitTests/test_driver.p/Common_adaptation_CNativeCADPatch3D_tests.cpp.o"]
    obj=compile_copy(unit,code,tmp)
    subprocess.run([link[0],"-o",str(root/"patch_tests"),*tests,obj,*libraries],cwd=build,check=True)
    driver=compile_copy(unit,code+'\n#include "m6_wall.inc"\n',tmp)
    subprocess.run([link[0],"-o",str(root/"joint"),driver,*libraries],cwd=build,check=True)
