#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <sys/resource.h>

namespace SU2NativeLocal3D {
struct SurfaceFixtureAccess {
  static void Replay(World& world, BLFreeBase& base, StateSurfaceGeometry& geometry, MemoryBudget& budget) {
    auto& cells = base.working;
    Id last=0, max_cell=0;
    for (const auto& entry : cells) {
      max_cell=std::max(max_cell,entry.second.cell.id);
      for (const auto& p : entry.second.cell.v) last=std::max(last,p.id);
    }
    IdSequence ids(world.reduce<uint64_t>(last,CPassiveComm::Op::MAX),world.rank,world.size);
    IdSequence cell_ids(world.reduce<uint64_t>(max_cell,CPassiveComm::Op::MAX),world.rank,world.size);
    CoreOptions opts;
    opts.surface_splits=opts.wall_collapses=opts.surface_collapses=opts.cap_repair=true;
    opts.distance_error_cut=opts.outward_collapses=opts.skip_legacy_patch_optimizer=true;
    opts.surface_hausd_aniso=true;
    opts.min_euclidean_tet_ratio=1./(50*5);
    budget.caller_bytes=geometry.ResidentBytes();
    auto meeting=MeetBorderPoints(world,cells,budget,0,true);
    const auto fixed=geometry.ResidentBytes()+Mesh::PatchReserveBytes()+SU2Native3D::OwnedStorageBytes(cells)+meeting.Bytes();
    const auto per_cell=Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+budget.owned_row_bytes;
    const auto admission=AdmittedContactPass(budget.ceiling,fixed,per_cell);
    if (admission.cell_limit<=cells.size() || admission.peak_bytes>budget.ceiling)
      throw std::runtime_error("Modeled storage");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes+meeting.Bytes());
    Mesh mesh(cells,true,opts);
    mesh.MarkBorderSurface(meeting);
    PassStats stats;
    stats.report=true;
    std::ofstream out("chords-"+std::to_string(world.rank)+".csv");
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out << "level,a,b,ratio,feature,result,id,x,y,z\n" << std::setprecision(17);
    struct Choice { Edge edge; Slot seed; double ratio; };
    for (int level : {16,4,1}) {
      const auto begin=MPI_Wtime();
      uint64_t wall=0,over=0,over4=0,over16=0,errors=0;
      double worst=0.;
      std::map<SurfaceEdge,Choice> marks;
      for (const auto face : mesh.PhysicalFaces()) {
        const auto f=mesh.SurfaceFaceAt(face);
        if (geometry.CADFaceForFacet(f.facet)<0) continue;
        ++wall;
        const auto tol=geometry.Tolerance(f.facet);
        const auto row=geometry.Samples(f);
        const auto v=OrientedFace(mesh.cells_[face.cell].vertices,face.face);
        double high=0.;
        for (unsigned k=0;k<4;++k) {
          const double ratio=row.distances[k]/tol;
          if (!std::isfinite(ratio)) { ++errors; continue; }
          high=std::max(high,ratio);
          if (!k || ratio<=level) continue;
          const auto e=mesh.ById({v[k-1],v[k%3]});
          const SurfaceEdge key{mesh.points_[e[0]].node.id,mesh.points_[e[1]].node.id};
          auto& candidate=marks[key];
          if (ratio>candidate.ratio) candidate={e,face.cell,ratio};
        }
        over+=high>1;
        over4+=high>4;
        over16+=high>16;
        worst=std::max(worst,high);
      }
      base.wall_faces=world.reduce<uint64_t>(wall,CPassiveComm::Op::SUM);
      if (level==16 && base.wall_faces!=77264) throw std::runtime_error("Initial wall inventory");
      using Item=std::pair<SurfaceEdge,Choice>;
      std::vector<Item> queue(marks.begin(),marks.end());
      std::sort(queue.begin(),queue.end(),[](const Item& a,const Item& b){
        return a.second.ratio!=b.second.ratio ? a.second.ratio>b.second.ratio : a.first<b.first;
      });
      uint64_t accepted=0;
      for (const auto& row : queue) {
        const auto e=row.second.edge;
        auto seed=row.second.seed;
        const auto owns=[&](Slot slot){
          const auto& c=mesh.cells_[slot];
          const auto& v=c.vertices;
          return c.live && std::find(v.begin(),v.end(),e[0])!=v.end() && std::find(v.begin(),v.end(),e[1])!=v.end();
        };
        if (!owns(seed)) {
          seed=NoSlot;
          for (Slot slot : mesh.Star(e[0])) if (owns(slot)) { seed=slot; break; }
        }
        int result=-1;
        const auto before=mesh.points_.size();
        const auto feature=geometry.Feature(row.first);
        if (seed!=NoSlot && level>1) {
          const auto a=mesh.points_[e[0]].node.p,b=mesh.points_[e[1]].node.p;
          if (std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<2*geometry.Limit() || mesh.DistanceMetricTooShort(e,stats))
            result=-2;
          else
            result=int(mesh.SplitSurface(e,seed,geometry,ids,++mesh.sweep_,admission.cell_limit,
                                         stats.surface,false,true,nullptr,HandoverMetricEdge));
        }
        out << level << ',' << row.first[0] << ',' << row.first[1] << ',' << row.second.ratio << ',' << feature << ',' << result;
        if (!result) {
          if (mesh.points_.size()!=before+1) throw std::logic_error("Missing inserted point");
          ++accepted;
          const auto& n=mesh.points_.back().node;
          out << ',' << n.id << ',' << n.p.x << ',' << n.p.y << ',' << n.p.z;
        } else out << ",-1,0,0,0";
        out << '\n';
      }
      out.flush();
      mesh.Check();
      std::ostringstream line;
      line << "EARLY rank=" << world.rank << " level=" << level << " wall=" << wall << " global=" << base.wall_faces
           << " over=" << over << " over4=" << over4 << " over16=" << over16 << " errors=" << errors
           << " max=" << worst << " marked=" << queue.size() << " split=" << accepted << " seconds=" << MPI_Wtime()-begin;
      std::cout << line.str() << std::endl;
    }
    out.close();
    mesh.WriteBack(cells,cell_ids);
    budget.caller_bytes=0;
  }
};
}  // namespace SU2NativeLocal3D

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    World world(MPI_COMM_WORLD);
    if (argc!=2 || world.size!=6) throw std::runtime_error("Supply STEP path at six ranks");
    const auto start=MPI_Wtime();
    const size_t modeled=size_t(196608)<<20, ceiling=size_t(19073)<<20;
    ReferenceState state;
    bool loaded=false;
    size_t peak=0;
    std::string reason;
    if (!LoadReference("../prebl1/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Authority "+reason);
    std::set<int> planes,excluded;
    for (size_t i=0; i<state.marker_names.size(); ++i) {
      if (state.marker_names[i]=="Symmetry") planes.insert(i);
      if (state.marker_names[i]=="Farfield") excluded.insert(i);
    }
    if (planes.size()!=1 || excluded.size()!=1) throw std::runtime_error("Boundary masks");
    auto raw=std::make_shared<PlanarReference>(state.facets,ceiling);
    double declared=0;
    SU2NativeCAD::CADPromotionStats stats;
    auto ref=SU2NativeCAD::PromoteCADReference(raw,state.facets,planes,argv[1],"IN",1.e-13,declared,stats,ceiling,excluded);
    size_t different=0;
    for (const auto& [id,net]:ref->Parameters()->Geometry().Curves()) {
      if (!SU2NativeGeometry::MappedFacetReference::ValidCubicNet(net)) throw std::runtime_error("Invalid control net");
      const auto& old=state.original->Parameters()->Geometry().Curves().at(id);
      bool same=true;
      for (size_t i=0; i<10; ++i) {
        if (net[i].x!=old[i].x || net[i].y!=old[i].y || net[i].z!=old[i].z) {
          if (i<3) throw std::runtime_error("Changed corner");
          same=false;
        }
      }
      different+=!same;
    }
    std::cout << "PROMOTED rank=" << world.rank << " changed=" << different << " elapsed=" << MPI_Wtime()-start << std::endl;
    double maximum=0;
    for (const auto& item:ref->Facets())
      for (const auto& node:item.second.v) maximum=std::max({maximum,std::abs(node.p.x),std::abs(node.p.y),std::abs(node.p.z)});
    MarkerTolerance3D table({{"Fuselage",0.05},{"WingLower",0.02},{"WingUpper",0.02},{"WingTEIB",0.005},
                             {"WingTEOB",0.005},{"WingTip",0.01},{"Farfield",50.0},{"Symmetry",1.0}},
                            state.marker_names,maximum);
    active_marker_tolerance=&table;
    bl::BLFreeBase base;
    state.original=state.original->WithParameterState(
        state.original->Parameters()->WithCADAttachment(ref->Parameters()->CADAttachment()));
    if (!bl::ReadBLFreeBase(world,"../prebl1/input.bin",state.original,ceiling,base,reason)) throw std::runtime_error(reason);
    if (!bl::WriteBLFreeBase(world,"control.bin",base,reason)) throw std::runtime_error(reason);
    {
      // The persisted policy includes the old control net. Rebuild as on the first import.
      const auto* old=base.reference->Parameters();
      const auto* next=ref->Parameters();
      const auto& policy=old->Mobility();
      if (!old->EntityGeometry() || policy.angle!=60 || !policy.identity ||
          old->Records().size()!=next->Records().size() || old->Surface().size()!=next->Surface().size())
        throw std::runtime_error("Initial mobility state");
      for (const auto& pair:old->Records()) {
        const auto& pt=pair.second.point;
        const auto& replacement=next->Records().at(pair.first).point;
        const auto a=pt.node.p,b=replacement.node.p;
        if (a.x!=b.x || a.y!=b.y || a.z!=b.z || pt.binding.dimension || replacement.binding.dimension ||
            pt.binding.feature!=replacement.binding.feature) throw std::runtime_error("Initial binding");
      }
      for (const auto& pair:old->Surface())
        if (next->Surface().at(pair.first).facet!=pair.second.facet) throw std::runtime_error("Initial facet");
      SU2NativeGeometry::AtlasBudget setup;
      const auto baseline=ref->ResidentBytes()+base.reference->ResidentBytes()+OwnedStorageBytes(base.working);
      setup.maximum_bytes=ceiling;
      setup.caller_bytes=baseline;
      setup.maximum_integer_bits=(ceiling-baseline)*8;
      setup.maximum_work=(ref->Facets().size()+next->Surface().size())*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
      const PreparationRanks ranks{world.comm,world.rank,world.size};
      const auto live=baseline+next->Geometry().ResidentBytes()+next->ResidentBytes();
      auto edges=SharedMobilityEdges(next->Geometry(),policy.angle,setup,live,ceiling,ranks);
      auto mobility=next->WithMobilityPolicy(policy.angle,policy.roles,setup,ceiling,baseline,std::move(edges));
      auto ready=mobility->WithEntityGeometry(old->GeometryTolerance(),setup,ceiling,baseline+mobility->ResidentBytes());
      const auto& after=ready->Mobility();
      if (policy.bodies!=after.bodies) throw std::runtime_error("Physical body change");
      if (!world.rank) {
        std::cout << "POLICY old=" << policy.identity << " new=" << after.identity
                  << " protected=" << policy.features.size() << "/" << after.features.size()
                  << " corners=" << policy.corners.size() << "/" << after.corners.size()
                  << " same_sheets=" << (policy.sheets==after.sheets) << std::endl;
        for (const auto& e:policy.features) if (!after.features.count(e.first))
          std::cout << "LOST " << e.first[0] << " " << e.first[1] << std::endl;
        for (const auto& e:after.features) if (!policy.features.count(e.first))
          std::cout << "ADDED " << e.first[0] << " " << e.first[1] << std::endl;
      }
      ref=ref->WithParameterState(std::move(ready));
      state.original=base.reference=ref;
    }
    WriteReference("initial.native_ref",state,ceiling,OwnedStorageBytes(base.working));
    SU2NativeGeometry::AtlasBudget budget;
    budget.maximum_bytes=modeled;
    budget.caller_bytes=OwnedStorageBytes(base.working);
    budget.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
    budget.maximum_work=65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    budget.within_time=[&]{return MPI_Wtime()-start<5400;};
    bl::StateSurfaceGeometry geometry(base.reference,std::move(budget));
    bl::MemoryBudget mem{modeled,0,sizeof(bl::Owned::value_type)+4*sizeof(void*)};
    bl::SurfaceFixtureAccess::Replay(world,base,geometry,mem);
    geometry.Exchange(world,mem,OwnedStorageBytes(base.working));
    auto rebuilt = bl::BuildSurfaceState(world,base.working,geometry,mem,OwnedStorageBytes(base.working),true,true);
    if (rebuilt.state) base.reference = base.reference->WithParameterState(rebuilt.state);
    if (!bl::WriteBLFreeBase(world,"early.bin",base,reason)) throw std::runtime_error(reason);
    active_marker_tolerance=nullptr;
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Reading peak");
    const auto sum=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
    if (sum>19073*1024 || MPI_Wtime()-start>5400) throw std::runtime_error("Resources");
    std::ostringstream line;
    line << "EARLY_STOP rank=" << world.rank << " rss_KiB=" << usage.ru_maxrss << " sum_KiB=" << sum
         << " modeled=" << mem.maximum_bytes << " elapsed=" << MPI_Wtime()-start;
    std::cout << line.str() << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "Replay exception " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
