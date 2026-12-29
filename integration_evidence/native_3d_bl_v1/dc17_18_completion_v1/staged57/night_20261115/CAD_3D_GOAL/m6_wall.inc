#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>

namespace SU2NativeLocal3D {
struct SurfaceFixtureAccess {
  static void Replay(BLFreeBase& base, StateSurfaceGeometry& geometry, const SU2NativeCAD::CADModel3D& cad,
                     const std::set<int>& active, const std::map<int,double>& tolerances, size_t modeled) {
    auto& cells = base.working;
    std::set<SurfaceFaceKey> original;
    CoreOptions opts;
    opts.surface_splits = opts.wall_collapses = opts.surface_collapses = opts.cap_repair = true;
    opts.distance_error_cut = opts.outward_collapses = opts.skip_legacy_patch_optimizer = true;
    opts.surface_hausd_aniso = true;
    opts.surface_geom_angle_deg = 0.;
    opts.min_euclidean_tet_ratio = 1./(50*5);
    Mesh mesh(cells,false,opts);
    const auto measure = [&](std::string stage) {
      const bool initial = stage=="initial";
      mesh.Check();
      std::vector<std::array<Point,3>> triangles;
      std::vector<double> limits;
      std::vector<SurfaceFace> skin;
      std::ofstream details(stage+"-faces.csv");
      details << "tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,support,tol,original\n" << std::setprecision(17);
      size_t live=0, total=0, new_faces=0;
      for (Slot c=0; c<mesh.Cells().size(); ++c) {
        const auto& cell=mesh.Cells()[c];
        if (!cell.live) continue;
        ++live;
        for (unsigned k=0; k<4; ++k) {
          if (cell.neighbors[k]!=Physical) continue;
          const auto face = mesh.SurfaceFaceAt({c,k});
          skin.push_back(face);
          const int fid = geometry.CADFaceForFacet(face.facet);
          if (fid<0) continue;
          ++total;
          if (!active.count(fid)) throw std::runtime_error("Unknown support");
          auto key=face.v;
          std::sort(key.begin(),key.end());
          if (initial && !original.insert(key).second) throw std::runtime_error("Duplicate original wall triangle");
          const bool old = original.count(key);
          if (!old) ++new_faces;
          const auto tol=geometry.Tolerance(face.facet);
          const auto v=OrientedFace(cell.vertices,k);
          const auto node=[&](unsigned i){return mesh.Points()[v[2-i]].node;};
          details << triangles.size() << ',' << node(0).id << ',' << node(1).id << ',' << node(2).id;
          triangles.push_back({node(0).p,node(1).p,node(2).p});
          for (const auto& p : triangles.back()) details << ',' << p.x << ',' << p.y << ',' << p.z;
          details << ',' << fid << ',' << tol << ',' << old << '\n';
          limits.push_back(tol);
        }
      }
      details.close();
      geometry.CheckSeam(geometry.GatherEdits(skin));
      if (!details || !triangles.size()) throw std::runtime_error("Empty wall comparison");
      if (initial && total!=base.wall_faces) throw std::runtime_error("Wall inventory mismatch");
      const auto open = [&](const char* suffix) {
        auto file = std::fopen((stage+suffix).c_str(),"wx");
        if (!file) throw std::runtime_error("Cannot record witnesses");
        return file;
      };
      ::coarse = false;
      ::forward = open("-witness.csv");
      ::inverse = open("-inverse.csv");
      ::coverage_file = open("-coverage.csv");
      const auto t = MPI_Wtime();
      const auto test = cad.CertifyHausdorff(triangles,limits,1.e-4,0.,&active,&tolerances,MPI_COMM_SELF);
      for (auto file : {::forward,::inverse,::coverage_file})
        if (std::ferror(file) || std::fclose(file)) throw std::runtime_error("Writing witnesses");
      std::cout << std::setprecision(17) << "JOINT_SURFACE stage=" << stage << " cells=" << live << " wall=" << total
                << " seam=valid fresh=" << new_faces << " m2s=" << test.mesh_exceeding_tol
                << " max_m=" << test.mesh_to_cad_max << " s2m=" << test.cad_exceeding_tol
                << " max_s=" << test.cad_to_mesh_sampled_max << " missing=" << test.failed_projections
                << " open_m=" << test.unproven_mesh_triangles << " open_s=" << test.unproven_cad_cells
                << " exceptions=" << test.occt_exceptions << " faces=" << test.covered_cad_faces
                << " tiles=" << test.continuous_tiles << " passed=" << test.within_tolerance
                << " seconds=" << MPI_Wtime()-t << std::endl;
      if (test.failed_projections || test.mesh_triangles_checked!=total || test.covered_cad_faces!=active.size())
        throw std::runtime_error("Incomplete replay");
      if (initial && !((total==19116 && test.mesh_exceeding_tol==6 && test.cad_exceeding_tol==19 &&
                        std::abs(test.mesh_to_cad_max-0.00019054612960580435)<1.e-11 &&
                        std::abs(test.cad_to_mesh_sampled_max-0.00015275219187138104)<1.e-11) ||
                       (total==35237 && test.mesh_exceeding_tol==4 && test.cad_exceeding_tol==15 &&
                        std::abs(test.mesh_to_cad_max-0.00019547190012769128)<1.e-11 &&
                        std::abs(test.cad_to_mesh_sampled_max-0.00011358292158925726)<1.e-11)))
        throw std::runtime_error("Control differs from the original measurement");
      return total;
    };
    measure("initial");
    IdSequence ids(1000000000);
    PassStats stats;
    stats.report=true;
    const auto fixed = geometry.ResidentBytes()+Mesh::PatchReserveBytes()+SU2Native3D::OwnedStorageBytes(cells);
    const auto per_cell = Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+sizeof(Owned::value_type)+4*sizeof(void*);
    const auto admission = AdmittedContactPass(modeled,fixed,per_cell);
    const size_t limit = admission.cell_limit;
    std::cout << "JOINT_LIMIT modeled=" << modeled << " job=" << (size_t(19073)<<20)
              << " input=" << ContactPassPeak(fixed,cells.size(),per_cell) << " limit=" << limit << std::endl;
    if (limit<=cells.size() || admission.peak_bytes>modeled) throw std::runtime_error("Insufficient replay room");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes);
    // Independent physical check before extrusion, including regions without a failed split.
    const auto start = MPI_Wtime();
    const auto accepted = mesh.CADPatchWork(geometry,ids,limit,stats,nullptr);
    const auto repair = MPI_Wtime()-start;
    if (accepted && !mesh.cad_modified_verts_.empty())
      mesh.SurfaceDistance(geometry,ids,limit,stats,&mesh.cad_modified_verts_);
    std::cout << "JOINT_EDITS patches=" << accepted << " extra_splits=" << stats.surface.splits_distance
              << " seconds_repair=" << repair << " elapsed=" << MPI_Wtime()-start << std::endl;
    base.wall_faces = measure("final");
    IdSequence cell_ids(1000000000);
    mesh.WriteBack(cells,cell_ids);
  }
};
}  // namespace SU2NativeLocal3D

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    if (argc!=3 || SU2_MPI::GetSize()!=1) throw std::runtime_error("Expected IGES path, base directory and one process");
    const auto start=MPI_Wtime();
    const auto* configured = std::getenv("STUDY_MODEL_MIB");
    if (!configured || std::string(configured)!="16384") throw std::runtime_error("Missing modeled ceiling");
    const auto modeled = std::stoull(configured)<<20;
    const auto ceiling=size_t(19073)<<20;
    ReferenceState state;
    bool loaded=false;
    size_t peak=0;
    std::string reason;
    if (!LoadReference(std::string(argv[2])+"/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Authority "+reason);
    std::set<int> planes,excluded;
    for (size_t i=0; i<state.marker_names.size(); ++i) {
      if (state.marker_names[i]=="SYMMETRY") planes.insert(i);
      if (state.marker_names[i]=="FARFIELD") excluded.insert(i);
    }
    if (planes.size()!=1 || excluded.size()!=1) throw std::runtime_error("Boundary masks");
    auto ref=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,argv[1],"M",excluded);
    World world(MPI_COMM_SELF);
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(world,std::string(argv[2])+"/prebl.bin",ref,ceiling,base,reason))
      throw std::runtime_error("BL-free base "+reason);
    auto params=base.reference->Parameters();
    const auto& att=*params->CADAttachment();
    std::map<int,double> tolerances;
    std::set<int> active;
    for (const auto& pair:att.facet_to_cad_face) {
      if (pair.second<0) continue;
      const int m=base.reference->Get(pair.first).marker;
      if (planes.count(m) || excluded.count(m)) continue;
      active.insert(pair.second);
      tolerances[pair.second]=1.e-4;
    }
    if (active.size()!=8) throw std::runtime_error("CAD inventory");
    SU2NativeGeometry::AtlasBudget budget;
    budget.maximum_bytes=modeled;
    budget.caller_bytes=OwnedStorageBytes(base.working);
    budget.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
    budget.maximum_work=65ull*303359*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    budget.within_time=[&]{return MPI_Wtime()-start<5400;};
    bl::StateSurfaceGeometry geometry(base.reference,std::move(budget));
    bl::SurfaceFixtureAccess::Replay(base,geometry,*att.model,active,tolerances,modeled);
    bl::MemoryBudget mem{modeled,0,sizeof(bl::Owned::value_type)+4*sizeof(void*)};
    geometry.Exchange(world,mem,OwnedStorageBytes(base.working));
    auto rebuilt = bl::BuildSurfaceState(world,base.working,geometry,mem,OwnedStorageBytes(base.working),true,true);
    if (rebuilt.state) base.reference = base.reference->WithParameterState(rebuilt.state);
    if (!bl::WriteBLFreeBase(world,"rebuilt.bin",base,reason)) throw std::runtime_error(reason);
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF,&usage) || usage.ru_maxrss>19073*1024 || MPI_Wtime()-start>5400)
      throw std::runtime_error("Resource limit");
    std::cout << "JOINT_STOP peak_KiB=" << usage.ru_maxrss << " elapsed=" << MPI_Wtime()-start << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "Replay exception " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
