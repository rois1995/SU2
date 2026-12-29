"""Private distributed HLPW5 chord trial with the original prescribed planes and independent final-wall controls."""
from pathlib import Path
import hashlib

template=Path("advance.py").read_text()
assert __debug__ and hashlib.sha256(template.encode()).hexdigest()=="4f6c038d9b5138ff6b758b20cddf22879f97053c8875d507bde6375ca51e1e3d"


def once(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)


exec(template[:template.index('driver="""')])
exec(template[template.index("def instrument("):template.index("link=shlex.split(")])
rounds=checked("advance.inc","f36e24212458c0b851ff90a381d1c8e63fff638282861594c9eaf14a49041663")
rounds=once(rounds,"for (int level : {16,4}) {", """for (int level : {1,2}) {
      std::vector<SurfaceEdge> border;
      border.reserve(CADChordRequests);""")
rounds=once(rounds,'const auto fixed=geometry.ResidentBytes()+',
            'const auto fixed=geometry.ResidentBytes()+CADChordRequests*sizeof(SurfaceEdge)+')
rounds=once(rounds,'stats,&remote,level);','stats,&remote,border);')
rounds=once(rounds,'if (level==16)','if (level==1)')
rounds=once(rounds,'FocusCADPatches(world,cells,budget,geometry,','FocusCADChords(world,cells,budget,border,')
driver=template.split('driver="""',1)[1].split('"""+block(',1)[0]
driver+=block(early,"    budget.caller_bytes=geometry.ResidentBytes();","  }\n};",rounds)
driver=once(driver,"../prebl1/initial.native_ref","../goal_pair2/initial.native_ref")
driver=block(driver,'    auto raw=','    double maximum=0;', '''    auto ref=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,argv[1],"IN",excluded);
    if (!ref->Parameters()->CADAttachment()) throw std::runtime_error("No model");
    if (!world.rank) std::cout << "ATTACHED elapsed=" << MPI_Wtime()-start << std::endl;
''')
driver=block(driver,"    state.original=state.original->WithParameterState(","    SU2NativeGeometry::AtlasBudget budget;",'''    if (!bl::ReadBLFreeBase(world,"../goal_pair2/input.bin",ref,ceiling,base,reason)) throw std::runtime_error(reason);
    if (!bl::WriteBLFreeBase(world,"control.bin",base,reason)) throw std::runtime_error(reason);
''')
driver=once(driver,'    geometry.Exchange(world,mem,OwnedStorageBytes(base.working));','')
driver=once(driver,'    if (rebuilt.state) base.reference','    if (!rebuilt.state) throw std::runtime_error("Unpublished");\n    if (rebuilt.state) base.reference')
frames=checked("frames.cpp","4c334675b902bb7ccefb1486a5957092f1481b797ac04d597a0e0e74679a961f")
test=frames[:frames.index("std::vector<bl::WallH0Sample>")]+frames[frames.index("void Chords("):frames.index("void Measure(")]
test=once(test,'px,py,pz','px,py,pz,sheet,walk,why')
test=once(test,"<< p.z << '\\n';","""<< p.z << ',' << geometry.CADWallDistance(f->facet,mid,nullptr) << ',' << int(placed.walk)
            << ',' << std::quoted(placed.reason) << '\\n';""")
driver=test+once(driver,"    bl::BLFreeBase base;",'''    for (const std::string name : {"goal_pair2","goal_direct1"}) {
      bl::BLFreeBase check;
      if (!bl::ReadBLFreeBase(world,"../"+name+"/prebl.bin",ref,ceiling,check,reason))
        throw std::runtime_error(reason);
      if (!world.rank) {
        Chords(ref,name,true,modeled);
        Chords(check.reference,name,false,modeled);
      }
    }
    bl::BLFreeBase base;''')
# All ranks in this private program load the same model together. Use the existing distributed association.
def distributed(unit):
    return once(unit,'  AssociateReference(*reference, facets, *attachment, stats, 0, 1);','''  int rank, size;
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &size);
  AssociateReference(*reference, facets, *attachment, stats, rank, size);''')


def record(code):
    code=once(instrument(code),'  std::ofstream out("chords-', '  static int iteration = 0;\n  const int factor = ++iteration;\n  std::ofstream out("chords-')
    code=code.replace("factor==16","factor==1")
    code=once(code,"-factor*candidate.order","-candidate.order")
    return once(code,'  if (!placement.Accepted()) {','''  if (!placement.Accepted()) {
    if (contact) std::cout << "WALK " << ends[0].id << " " << ends[1].id << " " << placement.reason << std::endl;''')

main=once(template[template.index("link=shlex.split("):],"advance.patch","sheet.patch")
main=once(main,'unit.write_text(driver)','''unit.write_text(distributed((src/"CNativeCADReference3D.cpp").read_text())+"\\n"+driver)
    (root/"generated.cpp").write_text(unit.read_text())''')
main=once(main,'("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp")',
          '("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp","CNativeLocalSurfaceGeometry3D.cpp","CNativeLocalCore3DShift.cpp")')
exec(once(main,"instrument(path.read_text())","record(path.read_text())"))
