"""Use the partition control with the actual production selection, including its mesh exchange."""
from pathlib import Path
src = Path("../pair1/partition.py").read_text()
site = '(work/"aft_mpi.inc").write_text(body)'
assert src.count(site)==1
edit = '''
body = body.replace('{"cut", "focus", "target", "volume", "link"}','{"owner", "quiet"}')
body = body.replace('if (mode == "focus")', 'if (mode == "owner" || mode == "quiet")')
start = body.index("      for (int pass = 0;")
stop = body.index("      for (auto& [id, row] : rows)",start)
body=body[:start]+"""      ShiftStats moves;
      const bool changed = FocusCADPatches(w, rows, budget, geometry, moves, mode == "owner");
      moved = moves.sent;
      Require(changed, "CAD ownership was not selected");
""" + body[stop:]
body=body.replace('    if (mode != "cut" && mode != "focus") Require(complete == 1, "incomplete target");','')
body="""namespace SU2NativeLocal3D {
bool FocusCADPatches(World&, Owned&, MemoryBudget&, SurfaceGeometry&, ShiftStats&, bool);
}
"""+body
'''
src=src.replace(site,edit+site)
build_shift='''
native = Path("Common/src/adaptation/native_local")
include = Path("Common/include/adaptation")
for path in [native,include]:
    (work/path).mkdir(parents=True)
for path in work.glob("CNative*"):
    target = include if path.suffix==".hpp" else native
    (work/target/path.name).write_bytes(path.read_bytes())
unit=work/native/"CNativeLocalCore3DShift.cpp"
args=flags[:flags.index("-MD")]
for sub in [native,include]:
    args+=["-iquote",str(build.parent/"src"/sub)]
sp.run(args+["-c",str(unit),"-o",str(work/"shift.o")],cwd=build,check=True)
'''
src=src.replace('link = shlex.split',build_shift+'link = shlex.split')
src=src.replace('str(driver),str(source/', 'str(driver),str(work/"shift.o"),str(source/')
src=src.replace('work/"partition.sge"', 'work/"owner.sge",work/"shift.o"')
exec(compile(src,"partition.py","exec"))
