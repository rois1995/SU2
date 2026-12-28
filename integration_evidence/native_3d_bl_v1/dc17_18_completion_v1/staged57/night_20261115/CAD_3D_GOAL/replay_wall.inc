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
  static void Replay(const Owned& cells, StateSurfaceGeometry& geometry, const SU2NativeCAD::CADModel3D& cad,
                     const std::set<int>& active, const std::map<int,double>& tolerances, size_t modeled) {
    std::set<size_t> bad;
    std::set<SurfaceEdge> tracked;
    std::set<SurfaceFaceKey> original, targets;
    for (unsigned i = 0; i < 6; ++i) {
      std::ifstream in("../../goal_trace1/witness-" + std::to_string(i) + ".csv");
      std::string line;
      while (std::getline(in, line))
        if (!bad.insert(std::stoull(line)).second) throw std::runtime_error("Duplicate witness");
      if (!in.eof()) throw std::runtime_error("Unreadable witness list");
    }
    std::ifstream wall("../../prebl1/prebl.csv");
    std::string line;
    std::getline(wall, line);
    while (std::getline(wall, line)) {
      std::replace(line.begin(), line.end(), ',', ' ');
      std::istringstream row(line);
      SurfaceFaceKey key;
      size_t tri;
      if (!(row >> tri >> key[0] >> key[1] >> key[2]) || tri != original.size()) throw std::runtime_error("Wall order");
      std::sort(key.begin(), key.end());
      original.insert(key);
      if (!bad.count(tri)) continue;
      targets.insert(key);
      for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = i + 1; j < 3; ++j) tracked.insert({key[i],key[j]});
    }
    if (original.size()!=214110 || targets.size()!=232) throw std::runtime_error("Missing direct control");
    std::ofstream proposals("placement.csv");
    proposals << "a,b,fid,neighbor,feature,frozen,trace,refusal,walk,why\n";
    for (const auto& edge : tracked) {
      const auto pair = geometry.State().IncidentFaces(edge);
      if (!pair[0] || !pair[1]) throw std::runtime_error("Missing edge parents");
      const auto proposal = geometry.Place({geometry.Find(edge[0])->node,geometry.Find(edge[1])->node},
                                           {*pair[0],*pair[1]},PatchTemporaryIds);
      proposals << edge[0] << ',' << edge[1] << ',' << geometry.CADFaceForFacet(pair[0]->facet) << ','
                << geometry.CADFaceForFacet(pair[1]->facet) << ',' << geometry.Feature(edge) << ','
                << geometry.FrozenSeamEdge(edge) << ',' << bool(geometry.FindTrace(edge)) << ','
                << int(proposal.refusal) << ',' << int(proposal.walk) << ',' << std::quoted(proposal.reason) << '\n';
    }
    proposals.close();
    if (!proposals || geometry.SkinEdits()) throw std::runtime_error("Geometry probe mutated data or failed");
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
      size_t live=0, total=0, retained=0, new_faces=0;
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
          const bool old=original.count(key);
          if (!old) ++new_faces;
          if (old && !targets.count(key)) continue;
          retained += old;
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
      ::forward = std::fopen((stage+"-witness.csv").c_str(),"wx");
      if (!::forward) throw std::runtime_error("Cannot record witnesses");
      const auto test=cad.CertifyHausdorff(triangles,limits,0.005,0.,&active,&tolerances,MPI_COMM_SELF);
      if (std::ferror(::forward) || std::fclose(::forward)) throw std::runtime_error("Writing witnesses");
      std::cout << std::setprecision(17) << "JOINT_SURFACE stage=" << stage << " cells=" << live << " wall=" << total
                << " seam=valid retained=" << retained << " fresh=" << new_faces << " checked=" << triangles.size()
                << " m2s=" << test.mesh_exceeding_tol << " max=" << test.mesh_to_cad_max
                << " missing=" << test.failed_projections << std::endl;
      if (test.failed_projections || test.mesh_triangles_checked!=triangles.size() ||
          (initial && (total!=214110 || live!=2731218 || retained!=232 || new_faces ||
                       test.mesh_exceeding_tol!=232 || std::abs(test.mesh_to_cad_max-1.054763598031657)>1.e-11)))
        throw std::runtime_error("Forward witness mismatch");
    };
    measure("initial");
    IdSequence ids(1000000000);
    PassStats stats;
    stats.report=true;
    std::ofstream operations("operations.csv");
    operations << "phase,a,b,refusal\n";
    stats.surface_refusal_sink = [&](const char* step,const SurfaceEdge& edge,SurfaceRefusal why) {
      if (tracked.count(edge)) operations << step << ',' << edge[0] << ',' << edge[1] << ',' << int(why) << '\n';
    };
    const auto fixed = geometry.ResidentBytes()+Mesh::PatchReserveBytes()+SU2Native3D::OwnedStorageBytes(cells);
    const auto per_cell = Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+sizeof(Owned::value_type)+4*sizeof(void*);
    const auto admission = AdmittedContactPass(modeled,fixed,per_cell);
    const size_t limit = admission.cell_limit;
    std::cout << "JOINT_LIMIT modeled=" << modeled << " job=" << (size_t(19073)<<20)
              << " input=" << ContactPassPeak(fixed,cells.size(),per_cell) << " limit=" << limit << std::endl;
    if (limit<=cells.size() || admission.peak_bytes>modeled) throw std::runtime_error("Insufficient replay room");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes);
    const double t0=MPI_Wtime();
    mesh.SurfaceDistance(geometry,ids,limit,stats);
    for (const auto& cand : mesh.cad_defect_candidates_) {
      const auto face=mesh.SurfaceFaceAt({cand.cell,cand.face});
      for (unsigned j=0; j<3; ++j) {
        SurfaceEdge edge{face.v[j],face.v[(j+1)%3]};
        std::sort(edge.begin(),edge.end());
        if (tracked.count(edge)) operations << "seed," << edge[0] << ',' << edge[1] << ',' << int(cand.refusal) << '\n';
      }
    }
    const double distance=MPI_Wtime()-t0;
    operations.flush();
    measure("distance");
    const auto before=stats.surface.splits_distance;
    const auto start=MPI_Wtime();
    const auto accepted=mesh.CADPatchWork(geometry,ids,limit,stats,nullptr);
    const double repair=MPI_Wtime()-start;
    measure("repair");
    if (accepted && !mesh.cad_modified_verts_.empty())
      mesh.SurfaceDistance(geometry,ids,limit,stats,&mesh.cad_modified_verts_);
    operations.close();
    if (!operations) throw std::runtime_error("Incomplete refusal record");
    measure("final");
    std::cout << "JOINT_EDITS surface_splits=" << before << " patches=" << accepted << " extra_splits="
              << stats.surface.splits_distance-before << " seconds_distance=" << distance << " seconds_repair=" << repair
              << " elapsed=" << MPI_Wtime()-t0 << std::endl;
  }
};
}  // namespace SU2NativeLocal3D

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    if (argc!=2 || SU2_MPI::GetSize()!=1) throw std::runtime_error("Expected STEP path and one process");
    const auto start=MPI_Wtime();
    const auto* configured = std::getenv("STUDY_MODEL_MIB");
    if (!configured || std::string(configured)!="196608") throw std::runtime_error("Missing modeled ceiling");
    const auto modeled = std::stoull(configured)<<20;
    const auto ceiling=size_t(19073)<<20;
    ReferenceState state;
    bool loaded=false;
    size_t peak=0;
    std::string reason;
    if (!LoadReference("../../prebl1/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Authority "+reason);
    std::set<int> planes,excluded;
    for (size_t i=0; i<state.marker_names.size(); ++i) {
      if (state.marker_names[i]=="Symmetry") planes.insert(i);
      if (state.marker_names[i]=="Farfield") excluded.insert(i);
    }
    double maximum=0;
    const auto include=[&](Point p){maximum=std::max({maximum,std::abs(p.x),std::abs(p.y),std::abs(p.z)});};
    for (const auto& item:state.original->Facets())
      for (const auto& node:item.second.v) include(node.p);
    for (const auto& item:state.original->Parameters()->Geometry().Curves())
      for (const auto& point:item.second) include(point);
    MarkerTolerance3D table({{"Fuselage",0.05},{"WingLower",0.02},{"WingUpper",0.02},{"WingTEIB",0.005},
                             {"WingTEOB",0.005},{"WingTip",0.01},{"Farfield",50.0},{"Symmetry",1.0}},
                            state.marker_names,maximum);
    active_marker_tolerance=&table;
    auto ref=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,argv[1],"IN",excluded);
    World world(MPI_COMM_SELF);
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(world,"../../prebl1/prebl.bin",ref,ceiling,base,reason)) throw std::runtime_error(reason);
    auto params=base.reference->Parameters();
    const auto& att=*params->CADAttachment();
    std::map<int,double> tolerances;
    std::set<int> active;
    for (const auto& pair:params->Surface()) {
      const auto& face=pair.second;
      const int m=base.reference->Get(face.facet).marker;
      if (planes.count(m) || excluded.count(m)) continue;
      const int f=att.facet_to_cad_face.at(face.facet);
      if (f<0) throw std::runtime_error("Unmapped wall");
      if (active.insert(f).second) tolerances[f]=table.Marker(m);
      else tolerances[f]=std::min(tolerances[f],table.Marker(m));
    }
    if (active.size()!=27 || table.Strict()!=0.005) throw std::runtime_error("Wall inventory");
    SU2NativeGeometry::AtlasBudget budget;
    budget.maximum_bytes=modeled;
    budget.caller_bytes=OwnedStorageBytes(base.working);
    budget.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
    budget.maximum_work=65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    budget.within_time=[&]{return MPI_Wtime()-start<5400;};
    bl::StateSurfaceGeometry geometry(base.reference,std::move(budget));
    bl::SurfaceFixtureAccess::Replay(base.working,geometry,*att.model,active,tolerances,modeled);
    active_marker_tolerance=nullptr;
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
