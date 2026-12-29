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

#include "endpoint.inc"
#include "seam.inc"
namespace SU2NativeLocal3D {
struct SurfaceFixtureAccess {
  using Tri = std::array<Point,3>;
  struct Panel {
    SurfaceFaceKey ids;
    Tri points;
    double tol;
    int marker,owner;
  };
  using Model = SU2NativeCAD::CADModel3D;

  // Reconstruct the same ordered wall as RunLocalCore directly from owned tetrahedra.
  static std::vector<Panel> Wall(World& world,const BLFreeBase& base,StateSurfaceGeometry& geometry) {
    constexpr unsigned face[4][3]={{1,2,3},{0,3,2},{0,1,3},{0,2,1}};
    std::vector<Panel> local;
    for (const auto& entry:base.working) {
      const auto& cell=entry.second;
      const auto& v=cell.cell.v;
      if (!cell.sensor_present || !(SU2Native3D::Orientation(v[0].p,v[1].p,v[2].p,v[3].p)>0))
        throw std::runtime_error("Invalid cell or missing composed metric");
      for (unsigned f=0;f<4;++f) {
        const auto& side=cell.physical[f];
        if (!side.present || geometry.CADFaceForFacet(side.facet)<0) continue;
        auto a=face[f][0],b=face[f][1],c=face[f][2];
        if (!(SU2Native3D::Orientation(v[a].p,v[b].p,v[c].p,v[f].p)>0)) std::swap(b,c);
        local.push_back({{v[a].id,v[b].id,v[c].id},{v[a].p,v[b].p,v[c].p},geometry.Tolerance(side.facet),
                         base.reference->Get(side.facet).marker,world.rank});
      }
    }
    const size_t total=world.reduce<uint64_t>(local.size(),CPassiveComm::Op::SUM);
    if (!total || total>size_t(INT_MAX)/sizeof(Panel)) throw std::runtime_error("Wall byte count");
    std::vector<Panel> result(total);
    std::vector<int> sizes(world.size),disp(world.size);
    int bytes=int(local.size()*sizeof(Panel));
    MPI_Allgather(&bytes,1,MPI_INT,sizes.data(),1,MPI_INT,world.comm);
    for (int i=1;i<world.size;++i) disp[i]=disp[i-1]+sizes[i-1];
    MPI_Allgatherv(local.data(),bytes,MPI_BYTE,result.data(),sizes.data(),disp.data(),MPI_BYTE,world.comm);
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.ids<b.ids;});
    return result;
  }

  static SurfaceFaceKey Key(SurfaceFaceKey v) {
    std::sort(v.begin(),v.end());
    return v;
  }

  static bool Replay(World& world, BLFreeBase& base, StateSurfaceGeometry& geometry, MemoryBudget& budget,
                     const Model& cad,const std::set<int>& active,const std::map<int,double>& tolerances,
                     const std::map<int,int>& spec) {
    auto panels=Wall(world,base,geometry);
    if (panels.size()!=base.wall_faces) throw std::runtime_error("Wall count");
    std::ifstream wall("../goal_fresh2/prebl.csv");
    std::string line;
    std::getline(wall,line);
    std::set<SurfaceFaceKey> original;
    for (size_t i=0;i<panels.size();++i) {
      if (!std::getline(wall,line)) throw std::runtime_error("Missing panel");
      std::replace(line.begin(),line.end(),',',' ');
      std::istringstream row(line);
      SurfaceFaceKey v;
      size_t n;
      if (!(row>>n>>v[0]>>v[1]>>v[2]) || n!=i || panels[i].ids!=v || !original.insert(Key(v)).second)
        throw std::runtime_error("Wall connectivity at "+std::to_string(i));
      for (const auto& p:panels[i].points) {
        Point q{};
        if (!(row>>q.x>>q.y>>q.z) || q.x!=p.x || q.y!=p.y || q.z!=p.z)
          throw std::runtime_error("Wall coordinates");
      }
      double tol;
      int marker;
      if (!(row>>marker>>tol) || marker!=spec.at(panels[i].marker) || tol!=panels[i].tol)
        throw std::runtime_error("Wall marker or tolerance");
    }
    if (std::getline(wall,line) || !wall.eof()) throw std::runtime_error("Wall length");

    struct Sample { Point p; double tol; };
    std::multimap<SurfaceFaceKey,Sample> assigned;
    std::set<size_t> hit,forward;
    for (const auto& name:{"witness","inverse"}) for (int r=0;r<world.size;++r) {
      std::ifstream in(std::string("../goal_fresh2/")+name+"-"+std::to_string(r)+".csv");
      while (std::getline(in,line)) {
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream row(line);
        size_t i;
        if (std::string(name)=="inverse") {
          int face;
          Sample s;
          double d;
          if (!(row>>face>>s.tol>>d>>s.p.x>>s.p.y>>s.p.z>>i) || !(d>s.tol) || tolerances.at(face)!=s.tol)
            throw std::runtime_error("Inverse observation");
          const auto& tri=panels.at(i).points;
          if (std::sqrt(SU2NativeCAD::PointToTriangleDistSq(s.p,tri[0],tri[1],tri[2]))!=d)
            throw std::runtime_error("Archived nearest triangle");
          assigned.emplace(Key(panels[i].ids),s);
        } else {
          int face,where;
          double d;
          if (!(row>>i>>face>>where>>d) || !(d>panels.at(i).tol) || !forward.insert(i).second)
            throw std::runtime_error("Forward observation");
        }
        hit.insert(i);
      }
      if (!in.eof()) throw std::runtime_error("Missing observations");
    }
    if (forward.size()!=std::stoull(std::getenv("EXPECTED_FORWARD")) ||
        assigned.size()!=std::stoull(std::getenv("EXPECTED_INVERSE")) || hit.empty())
      throw std::runtime_error("Check the witness archive");

    hit={1441,167458};
    if (!forward.count(1441) || !forward.count(167458)) throw std::runtime_error("Missing archived aft pair");
    CADWallTargets targets;
    targets.model=&cad;
    targets.faces=tolerances;
    size_t inverse=0;
    for (size_t panel:hit) {
      auto key=Key(panels[panel].ids);
      auto& samples=targets.panels[key];
      const auto range=assigned.equal_range(key);
      for (auto i=range.first; i!=range.second;++i) {
        samples.push_back({i->second.p,i->second.tol});
        ++inverse;
      }
    }
    if (targets.panels.size()!=2 || inverse!=1) throw std::runtime_error("Directed observation count");
    auto& cells=base.working;
    std::vector<SurfaceEdge> links;
    for (size_t i:hit) {
      if (panels[i].owner!=world.rank) continue;
      auto v=Key(panels[i].ids);
      links.push_back({v[0],v[1]});
      links.push_back({v[0],v[2]});
    }
    if (links.size()>CADChordRequests) throw std::runtime_error("Too many border requests");
    budget.caller_bytes=geometry.ResidentBytes();
    ShiftStats shift;
    FocusCADChords(world,cells,budget,links,shift,true);
    auto meeting=MeetBorderPoints(world,cells,budget,0,true);
    auto held=geometry.ResidentBytes()+SU2Native3D::OwnedStorageBytes(cells)+meeting.Bytes();
    auto remote=GatherRemoteSurface(world,cells,SurfaceContactMargin(geometry.Tolerance()),budget,held,true,true);
    const auto fixed=geometry.ResidentBytes()+Mesh::PatchReserveBytes()+meeting.Bytes()+remote.Bytes();
    const auto per_cell=Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+budget.owned_row_bytes;
    const auto admission=AdmittedContactPass(budget.ceiling,fixed,per_cell);
    budget.Require(world,admission.cell_limit<cells.size()?SIZE_MAX:admission.peak_bytes,"Contact stage admission");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes+meeting.Bytes()+
                            remote.Bytes()+Mesh::PatchReserveBytes());
    Id last=0,max_cell=0;
    for (const auto& entry:cells) {
      max_cell=std::max(max_cell,entry.second.cell.id);
      for (const auto& p:entry.second.cell.v) last=std::max(last,p.id);
    }
    IdSequence ids(world.reduce<uint64_t>(last,CPassiveComm::Op::MAX),world.rank,world.size);
    IdSequence new_cells(world.reduce<uint64_t>(max_cell,CPassiveComm::Op::MAX),world.rank,world.size);
    CoreOptions opts;
    opts.surface_splits=opts.distance_error_cut=opts.surface_hausd_aniso=opts.cap_repair=true;
    opts.outward_collapses=true;
    opts.min_euclidean_tet_ratio=1./(50*5);
    opts.cad_wall=CADWallStage::Close;
    Mesh mesh(cells,true,opts);
    mesh.MarkBorderSurface(meeting);
    PassStats stats;
    stats.report=true;
    mesh.RepairCADWall(targets,geometry,ids,admission.cell_limit,stats,&remote);
    mesh.Check();
    mesh.WriteBack(cells,new_cells);
    return false;
  }

  static void Certify(World& world,const std::vector<Panel>& panels,const std::map<int,int>& spec,
                      const Model& cad,const std::set<int>& active,const std::map<int,double>& tolerances,
                      double strict) {
    std::vector<Tri> tris;
    std::vector<double> limits;
    std::ofstream out;
    if (!world.rank) {
      out.exceptions(std::ios::failbit|std::ios::badbit);
      out.open("prebl.csv");
      out<<"tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd\n"<<std::setprecision(17);
    }
    for (const auto& p:panels) {
      if (!world.rank) {
        out<<tris.size();
        for (auto v:p.ids) out<<','<<v;
        for (auto q:p.points) out<<','<<q.x<<','<<q.y<<','<<q.z;
        out<<','<<spec.at(p.marker)<<','<<p.tol<<'\n';
      }
      tris.push_back(p.points);
      limits.push_back(p.tol);
    }
    if (!world.rank) out.close();
    const std::set<Id> region{464,222268,1381228,315988,1889495};
    std::vector<Tri> local;
    std::vector<double> markers;
    size_t remaining=0;
    for (const auto& p:panels) {
      const auto held=[&](Id id){return region.count(id)!=0;};
      if (!std::any_of(p.ids.begin(),p.ids.end(),held)) continue;
      if (std::find(p.ids.begin(),p.ids.end(),222268)!=p.ids.end() &&
          std::find(p.ids.begin(),p.ids.end(),1381228)!=p.ids.end()) ++remaining;
      local.push_back(p.points);
      markers.push_back(p.tol);
    }
    const auto samples=cad.SampleWall(local,markers,strict,tolerances);
    if (samples.forward.size()!=local.size() || local.empty()) throw std::runtime_error("Missing forward result");
    double ratio=0.;
    for (size_t i=0;i<local.size();++i) ratio=std::max(ratio,samples.forward[i]/markers[i]);
    if (!world.rank) std::cout<<"NEW_WALL size="<<panels.size()<<" patch="<<local.size()<<" old_edge="<<remaining
                              <<" forward_ratio="<<ratio<<std::endl;
    if (remaining || !(ratio<=1)) throw std::runtime_error("Local CAD check failed");
  }
};
}  // namespace SU2NativeLocal3D

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    if (argc!=2 || SU2_MPI::GetSize()!=6) throw std::runtime_error("Expected STEP path and six processes");
    const auto start=MPI_Wtime();
    const auto* configured = std::getenv("STUDY_MODEL_MIB");
    if (!configured || std::string(configured)!="196608") throw std::runtime_error("Missing modeled ceiling");
    const auto modeled = std::stoull(configured)<<20;
    const auto ceiling=size_t(19073)<<20;
    ReferenceState state;
    bool loaded=false;
    size_t peak=0;
    std::string reason;
    if (!LoadReference("../goal_fresh2/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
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
    World world(MPI_COMM_WORLD);
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(world,"../goal_fresh2/prebl.bin",ref,ceiling,base,reason)) throw std::runtime_error(reason);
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
    const auto model=att.model;
    std::map<int,int> spec;
    const std::vector<std::string> markers{"Fuselage","WingLower","WingUpper","WingTEIB","WingTEOB","WingTip"};
    for (size_t i=0;i<state.marker_names.size();++i) {
      auto it=std::find(markers.begin(),markers.end(),state.marker_names[i]);
      if (it!=markers.end()) spec[i]=int(it-markers.begin());
    }
    if (spec.size()!=markers.size()) throw std::runtime_error("Wall spec inventory");
    bl::MemoryBudget mem{modeled,0,sizeof(Owned::value_type)+4*sizeof(void*)};
    auto announce=[&](const std::string& stage) {
      struct rusage usage{};
      if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("Reading peak");
      const auto sum=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
      std::ostringstream msg;
      msg<<stage<<" rank="<<world.rank<<" peak_KiB="<<usage.ru_maxrss<<" sum_KiB="<<sum
         <<" modeled="<<mem.maximum_bytes<<" cells="<<base.working.size()<<" wall="<<base.wall_faces
         <<" elapsed="<<MPI_Wtime()-start;
      std::cout<<msg.str()<<std::endl;
      if (sum>19073*1024 || MPI_Wtime()-start>5400) throw std::runtime_error("Resource limit");
    };
    uint64_t pending=0;
    announce("ATTACHED");
    {
      bl::StateSurfaceGeometry input(ref,budget);
      bl::CheckJunctions(world,input);
    }
    announce("ENDPOINTS");
    {
      bl::StateSurfaceGeometry probe(base.reference,budget);
      bl::CheckCuts(world,*ref->Parameters(),*params,probe);
    }
    announce("CHAINS");
    {
      bl::StateSurfaceGeometry geometry(base.reference,std::move(budget));
      pending=bl::SurfaceFixtureAccess::Replay(world,base,geometry,mem,*model,active,tolerances,spec);
      pending=world.reduce<uint64_t>(pending,CPassiveComm::Op::SUM);
      mem.caller_bytes=0;
      const auto held=OwnedStorageBytes(base.working);
      const auto checked=bl::VerifyPassContact(world,base.working,mem,held+geometry.ResidentBytes(),true);
      geometry.Exchange(world,mem,held);
      auto rebuilt=bl::BuildSurfaceState(world,base.working,geometry,mem,held,true,true);
      if (!rebuilt.state) throw std::runtime_error("No committed change to certify");
      if (rebuilt.state) base.reference=base.reference->WithParameterState(rebuilt.state);
      base.wall_faces=bl::SurfaceFixtureAccess::Wall(world,base,geometry).size();
      if (!world.rank) std::cout<<"MODIFIED splits="<<rebuilt.splits<<" verify="<<checked.verify_calls<<std::endl;
    }
    announce("REBUILT");
    if (!bl::WriteBLFreeBase(world,"result.bin",base,reason)) throw std::runtime_error(reason);
    const auto count=base.wall_faces;
    base=bl::BLFreeBase{};
    if (!bl::ReadBLFreeBase(world,"result.bin",ref,ceiling,base,reason) || count!=base.wall_faces)
      throw std::runtime_error("Reread "+reason);
    if (!bl::WriteBLFreeBase(world,"roundtrip.bin",base,reason)) throw std::runtime_error(reason);
    announce("RESTORED");
    SU2NativeGeometry::AtlasBudget review;
    review.maximum_bytes=modeled;
    review.caller_bytes=OwnedStorageBytes(base.working);
    review.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
    review.maximum_work=65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    review.within_time=[&]{return MPI_Wtime()-start<5400;};
    bl::StateSurfaceGeometry restored(base.reference,std::move(review));
    auto wall=bl::SurfaceFixtureAccess::Wall(world,base,restored);
    if (wall.size()!=count) throw std::runtime_error("Stale panel count");
    if (pending) {
      if (!world.rank) std::cout<<"UNRESOLVED ranks="<<pending<<std::endl;
    } else bl::SurfaceFixtureAccess::Certify(world,wall,spec,*model,active,tolerances,table.Strict());
    active_marker_tolerance=nullptr;
    announce("JOINT_STOP");
  } catch (const CElectedFailure& e) {
    std::cerr<<"Collective error "<<e.message<<std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  } catch (const std::exception& e) {
    std::cerr << "Replay exception " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
  return 0;
}
