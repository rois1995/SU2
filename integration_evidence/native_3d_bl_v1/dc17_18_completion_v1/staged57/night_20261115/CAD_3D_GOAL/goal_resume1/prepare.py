"""Generate the private continuation from the signed full disk test, for a failed parent."""
from pathlib import Path
import hashlib

def replace(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)

assert __debug__
p=Path("isolate.sh")
s=p.read_text()
a=s.index('test -s results')
b=s.index('export STUDY=')
s=s[:a]+'''nice -n19 sha256sum --quiet -c disk.sha256
date; hostname; uptime; free -h;df -h .
(
  cd ../goal_crm1
  if qstat -j 690061 >/dev/null 2>&1; then exit 4; fi
  nice -n19 sha256sum --quiet -c "$OLDPWD/parent.sha256"
  nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256 -c results.sha256 -c checks.sha256
  grep -qx 'CFD_RC=1' cad_crm_step.o690061
  test "$(grep -c '^NATIVE3D_LOCAL_BL stage=' run.log)" = 2
  test "$(grep -c '^Native3D rejected event:' run.log)" = 1
  grep -Fxq 'Native3D rejected event: Native3D elapsed deadline exhausted after return-to-CFD packing.; accepted CFD mesh/solution retained.' run.log
)
'''+s[b:]
s=replace(s,'  cp "adapted_mesh','  cp "../goal_crm1/adapted_mesh')
s=replace(s,'cp restart_flow','cp ../goal_crm1/restart_flow')
s=replace(s,'cp height-2-?.bin symmetry_ref.txt replay/', 'cp ../goal_crm1/{height-2-?.bin,symmetry_ref.txt} replay/')
s=replace(s,'../results.sha256','../../goal_crm1/results.sha256')
s=replace(s,'../historical.sha256','../../goal_crm1/historical.sha256')
p.write_text(s)
p=Path("disk.sge")
s=p.read_text().replace("cad_crm_disk","cad_resume")
a="-c disk.sha256 -c pin.sha256 -c inputs.sha256 -c results.sha256"
assert s.count(a)==2
s=s.replace(a,"-c disk.sha256")
s=replace(s,"run.log *.kib","run.log projections-*.log *.kib")
p.write_text(s)

p=Path("restore.py")
s=replace(p.read_text(),'    return text.split("if __name__")[0]', '''    anchor = "        subprocess.run([link[0], '-o', dest, obj] + link[3:], cwd=build_dir,check=True)"
    assert text.count(anchor)==1
    text=text.replace(anchor, """
        from build_h8 import read, compile_copy
        from work import update, instrument
        name="CNativeCADReference3D.cpp"
        unit=instrument(update(read(name,"40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c")))
        assert hashlib.sha256(unit.encode()).hexdigest()=="221d4b978ba2ca7679a5ef050264d32ff7826828185ef9a0619a67f81705f8ac"
        cad=compile_copy(name,unit,Path(tmp))
        subprocess.run([link[0], '-o', dest, obj,cad] + link[3:], cwd=build_dir,check=True)""")
    return text.split("if __name__")[0]''')
p.write_text(s)
p=Path("disk_check.py")
s=replace(p.read_text(),'Separate CRM-HL disk/memory identity from accuracy of the reproduced mesh.',
          'Compare geometry and row decisions until the rejection of 690061. Check the continuation separately.')
s=replace(s,"import filecmp","import hashlib\nfrom check import grid")
s=replace(s,'Path("../run.log")','Path("../../goal_crm1/run.log")')
a=s.index('    same = True')
b=s.index('    for key in',a)
s=s[:a]+'''    print("690061 stopped before second transfer. No published second payload or CFD history to compare.")
    same = True
    name = "adapted_mesh_adap_00001.su2"
    base = hashlib.sha256(Path(name+".native_bl_base").read_bytes()).hexdigest()
    print("second base",base)
    same &= base=="c2b9d9b9940ce706eb5448106bdc7d210549df5c07c820328543ec95a0b1102e"
'''+s[b:]
a=s.index('    state("restart_flow_adap')
b=s.index('if __name__',a)
s=s[:a]+'''    result = state("restart_flow_adap_00001.dat")
    tags = grid(name,result[:,:3],31153885)
    assert sum(tags.values())-tags["Farfield"]-tags["Symmetry"]==int(disk["h9_faces"])
    check_history([1])
    fields, values = physical(Path("history.csv"), 1)
    print("one CFD step",list(zip(fields, values[0])))
    print("native seconds",max(float(t["total"]) for t in native),"sum of peaks MiB",peak/2**20)
    for i in range(6):
        words=Path(f"projections-{i}.log").read_text().split()
        counts=dict(zip(words[::2],map(int,words[1::2])))
        assert counts["checked"]==(counts["hits"]+256)//257
        print("UV checks",i,counts)
    other=rows(source,"CAD3E_HAUSDORFF_CERT ")[-1]
    for key in ("m2s_tris","s2m_samples","initial_open_mesh","initial_open_cad","initial_depth_exh","continuous_tiles","occt_exc","failed_proj"):
        if cert[key]!=other[key]:
            print("different certificate count",key,cert[key],other[key])
            same=False
    assert same, "different second base or decisions"
    assert int(disk["row_bad_after"])==0, "layer quality failed"


'''+s[b:]
p.write_text(s)
