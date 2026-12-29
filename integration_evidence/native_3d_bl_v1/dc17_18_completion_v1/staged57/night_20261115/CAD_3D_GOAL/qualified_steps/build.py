"""Use the indexed growth driver from 689885 with the identical CAD import and geometry of the sealed volume."""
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
art=Path("../goal_motion1/generated.cpp")
program=art.read_bytes()
assert hashlib.sha256(program).hexdigest()=="eb4fce54230671c9ad539d61e35d65714666f9e16acb01739b6c6de77457f7fb"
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
# Keep the real layer plan if growth fails. H8 has only one input on this wall.
record=section(code,'        std::ofstream samples("source.csv");','        tris.close();')+'        tris.close();'
code=code.replace(record,"")
code=once(code,"    const auto normal=bl::study::Normals(wall,frame,specs);","    if (!workers.rank) {\n"+record+"\n    }\n")
left=section(code,"    for (const bool control : {true,false}) {","        max_cell=c_base+10+ms.generated_tets;")
code=code.replace(left,"""    {
      auto& cells=outer_cells;
      Id max_point=0, max_cell=0;
      {
""")
code=once(code,"      for (const auto& item : cells) {", """      working.clear();
      records={};
""")
code=code.replace('save(control ? "previous.bin" : "after.bin",cells);','save("after.bin",cells);')
assert "goal_layers2" not in code and 'save("after.bin",cells);' in code
code=code.replace("size_t(metric?16384:196608)<<20","size_t(19073)<<20")
trigger="        if (!study::Advance(t, layer, order, height_so_far, actual_step, bot, top, act, layer_tets, cnt)) {\n"
assert code.count(trigger)==1
code=code.replace(trigger,trigger+"""          if (bl_diag_on && !world.rank) {
            std::cout << "WALL_BLOCK layer=" << layer << " retry=" << retry << " tri=" << ti;
            for (int k=0;k<3;++k) std::cout << " " << wall.vertex_ids[t[k]] << "/" << int(act[k]);
            std::cout << std::endl;
          }
""")

code=once(code,"    bl::BLFreeBase base;",Path("incidence.inc").read_text())
code=once(code,"        size_t newly_stopped = 0;",Path("rejected.inc").read_text())
from certificate import add_certificate
code=add_certificate(code,new,section,once)
code=once(code,"    const auto normal=bl::study::Normals(wall,frame,specs);",Path("plan.inc").read_text())
code=once(code,"    // Advance front surface.\n",'''
    struct rusage rss{};
    if (getrusage(RUSAGE_SELF,&rss)) throw std::runtime_error("RSS check");
    const auto total_kib=world.reduce<uint64_t>(rss.ru_maxrss,CPassiveComm::Op::SUM);
    if (!world.rank)
      std::cout << "LAYER_PEAK step=" << layer << " sum_kib=" << total_kib << std::endl;
    if (total_kib>19073*1024) throw std::runtime_error("Aggregate layer memory limit");
''')
code="#include <sys/resource.h>\n"+code
from row_metric import instrument as measure_rows
code=measure_rows(code)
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
    proof=units/"CNativeCADCoverage3D.inc"
    assert hashlib.sha256(proof.read_bytes()).hexdigest()=="e7728b6555950f335ad59ed0e62d6b5e2ef5a87469a957ee230d938a133b300e"
    shutil.copyfile("candidate.inc",proof)
    print(hashlib.sha256(proof.read_bytes()).hexdigest(),proof.name,flush=True)
    # All participants in this standalone replay have the same decoded reference.
    name="CNativeCADReference3D.cpp"
    original=(units/name).read_text()
    assert original.count("  AssociateReference(*reference, facets, *attachment, stats, 0, 1);")==1
    attachment=original.replace(
        '  AssociateReference(*reference, facets, *attachment, stats, 0, 1);',
        '''  int rank=0, size=1;
  MPI_Comm_rank(MPI_COMM_WORLD,&rank);
  MPI_Comm_size(MPI_COMM_WORLD,&size);
  const auto start=MPI_Wtime();
  AssociateReference(*reference, facets, *attachment, stats, rank, size);
  std::cout << "ASSOCIATION rank=" << rank << " seconds=" << MPI_Wtime()-start
            << " trim=" << stats.facets_reassigned_by_trim << " topo=" << stats.facets_reassigned_by_topo
            << " vertices=" << stats.vtx_cad_associated << " facets=" << std::hex << stats.association_digest
            << " points=" << stats.vertex_association_digest << std::dec << std::endl;''')
    (units/name).write_text(attachment)
    unit="native_local/CNativeLocalBL3D.cpp"
    (units/unit).write_text(code)
    parts=[compile_unit(src/unit,units/unit)]
    for f in sorted((changes/"Common/src/adaptation").rglob("*.cpp")):
        rel=f.relative_to(changes/"Common/src/adaptation")
        assert str(rel)!=unit
        parts.append(compile_unit(src/rel,units/rel))
    for suffix in ("Pass","Shift"):
        unit=Path("native_local")/("CNativeLocalCore3D"+suffix+".cpp")
        parts.append(compile_unit(src/unit,units/unit))
    subprocess.run([link[0],"-o",str(root/"grow"),*parts,*link[link.index("-Wl,--as-needed"):]],cwd=build,check=True)
