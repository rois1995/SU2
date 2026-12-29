#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../include/adaptation/CNativeReferenceIO3D.hpp"
#include "../../include/adaptation/CNativeLocalBL3D.hpp"
#include "../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../include/parallelization/mpi_structure.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/resource.h>
#include <unordered_set>

using namespace SU2Native3D;
namespace bl = SU2NativeLocal3D;
void Inspect(const std::shared_ptr<const PlanarReference>& ref, const std::string& name, size_t ceiling) {
  SU2NativeGeometry::AtlasBudget budget;
  budget.maximum_bytes = ceiling;
  budget.maximum_integer_bits = bl::SurfaceAtlasIntegerBits();
  budget.maximum_work = 65ull * 1224216 * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
  bl::StateSurfaceGeometry geometry(ref, std::move(budget));
  const auto& state = geometry.State();
  const auto& att = *state.CADAttachment();
  const auto& cad = *att.model;
  std::vector<int> shared;
  for (int e : cad.FaceIncidentEdges(6)) {
    const auto ids = cad.EdgeFaces(e);
    if (ids.first==17 || ids.second==17) shared.push_back(e);
  }
  std::ofstream faces(name+"-faces.csv"), points(name+"-points.csv");
  for (auto file : {&faces,&points}) file->exceptions(std::ios::failbit | std::ios::badbit);
  faces << "a,b,c,face,ab,bc,ca,frozen_ab,frozen_bc,frozen_ca\n";
  points << "id,x,y,z,dim,assoc,entity,edge,t,d,px,py,pz\n" << std::setprecision(17);
  std::set<Id> done;
  for (const auto& pair : state.Surface()) {
    const auto& face = pair.second;
    if (state.Geometry().Reference().Get(face.facet).marker!=2) continue;
    const auto& v = face.v;
    faces << v[0] << ',' << v[1] << ',' << v[2] << ',' << geometry.CADFaceForFacet(face.facet);
    for (bool frozen : {false,true}) for (unsigned i=0; i<3; ++i) {
      auto ids = std::minmax(v[i], v[(i+1)%3]);
      const Edge e{ids.first,ids.second};
      faces << ',' << (frozen?geometry.FrozenSeamEdge(e):geometry.Feature(e));
    }
    faces << '\n';
    for (Id id : v) if (done.insert(id).second) {
      const auto p = geometry.Find(id)->node.p;
      int edge = -1;
      double t = 0., distance = 1.e30;
      Point foot{};
      for (int candidate : shared) {
        double r, d;
        Point q{};
        if (cad.ProjectOnSpecificEdgeParam(p,candidate,q,r,d) && d<distance) {
          foot=q; distance=d; t=r; edge=candidate;
        }
      }
      const auto it=att.vertex_associations.find(id);
      const auto binding=it==att.vertex_associations.end()?SU2NativeCAD::CADEntityAssociation{}:it->second;
      points << id << ',' << p.x << ',' << p.y << ',' << p.z << ',' << geometry.Dimension(id)
             << ',' << int(binding.dim) << ',' << binding.entity_id << ',' << edge << ',' << t << ',' << distance
             << ',' << foot.x << ',' << foot.y << ',' << foot.z << '\n';
    }
  }
  faces.close();
  points.close();
  std::cout << "SEAM " << name << " smooth=" << cad.FacesSmoothAdjacent(6,17) << " edges=" << shared.size()
            << " angle=" << state.Mobility().angle << " vertices=" << done.size() << std::endl;
  if (state.Mobility().angle!=60 || done.empty()) throw std::runtime_error("Wrong mobility or empty wall");
}
int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    using namespace SU2Native3D;
    namespace bl=SU2NativeLocal3D;
    if (argc!=2 || SU2_MPI::GetSize()!=1) throw std::runtime_error("Expected STEP path and one process");
    const auto start=MPI_Wtime();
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
    Inspect(ref,"original",ceiling);
    const std::pair<std::string,std::string> checkpoints[] = {
        {"prepared","../goal_curve1/input.bin"}, {"rim","../goal_rim1/result.bin"},
        {"surface","../goal_surface2/prebl.bin"}};
    for (const auto& pair : checkpoints) {
      bl::BLFreeBase base;
      if (!bl::ReadBLFreeBase(world,pair.second,ref,ceiling,base,reason)) throw std::runtime_error(pair.first+" "+reason);
      Inspect(base.reference,pair.first,ceiling);
    }
    active_marker_tolerance=nullptr;
    std::cout << "SEAM_STOP elapsed=" << MPI_Wtime()-start << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "SEAM_FAIL " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
}
