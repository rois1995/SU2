"""Rebind the sealed FP2-P3 and NativeMapped cluster launchers to a frozen build."""
import hashlib
from pathlib import Path
import subprocess as sp
import sys

assert __debug__
history=Path(__file__).resolve().parents[3]/"HLPW5_CAD8"
name,out=sys.argv[1:]
out=Path(out)
assert out.is_dir()
case,stem,base={
    "prefix":("prefix-capture","prefix","cases/m6_cad8_fp2_gq_r6"),
    "g5":("g5-off","g5","cases/m6_cad8_26f83_G5_off"),
    "mapped":("cad9/mapped1","m6","cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9/mapped1")
}[name]
reference=history/case/"inputs.sha256"
rows=[line.split() for line in reference.read_text().splitlines()]
program="build/SU2_CFD/src/SU2_CFD"
study="/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study"
assert sum(path==study+"/"+program for h,path in rows)==1

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def write(file,data):
    if (out/file).exists():
        assert (out/file).read_bytes()==data
    else:
        (out/file).write_bytes(data)

pristine,inputs=[],[]
for digest,path in rows:
    if path==study+"/"+program:
        continue
    assert path and path[0]!="/" and ".." not in Path(path).parts
    pristine.append(f"{digest}  {path}\n")
    dst=out/path
    if path in {stem+".py",stem+".sge","run.cfg"}:
        src=history/((stem+".cfg" if name=="mapped" else case+"/run.cfg") if path=="run.cfg" else path)
        assert sha(src)==digest
        text=src.read_text()
        if path.endswith(".sge"):
            literal='"$study/'+program+'"'
            assert text.count(literal)==1
            text=text.replace(literal,'"$(realpath ../goal_build2/'+program+')"')
            text=text.replace("m6_cad8","m6_mapped").replace("cad8_","cad3d_")
            text=text.replace("set -euo pipefail","set -euo pipefail\nulimit -c 0",1) if name=="mapped" else text
            if name=="mapped":
                cmd='  -x OPENBLAS_NUM_THREADS -x MKL_NUM_THREADS '
                assert text.count(cmd)==1
                text=text.replace(cmd,cmd+"""bash -c 'exec /usr/bin/time -q -f "%M" -o "peak-$OMPI_COMM_WORLD_RANK.kib" "$@"' run """)
                text=text.replace('echo "M6_RC=$rc"',"""echo "M6_RC=$rc"
nice -n19 sha256sum --quiet -c inputs.sha256
awk '{s+=$1} END{print "RSS KiB",s; if (NR!=6 || s<=0 || s>19073*1024)exit 1}' peak-*.kib""")
        write(path,text.encode())
        digest=sha(dst)
    inputs.append(f"{digest}  {path}\n")
write("historical.sha256","".join(pristine).encode())
write("case.sha256","".join(inputs).encode())
write("source.txt",(study+"/"+base+"\n").encode())
write("prepare.sha256","".join(f"{sha(out/f)}  {f}\n" for f in ("historical.sha256","case.sha256","source.txt")).encode())
sp.run(["bash","-n",stem+".sge"],cwd=out,check=True)
cfg=(out/"run.cfg").read_text()
assert "ADAP_NATIVE_MAX_TIME= 5400" in cfg and "ADAP_NATIVE_RANKS= 6" in cfg
if name!="mapped":
    assert "ADAP_NORM= 1.0" in cfg and "ADAP_HGRAD= 1.3" in cfg
print(name,len(rows),sha(out/"run.cfg"),sha(out/"prepare.sha256"))
