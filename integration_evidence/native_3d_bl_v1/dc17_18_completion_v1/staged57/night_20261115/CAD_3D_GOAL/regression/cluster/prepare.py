"""Use the adopted N14 gate drivers against a separately frozen CFDHub candidate."""
from pathlib import Path
import hashlib
import subprocess as sp
import sys

assert __debug__
output=Path(sys.argv[1]).resolve()
changes=Path(sys.argv[2]).resolve()
night=Path(__file__).resolve().parents[3]
historical=night/"HLPW5_CAD8"
assert output.is_dir() and changes.is_dir() and historical.is_dir()

def write(name,data):
    if (output/name).is_file():
        assert (output/name).read_bytes()==data
    else:
        (output/name).write_bytes(data)

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

reference=night/"N14/section6_12/validation/adopted_reference"
pins=(historical/"checkpayload/refs.sha256").read_text().splitlines()[:5]
assert len(pins)==5
for line in pins:
    h,name=line.split()
    src=(night/"N10" if name.endswith(".py") else reference)/name
    assert digest(src)==h
    write(name,src.read_bytes())
for name in ["bl-inputs.sha256","g4-tests.sha256"]:
    write(name,(historical/name).read_bytes())
files=[line.split()[-1] for line in (historical/"g1-tests.sha256").read_text().splitlines()]
assert len(files)==len(set(files))==111
def candidate(f):
    return changes/f if (changes/f).is_file() else Path(f)
write("g1-tests.sha256","".join(f"{digest(candidate(f))}  {f}\n" for f in files).encode())
sp.run(["sha256sum","--quiet","-c",str(historical/"g4-tests.sha256")],check=True)
scripts=["g1.sge","g1_check.py","g4_link.py","shared.sge","bl-control.sge"]
for name in scripts:
    data=(historical/name).read_text()
    if name.endswith(".sge"):
        env='export STUDY=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study'
        assert data.count(env)==1
        data=data.replace('$STUDY/deps/',"$SITE/deps/").replace(env,env.replace("STUDY","SITE")+
                     '\nexport STUDY="$(realpath ../goal_build2)"\ntest -s "$STUDY/runtime.sha256" || exit 4')
        data=data.replace("cad8_","cad3d_")
    else:
        assert data.count('"../src/ninja", "-t"')==1
        data=data.replace('"../src/ninja", "-t"','"../src/ninja", "-f", "candidate.ninja", "-t"')
    write(name,data.encode())
    sp.run(["bash","-n",name] if name.endswith(".sge") else
           [sys.executable,"-B","-c","import sys;compile(open(sys.argv[1]).read(),sys.argv[1],'exec')",name],
           cwd=output,check=True)
write("refs.sha256",("\n".join(pins)+"\n"+"".join(f"{digest(output/f)}  {f}\n" for f in
                        scripts+["g1-tests.sha256","g4-tests.sha256","bl-inputs.sha256"])).encode())
sp.run(["sha256sum","--quiet","-c","refs.sha256"],cwd=output,check=True)
print("G1",len(files),"files",digest(output/"refs.sha256"))
