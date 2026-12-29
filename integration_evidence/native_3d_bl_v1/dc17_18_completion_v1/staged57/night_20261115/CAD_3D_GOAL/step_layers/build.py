"""Use the indexed growth driver from 689748 with the identical CAD import and geometry of the sealed volume."""
import hashlib
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

assert __debug__
trial=Path(sys.argv[1]).resolve()
changes=trial/"changes"
art=Path("../goal_layers2/generated.cpp")
program=art.read_bytes()
assert hashlib.sha256(program).hexdigest()=="7280a2d921d770051449281b3407ea584949e555dd592cb3780d06595d0d47a7"
run=Path("native_engine3d/NativeRemeshRun.inc")
if len(sys.argv)>2:
    src=Path(sys.argv[2]).resolve()
else:
    from build_h8 import src,root,build,commands

def section(s,start,end):
    assert s.count(start)==1,start
    i=s.index(start)
    return s[i:s.index(end,i+1)]

def once(s,match,extra):
    assert s.count(match)==1,match
    return s.replace(match,extra+match)

old=(src/run).read_text()
new=(changes/"Common/src/adaptation"/run).read_text()
for start,end in [('    // 2. Scan distributed BL-free working mesh','    // Opt-in reusable pre-BL'),
                  ('    // CAD-3D / CAD-4A: populate exact OCCT','    const double h_tol ='),
                  ('      p_base = workers.reduce<uint64_t>(p_base','      if (!ms.valid'),
                  ('    Owned outer_cells;','    Id max_p = 0, max_c = 0;'),
                  ('      if (!outer_skin_h.empty()) {','\n    }\n    if (!outer_cells.empty()) {')]:
    a=section(old,start,end)
    assert a==section(new,start,end)
    print("unchanged",hashlib.sha256(a.encode()).hexdigest(),start.strip())
code=program.decode()
forecast=(Path("plan.inc")).read_text()
code=once(code,"    const auto normal=bl::study::Normals(wall,frame,specs);",forecast)
code=once(code,"    // Advance front surface.\n",'''
    struct rusage rss{};
    if (getrusage(RUSAGE_SELF,&rss)) throw std::runtime_error("RSS check");
    const auto total_kib=world.reduce<uint64_t>(rss.ru_maxrss,CPassiveComm::Op::SUM);
    if (!world.rank)
      std::cout << "LAYER_PEAK step=" << layer << " sum_kib=" << total_kib << std::endl;
    if (total_kib>19073*1024) throw std::runtime_error("Aggregate layer memory limit");
''')
code="#include <sys/resource.h>\n"+code
Path("step.cpp").write_text(code)
print(hashlib.sha256(code.encode()).hexdigest(),"step.cpp",flush=True)
if len(sys.argv)>2: sys.exit()

def compile_unit(unit,source):
    command,=[c for c in commands if c["file"].endswith("/"+unit.name)]
    assert (build/command["file"]).samefile(unit)
    flags=shlex.split(command["command"])
    obj=str(source.with_suffix(".o"))
    print(hashlib.sha256(source.read_bytes()).hexdigest(),source.name,flush=True)
    subprocess.run(flags[:flags.index("-MD")]+["-iquote",str(unit.parent),"-c",str(source),"-o",obj],cwd=build,check=True)
    return obj

link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=root) as work:
    private=Path(work)
    for folder in src.parents[2].iterdir():
        if folder.is_dir() and folder.name not in ("Common","UnitTests"): (private/folder.name).symlink_to(folder)
    shutil.copytree(src.parents[1]/"include",private/"Common/include",symlinks=True)
    units=private/"Common/src/adaptation"
    shutil.copytree(src,units)
    for path in sorted((changes/"Common").rglob("*")):
        if path.is_file():
            dest=private/path.relative_to(changes)
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(path,dest)
    unit="native_local/CNativeLocalBL3D.cpp"
    (units/unit).write_text(code)
    parts=[compile_unit(src/unit,units/unit)]
    for f in sorted((changes/"Common/src/adaptation").rglob("*.cpp")):
        rel=f.relative_to(changes/"Common/src/adaptation")
        assert str(rel)!=unit
        parts.append(compile_unit(src/rel,units/rel))
    shift="native_local/CNativeLocalCore3DShift.cpp"
    parts.append(compile_unit(src/shift,units/shift))
    subprocess.run([link[0],"-o",str(root/"grow"),*parts,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
