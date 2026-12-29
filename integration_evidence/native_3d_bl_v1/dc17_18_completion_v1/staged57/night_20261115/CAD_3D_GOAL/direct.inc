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

  static void Replay(World& world, BLFreeBase& base, StateSurfaceGeometry& geometry, MemoryBudget& budget,
                     const Model& cad,const std::set<int>& active,const std::map<int,double>& tolerances,
                     const std::map<int,int>& spec) {
    auto panels=Wall(world,base,geometry);
    if (panels.size()!=base.wall_faces) throw std::runtime_error("Wall count");
    std::ifstream wall("../goal_curve1/prebl.csv");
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
      std::ifstream in(std::string("../goal_curve1/")+name+"-"+std::to_string(r)+".csv");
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
    std::set<SurfaceFaceKey> local;
    for (const auto face:mesh.PhysicalFaces()) {
      const auto f=mesh.SurfaceFaceAt(face);
      if (geometry.CADFaceForFacet(f.facet)>=0) local.insert(Key(f.v));
    }
    std::vector<Sample> samples;
    std::set<Id> region;
    size_t owned=0;
    for (size_t i:hit) {
      const auto key=Key(panels[i].ids);
      if (!local.count(key)) continue;
      ++owned;
      region.insert(key.begin(),key.end());
      const auto range=assigned.equal_range(key);
      for (auto it=range.first;it!=range.second;++it) samples.push_back(it->second);
    }
    if (world.reduce<uint64_t>(owned,CPassiveComm::Op::SUM)!=hit.size() ||
        world.reduce<uint64_t>(samples.size(),CPassiveComm::Op::SUM)!=assigned.size())
      throw std::runtime_error("Ownership of observations");
    std::ostringstream focused;
    focused<<"FOCUS rank="<<world.rank<<" hits="<<owned<<" samples="<<samples.size()
           <<" sent="<<shift.sent<<" received="<<shift.received<<" cells="<<cells.size();
    std::cout<<focused.str()<<std::endl;
    if (!owned) return;
    std::optional<LocalContactIndex> index;
    index.emplace(mesh,ContactFreshLimit,&stats.surface);
    const auto suffix="-"+std::to_string(world.rank)+".csv";
    std::ofstream edits("edits"+suffix),done("working"+suffix);
    for (auto out : {&edits,&done}) {
      out->exceptions(std::ios::failbit|std::ios::badbit);
      *out<<std::setprecision(17);
    }
    edits<<"round,a,b,before,after,operation,refusal,fraction\n";
    done<<"round,a,b,c,forward,inverse\n";
    struct Row {
      SurfaceFace face;
      Face v;
      Slot cell;
      unsigned side;
      double tol;
    };
    struct Offer {
      SurfaceEdge key;
      Edge e;
      size_t a,b,first;
      double before,after,fraction;
      Point position;
    };
    const auto ratio=[](const Sample& s,const Tri& p) {
      return std::sqrt(SU2NativeCAD::PointToTriangleDistSq(s.p,p[0],p[1],p[2]))/s.tol;
    };
    const auto start=MPI_Wtime();
    for (unsigned round=0;;++round) {
      std::vector<Row> rows;
      std::vector<Tri> tris;
      std::vector<double> limits;
      std::map<SurfaceEdge,std::vector<size_t>> adjacent;
      size_t wall_count=0;
      auto edge=[](Id a, Id b){return SurfaceEdge{std::min(a,b),std::max(a,b)};};
      for (const auto parent:mesh.PhysicalFaces()) {
        const auto f=mesh.SurfaceFaceAt(parent);
        if (geometry.CADFaceForFacet(f.facet)<0) continue;
        ++wall_count;
        auto key=f.v;
        std::sort(key.begin(),key.end());
        if (original.count(key) && std::none_of(key.begin(),key.end(),[&](Id p){return region.count(p);})) continue;
        const auto v=OrientedFace(mesh.Cells()[parent.cell].vertices,parent.face);
        for (unsigned j=0;j<3;++j) adjacent[edge(f.v[j],f.v[(j+1)%3])].push_back(rows.size());
        rows.push_back({f,v,parent.cell,parent.face,geometry.Tolerance(f.facet)});
        limits.push_back(rows.back().tol);
        tris.push_back({mesh.Points()[v[0]].node.p,mesh.Points()[v[1]].node.p,mesh.Points()[v[2]].node.p});
      }
      auto scan=[&] {
        ::values.clear();
        const auto cert=cad.CertifyHausdorff(tris,limits,geometry.Tolerance(),0.,&active,&tolerances,MPI_COMM_SELF);
        if (cert.failed_projections || ::values.size()!=tris.size()) throw std::runtime_error("Missing projection");
        return ::values;
      };
      auto error=scan();
      std::vector<double> rev(rows.size());
      std::vector<Point> peak(rows.size());
      size_t nf=0,ni=0;
      double mf=0,mi=0;
      for (const auto& s:samples) {
        size_t closest=0;
        double best=std::numeric_limits<double>::infinity();
        for (size_t i=0;i<rows.size();++i) {
          const double d=ratio(s,tris[i]);
          if (d<best) {closest=i;best=d;}
        }
        if (best>rev[closest]) { rev[closest]=best; peak[closest]=s.p; }
        ni+=best>1;
        mi=std::max(mi,best*s.tol);
      }
      std::set<SurfaceEdge> queue;
      for (size_t i=0;i<rows.size();++i) {
        const auto key=rows[i].face.v;
        nf+=error[i]>rows[i].tol;
        mf=std::max(mf,error[i]);
        error[i]/=rows[i].tol;
        done<<round<<','<<key[0]<<','<<key[1]<<','<<key[2]<<','<<error[i]<<','<<rev[i]<<'\n';
        error[i]=std::max(error[i],rev[i]);
        if (error[i]>1)
          for (int j=0;j<3;++j) queue.insert(edge(key[j],key[(j+1)%3]));
      }
      std::ostringstream progress;
      progress<<std::setprecision(17)<<"live rank="<<world.rank<<" step="<<round<<" wall="<<wall_count<<" local="<<rows.size()
               <<" forward="<<nf<<" inverse="<<ni<<" max_f="<<mf<<" max_i="<<mi<<" time="<<MPI_Wtime()-start;
      std::cout<<progress.str()<<std::endl;
      if (queue.empty() || round==40) break;
      // Include both parents, all four children and the unchanged local surroundings in the comparison.
      std::vector<Offer> trial;
      std::map<size_t,SurfaceRefusal> deferred;
      const auto postpone=[&](size_t a, size_t b, SurfaceRefusal why) {
        if (why!=SurfaceRefusal::Walk && why!=SurfaceRefusal::Validity) return;
        for (auto v:{a,b}) if (error[v]>1) deferred[v]=why;
      };
      for (const auto key:queue) {
        const auto& group=adjacent.at(key);
        if (group.size()!=2) continue;
        const size_t a=group[0],b=group[1];
        Edge e{};
        const auto& row=rows[a];
        for (int j=0;j<2;++j)
          e[j]=row.v[std::find(row.face.v.begin(),row.face.v.end(),key[j])-row.face.v.begin()];
        const auto p=mesh.Points()[e[0]].node,q=mesh.Points()[e[1]].node;
        const double before=std::max(error[a],error[b]);
        if (std::hypot(p.p.x-q.p.x,p.p.y-q.p.y,p.p.z-q.p.z)<2*geometry.Limit() ||
            mesh.DistanceMetricTooShort(e,stats)) {
          edits<<round<<','<<key[0]<<','<<key[1]<<','<<before<<",,floor,0,\n";
          continue;
        }
        const auto ring=mesh.EdgeRing(e,row.cell);
        const auto parents=mesh.SurfaceParents(e,ring);
        if (ring.border || parents.size()!=2) {
          edits<<round<<','<<key[0]<<','<<key[1]<<','<<before<<",,border,1,\n";
          continue;
        }
        const std::array<SurfaceFace,2> pair{mesh.SurfaceFaceAt(parents[0]),mesh.SurfaceFaceAt(parents[1])};
        if (mesh.ById(e)!=e ||
            std::set<SurfaceFaceKey>{Key(pair[0].v),Key(pair[1].v)}!=
            std::set<SurfaceFaceKey>{Key(row.face.v),Key(rows[b].face.v)})
          throw std::runtime_error("Mismatched surface parents");
        std::set<double> positions{.5};
        if (!geometry.Feature(key) && !geometry.FrozenSeamEdge(key) && !geometry.FindTrace(key)) {
          const Point d{q.p.x-p.p.x,q.p.y-p.p.y,q.p.z-p.p.z};
          for (auto i:group) if (rev[i]>1) {
            const Point z=peak[i];
            const double t=((z.x-p.p.x)*d.x+(z.y-p.p.y)*d.y+(z.z-p.p.z)*d.z)/(d.x*d.x+d.y*d.y+d.z*d.z);
            if (t>0 && t<1) positions.insert(t);
          }
        }
        for (double t:positions) {
          const auto proposal=geometry.PlaceOnChord({p,q},pair,ids.Peek(),t);
          if (!proposal.Accepted()) {
            postpone(a,b,proposal.refusal);
            std::cout<<"WALK edge="<<key[0]<<','<<key[1]<<" walk="<<int(proposal.walk)<<" why="<<proposal.reason<<std::endl;
            edits<<round<<','<<key[0]<<','<<key[1]<<','<<before<<",,place,"<<int(proposal.refusal)<<','<<t<<'\n';
            continue;
          }
          trial.push_back({key,e,a,b,tris.size(),before,0.,t,proposal.point.node.p});
          for (auto i:group) for (auto id:key) {
            Tri child=tris[i];
            const auto& v=rows[i].face.v;
            child[std::find(v.begin(),v.end(),id)-v.begin()]=proposal.point.node.p;
            tris.push_back(child);
            limits.push_back(rows[i].tol);
          }
        }
      }
      const auto predicted=trial.empty()?std::vector<double>{}:scan();
      for (auto& offer:trial) {
        for (size_t j=offer.first;j<offer.first+4;++j)
          offer.after=std::max(offer.after,predicted[j]/limits[j]);
        for (const auto& s:samples) {
          const double old=std::min(ratio(s,tris[offer.a]),ratio(s,tris[offer.b]));
          double best=std::numeric_limits<double>::infinity();
          for (size_t i=0;i<rows.size();++i)
            if (i!=offer.a && i!=offer.b) best=std::min(best,ratio(s,tris[i]));
          if (best<old) continue;
          for (size_t j=offer.first;j<offer.first+4;++j) best=std::min(best,ratio(s,tris[j]));
          offer.after=std::max(offer.after,best);
        }
      }
      std::sort(trial.begin(),trial.end(),[](const auto& x,const auto& y) {
        return std::make_tuple(-x.before,x.after,x.key,std::abs(x.fraction-.5),x.fraction)<std::make_tuple(-y.before,y.after,y.key,std::abs(y.fraction-.5),y.fraction);
      });
      bool changed=false;
      for (const auto& offer:trial) {
        edits<<round<<','<<offer.key[0]<<','<<offer.key[1]<<','<<offer.before<<','<<offer.after;
        if (!(offer.after<offer.before-1e-4)) {
          edits<<",gain,0,"<<offer.fraction<<'\n';
          continue;
        }
        ContactContext contact{*index,&remote};
        const auto next=ids.Peek();
        const auto n=mesh.Points().size();
        const auto result=mesh.SplitSurface(offer.e,rows[offer.a].cell,geometry,ids,++mesh.sweep_,admission.cell_limit,
                                            stats.surface,false,true,nullptr,HandoverMetricEdge,&contact,offer.fraction);
        edits<<",split,"<<int(result)<<','<<offer.fraction<<std::endl;
        postpone(offer.a,offer.b,result);
        if (result==SurfaceRefusal::None) {
          const auto& node=mesh.Points().back().node;
          if (mesh.Points().size()!=n+1 || node.id!=next || node.p.x!=offer.position.x ||
              node.p.y!=offer.position.y || node.p.z!=offer.position.z)
            throw std::runtime_error("Committed split differs from its evaluated point");
          for (auto i:{offer.a,offer.b}) region.insert(rows[i].face.v.begin(),rows[i].face.v.end());
          changed=true;
          break;
        }
      }
      if (changed) continue;
      if (deferred.empty()) break;
      index.reset();
      mesh.cad_defect_candidates_.clear();
      mesh.cad_candidates_populated_=true;
      mesh.cad_modified_verts_.clear();
      for (const auto& [i,why]:deferred) {
        const auto& row=rows[i];
        const auto& p=tris[i];
        const Point a{p[1].x-p[0].x,p[1].y-p[0].y,p[1].z-p[0].z};
        const Point b{p[2].x-p[0].x,p[2].y-p[0].y,p[2].z-p[0].z};
        const double area=.5*std::hypot(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
        mesh.cad_defect_candidates_.push_back({row.cell,row.side,geometry.CADFaceForFacet(row.face.facet),
                                               error[i]*row.tol,row.tol,area,why});
      }
      const auto made=mesh.CADPatchWork(geometry,ids,admission.cell_limit,stats,&remote);
      std::cout<<"deferred="<<deferred.size()<<" restored="<<made<<std::endl;
      if (!made) break;
      index.emplace(mesh,ContactFreshLimit,&stats.surface);
    }
    edits.close();
    done.close();
    mesh.Check();
    mesh.WriteBack(cells,new_cells);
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
    const auto t=MPI_Wtime();
    const auto cert=cad.CertifyHausdorff(tris,limits,strict,0.,&active,&tolerances,world.comm);
    std::ostringstream result;
    result<<std::setprecision(17)<<"AUDIT rank="<<world.rank<<" wall="<<tris.size()
          <<" verdict="<<int(cert.verdict)<<" faces="<<cert.covered_cad_faces<<"/"<<cert.expected_cad_faces
          <<" samples="<<cert.cad_ref_samples_checked<<" m2s_fail="<<cert.mesh_exceeding_tol
          <<" s2m_fail="<<cert.cad_exceeding_tol<<" max_m2s="<<cert.mesh_to_cad_max
          <<" sampled_s2m="<<cert.cad_to_mesh_sampled_max<<" s2m="<<cert.cad_to_mesh_max
          <<" open_mesh="<<cert.unproven_mesh_triangles<<" open_cad="<<cert.unproven_cad_cells
          <<" depth="<<cert.depth_exhausted_cells<<" failed="<<cert.failed_projections
          <<" exceptions="<<cert.occt_exceptions<<" tiles="<<cert.continuous_tiles<<" seconds="<<MPI_Wtime()-t;
    std::cout<<result.str()<<std::endl;
    if (cert.mesh_triangles_checked!=tris.size() || cert.expected_cad_faces!=active.size())
      throw std::runtime_error("Incomplete inventory");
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
    if (!LoadReference("../goal_curve1/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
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
    if (!bl::ReadBLFreeBase(world,"../goal_curve1/prebl.bin",ref,ceiling,base,reason)) throw std::runtime_error(reason);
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
    announce("ATTACHED");
    {
      bl::StateSurfaceGeometry geometry(base.reference,std::move(budget));
      bl::SurfaceFixtureAccess::Replay(world,base,geometry,mem,*model,active,tolerances,spec);
      mem.caller_bytes=0;
      const auto held=OwnedStorageBytes(base.working);
      const auto checked=bl::VerifyPassContact(world,base.working,mem,held+geometry.ResidentBytes(),true);
      geometry.Exchange(world,mem,held);
      auto rebuilt=bl::BuildSurfaceState(world,base.working,geometry,mem,held,true,true);
      if (!rebuilt.state) throw std::runtime_error("No committed change to certify");
      base.reference=base.reference->WithParameterState(rebuilt.state);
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
    bl::SurfaceFixtureAccess::Certify(world,wall,spec,*model,active,tolerances,table.Strict());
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
