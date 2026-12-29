"""Activate the original STEP assembly and sample it on both sides of each candidate."""
import hashlib
from pathlib import Path
assert __debug__
source=Path("advance.py").read_bytes()
assert hashlib.sha256(source).hexdigest()=="4f6c038d9b5138ff6b758b20cddf22879f97053c8875d507bde6375ca51e1e3d"
template=source.decode()
exec(template[:template.index('early=checked(')])
exec(template[template.index('def compile_unit('):template.index('link=shlex.split(')])
setup=checked("sheet.py","da46d5a4cc4fad4ec4813b19d3d3b75e3483dfe3e208dde35c813f8de0bef382")
exec(setup[setup.index('def once('):setup.index('exec(template[:')])
exec(setup[setup.index('def distributed('):setup.index('def record(')])
driver=checked("replay_wall.inc","b10cf5c3f9a74d2eb5b2b482351c0511b3019f56baf3734906fde7bdf2bf654a")
driver=block(driver,"    std::set<size_t> bad;","  }\n};",Path("cavity.inc").read_text())
driver=once(driver,"const Owned& cells","BLFreeBase& base")
driver=driver.replace("../../prebl1/","../goal_join1/")
driver=once(driver,"SU2_MPI::GetSize()!=1","SU2_MPI::GetSize()!=6")
driver=once(driver,"and one process","and six processes")
driver=once(driver,"    World world(MPI_COMM_SELF);", """    World distributed(MPI_COMM_WORLD);
    if (!distributed.rank) {
    std::cout << "attached " << MPI_Wtime()-start << std::endl;
    World world(MPI_COMM_SELF);""")
driver=once(driver,"Replay(base.working,","Replay(base,")
driver=once(driver,"    active_marker_tolerance=nullptr;", """    bl::MemoryBudget mem{modeled,0,sizeof(Owned::value_type)+4*sizeof(void*)};
    const auto held=OwnedStorageBytes(base.working);
    bl::VerifyPassContact(world,base.working,mem,held+geometry.ResidentBytes(),true);
    geometry.Exchange(world,mem,held);
    auto rebuilt=bl::BuildSurfaceState(world,base.working,geometry,mem,held,true,true);
    if (!rebuilt.state) throw std::runtime_error("Missing surface");
    base.reference=base.reference->WithParameterState(rebuilt.state);
    if (!bl::WriteBLFreeBase(world,"result.bin",base,reason)) throw std::runtime_error(reason);
    }
    active_marker_tolerance=nullptr;
    MPI_Barrier(MPI_COMM_WORLD);""")
driver=once(driver,"  } catch (const std::exception& e) {","""  } catch (const CElectedFailure& e) {
    std::cerr << "Collective error " << e.message << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  } catch (const std::exception& e) {""")
def assemble(source):
    text=distributed(source)
    anchor="  // 2. S -> M via deterministic error-bounded UV reference sampling of every trimmed TopoDS_Face."
    text=once(text,anchor,'  ::values=glob_m2s;\n  return cert;\n'+anchor)
    return '#include <vector>\nstatic std::vector<double> values;\n'+text+'\n'+driver
main=template[template.index("link=shlex.split("):].replace("advance.patch","joined.patch")
main=once(main,'shutil.copytree(src/"native_local",local)','shutil.copytree(src,local.parent)')
main=once(main,'unit.write_text(driver)','''unit.write_text(assemble((local.parent/"CNativeCADReference3D.cpp").read_text()))
    (root/"generated.cpp").write_text(unit.read_text())''')
main=once(main,'("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp")',
          '("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp","CNativeLocalSurfaceGeometry3D.cpp","CNativeLocalCore3DShift.cpp")')
main=once(main,'        if name.endswith("Surface.cpp"): path.write_text(instrument(path.read_text()))','')
exec(main)
